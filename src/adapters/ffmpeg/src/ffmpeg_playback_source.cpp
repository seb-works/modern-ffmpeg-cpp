#include "mff/adapters/ffmpeg/ffmpeg_playback_source.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <deque>
#include <stdexcept>
#include <string>
#include <vector>

namespace mff::adapters::ffmpeg {

namespace {

struct HwState {
    AVPixelFormat target_hw_pix_fmt = AV_PIX_FMT_NONE;
};

AVPixelFormat negotiate_hw_format(AVCodecContext* ctx, const AVPixelFormat* pix_fmts) {
    const auto* st = static_cast<const HwState*>(ctx->opaque);
    if (st && st->target_hw_pix_fmt != AV_PIX_FMT_NONE) {
        for (const AVPixelFormat* p = pix_fmts; *p != AV_PIX_FMT_NONE; ++p) {
            if (*p == st->target_hw_pix_fmt) {
                return *p;
            }
        }
    }
    return pix_fmts[0];
}

std::vector<AVHWDeviceType> hw_candidates(domain::HwAccelMode mode) {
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

AVPixelFormat find_hw_pix_fmt(const AVCodec* decoder, AVHWDeviceType hw_type) {
    for (int i = 0;; ++i) {
        const AVCodecHWConfig* cfg = avcodec_get_hw_config(decoder, i);
        if (!cfg) return AV_PIX_FMT_NONE;
        if ((cfg->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) &&
            cfg->device_type == hw_type) {
            return cfg->pix_fmt;
        }
    }
}

domain::ColorInfo extract_color_info(
    AVPixelFormat pix_fmt,
    AVColorSpace cs,
    AVColorRange cr,
    AVColorTransferCharacteristic trc,
    AVColorPrimaries pri) {
    domain::ColorInfo info;
    if (const char* name = av_get_pix_fmt_name(pix_fmt)) {
        info.pixel_format = name;
    }
    if (const AVPixFmtDescriptor* desc = av_pix_fmt_desc_get(pix_fmt)) {
        if (desc->nb_components > 0 && desc->comp[0].depth > 0) {
            info.bit_depth = desc->comp[0].depth;
        }
    }
    if (const char* s = av_color_space_name(cs)) {
        info.color_space = s;
    }
    if (const char* r = av_color_range_name(cr)) {
        info.color_range = r;
    }
    if (const char* t = av_color_transfer_name(trc)) {
        info.color_transfer = t;
    }
    if (const char* p = av_color_primaries_name(pri)) {
        info.color_primaries = p;
    }
    return info;
}

struct ChannelLayoutGuard {
    AVChannelLayout layout{};
    ~ChannelLayoutGuard() { av_channel_layout_uninit(&layout); }
};

int swr_convert_compat(
    SwrContext* ctx,
    uint8_t** out,
    int out_count,
    const uint8_t* const* in,
    int in_count) {
#if LIBSWRESAMPLE_VERSION_MAJOR >= 5
    return swr_convert(ctx, out, out_count, in, in_count);
#else
    return swr_convert(ctx, out, out_count, const_cast<const uint8_t**>(in), in_count);
#endif
}

}  // namespace

struct FfmpegPlaybackSource::Impl {
    FormatContextPtr fmt_ctx;
    int video_stream_idx = -1;
    int audio_stream_idx = -1;

    CodecContextPtr video_ctx;
    CodecContextPtr audio_ctx;
    BufferRefPtr hw_device_ctx;
    HwState hw_state;
    bool using_hw = false;
    std::string backend_name = "SW (cpu)";

    SwsContextPtr sws_ctx;
    int sws_w = 0;
    int sws_h = 0;
    AVPixelFormat sws_src_fmt = AV_PIX_FMT_NONE;

    SwrContextPtr swr_ctx;
    int audio_out_rate = 48000;
    int audio_out_channels = 2;

    PacketPtr packet;
    FramePtr raw_frame;
    FramePtr sw_frame;
    FramePtr yuv_frame;

    std::size_t video_frame_index = 0;
    std::size_t last_video_packet_bytes = 0;
    double default_frame_duration_sec = 1.0 / 30.0;
    double duration_sec = -1.0;
    bool eof_flushed = false;
    bool is_open = false;

    std::deque<domain::DecodedItem> pending;

    void reset() noexcept {
        pending.clear();
        sws_ctx.reset();
        swr_ctx.reset();
        yuv_frame.reset();
        sw_frame.reset();
        raw_frame.reset();
        packet.reset();
        audio_ctx.reset();
        video_ctx.reset();
        hw_device_ctx.reset();
        fmt_ctx.reset();
        video_stream_idx = -1;
        audio_stream_idx = -1;
        sws_w = 0;
        sws_h = 0;
        sws_src_fmt = AV_PIX_FMT_NONE;
        using_hw = false;
        backend_name = "SW (cpu)";
        video_frame_index = 0;
        last_video_packet_bytes = 0;
        eof_flushed = false;
        is_open = false;
    }

    domain::VideoFrame build_video_frame(AVFrame* src_frame) {
        AVFrame* cpu_frame = src_frame;
        if (using_hw && src_frame->format == hw_state.target_hw_pix_fmt) {
            av_frame_unref(sw_frame.get());
            check(av_hwframe_transfer_data(sw_frame.get(), src_frame, 0),
                  "av_hwframe_transfer_data(playback)");
            sw_frame->pts = src_frame->pts;
            sw_frame->best_effort_timestamp = src_frame->best_effort_timestamp;
            sw_frame->flags = src_frame->flags;
            sw_frame->colorspace = src_frame->colorspace;
            sw_frame->color_range = src_frame->color_range;
            sw_frame->color_trc = src_frame->color_trc;
            sw_frame->color_primaries = src_frame->color_primaries;
            cpu_frame = sw_frame.get();
        }

        const int w = cpu_frame->width;
        const int h = cpu_frame->height;
        const auto src_pix_fmt = static_cast<AVPixelFormat>(cpu_frame->format);

        AVFrame* yuv_src = cpu_frame;
        if (src_pix_fmt != AV_PIX_FMT_YUV420P) {
            if (!sws_ctx || sws_w != w || sws_h != h || sws_src_fmt != src_pix_fmt) {
                sws_ctx.reset(sws_getContext(
                    w, h, src_pix_fmt,
                    w, h, AV_PIX_FMT_YUV420P,
                    SWS_BILINEAR, nullptr, nullptr, nullptr));
                if (!sws_ctx) {
                    throw std::runtime_error(sws_context_error_message(
                        "sws_getContext(YUV420P)", w, h, src_pix_fmt, w, h, AV_PIX_FMT_YUV420P));
                }
                sws_w = w;
                sws_h = h;
                sws_src_fmt = src_pix_fmt;

                av_frame_unref(yuv_frame.get());
                yuv_frame->format = AV_PIX_FMT_YUV420P;
                yuv_frame->width = w;
                yuv_frame->height = h;
                check(av_frame_get_buffer(yuv_frame.get(), 32), "av_frame_get_buffer(YUV420P)");
            }
            check(av_frame_make_writable(yuv_frame.get()), "av_frame_make_writable(YUV420P)");
            sws_scale(
                sws_ctx.get(),
                cpu_frame->data, cpu_frame->linesize,
                0, h,
                yuv_frame->data, yuv_frame->linesize);
            yuv_src = yuv_frame.get();
        }

        domain::VideoFrame out;
        out.width = w;
        out.height = h;
        out.format = domain::PixelFormat::YUV420P;
        out.stride = w;
        out.u_stride = (w + 1) / 2;
        out.v_stride = (w + 1) / 2;
        out.frame_index = video_frame_index++;
        out.is_keyframe = (cpu_frame->flags & AV_FRAME_FLAG_KEY) != 0;
        out.packet_bytes = last_video_packet_bytes;
        last_video_packet_bytes = 0;

        const AVStream* vs = fmt_ctx->streams[video_stream_idx];
        const int64_t pts = (cpu_frame->best_effort_timestamp != AV_NOPTS_VALUE)
            ? cpu_frame->best_effort_timestamp
            : cpu_frame->pts;
        if (pts != AV_NOPTS_VALUE) {
            out.pts_sec = static_cast<double>(pts) * av_q2d(vs->time_base);
        } else {
            out.pts_sec = static_cast<double>(out.frame_index) * default_frame_duration_sec;
        }
        out.duration_sec = default_frame_duration_sec;

        // Report original decoded pixel format & color metadata for OSD telemetry
        const AVCodecParameters* vpar = vs->codecpar;
        out.color = extract_color_info(
            src_pix_fmt,
            cpu_frame->colorspace != AVCOL_SPC_UNSPECIFIED ? cpu_frame->colorspace : vpar->color_space,
            cpu_frame->color_range != AVCOL_RANGE_UNSPECIFIED ? cpu_frame->color_range : vpar->color_range,
            cpu_frame->color_trc != AVCOL_TRC_UNSPECIFIED ? cpu_frame->color_trc : vpar->color_trc,
            cpu_frame->color_primaries != AVCOL_PRI_UNSPECIFIED ? cpu_frame->color_primaries : vpar->color_primaries);

        // Tightly pack Y, U, V planes for zero-padding SDL_UpdateYUVTexture upload
        const int chroma_h = (h + 1) / 2;
        out.data.resize(static_cast<std::size_t>(out.stride) * static_cast<std::size_t>(h));
        out.u_data.resize(static_cast<std::size_t>(out.u_stride) * static_cast<std::size_t>(chroma_h));
        out.v_data.resize(static_cast<std::size_t>(out.v_stride) * static_cast<std::size_t>(chroma_h));

        for (int y = 0; y < h; ++y) {
            std::memcpy(
                out.data.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(out.stride),
                yuv_src->data[0] + static_cast<std::size_t>(y) * static_cast<std::size_t>(yuv_src->linesize[0]),
                static_cast<std::size_t>(out.stride));
        }
        for (int y = 0; y < chroma_h; ++y) {
            std::memcpy(
                out.u_data.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(out.u_stride),
                yuv_src->data[1] + static_cast<std::size_t>(y) * static_cast<std::size_t>(yuv_src->linesize[1]),
                static_cast<std::size_t>(out.u_stride));
            std::memcpy(
                out.v_data.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(out.v_stride),
                yuv_src->data[2] + static_cast<std::size_t>(y) * static_cast<std::size_t>(yuv_src->linesize[2]),
                static_cast<std::size_t>(out.v_stride));
        }

        return out;
    }

    void drain_video_decoder() {
        if (!video_ctx) return;
        while (true) {
            const int ret = avcodec_receive_frame(video_ctx.get(), raw_frame.get());
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                break;
            }
            check(ret, "avcodec_receive_frame(playback video)");
            domain::DecodedItem item;
            item.kind = domain::DecodedItem::Kind::Video;
            item.video = build_video_frame(raw_frame.get());
            pending.push_back(std::move(item));
            av_frame_unref(raw_frame.get());
        }
    }

    void emit_audio_chunk(const uint8_t* const* in_data, int in_samples, double pts_sec) {
        const int max_out = swr_get_out_samples(swr_ctx.get(), in_samples);
        if (max_out <= 0) return;

        domain::AudioBuffer buf;
        buf.sample_rate = audio_out_rate;
        buf.channels = audio_out_channels;
        buf.pts_sec = pts_sec;
        buf.pcm_s16.resize(static_cast<std::size_t>(max_out) * static_cast<std::size_t>(audio_out_channels));

        uint8_t* out_planes[1] = { reinterpret_cast<uint8_t*>(buf.pcm_s16.data()) };
        const int converted = swr_convert_compat(swr_ctx.get(), out_planes, max_out, in_data, in_samples);
        check(converted, "swr_convert(playback)");
        if (converted <= 0) return;

        buf.num_samples_per_channel = converted;
        buf.pcm_s16.resize(static_cast<std::size_t>(converted) * static_cast<std::size_t>(audio_out_channels));

        domain::DecodedItem item;
        item.kind = domain::DecodedItem::Kind::Audio;
        item.audio = std::move(buf);
        pending.push_back(std::move(item));
    }

    void drain_audio_decoder() {
        if (!audio_ctx || !swr_ctx) return;
        const AVStream* as = fmt_ctx->streams[audio_stream_idx];
        while (true) {
            const int ret = avcodec_receive_frame(audio_ctx.get(), raw_frame.get());
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                break;
            }
            check(ret, "avcodec_receive_frame(playback audio)");

            double pts_sec = 0.0;
            const int64_t pts = (raw_frame->best_effort_timestamp != AV_NOPTS_VALUE)
                ? raw_frame->best_effort_timestamp
                : raw_frame->pts;
            if (pts != AV_NOPTS_VALUE) {
                pts_sec = static_cast<double>(pts) * av_q2d(as->time_base);
            }

            emit_audio_chunk(
                const_cast<const uint8_t* const*>(raw_frame->extended_data),
                raw_frame->nb_samples,
                pts_sec);
            av_frame_unref(raw_frame.get());
        }
    }
};

FfmpegPlaybackSource::FfmpegPlaybackSource() : impl_(std::make_unique<Impl>()) {}
FfmpegPlaybackSource::~FfmpegPlaybackSource() { close(); }

domain::PlaybackStreamMeta FfmpegPlaybackSource::open(
    const std::string& uri,
    const domain::PlaybackSourceOptions& options) {
    impl_->reset();

    impl_->fmt_ctx = open_input(uri);
    impl_->packet = make_packet();
    impl_->raw_frame = make_frame();
    impl_->sw_frame = make_frame();
    impl_->yuv_frame = make_frame();

    domain::PlaybackStreamMeta meta;
    if (impl_->fmt_ctx->iformat && impl_->fmt_ctx->iformat->name) {
        meta.container_format = impl_->fmt_ctx->iformat->name;
    }
    if (impl_->fmt_ctx->duration != AV_NOPTS_VALUE && impl_->fmt_ctx->duration > 0) {
        meta.duration_sec = static_cast<double>(impl_->fmt_ctx->duration) / AV_TIME_BASE;
        impl_->duration_sec = meta.duration_sec;
    }
    if (impl_->fmt_ctx->bit_rate > 0) {
        meta.avg_bitrate_kbps = static_cast<double>(impl_->fmt_ctx->bit_rate) / 1000.0;
    }

    // --- Video stream setup (with optional HW acceleration + SW fallback) ---
    if (options.enable_video) {
        const int v_idx = av_find_best_stream(
            impl_->fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (v_idx >= 0) {
            impl_->video_stream_idx = v_idx;
            AVStream* vs = impl_->fmt_ctx->streams[v_idx];
            const AVCodec* vdec = avcodec_find_decoder(vs->codecpar->codec_id);
            if (!vdec) {
                throw std::runtime_error(
                    "Unsupported video codec: " + describe_codec_id(vs->codecpar->codec_id));
            }

            const std::string vdec_name = vdec->name ? vdec->name : "unknown";
            const char* hw_device_arg = options.hw_device.empty() ? nullptr : options.hw_device.c_str();

            auto try_open_video = [&](bool attempt_hw) -> bool {
                impl_->hw_device_ctx.reset();
                impl_->hw_state.target_hw_pix_fmt = AV_PIX_FMT_NONE;
                impl_->using_hw = false;
                impl_->backend_name = "SW (cpu)";

                auto ctx = make_codec_context(vdec);
                check(avcodec_parameters_to_context(ctx.get(), vs->codecpar),
                      "avcodec_parameters_to_context(video)");
                ctx->thread_count = 0;

                if (attempt_hw) {
                    for (AVHWDeviceType hw_type : hw_candidates(options.hw_accel)) {
                        const char* tname_c = av_hwdevice_get_type_name(hw_type);
                        const std::string tname = tname_c ? tname_c : "unknown";

                        const AVPixelFormat hw_fmt = find_hw_pix_fmt(vdec, hw_type);
                        if (hw_fmt == AV_PIX_FMT_NONE) {
                            meta.hw_attempts.push_back(domain::HwInitAttempt{
                                tname,
                                "hw_config",
                                0,
                                "decoder '" + vdec_name + "' does not advertise HW_DEVICE_CTX support for " + tname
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
                            meta.hw_attempts.push_back(domain::HwInitAttempt{
                                tname,
                                "hwdevice_ctx_create",
                                hw_ret,
                                std::move(reason)
                            });
                            continue;
                        }
                        impl_->hw_device_ctx.reset(raw_hw);
                        impl_->hw_state.target_hw_pix_fmt = hw_fmt;
                        ctx->hw_device_ctx = av_buffer_ref(impl_->hw_device_ctx.get());
                        if (!ctx->hw_device_ctx) {
                            meta.hw_attempts.push_back(domain::HwInitAttempt{
                                tname,
                                "hw_device_ref",
                                AVERROR(ENOMEM),
                                "av_buffer_ref(hw_device_ctx) returned null"
                            });
                            impl_->hw_device_ctx.reset();
                            continue;
                        }
                        ctx->opaque = &impl_->hw_state;
                        ctx->get_format = negotiate_hw_format;
                        const int open_ret = avcodec_open2(ctx.get(), vdec, nullptr);
                        if (open_ret == 0) {
                            impl_->video_ctx = std::move(ctx);
                            impl_->using_hw = true;
                            impl_->backend_name = "HW (" + tname + ")";
                            return true;
                        }

                        meta.hw_attempts.push_back(domain::HwInitAttempt{
                            tname,
                            "avcodec_open2",
                            open_ret,
                            error_string(open_ret)
                        });

                        // Fallback clean retry for next candidate
                        impl_->hw_device_ctx.reset();
                        ctx = make_codec_context(vdec);
                        check(avcodec_parameters_to_context(ctx.get(), vs->codecpar),
                              "avcodec_parameters_to_context(video retry)");
                        ctx->thread_count = 0;
                    }
                    return false;
                }

                check(avcodec_open2(ctx.get(), vdec, nullptr), "avcodec_open2(video SW)");
                impl_->video_ctx = std::move(ctx);
                return true;
            };

            const bool want_hw = (options.hw_accel != domain::HwAccelMode::None);
            if (!want_hw || !try_open_video(true)) {
                if (want_hw) {
                    meta.fell_back_to_sw = true;
                }
                try_open_video(false);
            }

            meta.has_video = true;
            meta.video_codec = vdec->name ? vdec->name : "unknown";
            meta.decode_backend = impl_->backend_name;
            meta.width = vs->codecpar->width;
            meta.height = vs->codecpar->height;
            const AVRational fps_q = (vs->avg_frame_rate.num > 0 && vs->avg_frame_rate.den > 0)
                ? vs->avg_frame_rate
                : vs->r_frame_rate;
            if (fps_q.num > 0 && fps_q.den > 0) {
                meta.source_fps = av_q2d(fps_q);
                impl_->default_frame_duration_sec = 1.0 / meta.source_fps;
            }
            meta.color = extract_color_info(
                static_cast<AVPixelFormat>(vs->codecpar->format),
                vs->codecpar->color_space,
                vs->codecpar->color_range,
                vs->codecpar->color_trc,
                vs->codecpar->color_primaries);
        }
    }

    // --- Audio stream setup (SwrContext S16LE) ---
    if (options.enable_audio) {
        const int a_idx = av_find_best_stream(
            impl_->fmt_ctx.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (a_idx >= 0) {
            impl_->audio_stream_idx = a_idx;
            AVStream* as = impl_->fmt_ctx->streams[a_idx];
            const AVCodec* adec = avcodec_find_decoder(as->codecpar->codec_id);
            if (!adec) {
                throw std::runtime_error(
                    "Unsupported audio codec: " + describe_codec_id(as->codecpar->codec_id));
            }

            impl_->audio_ctx = make_codec_context(adec);
            check(avcodec_parameters_to_context(impl_->audio_ctx.get(), as->codecpar),
                  "avcodec_parameters_to_context(audio)");
            check(avcodec_open2(impl_->audio_ctx.get(), adec, nullptr), "avcodec_open2(audio)");

            impl_->audio_out_rate = (options.audio_sample_rate > 0)
                ? options.audio_sample_rate
                : impl_->audio_ctx->sample_rate;
            impl_->audio_out_channels = (options.audio_channels > 0)
                ? options.audio_channels
                : impl_->audio_ctx->ch_layout.nb_channels;

            ChannelLayoutGuard out_layout;
            av_channel_layout_default(&out_layout.layout, impl_->audio_out_channels);

            SwrContext* raw_swr = nullptr;
            check(swr_alloc_set_opts2(
                      &raw_swr,
                      &out_layout.layout,
                      AV_SAMPLE_FMT_S16,
                      impl_->audio_out_rate,
                      &impl_->audio_ctx->ch_layout,
                      impl_->audio_ctx->sample_fmt,
                      impl_->audio_ctx->sample_rate,
                      0,
                      nullptr),
                  "swr_alloc_set_opts2(playback)");
            impl_->swr_ctx.reset(raw_swr);
            check(swr_init(impl_->swr_ctx.get()), "swr_init(playback)");

            meta.has_audio = true;
            meta.audio_codec = adec->name ? adec->name : "unknown";
            meta.audio_sample_rate = impl_->audio_out_rate;
            meta.audio_channels = impl_->audio_out_channels;
        }
    }

    impl_->is_open = true;

    if (options.start_sec > 0.0) {
        seek(options.start_sec);
    }

    return meta;
}

domain::DecodedItem FfmpegPlaybackSource::read_next() {
    if (!impl_->is_open) {
        return domain::DecodedItem{};
    }

    while (impl_->pending.empty()) {
        if (impl_->eof_flushed) {
            return domain::DecodedItem{};
        }

        const int ret = av_read_frame(impl_->fmt_ctx.get(), impl_->packet.get());
        if (ret == AVERROR_EOF) {
            impl_->eof_flushed = true;
            if (impl_->video_ctx) {
                avcodec_send_packet(impl_->video_ctx.get(), nullptr);
                impl_->drain_video_decoder();
            }
            if (impl_->audio_ctx && impl_->swr_ctx) {
                avcodec_send_packet(impl_->audio_ctx.get(), nullptr);
                impl_->drain_audio_decoder();
                impl_->emit_audio_chunk(nullptr, 0, 0.0);
            }
            break;
        }
        check(ret, "av_read_frame(playback)");

        const int sidx = impl_->packet->stream_index;
        if (sidx == impl_->video_stream_idx && impl_->video_ctx) {
            impl_->last_video_packet_bytes = impl_->packet->size > 0
                ? static_cast<std::size_t>(impl_->packet->size)
                : 0;
            int sret = avcodec_send_packet(impl_->video_ctx.get(), impl_->packet.get());
            if (sret == AVERROR(EAGAIN)) {
                impl_->drain_video_decoder();
                sret = avcodec_send_packet(impl_->video_ctx.get(), impl_->packet.get());
            }
            av_packet_unref(impl_->packet.get());
            if (sret < 0 && sret != AVERROR_EOF) {
                check(sret, "avcodec_send_packet(playback video)");
            }
            impl_->drain_video_decoder();
        } else if (sidx == impl_->audio_stream_idx && impl_->audio_ctx) {
            int sret = avcodec_send_packet(impl_->audio_ctx.get(), impl_->packet.get());
            if (sret == AVERROR(EAGAIN)) {
                impl_->drain_audio_decoder();
                sret = avcodec_send_packet(impl_->audio_ctx.get(), impl_->packet.get());
            }
            av_packet_unref(impl_->packet.get());
            if (sret < 0 && sret != AVERROR_EOF) {
                check(sret, "avcodec_send_packet(playback audio)");
            }
            impl_->drain_audio_decoder();
        } else {
            av_packet_unref(impl_->packet.get());
        }
    }

    if (impl_->pending.empty()) {
        return domain::DecodedItem{};
    }

    auto item = std::move(impl_->pending.front());
    impl_->pending.pop_front();
    return item;
}

double FfmpegPlaybackSource::seek(double target_sec) {
    if (!impl_->is_open) {
        return 0.0;
    }

    double clamped = target_sec < 0.0 ? 0.0 : target_sec;
    if (impl_->duration_sec > 0.0 && clamped > impl_->duration_sec) {
        clamped = std::max(0.0, impl_->duration_sec - 0.1);
    }

    impl_->pending.clear();
    impl_->eof_flushed = false;

    const int64_t seek_ts = static_cast<int64_t>(clamped * static_cast<double>(AV_TIME_BASE));
    check(av_seek_frame(impl_->fmt_ctx.get(), -1, seek_ts, AVSEEK_FLAG_BACKWARD),
          "av_seek_frame(playback)");

    if (impl_->video_ctx) {
        avcodec_flush_buffers(impl_->video_ctx.get());
    }
    if (impl_->audio_ctx) {
        avcodec_flush_buffers(impl_->audio_ctx.get());
    }
    if (impl_->swr_ctx) {
        swr_close(impl_->swr_ctx.get());
        check(swr_init(impl_->swr_ctx.get()), "swr_init(seek reset)");
    }

    // Fast-forward decoded frames until reaching target_sec (capped for safety).
    // Keep post-target audio in a local buffer so read_next() never re-reads it in the loop!
    double actual_pts = clamped;
    if (clamped > 0.0) {
        std::deque<domain::DecodedItem> saved_audio;
        constexpr int kMaxSkipItems = 600;
        for (int i = 0; i < kMaxSkipItems; ++i) {
            auto item = read_next();
            if (item.kind == domain::DecodedItem::Kind::Eof) {
                break;
            }
            if (item.kind == domain::DecodedItem::Kind::Video) {
                if (item.video.pts_sec + 0.04 >= clamped) {
                    actual_pts = item.video.pts_sec;
                    impl_->pending.push_front(std::move(item));
                    break;
                }
            } else if (item.kind == domain::DecodedItem::Kind::Audio) {
                if (item.audio.pts_sec + 0.04 >= clamped) {
                    if (!impl_->video_ctx) {
                        actual_pts = item.audio.pts_sec;
                        impl_->pending.push_front(std::move(item));
                        break;
                    }
                    saved_audio.push_back(std::move(item));
                }
            }
        }

        // Re-inject post-target audio aligned with actual_pts after the first video frame
        for (auto& audio_item : saved_audio) {
            if (audio_item.audio.pts_sec + 0.05 >= actual_pts) {
                impl_->pending.push_back(std::move(audio_item));
            }
        }
    }

    return actual_pts;
}

void FfmpegPlaybackSource::close() noexcept {
    if (impl_) {
        impl_->reset();
    }
}

}  // namespace mff::adapters::ffmpeg
