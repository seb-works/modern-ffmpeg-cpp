#include "mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <string>

namespace mff::adapters::ffmpeg {

namespace {

std::string describe_layout(const AVChannelLayout& layout) {
    std::array<char, 64> buf{};
    if (av_channel_layout_describe(&layout, buf.data(), buf.size()) >= 0) {
        return std::string(buf.data());
    }
    return (layout.nb_channels == 1) ? "mono" : "stereo";
}

}  // namespace

struct AudioFilterPipeline::Impl {
    FilterGraphPtr graph;
    AVFilterContext* src_ctx = nullptr;
    AVFilterContext* sink_ctx = nullptr;
    std::string resolved_chain;
};

AudioFilterPipeline::AudioFilterPipeline() : impl_(std::make_unique<Impl>()) {}
AudioFilterPipeline::~AudioFilterPipeline() = default;
AudioFilterPipeline::AudioFilterPipeline(AudioFilterPipeline&&) noexcept = default;
AudioFilterPipeline& AudioFilterPipeline::operator=(AudioFilterPipeline&&) noexcept = default;

void AudioFilterPipeline::configure(const AudioFilterSpec& spec) {
    if (spec.src_sample_rate <= 0 || spec.dst_sample_rate <= 0) {
        throw std::invalid_argument("AudioFilterPipeline: sample rates must be > 0");
    }
    if (spec.dst_channels != 1 && spec.dst_channels != 2) {
        throw std::invalid_argument("AudioFilterPipeline: dst_channels must be 1 (mono) or 2 (stereo)");
    }
    if (spec.src_sample_fmt.empty() || spec.src_channel_layout.empty()) {
        throw std::invalid_argument("AudioFilterPipeline: source sample format and channel layout are required");
    }

    FilterGraphPtr candidate(avfilter_graph_alloc());
    if (!candidate) {
        throw std::bad_alloc();
    }

    const AVFilter* abuffer = avfilter_get_by_name("abuffer");
    const AVFilter* abuffersink = avfilter_get_by_name("abuffersink");
    if (!abuffer || !abuffersink) {
        throw std::runtime_error("libavfilter missing required abuffer/abuffersink filters");
    }

    std::ostringstream src_args;
    src_args << "time_base=1/" << spec.src_sample_rate
             << ":sample_rate=" << spec.src_sample_rate
             << ":sample_fmt=" << spec.src_sample_fmt
             << ":channel_layout=" << spec.src_channel_layout;

    AVFilterContext* src_ctx = nullptr;
    check(avfilter_graph_create_filter(
              &src_ctx, abuffer, "in", src_args.str().c_str(), nullptr, candidate.get()),
          "avfilter_graph_create_filter(abuffer)");

    AVFilterContext* sink_ctx = nullptr;
    check(avfilter_graph_create_filter(
              &sink_ctx, abuffersink, "out", nullptr, nullptr, candidate.get()),
          "avfilter_graph_create_filter(abuffersink)");

    const std::string dst_layout = (spec.dst_channels == 1) ? "mono" : "stereo";
    std::ostringstream chain;
    if (!spec.filter_desc.empty()) {
        chain << spec.filter_desc << ",";
    }
    chain << "aformat=sample_fmts=s16:sample_rates=" << spec.dst_sample_rate
          << ":channel_layouts=" << dst_layout;
    const std::string chain_str = chain.str();

    FilterInOutPtr outputs(avfilter_inout_alloc());
    FilterInOutPtr inputs(avfilter_inout_alloc());
    if (!outputs || !inputs) {
        throw std::bad_alloc();
    }

    outputs->name = av_strdup("in");
    outputs->filter_ctx = src_ctx;
    outputs->pad_idx = 0;
    outputs->next = nullptr;

    inputs->name = av_strdup("out");
    inputs->filter_ctx = sink_ctx;
    inputs->pad_idx = 0;
    inputs->next = nullptr;

    AVFilterInOut* raw_inputs = inputs.release();
    AVFilterInOut* raw_outputs = outputs.release();
    const int parse_ret = avfilter_graph_parse_ptr(
        candidate.get(), chain_str.c_str(), &raw_inputs, &raw_outputs, nullptr);
    FilterInOutPtr cleanup_in(raw_inputs);
    FilterInOutPtr cleanup_out(raw_outputs);
    if (parse_ret < 0) {
        throw std::runtime_error(
            "avfilter_graph_parse_ptr('" + chain_str + "'): " + error_string(parse_ret));
    }

    check(avfilter_graph_config(candidate.get(), nullptr), "avfilter_graph_config(audio)");

    // Commit atomically (strong exception guarantee)
    impl_->graph = std::move(candidate);
    impl_->src_ctx = src_ctx;
    impl_->sink_ctx = sink_ctx;
    impl_->resolved_chain = chain_str;
}

void AudioFilterPipeline::push_frame(const AVFrame* src_frame) {
    if (!impl_->graph || !impl_->src_ctx) {
        throw std::logic_error("AudioFilterPipeline::push_frame() called before configure()");
    }
    check(av_buffersrc_add_frame_flags(
              impl_->src_ctx,
              const_cast<AVFrame*>(src_frame),
              src_frame ? AV_BUFFERSRC_FLAG_KEEP_REF : 0),
          "av_buffersrc_add_frame_flags(audio)");
}

bool AudioFilterPipeline::pull_frame(AVFrame& dst_frame) {
    if (!impl_->graph || !impl_->sink_ctx) {
        throw std::logic_error("AudioFilterPipeline::pull_frame() called before configure()");
    }
    av_frame_unref(&dst_frame);
    const int ret = av_buffersink_get_frame(impl_->sink_ctx, &dst_frame);
    if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
        return false;
    }
    check(ret, "av_buffersink_get_frame(audio)");
    return true;
}

const std::string& AudioFilterPipeline::resolved_filter_chain() const noexcept {
    return impl_->resolved_chain;
}

bool AudioFilterPipeline::is_configured() const noexcept {
    return impl_->graph != nullptr;
}

void AudioFilterPipeline::reset() noexcept {
    impl_->graph.reset();
    impl_->src_ctx = nullptr;
    impl_->sink_ctx = nullptr;
    impl_->resolved_chain.clear();
}

AudioFilterStats FfmpegAudioFilterProcessor::process_file(
    const std::string& uri,
    const AudioFilterFileOptions& options,
    domain::IAudioSink& sink) {
    const auto start_tp = std::chrono::steady_clock::now();

    auto fmt_ctx = open_input(uri);

    int audio_idx = options.stream_index;
    if (audio_idx < 0) {
        audio_idx = av_find_best_stream(fmt_ctx.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (audio_idx < 0) {
            throw std::runtime_error("No audio stream found in: " + uri);
        }
    } else if (static_cast<unsigned int>(audio_idx) >= fmt_ctx->nb_streams ||
               fmt_ctx->streams[audio_idx]->codecpar->codec_type != AVMEDIA_TYPE_AUDIO) {
        throw std::invalid_argument("Invalid audio stream index: " + std::to_string(audio_idx));
    }

    AVStream* st = fmt_ctx->streams[audio_idx];
    const AVCodec* decoder = avcodec_find_decoder(st->codecpar->codec_id);
    if (!decoder) {
        throw std::runtime_error("Unsupported audio codec: " + describe_codec_id(st->codecpar->codec_id));
    }

    auto codec_ctx = make_codec_context(decoder);
    check(avcodec_parameters_to_context(codec_ctx.get(), st->codecpar), "avcodec_parameters_to_context(audio)");
    check(avcodec_open2(codec_ctx.get(), decoder, nullptr), "avcodec_open2(audio)");

    if (options.start_sec > 0.0) {
        const double tb = av_q2d(st->time_base);
        const int64_t seek_ts = (tb > 0.0) ? static_cast<int64_t>(options.start_sec / tb) : 0;
        if (av_seek_frame(fmt_ctx.get(), audio_idx, seek_ts, AVSEEK_FLAG_BACKWARD) >= 0) {
            avcodec_flush_buffers(codec_ctx.get());
        }
    }

    AudioFilterPipeline pipeline;
    auto pkt = make_packet();
    auto raw_frame = make_frame();
    auto filt_frame = make_frame();

    std::size_t total_out_samples = 0;
    const std::size_t max_out_samples = (options.max_duration_sec > 0.0)
        ? static_cast<std::size_t>(options.max_duration_sec * static_cast<double>(options.target_sample_rate))
        : 0;
    bool stop_requested = false;
    std::string src_layout_str;

    auto drain_filter = [&]() {
        while (!stop_requested && pipeline.pull_frame(*filt_frame)) {
            int n_samples = filt_frame->nb_samples;
            if (max_out_samples > 0 && total_out_samples + static_cast<std::size_t>(n_samples) > max_out_samples) {
                n_samples = static_cast<int>(max_out_samples - total_out_samples);
                stop_requested = true;
            }
            if (n_samples > 0) {
                domain::AudioBuffer buf;
                buf.sample_rate = options.target_sample_rate;
                buf.channels = options.target_channels;
                buf.num_samples_per_channel = n_samples;
                buf.pcm_s16.resize(static_cast<std::size_t>(n_samples) * static_cast<std::size_t>(options.target_channels));
                std::memcpy(
                    buf.pcm_s16.data(),
                    filt_frame->data[0],
                    buf.pcm_s16.size() * sizeof(std::int16_t));
                total_out_samples += static_cast<std::size_t>(n_samples);
                if (!sink.on_audio(buf)) {
                    stop_requested = true;
                }
            }
            av_frame_unref(filt_frame.get());
        }
    };

    auto drain_decoder = [&]() {
        while (!stop_requested) {
            const int ret = avcodec_receive_frame(codec_ctx.get(), raw_frame.get());
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                break;
            }
            check(ret, "avcodec_receive_frame(audio_filter)");

            if (options.start_sec > 0.0 && raw_frame->pts != AV_NOPTS_VALUE) {
                const double frame_sec = static_cast<double>(raw_frame->pts) * av_q2d(st->time_base);
                if (frame_sec + 0.05 < options.start_sec) {
                    av_frame_unref(raw_frame.get());
                    continue;
                }
            }

            if (!pipeline.is_configured()) {
                AudioFilterSpec spec;
                spec.src_sample_rate = raw_frame->sample_rate > 0 ? raw_frame->sample_rate : codec_ctx->sample_rate;
                const char* fmt_name = av_get_sample_fmt_name(static_cast<AVSampleFormat>(raw_frame->format));
                spec.src_sample_fmt = fmt_name ? fmt_name : "fltp";
                if (raw_frame->ch_layout.nb_channels <= 0) {
                    av_channel_layout_default(&raw_frame->ch_layout, codec_ctx->ch_layout.nb_channels);
                }
                src_layout_str = describe_layout(raw_frame->ch_layout);
                spec.src_channel_layout = src_layout_str;
                spec.filter_desc = options.filter_desc;
                spec.dst_sample_rate = options.target_sample_rate;
                spec.dst_channels = options.target_channels;
                pipeline.configure(spec);
            }

            pipeline.push_frame(raw_frame.get());
            av_frame_unref(raw_frame.get());
            drain_filter();
        }
    };

    while (!stop_requested) {
        const int r = av_read_frame(fmt_ctx.get(), pkt.get());
        if (r == AVERROR_EOF) break;
        check(r, "av_read_frame(audio_filter)");
        if (pkt->stream_index == audio_idx) {
            const int s = avcodec_send_packet(codec_ctx.get(), pkt.get());
            av_packet_unref(pkt.get());
            check(s, "avcodec_send_packet(audio_filter)");
            drain_decoder();
        } else {
            av_packet_unref(pkt.get());
        }
    }

    if (!stop_requested) {
        check(avcodec_send_packet(codec_ctx.get(), nullptr), "avcodec_send_packet(audio_filter_flush)");
        drain_decoder();
        if (pipeline.is_configured()) {
            pipeline.push_frame(nullptr);  // Flush filtergraph (crucial for loudnorm/atempo!)
            drain_filter();
        }
    }

    sink.finish();

    AudioFilterStats stats;
    stats.codec_name = decoder->name ? decoder->name : "unknown";
    stats.source_sample_rate = codec_ctx->sample_rate;
    stats.source_channels = codec_ctx->ch_layout.nb_channels;
    stats.source_channel_layout = src_layout_str.empty() ? describe_layout(codec_ctx->ch_layout) : src_layout_str;
    stats.output_sample_rate = options.target_sample_rate;
    stats.output_channels = options.target_channels;
    stats.filter_chain = pipeline.resolved_filter_chain();
    stats.total_samples_per_channel = total_out_samples;
    stats.duration_sec = static_cast<double>(total_out_samples) / static_cast<double>(options.target_sample_rate);
    stats.elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start_tp).count();
    return stats;
}

}  // namespace mff::adapters::ffmpeg
