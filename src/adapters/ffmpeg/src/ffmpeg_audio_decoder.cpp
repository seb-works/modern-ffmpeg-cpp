#include "mff/adapters/ffmpeg/ffmpeg_audio_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <chrono>
#include <cstdint>
#include <sstream>
#include <stdexcept>

namespace mff::adapters::ffmpeg {

namespace {

struct ChannelLayoutGuard {
    AVChannelLayout layout{};
    ~ChannelLayoutGuard() { av_channel_layout_uninit(&layout); }
};

void validate_audio_options(const domain::AudioDecodeOptions& options, double duration_sec) {
    if (options.start_sec < 0.0) {
        throw std::invalid_argument("Invalid start_sec: must be >= 0");
    }
    if (options.max_duration_sec < 0.0) {
        throw std::invalid_argument("Invalid max_duration_sec: must be >= 0");
    }
    if (options.target_sample_rate < 0) {
        throw std::invalid_argument("Invalid target_sample_rate: must be >= 0");
    }
    if (options.target_channels < 0 || options.target_channels > 2) {
        throw std::invalid_argument("Invalid target_channels: must be 0 (auto), 1 (mono), or 2 (stereo)");
    }
    if (duration_sec > 0.0 && options.start_sec >= duration_sec) {
        std::ostringstream oss;
        oss << "Requested start_sec " << options.start_sec << "s exceeds media duration (" << duration_sec << "s)";
        throw std::invalid_argument(oss.str());
    }
}

}  // namespace

domain::AudioDecodeStats FfmpegAudioDecoder::decode_audio(
    const std::string& uri,
    const domain::AudioDecodeOptions& options,
    domain::IAudioSink& sink) {
    const auto start_tp = std::chrono::steady_clock::now();

    auto fmt_ctx = open_input(uri);

    const double media_duration_sec = (fmt_ctx->duration != AV_NOPTS_VALUE && fmt_ctx->duration > 0)
        ? (static_cast<double>(fmt_ctx->duration) / AV_TIME_BASE)
        : -1.0;
    validate_audio_options(options, media_duration_sec);

    int audio_stream_idx = options.stream_index;
    if (audio_stream_idx < 0) {
        audio_stream_idx = av_find_best_stream(
            fmt_ctx.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        check(audio_stream_idx, "av_find_best_stream(audio)");
    } else if (audio_stream_idx >= static_cast<int>(fmt_ctx->nb_streams) ||
               fmt_ctx->streams[audio_stream_idx]->codecpar->codec_type != AVMEDIA_TYPE_AUDIO) {
        throw std::invalid_argument("Requested stream index is not a valid audio stream");
    }

    AVStream* audio_stream = fmt_ctx->streams[audio_stream_idx];
    const AVCodec* decoder = avcodec_find_decoder(audio_stream->codecpar->codec_id);
    if (!decoder) {
        throw std::runtime_error(
            "Unsupported audio codec: " + describe_codec_id(audio_stream->codecpar->codec_id));
    }

    auto codec_ctx = make_codec_context(decoder);
    check(avcodec_parameters_to_context(codec_ctx.get(), audio_stream->codecpar),
          "avcodec_parameters_to_context");
    check(avcodec_open2(codec_ctx.get(), decoder, nullptr), "avcodec_open2(audio)");

    if (options.start_sec > 0.0) {
        const double tb = av_q2d(audio_stream->time_base);
        const int64_t seek_ts = (tb > 0.0) ? static_cast<int64_t>(options.start_sec / tb) : 0;
        check(av_seek_frame(fmt_ctx.get(), audio_stream_idx, seek_ts, AVSEEK_FLAG_BACKWARD),
              "av_seek_frame(audio start_sec)");
        avcodec_flush_buffers(codec_ctx.get());
    }

    const int out_rate = (options.target_sample_rate > 0) ? options.target_sample_rate : codec_ctx->sample_rate;
    const int out_channels = (options.target_channels > 0) ? options.target_channels : codec_ctx->ch_layout.nb_channels;

    ChannelLayoutGuard out_layout_guard;
    av_channel_layout_default(&out_layout_guard.layout, out_channels);

    SwrContext* raw_swr = nullptr;
    check(swr_alloc_set_opts2(
              &raw_swr,
              &out_layout_guard.layout,
              AV_SAMPLE_FMT_S16,
              out_rate,
              &codec_ctx->ch_layout,
              codec_ctx->sample_fmt,
              codec_ctx->sample_rate,
              0,
              nullptr),
          "swr_alloc_set_opts2");
    SwrContextPtr swr_ctx(raw_swr);
    check(swr_init(swr_ctx.get()), "swr_init");

    auto packet = make_packet();
    auto raw_frame = make_frame();

    std::size_t total_samples = 0;
    const std::size_t max_samples = (options.max_duration_sec > 0.0)
        ? static_cast<std::size_t>(options.max_duration_sec * static_cast<double>(out_rate))
        : 0;
    bool stop_requested = false;

    auto emit_converted = [&](const uint8_t* const* in_data, int in_samples, double pts_sec, domain::Timestamp ts = {}) {
        const int max_out = swr_get_out_samples(swr_ctx.get(), in_samples);
        if (max_out <= 0) return;

        domain::AudioBuffer out;
        out.sample_rate = out_rate;
        out.channels = out_channels;
        out.pts_sec = pts_sec;
        out.timestamp = ts;
        out.pcm_s16.resize(static_cast<std::size_t>(max_out) * static_cast<std::size_t>(out_channels));

        uint8_t* out_planes[1] = { reinterpret_cast<uint8_t*>(out.pcm_s16.data()) };
#if LIBSWRESAMPLE_VERSION_MAJOR >= 5
        const int converted = swr_convert(swr_ctx.get(), out_planes, max_out, in_data, in_samples);
#else
        const int converted = swr_convert(
            swr_ctx.get(), out_planes, max_out, const_cast<const uint8_t**>(in_data), in_samples);
#endif
        check(converted, "swr_convert");
        if (converted == 0) return;

        std::size_t keep = static_cast<std::size_t>(converted);
        if (max_samples > 0 && total_samples + keep >= max_samples) {
            keep = (max_samples > total_samples) ? (max_samples - total_samples) : 0;
            stop_requested = true;
        }
        if (keep == 0) return;

        out.num_samples_per_channel = static_cast<int>(keep);
        out.pcm_s16.resize(keep * static_cast<std::size_t>(out_channels));
        total_samples += keep;

        if (!sink.on_audio(out)) {
            stop_requested = true;
        }
    };

    auto drain_frames = [&]() {
        while (!stop_requested) {
            const int ret = avcodec_receive_frame(codec_ctx.get(), raw_frame.get());
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
            check(ret, "avcodec_receive_frame(audio)");

            double pts_sec = 0.0;
            const int64_t pts = (raw_frame->best_effort_timestamp != AV_NOPTS_VALUE)
                ? raw_frame->best_effort_timestamp
                : raw_frame->pts;
            domain::Timestamp ts{};
            ts.time_base = domain::Rational{audio_stream->time_base.num, audio_stream->time_base.den};
            ts.pts = (pts != AV_NOPTS_VALUE) ? pts : domain::kNoPts;
            ts.dts = (raw_frame->pkt_dts != AV_NOPTS_VALUE) ? raw_frame->pkt_dts : domain::kNoPts;
#if LIBAVUTIL_VERSION_MAJOR >= 58
            ts.duration = raw_frame->duration;
#endif
            if (pts != AV_NOPTS_VALUE) {
                pts_sec = ts.pts_sec();
            }

            if (options.start_sec > 0.0 && pts_sec + 0.02 < options.start_sec) {
                av_frame_unref(raw_frame.get());
                continue;
            }

            emit_converted(raw_frame->extended_data, raw_frame->nb_samples, pts_sec, ts);
            av_frame_unref(raw_frame.get());
        }
    };

    while (!stop_requested) {
        const int r = av_read_frame(fmt_ctx.get(), packet.get());
        if (r == AVERROR_EOF) break;
        check(r, "av_read_frame(audio)");

        if (packet->stream_index == audio_stream_idx) {
            const int s = avcodec_send_packet(codec_ctx.get(), packet.get());
            av_packet_unref(packet.get());
            check(s, "avcodec_send_packet(audio)");
            drain_frames();
        } else {
            av_packet_unref(packet.get());
        }
    }

    if (!stop_requested) {
        check(avcodec_send_packet(codec_ctx.get(), nullptr), "avcodec_send_packet(audio flush)");
        drain_frames();
        emit_converted(nullptr, 0, 0.0);
    }

    domain::AudioDecodeStats stats;
    stats.codec_name = decoder->name ? decoder->name : "unknown";
    stats.source_sample_rate = codec_ctx->sample_rate;
    stats.source_channels = codec_ctx->ch_layout.nb_channels;
    stats.output_sample_rate = out_rate;
    stats.output_channels = out_channels;
    stats.total_samples_per_channel = total_samples;
    stats.duration_sec = (out_rate > 0)
        ? (static_cast<double>(total_samples) / static_cast<double>(out_rate))
        : 0.0;
    stats.elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start_tp).count();
    return stats;
}

}  // namespace mff::adapters::ffmpeg
