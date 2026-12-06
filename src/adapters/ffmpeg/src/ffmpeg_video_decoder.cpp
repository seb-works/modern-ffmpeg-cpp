#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <array>
#include <chrono>
#include <cstdint>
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
    // Fallback to first offered format if the hardware pixel format isn't supported for this stream
    return pix_fmts[0];
}

std::vector<AVHWDeviceType> candidate_hw_types(domain::HwAccelMode mode) {
    switch (mode) {
        case domain::HwAccelMode::None:
            return {};
        case domain::HwAccelMode::D3D11VA:
            return { AV_HWDEVICE_TYPE_D3D11VA };
        case domain::HwAccelMode::CUDA:
            return { AV_HWDEVICE_TYPE_CUDA };
        case domain::HwAccelMode::VAAPI:
            return { AV_HWDEVICE_TYPE_VAAPI };
        case domain::HwAccelMode::VideoToolbox:
            return { AV_HWDEVICE_TYPE_VIDEOTOOLBOX };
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
        if (!cfg) {
            return AV_PIX_FMT_NONE;
        }
        if ((cfg->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) &&
            cfg->device_type == hw_type) {
            return cfg->pix_fmt;
        }
    }
}

AVPixelFormat to_av_pix_fmt(domain::PixelFormat fmt) noexcept {
    switch (fmt) {
        case domain::PixelFormat::RGB24:  return AV_PIX_FMT_RGB24;
        case domain::PixelFormat::RGBA32: return AV_PIX_FMT_RGBA;
    }
    return AV_PIX_FMT_RGB24;
}

int bytes_per_pixel(domain::PixelFormat fmt) noexcept {
    switch (fmt) {
        case domain::PixelFormat::RGB24:  return 3;
        case domain::PixelFormat::RGBA32: return 4;
    }
    return 3;
}

}  // namespace

domain::DecodeStats FfmpegVideoDecoder::decode_with_stats(
    const std::string& uri,
    const domain::VideoDecodeOptions& options,
    domain::IVideoSink& sink) {
    const auto start_tp = std::chrono::steady_clock::now();

    auto fmt_ctx = open_input(uri);

    const int video_stream_idx = av_find_best_stream(
        fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    check(video_stream_idx, "av_find_best_stream(video)");

    AVStream* video_stream = fmt_ctx->streams[video_stream_idx];
    const AVCodec* decoder = avcodec_find_decoder(video_stream->codecpar->codec_id);
    if (!decoder) {
        throw std::runtime_error("Unsupported video codec");
    }

    domain::DecodeStats stats;
    stats.codec_name = decoder->name ? decoder->name : "unknown";
    stats.width = video_stream->codecpar->width;
    stats.height = video_stream->codecpar->height;

    CodecContextPtr codec_ctx;
    BufferRefPtr hw_device_ctx;
    HwNegotiationState hw_state;

    // 1. Try requested hardware acceleration backends first
    const auto candidates = candidate_hw_types(options.hw_accel);
    for (AVHWDeviceType hw_type : candidates) {
        const AVPixelFormat hw_fmt = find_hw_pix_fmt_for_decoder(decoder, hw_type);
        if (hw_fmt == AV_PIX_FMT_NONE) {
            continue;
        }

        AVBufferRef* raw_hw = nullptr;
        if (av_hwdevice_ctx_create(&raw_hw, hw_type, nullptr, nullptr, 0) < 0) {
            continue;
        }
        BufferRefPtr candidate_hw(raw_hw);

        auto candidate_ctx = make_codec_context(decoder);
        if (avcodec_parameters_to_context(candidate_ctx.get(), video_stream->codecpar) < 0) {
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
            continue;
        }

        if (avcodec_open2(candidate_ctx.get(), decoder, nullptr) == 0) {
            codec_ctx = std::move(candidate_ctx);
            hw_device_ctx = std::move(candidate_hw);
            stats.used_hw_accel = true;
            const char* hw_name = av_hwdevice_get_type_name(hw_type);
            stats.backend_name = std::string("HW (") + (hw_name ? hw_name : "unknown") + ")";
            break;
        }
    }

    // 2. Fallback (or direct path when HwAccelMode::None) to Software (CPU) decoding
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

    SwsContextPtr sws_ctx;
    int sws_w = 0;
    int sws_h = 0;
    AVPixelFormat sws_src_fmt = AV_PIX_FMT_NONE;

    std::size_t delivered = 0;
    bool stop_requested = false;

    auto drain_frames = [&]() {
        while (!stop_requested) {
            const int ret = avcodec_receive_frame(codec_ctx.get(), raw_frame.get());
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                break;
            }
            check(ret, "avcodec_receive_frame");

            const bool is_key = (raw_frame->flags & AV_FRAME_FLAG_KEY) != 0;
            if (options.keyframes_only && !is_key) {
                av_frame_unref(raw_frame.get());
                continue;
            }

            AVFrame* src_frame = raw_frame.get();
            if (hw_state.target_hw_pix_fmt != AV_PIX_FMT_NONE &&
                raw_frame->format == hw_state.target_hw_pix_fmt) {
                // Transfer GPU surface (e.g. D3D11 / CUDA / VAAPI) to CPU memory (NV12 / P010)
                check(av_hwframe_transfer_data(sw_frame.get(), raw_frame.get(), 0),
                      "av_hwframe_transfer_data");
                sw_frame->pts = raw_frame->pts;
                sw_frame->best_effort_timestamp = raw_frame->best_effort_timestamp;
                sw_frame->flags = raw_frame->flags;
                src_frame = sw_frame.get();
            }

            const auto src_fmt = static_cast<AVPixelFormat>(src_frame->format);
            if (!sws_ctx || sws_w != src_frame->width || sws_h != src_frame->height || sws_src_fmt != src_fmt) {
                sws_ctx.reset(sws_getContext(
                    src_frame->width, src_frame->height, src_fmt,
                    src_frame->width, src_frame->height, dst_fmt,
                    SWS_BILINEAR, nullptr, nullptr, nullptr));
                if (!sws_ctx) {
                    av_frame_unref(sw_frame.get());
                    av_frame_unref(raw_frame.get());
                    throw std::runtime_error("sws_getContext failed");
                }
                sws_w = src_frame->width;
                sws_h = src_frame->height;
                sws_src_fmt = src_fmt;
            }

            domain::VideoFrame out;
            out.width = src_frame->width;
            out.height = src_frame->height;
            out.format = options.output_format;
            out.stride = out.width * bpp;
            out.is_keyframe = is_key;
            out.frame_index = delivered;

            const int64_t pts = (src_frame->best_effort_timestamp != AV_NOPTS_VALUE)
                ? src_frame->best_effort_timestamp
                : src_frame->pts;
            if (pts != AV_NOPTS_VALUE) {
                out.pts_sec = static_cast<double>(pts) * av_q2d(video_stream->time_base);
            }

            out.data.resize(static_cast<std::size_t>(out.stride) * static_cast<std::size_t>(out.height));
            std::array<uint8_t*, 4> dst_data = { out.data.data(), nullptr, nullptr, nullptr };
            std::array<int, 4> dst_linesize = { out.stride, 0, 0, 0 };

            sws_scale(
                sws_ctx.get(),
                src_frame->data, src_frame->linesize,
                0, src_frame->height,
                dst_data.data(), dst_linesize.data());

            av_frame_unref(sw_frame.get());
            av_frame_unref(raw_frame.get());

            ++delivered;
            if (!sink.on_frame(out)) {
                stop_requested = true;
            }
            if (options.max_frames > 0 && delivered >= options.max_frames) {
                stop_requested = true;
            }
        }
    };

    while (!stop_requested) {
        const int read_ret = av_read_frame(fmt_ctx.get(), packet.get());
        if (read_ret == AVERROR_EOF) {
            break;
        }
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

    const auto end_tp = std::chrono::steady_clock::now();
    stats.frames_delivered = delivered;
    stats.elapsed_ms = std::chrono::duration<double, std::milli>(end_tp - start_tp).count();
    return stats;
}

}  // namespace mff::adapters::ffmpeg
