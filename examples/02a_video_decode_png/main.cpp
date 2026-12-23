// Example 02a: Decode video frames and save them as individual PNG files
// v0.1.1: Supports --timestamps 10,20,30, --start/--end, --interval, --even, --max-width, --hw, --json.

#include "mff/adapters/ffmpeg/ffmpeg_logging.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_png_sink.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/application/decode_video.hpp"
#include "mff/domain/json_util.hpp"

#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

mff::domain::HwAccelMode parse_hw_mode(const std::string& s) {
    if (s == "auto")         return mff::domain::HwAccelMode::Auto;
    if (s == "d3d11va")      return mff::domain::HwAccelMode::D3D11VA;
    if (s == "cuda")         return mff::domain::HwAccelMode::CUDA;
    if (s == "vaapi")        return mff::domain::HwAccelMode::VAAPI;
    if (s == "videotoolbox") return mff::domain::HwAccelMode::VideoToolbox;
    return mff::domain::HwAccelMode::None;
}

void parse_timestamps_csv(const std::string& csv, std::vector<double>& out) {
    std::stringstream ss(csv);
    std::string token;
    while (std::getline(ss, token, ',')) {
        if (!token.empty()) {
            out.push_back(std::atof(token.c_str()));
        }
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: 02a_video_decode_png <media-file> [output-dir] [max-frames=5]\n"
                  << "       [--timestamps 10,20,30] [--start S] [--end S] [--interval S]\n"
                  << "       [--even] [--max-width W] [--hw auto|d3d11va|cuda|vaapi|videotoolbox|none]\n"
                  << "       [--hw-device <path-or-index>] [--verbose] [--ffmpeg-log <level>]\n"
                  << "       [--all-frames] [--json]\n";
        return 1;
    }

    const std::string input_uri = argv[1];
    std::filesystem::path output_dir = "out_png";

    mff::domain::VideoDecodeOptions options;
    options.output_format = mff::domain::PixelFormat::RGB24;
    options.keyframes_only = true;
    options.max_frames = 5;

    bool json_output = false;
    bool verbose = false;
    std::string ffmpeg_log_level;
    int positional_idx = 0;

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--all-frames") {
            options.keyframes_only = false;
        } else if (arg == "--even") {
            options.even_spread = true;
        } else if (arg == "--json") {
            json_output = true;
        } else if (arg == "--verbose") {
            verbose = true;
        } else if (arg == "--ffmpeg-log" && i + 1 < argc) {
            ffmpeg_log_level = argv[++i];
        } else if (arg == "--hw-device" && i + 1 < argc) {
            options.hw_device = argv[++i];
        } else if (arg == "--timestamps" && i + 1 < argc) {
            parse_timestamps_csv(argv[++i], options.timestamps_sec);
        } else if (arg == "--start" && i + 1 < argc) {
            options.start_sec = std::atof(argv[++i]);
        } else if (arg == "--end" && i + 1 < argc) {
            options.end_sec = std::atof(argv[++i]);
        } else if (arg == "--interval" && i + 1 < argc) {
            options.interval_sec = std::atof(argv[++i]);
        } else if (arg == "--max-width" && i + 1 < argc) {
            options.max_width = std::atoi(argv[++i]);
        } else if (arg == "--hw" && i + 1 < argc) {
            options.hw_accel = parse_hw_mode(argv[++i]);
        } else if (!arg.starts_with("--")) {
            if (positional_idx == 0) {
                output_dir = arg;
            } else if (positional_idx == 1) {
                options.max_frames = static_cast<std::size_t>(std::strtoull(arg.c_str(), nullptr, 10));
            }
            ++positional_idx;
        }
    }

    try {
        mff::adapters::ffmpeg::configure_ffmpeg_logging(verbose, ffmpeg_log_level);
        mff::adapters::ffmpeg::FfmpegVideoDecoder decoder;
        mff::adapters::ffmpeg::FfmpegPngSink png_sink(output_dir);
        mff::application::DecodeVideoUseCase use_case(decoder, png_sink);

        const auto stats = use_case.execute_with_stats(input_uri, options);

        if (json_output) {
            using mff::domain::json_escape;
            std::cout << "{"
                      << "\"input\":\"" << json_escape(input_uri) << "\","
                      << "\"output_dir\":\"" << json_escape(std::filesystem::absolute(output_dir).string()) << "\","
                      << "\"backend\":\"" << json_escape(stats.backend_name) << "\","
                      << "\"fell_back_to_sw\":" << (stats.fell_back_to_sw ? "true" : "false") << ","
                      << "\"hw_attempts\":[";
            for (std::size_t i = 0; i < stats.hw_attempts.size(); ++i) {
                if (i > 0) std::cout << ",";
                const auto& a = stats.hw_attempts[i];
                std::cout << "{\"backend\":\"" << json_escape(a.backend) << "\","
                          << "\"stage\":\"" << json_escape(a.stage) << "\","
                          << "\"error_code\":" << a.error_code << ","
                          << "\"reason\":\"" << json_escape(a.reason) << "\"}";
            }
            std::cout << "],"
                      << "\"width\":" << stats.width << ","
                      << "\"height\":" << stats.height << ","
                      << "\"frames\":" << stats.frames_delivered << ","
                      << "\"elapsed_ms\":" << std::fixed << std::setprecision(2) << stats.elapsed_ms << ","
                      << "\"files\":[";
            for (std::size_t i = 0; i < png_sink.saved_files().size(); ++i) {
                if (i > 0) std::cout << ",";
                std::cout << "\"" << json_escape(png_sink.saved_files()[i].string()) << "\"";
            }
            std::cout << "]}\n";
            return 0;
        }

        std::cout << "Input  : " << input_uri << "\n";
        std::cout << "Output : " << std::filesystem::absolute(output_dir).string() << "\n";
        std::cout << "Size   : " << stats.width << "x" << stats.height
                  << " (backend=" << stats.backend_name
                  << (stats.fell_back_to_sw ? " [fallback]" : "") << ")\n";
        if (!stats.hw_attempts.empty() && (stats.fell_back_to_sw || verbose)) {
            for (const auto& a : stats.hw_attempts) {
                std::cerr << "  [hw-diag] backend=" << a.backend
                          << " stage=" << a.stage
                          << " err=" << a.error_code
                          << " reason=" << a.reason << "\n";
            }
        }
        std::cout << "\nSaved " << stats.frames_delivered << " PNG file(s) in "
                  << std::fixed << std::setprecision(1) << stats.elapsed_ms << " ms:\n";
        for (const auto& file : png_sink.saved_files()) {
            std::cout << "  - " << file.string() << "\n";
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
