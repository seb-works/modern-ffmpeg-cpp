#pragma once

#include "mff/domain/frames.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace mff::adapters::ffmpeg {

struct BenchmarkOptions {
    std::size_t decode_frames = 60;
    domain::HwAccelMode hw_mode = domain::HwAccelMode::Auto;
    std::string hw_device;
    // Empty = automatically select 4 non-keyframe seek targets across stream duration.
    std::vector<double> seek_targets_sec;
};

struct DecodeBenchEntry {
    std::string backend = "SW (cpu)";
    bool used_hw_accel = false;
    bool fell_back_to_sw = false;
    std::size_t frames_decoded = 0;
    int width = 0;
    int height = 0;
    double elapsed_ms = 0.0;
    double fps = 0.0;
    double ms_per_frame = 0.0;
    std::vector<domain::HwInitAttempt> hw_attempts;
};

struct SeekSampleEntry {
    double target_sec = 0.0;
    double actual_pts_sec = 0.0;
    double error_ms = 0.0;    // (actual_pts_sec - target_sec) * 1000.0
    double latency_ms = 0.0;
};

struct BenchmarkReport {
    std::string schema_version = "1.0";
    std::string uri;
    double duration_sec = 0.0;
    DecodeBenchEntry sw_decode;
    DecodeBenchEntry hw_decode;
    double hw_vs_sw_speedup = 0.0;
    std::vector<SeekSampleEntry> seek_samples;
    double mean_abs_seek_error_ms = 0.0;
    double max_abs_seek_error_ms = 0.0;
    double mean_seek_latency_ms = 0.0;
    double p95_seek_latency_ms = 0.0;
};

// Reproducible HW vs SW video decode throughput & Seek accuracy/latency benchmark runner.
class FfmpegBenchmarkRunner {
public:
    [[nodiscard]] BenchmarkReport run(
        const std::string& uri,
        const BenchmarkOptions& opts = {}) const;

    // Synthesizes a temporary 3-second (90-frame, GOP=15) MP4 and runs full decode + seek benchmarks.
    [[nodiscard]] BenchmarkReport run_synthetic(const BenchmarkOptions& opts = {}) const;
};

std::string format_benchmark_report_json(const BenchmarkReport& report);

}  // namespace mff::adapters::ffmpeg
