#include "mff/adapters/ffmpeg/ffmpeg_avio_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"
#include "mff/adapters/ffmpeg/software_scaler.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <stdexcept>

namespace mff::adapters::ffmpeg {

namespace {

// Safe RAII wrapper for custom AVIOContext:
// FFmpeg may reallocate avio->buffer internally, so we must always free avio->buffer
// right before avio_context_free(&avio).
struct AvioContextDeleter {
    void operator()(AVIOContext* avio) const noexcept {
        if (avio) {
            av_freep(&avio->buffer);
            avio_context_free(&avio);
        }
    }
};
using AvioContextPtr = std::unique_ptr<AVIOContext, AvioContextDeleter>;

int avio_read_callback(void* opaque, uint8_t* buf, int buf_size) noexcept {
    try {
        auto* stream = static_cast<domain::IByteStream*>(opaque);
        if (!stream) {
            return AVERROR(EINVAL);
        }
        const int n = stream->read(buf, buf_size);
        if (n == 0) {
            return AVERROR_EOF;
        }
        if (n < 0) {
            return AVERROR(EIO);
        }
        return n;
    } catch (...) {
        return AVERROR(EIO);
    }
}

int64_t avio_seek_callback(void* opaque, int64_t offset, int whence) noexcept {
    try {
        auto* stream = static_cast<domain::IByteStream*>(opaque);
        if (!stream) {
            return AVERROR(EINVAL);
        }
        if ((whence & AVSEEK_SIZE) != 0) {
            return stream->size();
        }
        const int base_whence = whence & ~AVSEEK_FORCE;
        domain::SeekOrigin origin = domain::SeekOrigin::Begin;
        switch (base_whence) {
            case SEEK_SET: origin = domain::SeekOrigin::Begin; break;
            case SEEK_CUR: origin = domain::SeekOrigin::Current; break;
            case SEEK_END: origin = domain::SeekOrigin::End; break;
            default:       return AVERROR(EINVAL);
        }
        const int64_t pos = stream->seek(offset, origin);
        return (pos < 0) ? AVERROR(EINVAL) : pos;
    } catch (...) {
        return AVERROR(EIO);
    }
}

AVPixelFormat to_av_pix_fmt(domain::PixelFormat fmt) noexcept {
    return (fmt == domain::PixelFormat::RGBA32) ? AV_PIX_FMT_RGBA : AV_PIX_FMT_RGB24;
}

int bytes_per_pixel(domain::PixelFormat fmt) noexcept {
    return (fmt == domain::PixelFormat::RGBA32) ? 4 : 3;
}

}  // namespace

domain::DecodeStats FfmpegAvioVideoDecoder::decode_stream(
    domain::IByteStream& stream,
    const domain::VideoDecodeOptions& options,
    domain::IVideoSink& sink) {
    const auto start_tp = std::chrono::steady_clock::now();

    auto* avio_buf = static_cast<uint8_t*>(av_malloc(io_buffer_size_));
    if (!avio_buf) {
        throw std::bad_alloc();
    }

    AVIOContext* raw_avio = avio_alloc_context(
        avio_buf,
        static_cast<int>(io_buffer_size_),
        0,  // read-only
        &stream,
        &avio_read_callback,
        nullptr,
        &avio_seek_callback);
    if (!raw_avio) {
        av_free(avio_buf);
        throw std::bad_alloc();
    }
    AvioContextPtr avio_ctx(raw_avio);

    AVFormatContext* raw_fmt = avformat_alloc_context();
    if (!raw_fmt) {
        throw std::bad_alloc();
    }
    raw_fmt->pb = avio_ctx.get();
    raw_fmt->flags |= AVFMT_FLAG_CUSTOM_IO;

    // Note: if avformat_open_input fails, FFmpeg frees raw_fmt automatically.
    const int open_ret = avformat_open_input(&raw_fmt, nullptr, nullptr, nullptr);
    check(open_ret, "avformat_open_input(custom_avio)");
    FormatContextPtr fmt_ctx(raw_fmt);
    check(avformat_find_stream_info(fmt_ctx.get(), nullptr), "avformat_find_stream_info");

    const int video_stream_idx = av_find_best_stream(
        fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    check(video_stream_idx, "av_find_best_stream(video)");

    AVStream* video_stream = fmt_ctx->streams[video_stream_idx];
    const AVCodec* decoder = avcodec_find_decoder(video_stream->codecpar->codec_id);
    if (!decoder) {
        throw std::runtime_error(
            "Unsupported video codec: " + describe_codec_id(video_stream->codecpar->codec_id));
    }

    auto codec_ctx = make_codec_context(decoder);
    check(avcodec_parameters_to_context(codec_ctx.get(), video_stream->codecpar),
          "avcodec_parameters_to_context");
    if (options.keyframes_only) {
        codec_ctx->skip_frame = AVDISCARD_NONKEY;
    }
    check(avcodec_open2(codec_ctx.get(), decoder, nullptr), "avcodec_open2");

    auto packet = make_packet();
    auto raw_frame = make_frame();
    SoftwareScaler scaler;

    const AVPixelFormat dst_fmt = to_av_pix_fmt(options.output_format);
    const int bpp = bytes_per_pixel(options.output_format);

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

            ScaleSpec spec{};
            spec.src_width = raw_frame->width;
            spec.src_height = raw_frame->height;
            spec.src_format = static_cast<AVPixelFormat>(raw_frame->format);
            spec.dst_width = raw_frame->width;
            spec.dst_height = raw_frame->height;
            spec.dst_format = dst_fmt;
            spec.flags = SWS_BILINEAR;
            spec.color.src_colorspace = raw_frame->colorspace;
            spec.color.dst_colorspace = AVCOL_SPC_RGB;
            spec.color.src_range = raw_frame->color_range;
            spec.color.dst_range = AVCOL_RANGE_UNSPECIFIED;
            spec.color.primaries = raw_frame->color_primaries;
            spec.color.transfer = raw_frame->color_trc;
            scaler.configure(spec);

            domain::VideoFrame out;
            out.width = raw_frame->width;
            out.height = raw_frame->height;
            out.format = options.output_format;
            out.stride = out.width * bpp;
            out.is_keyframe = is_key;
            out.frame_index = delivered;
            const int64_t pts = (raw_frame->best_effort_timestamp != AV_NOPTS_VALUE)
                ? raw_frame->best_effort_timestamp
                : raw_frame->pts;
            out.timestamp.time_base = domain::Rational{video_stream->time_base.num, video_stream->time_base.den};
            out.timestamp.pts = (pts != AV_NOPTS_VALUE) ? pts : domain::kNoPts;
            out.timestamp.dts = (raw_frame->pkt_dts != AV_NOPTS_VALUE) ? raw_frame->pkt_dts : domain::kNoPts;
#if LIBAVUTIL_VERSION_MAJOR >= 58
            out.timestamp.duration = raw_frame->duration;
#endif
            if (pts != AV_NOPTS_VALUE) {
                out.pts_sec = out.timestamp.pts_sec();
            }

            out.data.resize(static_cast<std::size_t>(out.stride) * static_cast<std::size_t>(out.height));
            std::array<uint8_t*, 4> dst_data = { out.data.data(), nullptr, nullptr, nullptr };
            std::array<int, 4> dst_linesize = { out.stride, 0, 0, 0 };
            scaler.scale(
                const_cast<const uint8_t* const*>(raw_frame->data),
                raw_frame->linesize,
                dst_data.data(),
                dst_linesize.data());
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
        const int r = av_read_frame(fmt_ctx.get(), packet.get());
        if (r == AVERROR_EOF) {
            break;
        }
        check(r, "av_read_frame");

        if (packet->stream_index == video_stream_idx) {
            const int s = avcodec_send_packet(codec_ctx.get(), packet.get());
            av_packet_unref(packet.get());
            check(s, "avcodec_send_packet");
            drain_frames();
        } else {
            av_packet_unref(packet.get());
        }
    }

    if (!stop_requested) {
        check(avcodec_send_packet(codec_ctx.get(), nullptr), "avcodec_send_packet(flush)");
        drain_frames();
    }

    // Must close fmt_ctx before avio_ctx is destroyed!
    fmt_ctx.reset();

    domain::DecodeStats stats;
    stats.frames_delivered = delivered;
    stats.used_hw_accel = false;
    stats.backend_name = "SW (custom_avio)";
    stats.codec_name = decoder->name ? decoder->name : "unknown";
    stats.width = scaler.spec().dst_width;
    stats.height = scaler.spec().dst_height;
    stats.elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start_tp).count();
    return stats;
}

}  // namespace mff::adapters::ffmpeg
