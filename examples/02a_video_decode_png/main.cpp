// Example 02a: Decode video frames and save them as individual PNG files
// Defaults to extracting 5 keyframes (fast via AVDISCARD_NONKEY + AV_FRAME_FLAG_KEY).
// Supports --json for AI agents and automation pipelines.

#include "mff/adapters/ffmpeg/ffmpeg_png_sink.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/application/decode_video.hpp"
#include "mff/domain/json_util.hpp"

#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: 02a_video_decode_png <media-file> [output-dir] [max-frames=5] [--all-frames] [--json]\n";
        return 1;
    }

    const std::string input_uri = argv[1];
    std::filesystem::path output_dir = "out_png";

    mff::domain::VideoDecodeOptions options;
    options.output_format = mff::domain::PixelFormat::RGB24;
    options.keyframes_only = true;
    options.max_frames = 5;

    bool json_output = false;
    int positional_idx = 0;

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--all-frames") {
            options.keyframes_only = false;
        } else if (arg == "--json") {
            json_output = true;
        } else {
            if (positional_idx == 0) {
                output_dir = arg;
            } else if (positional_idx == 1) {
                options.max_frames = static_cast<std::size_t>(std::strtoull(arg.c_str(), nullptr, 10));
            }
            ++positional_idx;
        }
    }

    try {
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
        std::cout << "Mode   : " << (options.keyframes_only ? "keyframes only" : "all frames")
                  << " (max=" << options.max_frames << ", backend=" << stats.backend_name << ")\n";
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
