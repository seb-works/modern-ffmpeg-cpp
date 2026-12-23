// Example 02b: Hardware-accelerated video decoding with automatic SW fallback
// Supports D3D11VA / CUDA (Windows), VideoToolbox (macOS), VAAPI (Linux) + benchmark & --json.

#include "mff/adapters/ffmpeg/ffmpeg_logging.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_png_sink.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/application/decode_video.hpp"
#include "mff/domain/json_util.hpp"

#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

class NullVideoSink final : public mff::domain::IVideoSink {
public:
    bool on_frame(const mff::domain::VideoFrame&) override { return true; }
};

mff::domain::HwAccelMode parse_hw_mode(const std::string& s) {
    if (s == "auto")         return mff::domain::HwAccelMode::Auto;
    if (s == "d3d11va")      return mff::domain::HwAccelMode::D3D11VA;
    if (s == "cuda")         return mff::domain::HwAccelMode::CUDA;
    if (s == "vaapi")        return mff::domain::HwAccelMode::VAAPI;
    if (s == "videotoolbox") return mff::domain::HwAccelMode::VideoToolbox;
    if (s == "none" || s == "sw") return mff::domain::HwAccelMode::None;
    return mff::domain::HwAccelMode::Auto;
}

void print_hw_attempts_json(const std::vector<mff::domain::HwInitAttempt>& attempts) {
    std::cout << "[";
    for (std::size_t i = 0; i < attempts.size(); ++i) {
        if (i > 0) std::cout << ",";
        const auto& a = attempts[i];
        std::cout << "{"
                  << "\"backend\":\"" << mff::domain::json_escape(a.backend) << "\","
                  << "\"stage\":\"" << mff::domain::json_escape(a.stage) << "\","
                  << "\"error_code\":" << a.error_code << ","
                  << "\"reason\":\"" << mff::domain::json_escape(a.reason) << "\""
                  << "}";
    }
    std::cout << "]";
}

void print_stats_json(const mff::domain::DecodeStats& s) {
    const double fps = (s.elapsed_ms > 0.0) ? (static_cast<double>(s.frames_delivered) * 1000.0 / s.elapsed_ms) : 0.0;
    std::cout << "{"
              << "\"backend\":\"" << mff::domain::json_escape(s.backend_name) << "\","
              << "\"used_hw_accel\":" << (s.used_hw_accel ? "true" : "false") << ","
              << "\"fell_back_to_sw\":" << (s.fell_back_to_sw ? "true" : "false") << ","
              << "\"hw_attempts\":";
    print_hw_attempts_json(s.hw_attempts);
    std::cout << ","
              << "\"codec\":\"" << mff::domain::json_escape(s.codec_name) << "\","
              << "\"width\":" << s.width << ","
              << "\"height\":" << s.height << ","
              << "\"frames\":" << s.frames_delivered << ","
              << "\"elapsed_ms\":" << std::fixed << std::setprecision(2) << s.elapsed_ms << ","
              << "\"throughput_fps\":" << std::fixed << std::setprecision(2) << fps
              << "}";
}

void print_stats_text(const char* label, const mff::domain::DecodeStats& s, bool verbose) {
    const double fps = (s.elapsed_ms > 0.0) ? (static_cast<double>(s.frames_delivered) * 1000.0 / s.elapsed_ms) : 0.0;
    std::cout << "[" << label << "] "
              << "backend=" << s.backend_name
              << (s.fell_back_to_sw ? " (fallback)" : "")
              << ", codec=" << s.codec_name
              << ", " << s.width << "x" << s.height
              << ", frames=" << s.frames_delivered
              << ", elapsed=" << std::fixed << std::setprecision(1) << s.elapsed_ms << " ms"
              << " (" << std::setprecision(1) << fps << " fps)\n";
    if (!s.hw_attempts.empty() && (s.fell_back_to_sw || verbose)) {
        for (const auto& a : s.hw_attempts) {
            std::cerr << "  [hw-diag] backend=" << a.backend
                      << " stage=" << a.stage
                      << " err=" << a.error_code
                      << " reason=" << a.reason << "\n";
        }
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: 02b_hw_decode <media-file> [--mode auto|d3d11va|cuda|vaapi|videotoolbox|none]\n"
                  << "       [--hw-device <path-or-index>] [--frames N] [--all-frames] [--save-png <dir>]\n"
                  << "       [--benchmark] [--verbose] [--ffmpeg-log <quiet|error|warning|info|verbose|debug>] [--json]\n";
        return 1;
    }

    const std::string input_uri = argv[1];
    mff::domain::VideoDecodeOptions options;
    options.hw_accel = mff::domain::HwAccelMode::Auto;
    options.keyframes_only = true;
    options.max_frames = 5;

    bool benchmark = false;
    bool json_output = false;
    bool frames_overridden = false;
    bool verbose = false;
    std::string ffmpeg_log_level;
    std::filesystem::path save_png_dir;

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--mode" && i + 1 < argc) {
            options.hw_accel = parse_hw_mode(argv[++i]);
        } else if (arg == "--hw-device" && i + 1 < argc) {
            options.hw_device = argv[++i];
        } else if (arg == "--frames" && i + 1 < argc) {
            options.max_frames = static_cast<std::size_t>(std::strtoull(argv[++i], nullptr, 10));
            frames_overridden = true;
        } else if (arg == "--all-frames") {
            options.keyframes_only = false;
        } else if (arg == "--save-png" && i + 1 < argc) {
            save_png_dir = argv[++i];
        } else if (arg == "--benchmark") {
            benchmark = true;
        } else if (arg == "--verbose") {
            verbose = true;
        } else if (arg == "--ffmpeg-log" && i + 1 < argc) {
            ffmpeg_log_level = argv[++i];
        } else if (arg == "--json") {
            json_output = true;
        }
    }

    try {
        mff::adapters::ffmpeg::configure_ffmpeg_logging(verbose, ffmpeg_log_level);
        mff::adapters::ffmpeg::FfmpegVideoDecoder decoder;

        if (benchmark) {
            auto hw_opts = options;
            hw_opts.keyframes_only = false;
            if (!frames_overridden) {
                hw_opts.max_frames = 30;
            }
            auto sw_opts = hw_opts;
            sw_opts.hw_accel = mff::domain::HwAccelMode::None;

            NullVideoSink null_sink;
            mff::application::DecodeVideoUseCase use_case(decoder, null_sink);
            const auto hw_stats = use_case.execute_with_stats(input_uri, hw_opts);
            const auto sw_stats = use_case.execute_with_stats(input_uri, sw_opts);

            if (json_output) {
                std::cout << "{\"input\":\"" << mff::domain::json_escape(input_uri) << "\",\"hw\":";
                print_stats_json(hw_stats);
                std::cout << ",\"sw\":";
                print_stats_json(sw_stats);
                std::cout << "}\n";
            } else {
                std::cout << "=== Hardware vs Software Decode Benchmark ===\n";
                std::cout << "Input: " << input_uri << "\n";
                print_stats_text("HW", hw_stats, verbose);
                print_stats_text("SW", sw_stats, verbose);
            }
            return 0;
        }

        if (!save_png_dir.empty()) {
            mff::adapters::ffmpeg::FfmpegPngSink png_sink(save_png_dir);
            mff::application::DecodeVideoUseCase use_case(decoder, png_sink);
            const auto stats = use_case.execute_with_stats(input_uri, options);
            if (json_output) {
                print_stats_json(stats);
                std::cout << "\n";
            } else {
                print_stats_text("Decode+PNG", stats, verbose);
                for (const auto& f : png_sink.saved_files()) {
                    std::cout << "  - " << f.string() << "\n";
                }
            }
        } else {
            NullVideoSink null_sink;
            mff::application::DecodeVideoUseCase use_case(decoder, null_sink);
            const auto stats = use_case.execute_with_stats(input_uri, options);
            if (json_output) {
                print_stats_json(stats);
                std::cout << "\n";
            } else {
                print_stats_text("Decode", stats, verbose);
            }
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
