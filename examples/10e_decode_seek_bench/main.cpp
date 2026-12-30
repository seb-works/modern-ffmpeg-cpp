#include "mff/adapters/ffmpeg/ffmpeg_benchmark.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

mff::domain::HwAccelMode parse_hw_mode(const std::string& val) {
    if (val == "d3d11va") return mff::domain::HwAccelMode::D3D11VA;
    if (val == "cuda") return mff::domain::HwAccelMode::CUDA;
    if (val == "vaapi") return mff::domain::HwAccelMode::VAAPI;
    if (val == "videotoolbox") return mff::domain::HwAccelMode::VideoToolbox;
    return mff::domain::HwAccelMode::Auto;
}

std::vector<double> parse_seek_points(const std::string& csv) {
    std::vector<double> out;
    std::stringstream ss(csv);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        if (!tok.empty()) out.push_back(std::stod(tok));
    }
    return out;
}

void print_usage(const char* prog) {
    std::cout
        << "Usage:\n"
        << "  " << prog << " <media-file> [--frames <N>] [--hw <mode>] [--hw-device <dev>] [--seek-points <t1,t2,...>] [--json]\n"
        << "  " << prog << " --synthetic  [--frames <N>] [--hw <mode>] [--seek-points <t1,t2,...>] [--json]\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    bool synthetic = false;
    bool json_mode = false;
    std::string input_path;
    mff::adapters::ffmpeg::BenchmarkOptions opts;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--synthetic") {
            synthetic = true;
        } else if (arg == "--json") {
            json_mode = true;
        } else if (arg == "--frames" && i + 1 < argc) {
            opts.decode_frames = static_cast<std::size_t>(std::stoull(argv[++i]));
        } else if (arg == "--hw" && i + 1 < argc) {
            opts.hw_mode = parse_hw_mode(argv[++i]);
        } else if (arg == "--hw-device" && i + 1 < argc) {
            opts.hw_device = argv[++i];
        } else if (arg == "--seek-points" && i + 1 < argc) {
            opts.seek_targets_sec = parse_seek_points(argv[++i]);
        } else if (!arg.empty() && arg[0] != '-' && input_path.empty()) {
            input_path = arg;
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            print_usage(argv[0]);
            return 1;
        }
    }

    if (!synthetic && input_path.empty()) {
        print_usage(argv[0]);
        return 1;
    }

    try {
        mff::adapters::ffmpeg::FfmpegBenchmarkRunner runner;
        const auto rep = synthetic ? runner.run_synthetic(opts)
                                   : runner.run(input_path, opts);

        if (json_mode) {
            std::cout << mff::adapters::ffmpeg::format_benchmark_report_json(rep) << "\n";
        } else {
            std::cout << "=== 10e_decode_seek_bench (HW vs SW Decode & Seek Accuracy) ===\n"
                      << "Source       : " << rep.uri << " (duration=" << std::fixed << std::setprecision(2)
                      << rep.duration_sec << " s)\n\n"
                      << "[Decode Throughput]\n"
                      << "  SW         : " << rep.sw_decode.backend
                      << " | " << rep.sw_decode.frames_decoded << " frames in " << rep.sw_decode.elapsed_ms << " ms"
                      << " (" << rep.sw_decode.fps << " fps, " << rep.sw_decode.ms_per_frame << " ms/f)\n"
                      << "  HW         : " << rep.hw_decode.backend
                      << (rep.hw_decode.fell_back_to_sw ? " [fallback]" : "")
                      << " | " << rep.hw_decode.frames_decoded << " frames in " << rep.hw_decode.elapsed_ms << " ms"
                      << " (" << rep.hw_decode.fps << " fps, " << rep.hw_decode.ms_per_frame << " ms/f)\n"
                      << "  Speedup    : " << rep.hw_vs_sw_speedup << "x (SW_ms / HW_ms)\n\n"
                      << "[Seek Accuracy & Latency]\n"
                      << "  Summary    : mean_abs_err=" << rep.mean_abs_seek_error_ms << " ms"
                      << " | max_abs_err=" << rep.max_abs_seek_error_ms << " ms"
                      << " | mean_lat=" << rep.mean_seek_latency_ms << " ms"
                      << " | p95_lat=" << rep.p95_seek_latency_ms << " ms\n";
            for (const auto& s : rep.seek_samples) {
                std::cout << "  target=" << std::setprecision(3) << s.target_sec << "s"
                          << " -> actual=" << s.actual_pts_sec << "s"
                          << " (err=" << std::showpos << std::setprecision(2) << s.error_ms << std::noshowpos
                          << " ms, lat=" << s.latency_ms << " ms)\n";
            }
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
