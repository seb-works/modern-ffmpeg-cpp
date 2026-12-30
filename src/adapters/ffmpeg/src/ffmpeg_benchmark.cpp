#include "mff/adapters/ffmpeg/ffmpeg_benchmark.hpp"

#include "mff/adapters/ffmpeg/ffmpeg_media_probe.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_playback_source.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp"
#include "mff/domain/json_util.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace mff::adapters::ffmpeg {

namespace {

class NullVideoSink final : public domain::IVideoSink {
public:
    bool on_frame(const domain::VideoFrame&) override { return true; }
};

DecodeBenchEntry run_decode_pass(
    const std::string& uri,
    domain::HwAccelMode hw_mode,
    const std::string& hw_device,
    std::size_t max_frames) {
    domain::VideoDecodeOptions opts;
    opts.output_format = domain::PixelFormat::RGB24;
    opts.hw_accel = hw_mode;
    opts.hw_device = hw_device;
    opts.keyframes_only = false;
    opts.max_frames = max_frames;

    FfmpegVideoDecoder decoder;
    NullVideoSink sink;
    const auto stats = decoder.decode_with_stats(uri, opts, sink);

    DecodeBenchEntry entry;
    entry.backend = stats.backend_name;
    entry.used_hw_accel = stats.used_hw_accel;
    entry.fell_back_to_sw = stats.fell_back_to_sw;
    entry.frames_decoded = stats.frames_delivered;
    entry.width = stats.width;
    entry.height = stats.height;
    entry.elapsed_ms = stats.elapsed_ms;
    entry.hw_attempts = stats.hw_attempts;
    if (stats.elapsed_ms > 0.0 && stats.frames_delivered > 0) {
        entry.fps = static_cast<double>(stats.frames_delivered) / (stats.elapsed_ms / 1000.0);
        entry.ms_per_frame = stats.elapsed_ms / static_cast<double>(stats.frames_delivered);
    }
    return entry;
}

std::string format_decode_entry_json(const DecodeBenchEntry& e) {
    using mff::domain::json_escape;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "{\"backend\":\"" << json_escape(e.backend) << "\""
        << ",\"used_hw_accel\":" << (e.used_hw_accel ? "true" : "false")
        << ",\"fell_back_to_sw\":" << (e.fell_back_to_sw ? "true" : "false")
        << ",\"frames_decoded\":" << e.frames_decoded
        << ",\"width\":" << e.width
        << ",\"height\":" << e.height
        << ",\"elapsed_ms\":" << e.elapsed_ms
        << ",\"fps\":" << e.fps
        << ",\"ms_per_frame\":" << std::setprecision(3) << e.ms_per_frame
        << ",\"hw_attempts\":[";
    for (std::size_t i = 0; i < e.hw_attempts.size(); ++i) {
        const auto& a = e.hw_attempts[i];
        if (i > 0) oss << ",";
        oss << "{\"backend\":\"" << json_escape(a.backend) << "\""
            << ",\"stage\":\"" << json_escape(a.stage) << "\""
            << ",\"error_code\":" << a.error_code
            << ",\"reason\":\"" << json_escape(a.reason) << "\"}";
    }
    oss << "]}";
    return oss.str();
}

}  // namespace

BenchmarkReport FfmpegBenchmarkRunner::run(
    const std::string& uri,
    const BenchmarkOptions& opts) const {
    BenchmarkReport rep;
    rep.uri = uri;

    FfmpegMediaProbe probe;
    const auto info = probe.probe(uri);
    rep.duration_sec = info.duration_sec;

    // 1. SW baseline decode pass
    rep.sw_decode = run_decode_pass(uri, domain::HwAccelMode::None, "", opts.decode_frames);

    // 2. HW decode pass (with transparent fallback trace)
    const auto hw_mode = (opts.hw_mode == domain::HwAccelMode::None)
                             ? domain::HwAccelMode::Auto
                             : opts.hw_mode;
    rep.hw_decode = run_decode_pass(uri, hw_mode, opts.hw_device, opts.decode_frames);
    if (rep.hw_decode.elapsed_ms > 0.0) {
        rep.hw_vs_sw_speedup = rep.sw_decode.elapsed_ms / rep.hw_decode.elapsed_ms;
    }

    // 3. Seek accuracy & latency benchmark via FfmpegPlaybackSource
    std::vector<double> targets = opts.seek_targets_sec;
    if (targets.empty()) {
        const double dur = (rep.duration_sec > 0.4) ? rep.duration_sec : 2.0;
        targets = {
            dur * 0.15,
            dur * 0.42,
            dur * 0.71,
            dur * 0.27
        };
    }

    FfmpegPlaybackSource source;
    domain::PlaybackSourceOptions src_opts;
    src_opts.hw_accel = domain::HwAccelMode::None;  // deterministic seek-accuracy measurement
    src_opts.enable_video = true;
    src_opts.enable_audio = false;
    (void)source.open(uri, src_opts);

    std::vector<double> latencies;
    double sum_abs_err = 0.0;
    double max_abs_err = 0.0;
    double sum_lat = 0.0;

    for (double target : targets) {
        if (rep.duration_sec > 0.2) {
            target = std::clamp(target, 0.0, rep.duration_sec - 0.1);
        } else {
            target = std::max(0.0, target);
        }
        const auto t0 = std::chrono::steady_clock::now();
        const double actual_pts = source.seek(target);
        const double lat_ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const double err_ms = (actual_pts - target) * 1000.0;
        const double abs_err = std::abs(err_ms);

        rep.seek_samples.push_back(SeekSampleEntry{target, actual_pts, err_ms, lat_ms});
        latencies.push_back(lat_ms);
        sum_abs_err += abs_err;
        max_abs_err = std::max(max_abs_err, abs_err);
        sum_lat += lat_ms;
    }
    source.close();

    if (!rep.seek_samples.empty()) {
        const double n = static_cast<double>(rep.seek_samples.size());
        rep.mean_abs_seek_error_ms = sum_abs_err / n;
        rep.max_abs_seek_error_ms = max_abs_err;
        rep.mean_seek_latency_ms = sum_lat / n;
        std::sort(latencies.begin(), latencies.end());
        const std::size_t p95_idx = std::min(
            latencies.size() - 1,
            static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(latencies.size()))) - 1);
        rep.p95_seek_latency_ms = latencies[p95_idx];
    }

    return rep;
}

BenchmarkReport FfmpegBenchmarkRunner::run_synthetic(const BenchmarkOptions& opts) const {
    const auto tmp_dir = std::filesystem::temp_directory_path() / "mff_bench_synthetic";
    std::filesystem::create_directories(tmp_dir);
    const auto mp4_path = (tmp_dir / "bench_3s.mp4").string();

    EncodeMuxOptions enc;
    enc.output_path = mp4_path;
    enc.width = 320;
    enc.height = 240;
    enc.fps = 30;
    enc.frame_count = 90;  // 3.0 seconds, GOP=15 (6 GOPs)
    enc.bitrate_bps = 600000;
    enc.gop_size = 15;
    FfmpegVideoMuxEncoder encoder;
    (void)encoder.encode_synthetic(enc);

    BenchmarkReport rep;
    try {
        rep = run(mp4_path, opts);
        rep.uri = "synthetic://bench-3s-90f-gop15";
    } catch (...) {
        std::error_code ec;
        std::filesystem::remove_all(tmp_dir, ec);
        throw;
    }
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    return rep;
}

std::string format_benchmark_report_json(const BenchmarkReport& r) {
    using mff::domain::json_escape;
    std::ostringstream oss;
    oss << std::fixed
        << "{\"schema_version\":\"" << json_escape(r.schema_version) << "\""
        << ",\"uri\":\"" << json_escape(r.uri) << "\""
        << ",\"duration_sec\":" << std::setprecision(3) << r.duration_sec
        << ",\"decode\":{\"sw\":" << format_decode_entry_json(r.sw_decode)
        << ",\"hw\":" << format_decode_entry_json(r.hw_decode)
        << ",\"hw_vs_sw_speedup\":" << std::setprecision(2) << r.hw_vs_sw_speedup
        << "},\"seek\":{\"sample_count\":" << r.seek_samples.size()
        << ",\"mean_abs_error_ms\":" << std::setprecision(2) << r.mean_abs_seek_error_ms
        << ",\"max_abs_error_ms\":" << r.max_abs_seek_error_ms
        << ",\"mean_latency_ms\":" << r.mean_seek_latency_ms
        << ",\"p95_latency_ms\":" << r.p95_seek_latency_ms
        << ",\"samples\":[";
    for (std::size_t i = 0; i < r.seek_samples.size(); ++i) {
        const auto& s = r.seek_samples[i];
        if (i > 0) oss << ",";
        oss << "{\"target_sec\":" << std::setprecision(3) << s.target_sec
            << ",\"actual_pts_sec\":" << s.actual_pts_sec
            << ",\"error_ms\":" << std::setprecision(2) << s.error_ms
            << ",\"latency_ms\":" << s.latency_ms << "}";
    }
    oss << "]}}";
    return oss.str();
}

}  // namespace mff::adapters::ffmpeg
