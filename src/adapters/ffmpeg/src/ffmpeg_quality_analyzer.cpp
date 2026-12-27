#include "mff/adapters/ffmpeg/ffmpeg_quality_analyzer.hpp"

#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"
#include "mff/adapters/ffmpeg/video_filter_graph.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>

namespace mff::adapters::ffmpeg {

namespace {

std::optional<double> read_meta_double(const AVDictionary* meta, const char* key) {
    if (!meta || !key) return std::nullopt;
    const AVDictionaryEntry* entry = av_dict_get(meta, key, nullptr, 0);
    if (!entry || !entry->value) return std::nullopt;
    try {
        return std::stod(entry->value);
    } catch (...) {
        return std::nullopt;
    }
}

class AudioAnalysisGraph {
public:
    void configure(int sample_rate,
                   AVSampleFormat sample_fmt,
                   const AVChannelLayout& ch_layout,
                   const std::string& filter_desc) {
        if (sample_rate <= 0) {
            throw std::runtime_error("AudioAnalysisGraph: invalid sample_rate");
        }
        const char* fmt_name = av_get_sample_fmt_name(sample_fmt);
        if (!fmt_name) {
            throw std::runtime_error("AudioAnalysisGraph: unknown sample_fmt");
        }
        char layout_buf[128] = {};
        if (av_channel_layout_describe(&ch_layout, layout_buf, sizeof(layout_buf)) < 0 ||
            layout_buf[0] == '\0') {
            std::snprintf(layout_buf, sizeof(layout_buf), "stereo");
        }

        FilterGraphPtr new_graph(avfilter_graph_alloc());
        if (!new_graph) throw std::runtime_error("AudioAnalysisGraph: avfilter_graph_alloc failed");

        const AVFilter* abuffer = avfilter_get_by_name("abuffer");
        const AVFilter* abuffersink = avfilter_get_by_name("abuffersink");
        if (!abuffer || !abuffersink) {
            throw std::runtime_error("AudioAnalysisGraph: abuffer/abuffersink unavailable");
        }

        std::ostringstream args;
        args << "time_base=1/" << sample_rate
             << ":sample_rate=" << sample_rate
             << ":sample_fmt=" << fmt_name
             << ":channel_layout=" << layout_buf;

        AVFilterContext* src_ctx = nullptr;
        const std::string src_err = "AudioAnalysisGraph: create abuffer (" + args.str() + ")";
        check(avfilter_graph_create_filter(
                  &src_ctx, abuffer, "in", args.str().c_str(), nullptr, new_graph.get()),
              src_err.c_str());

        AVFilterContext* sink_ctx = nullptr;
        check(avfilter_graph_create_filter(
                  &sink_ctx, abuffersink, "out", nullptr, nullptr, new_graph.get()),
              "AudioAnalysisGraph: create abuffersink");

        FilterInOutPtr outputs(avfilter_inout_alloc());
        FilterInOutPtr inputs(avfilter_inout_alloc());
        if (!outputs || !inputs) {
            throw std::runtime_error("AudioAnalysisGraph: avfilter_inout_alloc failed");
        }
        outputs->name = av_strdup("in");
        outputs->filter_ctx = src_ctx;
        outputs->pad_idx = 0;
        outputs->next = nullptr;

        inputs->name = av_strdup("out");
        inputs->filter_ctx = sink_ctx;
        inputs->pad_idx = 0;
        inputs->next = nullptr;

        AVFilterInOut* raw_in = inputs.release();
        AVFilterInOut* raw_out = outputs.release();
        const int parse_ret = avfilter_graph_parse_ptr(
            new_graph.get(), filter_desc.c_str(), &raw_in, &raw_out, nullptr);
        inputs.reset(raw_in);
        outputs.reset(raw_out);
        const std::string parse_err = "AudioAnalysisGraph: parse('" + filter_desc + "')";
        check(parse_ret, parse_err.c_str());

        check(avfilter_graph_config(new_graph.get(), nullptr), "AudioAnalysisGraph: config");

        graph_ = std::move(new_graph);
        src_ = src_ctx;
        sink_ = sink_ctx;
    }

    [[nodiscard]] bool is_configured() const noexcept { return graph_ != nullptr; }

    void push_frame(const AVFrame* frame) {
        check(av_buffersrc_add_frame_flags(
                  src_, const_cast<AVFrame*>(frame), AV_BUFFERSRC_FLAG_KEEP_REF),
              frame ? "AudioAnalysisGraph: push" : "AudioAnalysisGraph: flush");
    }

    [[nodiscard]] bool pull_frame(AVFrame& out) {
        av_frame_unref(&out);
        const int r = av_buffersink_get_frame(sink_, &out);
        if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) return false;
        check(r, "AudioAnalysisGraph: pull");
        return true;
    }

private:
    FilterGraphPtr graph_;
    AVFilterContext* src_ = nullptr;
    AVFilterContext* sink_ = nullptr;
};

struct VideoAccumulator {
    domain::VideoQualityMetrics metrics;
    double sum_yavg = 0.0;
    double sum_satavg = 0.0;
    double sum_brng = 0.0;
    double min_ymin = std::numeric_limits<double>::infinity();
    double max_ymax = -std::numeric_limits<double>::infinity();
    double first_pts = std::numeric_limits<double>::quiet_NaN();
    double last_pts = 0.0;
    double last_frame_step = 1.0 / 30.0;
    std::optional<double> open_black_start;
    std::optional<double> open_freeze_start;
    bool collect_samples = false;

    void on_frame(const AVFrame& f, AVRational out_tb) {
        metrics.present = true;
        const double pts_sec = (f.pts != AV_NOPTS_VALUE)
                                   ? static_cast<double>(f.pts) * av_q2d(out_tb)
                                   : static_cast<double>(metrics.frames_analyzed) * last_frame_step;
        if (std::isnan(first_pts)) {
            first_pts = pts_sec;
        } else if (pts_sec > last_pts) {
            last_frame_step = pts_sec - last_pts;
        }
        last_pts = std::max(last_pts, pts_sec);

        const double yavg = read_meta_double(f.metadata, "lavfi.signalstats.YAVG").value_or(0.0);
        const double ymin = read_meta_double(f.metadata, "lavfi.signalstats.YMIN").value_or(0.0);
        const double ymax = read_meta_double(f.metadata, "lavfi.signalstats.YMAX").value_or(0.0);
        const double satavg = read_meta_double(f.metadata, "lavfi.signalstats.SATAVG").value_or(0.0);
        const double brng = read_meta_double(f.metadata, "lavfi.signalstats.BRNG").value_or(0.0);
        const double scd_score = read_meta_double(f.metadata, "lavfi.scd.score").value_or(0.0);
        const auto scd_time = read_meta_double(f.metadata, "lavfi.scd.time");

        sum_yavg += yavg;
        sum_satavg += satavg;
        sum_brng += brng;
        min_ymin = std::min(min_ymin, ymin);
        max_ymax = std::max(max_ymax, ymax);

        if (scd_time.has_value()) {
            metrics.scene_cuts_sec.push_back(*scd_time);
        }

        if (const auto bs = read_meta_double(f.metadata, "lavfi.black_start")) {
            open_black_start = *bs;
        }
        if (const auto be = read_meta_double(f.metadata, "lavfi.black_end")) {
            const double st = open_black_start.value_or(0.0);
            const double dur = std::max(0.0, *be - st);
            metrics.black_segments.push_back(domain::TimeSegment{st, *be, dur});
            open_black_start.reset();
        }

        if (const auto fs = read_meta_double(f.metadata, "lavfi.freezedetect.freeze_start")) {
            open_freeze_start = *fs;
        }
        if (const auto fe = read_meta_double(f.metadata, "lavfi.freezedetect.freeze_end")) {
            const double st = open_freeze_start.value_or(0.0);
            const double dur = std::max(0.0, *fe - st);
            metrics.freeze_segments.push_back(domain::TimeSegment{st, *fe, dur});
            open_freeze_start.reset();
        }

        if (collect_samples) {
            metrics.samples.push_back(domain::FrameQualitySample{
                metrics.frames_analyzed,
                pts_sec,
                yavg,
                ymin,
                ymax,
                satavg,
                brng,
                scd_score,
                scd_time.has_value()});
        }
        ++metrics.frames_analyzed;
    }

    void finalize() {
        if (metrics.frames_analyzed <= 0) return;
        const double n = static_cast<double>(metrics.frames_analyzed);
        metrics.mean_yavg = sum_yavg / n;
        metrics.mean_satavg = sum_satavg / n;
        metrics.mean_brng = sum_brng / n;
        metrics.min_ymin = std::isfinite(min_ymin) ? min_ymin : 0.0;
        metrics.max_ymax = std::isfinite(max_ymax) ? max_ymax : 0.0;
        const double start = std::isnan(first_pts) ? 0.0 : first_pts;
        metrics.duration_sec = std::max(last_frame_step, (last_pts - start) + last_frame_step);

        if (open_black_start.has_value() && metrics.duration_sec > *open_black_start) {
            const double end = start + metrics.duration_sec;
            metrics.black_segments.push_back(
                domain::TimeSegment{*open_black_start, end, std::max(0.0, end - *open_black_start)});
        }
        if (open_freeze_start.has_value() && metrics.duration_sec > *open_freeze_start) {
            const double end = start + metrics.duration_sec;
            metrics.freeze_segments.push_back(
                domain::TimeSegment{*open_freeze_start, end, std::max(0.0, end - *open_freeze_start)});
        }

        metrics.black_total_sec = 0.0;
        for (const auto& s : metrics.black_segments) metrics.black_total_sec += s.duration_sec;
        metrics.freeze_total_sec = 0.0;
        for (const auto& s : metrics.freeze_segments) metrics.freeze_total_sec += s.duration_sec;

        if (metrics.duration_sec > 0.0) {
            metrics.black_ratio = std::clamp(metrics.black_total_sec / metrics.duration_sec, 0.0, 1.0);
            metrics.freeze_ratio = std::clamp(metrics.freeze_total_sec / metrics.duration_sec, 0.0, 1.0);
        }
    }
};

struct AudioAccumulator {
    domain::AudioQualityMetrics metrics;
    double total_samples = 0.0;
    int last_rate = 48000;
    double max_true_peak_linear = 0.0;
    std::optional<double> open_silence_start;

    void on_frame(const AVFrame& f) {
        metrics.present = true;
        if (f.sample_rate > 0) last_rate = f.sample_rate;
        total_samples += static_cast<double>(f.nb_samples);
        ++metrics.frames_analyzed;

        if (const auto i_val = read_meta_double(f.metadata, "lavfi.r128.I")) {
            metrics.integrated_lufs = *i_val;
        }
        if (const auto lra_val = read_meta_double(f.metadata, "lavfi.r128.LRA")) {
            metrics.loudness_range_lu = *lra_val;
        }
        if (const auto tp_val = read_meta_double(f.metadata, "lavfi.r128.true_peak")) {
            if (*tp_val > max_true_peak_linear) {
                max_true_peak_linear = *tp_val;
            }
        }
        if (const auto ss = read_meta_double(f.metadata, "lavfi.silence_start")) {
            open_silence_start = *ss;
        }
        if (const auto se = read_meta_double(f.metadata, "lavfi.silence_end")) {
            const double st = open_silence_start.value_or(0.0);
            const double dur = read_meta_double(f.metadata, "lavfi.silence_duration")
                                   .value_or(std::max(0.0, *se - st));
            metrics.silence_segments.push_back(domain::TimeSegment{st, *se, dur});
            open_silence_start.reset();
        }
    }

    void finalize() {
        if (metrics.frames_analyzed <= 0) return;
        metrics.duration_sec = (last_rate > 0) ? (total_samples / static_cast<double>(last_rate)) : 0.0;
        metrics.true_peak_dbtp = (max_true_peak_linear > 1e-12)
                                     ? (20.0 * std::log10(max_true_peak_linear))
                                     : -120.0;
        if (open_silence_start.has_value() && metrics.duration_sec > *open_silence_start) {
            metrics.silence_segments.push_back(domain::TimeSegment{
                *open_silence_start,
                metrics.duration_sec,
                std::max(0.0, metrics.duration_sec - *open_silence_start)});
        }
        metrics.silence_total_sec = 0.0;
        for (const auto& s : metrics.silence_segments) metrics.silence_total_sec += s.duration_sec;
        if (metrics.duration_sec > 0.0) {
            metrics.silence_ratio = std::clamp(metrics.silence_total_sec / metrics.duration_sec, 0.0, 1.0);
        }
    }
};

std::string build_video_filter_expr(const QualityAnalyzeOptions& opts) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4)
        << "format=yuv420p"
        << ",signalstats=stat=brng"
        << ",scdet=t=" << opts.scene_threshold
        << ",blackdetect=d=" << opts.black_min_duration << ":pix_th=" << opts.black_pix_th
        << ",freezedetect=n=" << opts.freeze_noise << ":d=" << opts.freeze_min_duration;
    return oss.str();
}

std::string build_audio_filter_expr(const QualityAnalyzeOptions& opts) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3)
        << "silencedetect=n=" << opts.silence_noise_db << "dB:d=" << opts.silence_min_duration
        << ",ebur128=metadata=1:peak=true";
    return oss.str();
}

}  // namespace

domain::MediaQualityReport FfmpegQualityAnalyzer::analyze(
    const std::string& uri,
    const QualityAnalyzeOptions& opts) const {
    const auto t0 = std::chrono::steady_clock::now();

    domain::MediaQualityReport report;
    report.uri = uri;

    AVFormatContext* raw_fmt = nullptr;
    AVDictionary* open_opts = nullptr;
    if (uri.find("://") != std::string::npos) {
        av_dict_set(&open_opts, "rw_timeout", "10000000", 0);
        av_dict_set(&open_opts, "stimeout", "10000000", 0);
    }
    const int open_ret = avformat_open_input(&raw_fmt, uri.c_str(), nullptr, &open_opts);
    av_dict_free(&open_opts);
    check(open_ret, "FfmpegQualityAnalyzer: avformat_open_input");
    FormatContextPtr fmt_ctx(raw_fmt);
    check(avformat_find_stream_info(fmt_ctx.get(), nullptr),
          "FfmpegQualityAnalyzer: avformat_find_stream_info");

    const int v_idx = av_find_best_stream(fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    const int a_idx = av_find_best_stream(fmt_ctx.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);

    CodecContextPtr v_dec;
    if (v_idx >= 0) {
        const AVCodec* dec = avcodec_find_decoder(fmt_ctx->streams[v_idx]->codecpar->codec_id);
        if (dec) {
            v_dec.reset(avcodec_alloc_context3(dec));
            check(avcodec_parameters_to_context(v_dec.get(), fmt_ctx->streams[v_idx]->codecpar),
                  "FfmpegQualityAnalyzer: video parameters_to_context");
            check(avcodec_open2(v_dec.get(), dec, nullptr), "FfmpegQualityAnalyzer: video open2");
        }
    }

    CodecContextPtr a_dec;
    if (a_idx >= 0) {
        const AVCodec* dec = avcodec_find_decoder(fmt_ctx->streams[a_idx]->codecpar->codec_id);
        if (dec) {
            a_dec.reset(avcodec_alloc_context3(dec));
            check(avcodec_parameters_to_context(a_dec.get(), fmt_ctx->streams[a_idx]->codecpar),
                  "FfmpegQualityAnalyzer: audio parameters_to_context");
            check(avcodec_open2(a_dec.get(), dec, nullptr), "FfmpegQualityAnalyzer: audio open2");
        }
    }

    VideoFilterGraph v_graph;
    AudioAnalysisGraph a_graph;
    const std::string v_expr = build_video_filter_expr(opts);
    const std::string a_expr = build_audio_filter_expr(opts);

    VideoAccumulator v_acc;
    v_acc.collect_samples = opts.collect_frame_samples;
    AudioAccumulator a_acc;

    auto pkt = make_packet();
    auto raw_frame = make_frame();
    auto filt_frame = make_frame();

    bool v_done = (v_dec == nullptr);
    bool a_done = (a_dec == nullptr);

    auto drain_video_graph = [&]() {
        while (v_graph.pull_frame(*filt_frame)) {
            v_acc.on_frame(*filt_frame, v_graph.output_time_base());
            av_frame_unref(filt_frame.get());
        }
    };
    auto drain_audio_graph = [&]() {
        while (a_graph.pull_frame(*filt_frame)) {
            a_acc.on_frame(*filt_frame);
            av_frame_unref(filt_frame.get());
        }
    };

    auto handle_video_frame = [&]() {
        const AVStream* st = fmt_ctx->streams[v_idx];
        const double pts_sec = (raw_frame->best_effort_timestamp != AV_NOPTS_VALUE)
                                   ? static_cast<double>(raw_frame->best_effort_timestamp) * av_q2d(st->time_base)
                                   : 0.0;
        if (opts.max_duration_sec > 0.0 && pts_sec >= opts.max_duration_sec) {
            v_done = true;
            return;
        }
        if (!v_graph.is_configured()) {
            VideoFilterSpec spec;
            spec.src_width = raw_frame->width;
            spec.src_height = raw_frame->height;
            spec.src_pix_fmt = static_cast<AVPixelFormat>(raw_frame->format);
            spec.time_base = st->time_base;
            spec.pixel_aspect = (raw_frame->sample_aspect_ratio.num > 0)
                                    ? raw_frame->sample_aspect_ratio
                                    : AVRational{1, 1};
            spec.filter_desc = v_expr;
            v_graph.configure(spec);
        }
        v_graph.push_frame(raw_frame.get());
        drain_video_graph();
    };

    auto handle_audio_frame = [&]() {
        const AVStream* st = fmt_ctx->streams[a_idx];
        const double pts_sec = (raw_frame->best_effort_timestamp != AV_NOPTS_VALUE)
                                   ? static_cast<double>(raw_frame->best_effort_timestamp) * av_q2d(st->time_base)
                                   : (a_acc.total_samples / std::max(1, a_acc.last_rate));
        if (opts.max_duration_sec > 0.0 && pts_sec >= opts.max_duration_sec) {
            a_done = true;
            return;
        }
        if (!a_graph.is_configured()) {
            AVChannelLayout layout{};
            if (raw_frame->ch_layout.nb_channels > 0) {
                av_channel_layout_copy(&layout, &raw_frame->ch_layout);
            } else {
                av_channel_layout_default(&layout, 2);
            }
            a_graph.configure(raw_frame->sample_rate,
                              static_cast<AVSampleFormat>(raw_frame->format),
                              layout,
                              a_expr);
            av_channel_layout_uninit(&layout);
        }
        a_graph.push_frame(raw_frame.get());
        drain_audio_graph();
    };

    while (!(v_done && a_done) && av_read_frame(fmt_ctx.get(), pkt.get()) >= 0) {
        if (!v_done && pkt->stream_index == v_idx) {
            if (avcodec_send_packet(v_dec.get(), pkt.get()) >= 0) {
                while (!v_done) {
                    const int r = avcodec_receive_frame(v_dec.get(), raw_frame.get());
                    if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
                    check(r, "FfmpegQualityAnalyzer: video receive_frame");
                    handle_video_frame();
                    av_frame_unref(raw_frame.get());
                }
            }
        } else if (!a_done && pkt->stream_index == a_idx) {
            if (avcodec_send_packet(a_dec.get(), pkt.get()) >= 0) {
                while (!a_done) {
                    const int r = avcodec_receive_frame(a_dec.get(), raw_frame.get());
                    if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
                    check(r, "FfmpegQualityAnalyzer: audio receive_frame");
                    handle_audio_frame();
                    av_frame_unref(raw_frame.get());
                }
            }
        }
        av_packet_unref(pkt.get());
    }

    if (v_dec && !v_done) {
        avcodec_send_packet(v_dec.get(), nullptr);
        while (!v_done) {
            const int r = avcodec_receive_frame(v_dec.get(), raw_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
            if (r < 0) break;
            handle_video_frame();
            av_frame_unref(raw_frame.get());
        }
    }
    if (a_dec && !a_done) {
        avcodec_send_packet(a_dec.get(), nullptr);
        while (!a_done) {
            const int r = avcodec_receive_frame(a_dec.get(), raw_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
            if (r < 0) break;
            handle_audio_frame();
            av_frame_unref(raw_frame.get());
        }
    }

    if (v_graph.is_configured()) {
        v_graph.push_frame(nullptr);
        drain_video_graph();
    }
    if (a_graph.is_configured()) {
        a_graph.push_frame(nullptr);
        drain_audio_graph();
    }

    v_acc.finalize();
    a_acc.finalize();

    report.video = std::move(v_acc.metrics);
    report.audio = std::move(a_acc.metrics);
    domain::evaluate_baseline_qc(report);
    report.elapsed_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return report;
}

domain::MediaQualityReport FfmpegQualityAnalyzer::analyze_synthetic(
    const QualityAnalyzeOptions& opts) const {
    const auto t0 = std::chrono::steady_clock::now();

    domain::MediaQualityReport report;
    report.uri = "synthetic://qc-test-2s";

    constexpr int kWidth = 160;
    constexpr int kHeight = 120;
    constexpr int kFps = 25;
    constexpr int kTotalFrames = 50;  // 2.0s: 0.0..0.48s black, 0.52..2.0s moving color bars
    constexpr int kSampleRate = 48000;
    constexpr int kChannels = 2;

    VideoFilterSpec vspec;
    vspec.src_width = kWidth;
    vspec.src_height = kHeight;
    vspec.src_pix_fmt = AV_PIX_FMT_YUV420P;
    vspec.time_base = AVRational{1, kFps};
    vspec.pixel_aspect = AVRational{1, 1};
    vspec.filter_desc = build_video_filter_expr(opts);

    VideoFilterGraph v_graph;
    v_graph.configure(vspec);

    AVChannelLayout layout{};
    av_channel_layout_default(&layout, kChannels);
    AudioAnalysisGraph a_graph;
    a_graph.configure(kSampleRate, AV_SAMPLE_FMT_S16, layout, build_audio_filter_expr(opts));
    av_channel_layout_uninit(&layout);

    VideoAccumulator v_acc;
    v_acc.collect_samples = opts.collect_frame_samples;
    AudioAccumulator a_acc;

    auto filt = make_frame();

    // Feed 50 synthetic video frames (0..12 black, 13..49 moving bars)
    for (int i = 0; i < kTotalFrames; ++i) {
        auto f = make_frame();
        f->width = kWidth;
        f->height = kHeight;
        f->format = AV_PIX_FMT_YUV420P;
        f->pts = i;
        check(av_frame_get_buffer(f.get(), 32), "syn_qc video get_buffer");
        check(av_frame_make_writable(f.get()), "syn_qc video make_writable");

        const bool is_black = (i < 13);
        if (is_black) {
            for (int y = 0; y < kHeight; ++y) {
                std::memset(f->data[0] + y * f->linesize[0], 16, static_cast<std::size_t>(kWidth));
            }
            for (int y = 0; y < kHeight / 2; ++y) {
                std::memset(f->data[1] + y * f->linesize[1], 128, static_cast<std::size_t>(kWidth / 2));
                std::memset(f->data[2] + y * f->linesize[2], 128, static_cast<std::size_t>(kWidth / 2));
            }
        } else {
            const uint8_t yb[4] = {220, 170, 120, 60};
            const uint8_t ub[4] = {128, 90, 175, 128};
            const uint8_t vb[4] = {128, 175, 95, 128};
            const int shift = ((i - 13) * 8) % kWidth;
            for (int y = 0; y < kHeight; ++y) {
                uint8_t* row = f->data[0] + y * f->linesize[0];
                for (int x = 0; x < kWidth; ++x) {
                    row[x] = yb[(((x + shift) % kWidth) * 4) / kWidth];
                }
            }
            for (int y = 0; y < kHeight / 2; ++y) {
                uint8_t* ur = f->data[1] + y * f->linesize[1];
                uint8_t* vr = f->data[2] + y * f->linesize[2];
                for (int x = 0; x < kWidth / 2; ++x) {
                    const int b = ((((x * 2) + shift) % kWidth) * 4) / kWidth;
                    ur[x] = ub[b];
                    vr[x] = vb[b];
                }
            }
        }
        v_graph.push_frame(f.get());
        while (v_graph.pull_frame(*filt)) {
            v_acc.on_frame(*filt, v_graph.output_time_base());
            av_frame_unref(filt.get());
        }
    }
    v_graph.push_frame(nullptr);
    while (v_graph.pull_frame(*filt)) {
        v_acc.on_frame(*filt, v_graph.output_time_base());
        av_frame_unref(filt.get());
    }

    // Feed 2.0s synthetic audio (0.0..0.5s silence, 0.5..2.0s -18 dBFS 440Hz stereo tone)
    constexpr int kTotalSamples = kSampleRate * 2;
    constexpr double kTwoPi = 6.28318530717958647692;
    for (int off = 0; off < kTotalSamples; off += 1024) {
        const int n = std::min(1024, kTotalSamples - off);
        auto af = make_frame();
        af->format = AV_SAMPLE_FMT_S16;
        af->sample_rate = kSampleRate;
        af->nb_samples = n;
        av_channel_layout_default(&af->ch_layout, kChannels);
        af->pts = off;
        check(av_frame_get_buffer(af.get(), 0), "syn_qc audio get_buffer");
        check(av_frame_make_writable(af.get()), "syn_qc audio make_writable");

        auto* pcm = reinterpret_cast<std::int16_t*>(af->data[0]);
        for (int i = 0; i < n; ++i) {
            const int idx = off + i;
            const bool silent = (idx < kSampleRate / 2);
            const double t = static_cast<double>(idx) / static_cast<double>(kSampleRate);
            const std::int16_t s = silent
                                       ? 0
                                       : static_cast<std::int16_t>(5500.0 * std::sin(kTwoPi * 440.0 * t));
            pcm[i * 2] = s;
            pcm[i * 2 + 1] = s;
        }
        a_graph.push_frame(af.get());
        while (a_graph.pull_frame(*filt)) {
            a_acc.on_frame(*filt);
            av_frame_unref(filt.get());
        }
    }
    a_graph.push_frame(nullptr);
    while (a_graph.pull_frame(*filt)) {
        a_acc.on_frame(*filt);
        av_frame_unref(filt.get());
    }

    v_acc.finalize();
    a_acc.finalize();

    report.video = std::move(v_acc.metrics);
    report.audio = std::move(a_acc.metrics);
    domain::evaluate_baseline_qc(report);
    report.elapsed_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return report;
}

}  // namespace mff::adapters::ffmpeg
