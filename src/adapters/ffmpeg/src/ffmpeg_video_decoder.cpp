#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"
#include "mff/adapters/ffmpeg/software_scaler.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace mff::adapters::ffmpeg {

namespace {

struct HwNegotiationState {
    AVPixelFormat target_hw_pix_fmt = AV_PIX_FMT_NONE;
};

AVPixelFormat select_hw_pixel_format(AVCodecContext* ctx, const AVPixelFormat* pix_fmts) {
    const auto* state = static_cast<const HwNegotiationState*>(ctx->opaque);
    if (state && state->target_hw_pix_fmt != AV_PIX_FMT_NONE) {
        for (const AVPixelFormat* p = pix_fmts; *p != AV_PIX_FMT_NONE; ++p) {
            if (*p == state->target_hw_pix_fmt) {
                return *p;
            }
        }
    }
    return pix_fmts[0];
}

std::vector<AVHWDeviceType> candidate_hw_types(domain::HwAccelMode mode) {
    switch (mode) {
        case domain::HwAccelMode::None:         return {};
        case domain::HwAccelMode::D3D11VA:      return { AV_HWDEVICE_TYPE_D3D11VA };
        case domain::HwAccelMode::CUDA:         return { AV_HWDEVICE_TYPE_CUDA };
        case domain::HwAccelMode::VAAPI:        return { AV_HWDEVICE_TYPE_VAAPI };
        case domain::HwAccelMode::VideoToolbox: return { AV_HWDEVICE_TYPE_VIDEOTOOLBOX };
        case domain::HwAccelMode::Auto:
#ifdef _WIN32
            return { AV_HWDEVICE_TYPE_D3D11VA, AV_HWDEVICE_TYPE_CUDA };
#elif defined(__APPLE__)
            return { AV_HWDEVICE_TYPE_VIDEOTOOLBOX };
#else
            return { AV_HWDEVICE_TYPE_VAAPI, AV_HWDEVICE_TYPE_CUDA };
#endif
    }
    return {};
}

AVPixelFormat find_hw_pix_fmt_for_decoder(const AVCodec* decoder, AVHWDeviceType hw_type) {
    for (int i = 0;; ++i) {
        const AVCodecHWConfig* cfg = avcodec_get_hw_config(decoder, i);
        if (!cfg) return AV_PIX_FMT_NONE;
        if ((cfg->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) &&
            cfg->device_type == hw_type) {
            return cfg->pix_fmt;
        }
    }
}

AVPixelFormat to_av_pix_fmt(domain::PixelFormat fmt) noexcept {
    return (fmt == domain::PixelFormat::RGBA32) ? AV_PIX_FMT_RGBA : AV_PIX_FMT_RGB24;
}

int bytes_per_pixel(domain::PixelFormat fmt) noexcept {
    return (fmt == domain::PixelFormat::RGBA32) ? 4 : 3;
}

void compute_output_dimensions(int src_w, int src_h, int max_width, int& out_w, int& out_h) noexcept {
    if (max_width > 0 && src_w > max_width) {
        out_w = (max_width / 2) * 2;
        if (out_w < 2) out_w = 2;
        const double scale = static_cast<double>(out_w) / static_cast<double>(src_w);
        out_h = (static_cast<int>(std::lround(static_cast<double>(src_h) * scale)) / 2) * 2;
        if (out_h < 2) out_h = 2;
    } else {
        out_w = src_w;
        out_h = src_h;
    }
}

void validate_options(const domain::VideoDecodeOptions& options, double duration_sec) {
    if (options.start_sec < 0.0) {
        throw std::invalid_argument("Invalid start_sec: must be >= 0");
    }
    if (options.end_sec < 0.0) {
        throw std::invalid_argument("Invalid end_sec: must be >= 0");
    }
    if (options.end_sec > 0.0 && options.end_sec < options.start_sec) {
        throw std::invalid_argument("Invalid range: end_sec must be >= start_sec");
    }
    if (options.interval_sec < 0.0) {
        throw std::invalid_argument("Invalid interval_sec: must be >= 0");
    }
    if (options.max_width < 0) {
        throw std::invalid_argument("Invalid max_width: must be >= 0");
    }
    for (double t : options.timestamps_sec) {
        if (t < 0.0 || std::isnan(t) || std::isinf(t)) {
            throw std::invalid_argument("Invalid timestamps_sec value: must be finite and >= 0");
        }
        if (duration_sec > 0.0 && t > duration_sec + 0.5) {
            std::ostringstream oss;
            oss << "Requested timestamp " << t << "s exceeds media duration (" << duration_sec << "s)";
            throw std::invalid_argument(oss.str());
        }
    }
    if (duration_sec > 0.0 && options.start_sec > duration_sec + 0.5) {
        std::ostringstream oss;
        oss << "Requested start_sec " << options.start_sec << "s exceeds media duration (" << duration_sec << "s)";
        throw std::invalid_argument(oss.str());
    }
}

std::vector<double> build_seek_targets(const domain::VideoDecodeOptions& options, double duration_sec) {
    std::vector<double> targets;
    if (!options.timestamps_sec.empty()) {
        targets = options.timestamps_sec;
        if (options.max_frames > 0 && targets.size() > options.max_frames) {
            targets.resize(options.max_frames);
        }
        return targets;
    }

    const double eff_end = (options.end_sec > 0.0)
        ? ((duration_sec > 0.0) ? std::min(options.end_sec, duration_sec) : options.end_sec)
        : duration_sec;

    if (options.interval_sec > 0.0) {
        if (eff_end <= options.start_sec) {
            targets.push_back(options.start_sec);
            return targets;
        }
        const std::size_t cap = (options.max_frames > 0) ? options.max_frames : 100;
        for (double t = options.start_sec; t <= eff_end + 1e-6 && targets.size() < cap; t += options.interval_sec) {
            targets.push_back(t);
        }
        return targets;
    }

    if (options.even_spread) {
        const std::size_t count = (options.max_frames > 0) ? options.max_frames : 5;
        if (eff_end <= options.start_sec || count <= 1) {
            targets.push_back(options.start_sec);
            return targets;
        }
        const double span = eff_end - options.start_sec;
        const double pad = span * 0.05;
        const double lo = options.start_sec + pad;
        const double hi = eff_end - pad;
        for (std::size_t i = 0; i < count; ++i) {
            const double ratio = static_cast<double>(i) / static_cast<double>(count - 1);
            targets.push_back(lo + (hi - lo) * ratio);
        }
        return targets;
    }

    return targets;
}

}  // namespace

domain::DecodeStats FfmpegVideoDecoder::decode_with_stats(
    const std::string& uri,
    const domain::VideoDecodeOptions& options,
    domain::IVideoSink& sink) {
    const auto start_tp = std::chrono::steady_clock::now();

    auto fmt_ctx = open_input(uri);

    const double duration_sec = (fmt_ctx->duration != AV_NOPTS_VALUE && fmt_ctx->duration > 0)
        ? (static_cast<double>(fmt_ctx->duration) / AV_TIME_BASE)
        : -1.0;

    validate_options(options, duration_sec);

    const int video_stream_idx = av_find_best_stream(
        fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    check(video_stream_idx, "av_find_best_stream(video)");

    AVStream* video_stream = fmt_ctx->streams[video_stream_idx];
    const AVCodec* decoder = avcodec_find_decoder(video_stream->codecpar->codec_id);
    if (!decoder) {
        throw std::runtime_error(
            "Unsupported video codec: " + describe_codec_id(video_stream->codecpar->codec_id));
    }

    domain::DecodeStats stats;
    stats.codec_name = decoder->name ? decoder->name : "unknown";
    stats.width = video_stream->codecpar->width;
    stats.height = video_stream->codecpar->height;

    CodecContextPtr codec_ctx;
    BufferRefPtr hw_device_ctx;
    HwNegotiationState hw_state;

    const char* hw_device_arg = options.hw_device.empty() ? nullptr : options.hw_device.c_str();
    const auto candidates = candidate_hw_types(options.hw_accel);
    for (AVHWDeviceType hw_type : candidates) {
        const char* hw_name_c = av_hwdevice_get_type_name(hw_type);
        const std::string hw_name = hw_name_c ? hw_name_c : "unknown";

        const AVPixelFormat hw_fmt = find_hw_pix_fmt_for_decoder(decoder, hw_type);
        if (hw_fmt == AV_PIX_FMT_NONE) {
            stats.hw_attempts.push_back(domain::HwInitAttempt{
                hw_name,
                "hw_config",
                0,
                "decoder '" + stats.codec_name + "' does not advertise HW_DEVICE_CTX support for " + hw_name
            });
            continue;
        }

        AVBufferRef* raw_hw = nullptr;
        const int hw_ret = av_hwdevice_ctx_create(&raw_hw, hw_type, hw_device_arg, nullptr, 0);
        if (hw_ret < 0) {
            std::string reason = error_string(hw_ret);
            if (!options.hw_device.empty()) {
                reason += " (device='" + options.hw_device + "')";
            }
            stats.hw_attempts.push_back(domain::HwInitAttempt{
                hw_name,
                "hwdevice_ctx_create",
                hw_ret,
                std::move(reason)
            });
            continue;
        }
        BufferRefPtr candidate_hw(raw_hw);

        auto candidate_ctx = make_codec_context(decoder);
        const int par_ret = avcodec_parameters_to_context(candidate_ctx.get(), video_stream->codecpar);
        if (par_ret < 0) {
            stats.hw_attempts.push_back(domain::HwInitAttempt{
                hw_name,
                "parameters_to_context",
                par_ret,
                error_string(par_ret)
            });
            continue;
        }
        if (options.keyframes_only) {
            candidate_ctx->skip_frame = AVDISCARD_NONKEY;
        }

        hw_state.target_hw_pix_fmt = hw_fmt;
        candidate_ctx->opaque = &hw_state;
        candidate_ctx->get_format = select_hw_pixel_format;
        candidate_ctx->hw_device_ctx = av_buffer_ref(candidate_hw.get());
        if (!candidate_ctx->hw_device_ctx) {
            stats.hw_attempts.push_back(domain::HwInitAttempt{
                hw_name,
                "hw_device_ref",
                AVERROR(ENOMEM),
                "av_buffer_ref(hw_device_ctx) returned null"
            });
            continue;
        }

        const int open_ret = avcodec_open2(candidate_ctx.get(), decoder, nullptr);
        if (open_ret == 0) {
            codec_ctx = std::move(candidate_ctx);
            hw_device_ctx = std::move(candidate_hw);
            stats.used_hw_accel = true;
            stats.backend_name = "HW (" + hw_name + ")";
            break;
        }

        stats.hw_attempts.push_back(domain::HwInitAttempt{
            hw_name,
            "avcodec_open2",
            open_ret,
            error_string(open_ret)
        });
    }

    if (!codec_ctx) {
        if (options.hw_accel != domain::HwAccelMode::None) {
            stats.fell_back_to_sw = true;
        }
        hw_state.target_hw_pix_fmt = AV_PIX_FMT_NONE;
        codec_ctx = make_codec_context(decoder);
        check(avcodec_parameters_to_context(codec_ctx.get(), video_stream->codecpar),
              "avcodec_parameters_to_context");
        if (options.keyframes_only) {
            codec_ctx->skip_frame = AVDISCARD_NONKEY;
        }
        check(avcodec_open2(codec_ctx.get(), decoder, nullptr), "avcodec_open2(sw)");
        stats.used_hw_accel = false;
        stats.backend_name = "SW (cpu)";
    }

    auto packet = make_packet();
    auto raw_frame = make_frame();
    auto sw_frame = make_frame();

    const AVPixelFormat dst_fmt = to_av_pix_fmt(options.output_format);
    const int bpp = bytes_per_pixel(options.output_format);

    SoftwareScaler scaler;

    std::size_t delivered = 0;

    auto convert_and_emit = [&](AVFrame* avf, bool is_key, double pts_sec) -> bool {
        AVFrame* src_frame = avf;
        if (hw_state.target_hw_pix_fmt != AV_PIX_FMT_NONE &&
            avf->format == hw_state.target_hw_pix_fmt) {
            check(av_hwframe_transfer_data(sw_frame.get(), avf, 0), "av_hwframe_transfer_data");
            sw_frame->pts = avf->pts;
            sw_frame->best_effort_timestamp = avf->best_effort_timestamp;
            sw_frame->flags = avf->flags;
            sw_frame->colorspace = avf->colorspace;
            sw_frame->color_range = avf->color_range;
            sw_frame->color_trc = avf->color_trc;
            sw_frame->color_primaries = avf->color_primaries;
            src_frame = sw_frame.get();
        }

        int out_w = 0;
        int out_h = 0;
        compute_output_dimensions(src_frame->width, src_frame->height, options.max_width, out_w, out_h);

        ScaleSpec spec{};
        spec.src_width = src_frame->width;
        spec.src_height = src_frame->height;
        spec.src_format = static_cast<AVPixelFormat>(src_frame->format);
        spec.dst_width = out_w;
        spec.dst_height = out_h;
        spec.dst_format = dst_fmt;
        spec.flags = SWS_BILINEAR;
        spec.color.src_colorspace = src_frame->colorspace;
        spec.color.dst_colorspace = AVCOL_SPC_RGB;
        spec.color.src_range = src_frame->color_range;
        spec.color.dst_range = AVCOL_RANGE_UNSPECIFIED;
        spec.color.primaries = src_frame->color_primaries;
        spec.color.transfer = src_frame->color_trc;
        scaler.configure(spec);

        domain::VideoFrame out;
        out.width = out_w;
        out.height = out_h;
        out.format = options.output_format;
        out.stride = out_w * bpp;
        out.is_keyframe = is_key;
        out.frame_index = delivered;
        out.pts_sec = pts_sec;
        out.timestamp.time_base = domain::Rational{video_stream->time_base.num, video_stream->time_base.den};
        {
            const int64_t raw_pts = (src_frame->best_effort_timestamp != AV_NOPTS_VALUE)
                ? src_frame->best_effort_timestamp
                : src_frame->pts;
            out.timestamp.pts = (raw_pts != AV_NOPTS_VALUE) ? raw_pts : domain::kNoPts;
            out.timestamp.dts = (src_frame->pkt_dts != AV_NOPTS_VALUE) ? src_frame->pkt_dts : domain::kNoPts;
#if LIBAVUTIL_VERSION_MAJOR >= 58
            out.timestamp.duration = src_frame->duration;
#endif
        }

        out.data.resize(static_cast<std::size_t>(out.stride) * static_cast<std::size_t>(out.height));
        std::array<uint8_t*, 4> dst_data = { out.data.data(), nullptr, nullptr, nullptr };
        std::array<int, 4> dst_linesize = { out.stride, 0, 0, 0 };

        scaler.scale(
            const_cast<const uint8_t* const*>(src_frame->data),
            src_frame->linesize,
            dst_data.data(),
            dst_linesize.data());

        av_frame_unref(sw_frame.get());
        stats.width = out_w;
        stats.height = out_h;
        ++delivered;
        return sink.on_frame(out);
    };

    auto frame_pts_sec = [&](const AVFrame* f) -> double {
        const int64_t pts = (f->best_effort_timestamp != AV_NOPTS_VALUE)
            ? f->best_effort_timestamp
            : f->pts;
        return (pts != AV_NOPTS_VALUE) ? (static_cast<double>(pts) * av_q2d(video_stream->time_base)) : 0.0;
    };

    const auto seek_targets = build_seek_targets(options, duration_sec);

    if (!seek_targets.empty()) {
        // Multi-point fast seek mode (timestamps_sec / interval_sec / even_spread)
        bool stop_all = false;
        for (double target_sec : seek_targets) {
            if (stop_all) break;

            const double tb = av_q2d(video_stream->time_base);
            const int64_t seek_ts = (tb > 0.0) ? static_cast<int64_t>(target_sec / tb) : 0;
            check(av_seek_frame(fmt_ctx.get(), video_stream_idx, seek_ts, AVSEEK_FLAG_BACKWARD),
                  "av_seek_frame");
            avcodec_flush_buffers(codec_ctx.get());

            bool got_target_frame = false;
            auto try_receive = [&]() {
                while (!got_target_frame) {
                    const int ret = avcodec_receive_frame(codec_ctx.get(), raw_frame.get());
                    if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
                    check(ret, "avcodec_receive_frame");

                    const bool is_key = (raw_frame->flags & AV_FRAME_FLAG_KEY) != 0;
                    const double pts_sec = frame_pts_sec(raw_frame.get());

                    bool accept = false;
                    if (options.keyframes_only) {
                        accept = is_key;
                    } else {
                        accept = (pts_sec >= target_sec - 0.02);
                    }

                    if (accept) {
                        const bool keep_going = convert_and_emit(raw_frame.get(), is_key, pts_sec);
                        got_target_frame = true;
                        if (!keep_going) stop_all = true;
                    }
                    av_frame_unref(raw_frame.get());
                }
            };

            while (!got_target_frame) {
                const int read_ret = av_read_frame(fmt_ctx.get(), packet.get());
                if (read_ret == AVERROR_EOF) {
                    check(avcodec_send_packet(codec_ctx.get(), nullptr), "avcodec_send_packet(seek flush)");
                    try_receive();
                    break;
                }
                check(read_ret, "av_read_frame");

                if (packet->stream_index == video_stream_idx) {
                    const int send_ret = avcodec_send_packet(codec_ctx.get(), packet.get());
                    av_packet_unref(packet.get());
                    check(send_ret, "avcodec_send_packet");
                    try_receive();
                } else {
                    av_packet_unref(packet.get());
                }
            }
        }
    } else {
        // Sequential (or range-bounded) decode mode
        if (options.start_sec > 0.0) {
            const double tb = av_q2d(video_stream->time_base);
            const int64_t seek_ts = (tb > 0.0) ? static_cast<int64_t>(options.start_sec / tb) : 0;
            check(av_seek_frame(fmt_ctx.get(), video_stream_idx, seek_ts, AVSEEK_FLAG_BACKWARD),
                  "av_seek_frame(start_sec)");
            avcodec_flush_buffers(codec_ctx.get());
        }

        bool stop_requested = false;
        auto drain_frames = [&]() {
            while (!stop_requested) {
                const int ret = avcodec_receive_frame(codec_ctx.get(), raw_frame.get());
                if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
                check(ret, "avcodec_receive_frame");

                const bool is_key = (raw_frame->flags & AV_FRAME_FLAG_KEY) != 0;
                const double pts_sec = frame_pts_sec(raw_frame.get());

                if (options.keyframes_only && !is_key) {
                    av_frame_unref(raw_frame.get());
                    continue;
                }
                if (options.start_sec > 0.0 && !options.keyframes_only && pts_sec < options.start_sec - 0.02) {
                    av_frame_unref(raw_frame.get());
                    continue;
                }
                if (options.end_sec > 0.0 && pts_sec > options.end_sec + 0.02) {
                    av_frame_unref(raw_frame.get());
                    stop_requested = true;
                    break;
                }

                const bool keep_going = convert_and_emit(raw_frame.get(), is_key, pts_sec);
                av_frame_unref(raw_frame.get());

                if (!keep_going || (options.max_frames > 0 && delivered >= options.max_frames)) {
                    stop_requested = true;
                }
            }
        };

        while (!stop_requested) {
            const int read_ret = av_read_frame(fmt_ctx.get(), packet.get());
            if (read_ret == AVERROR_EOF) break;
            check(read_ret, "av_read_frame");

            if (packet->stream_index == video_stream_idx) {
                const int send_ret = avcodec_send_packet(codec_ctx.get(), packet.get());
                av_packet_unref(packet.get());
                check(send_ret, "avcodec_send_packet");
                drain_frames();
            } else {
                av_packet_unref(packet.get());
            }
        }

        if (!stop_requested) {
            check(avcodec_send_packet(codec_ctx.get(), nullptr), "avcodec_send_packet(flush)");
            drain_frames();
        }
    }

    stats.frames_delivered = delivered;
    stats.elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start_tp).count();
    return stats;
}

}  // namespace mff::adapters::ffmpeg
