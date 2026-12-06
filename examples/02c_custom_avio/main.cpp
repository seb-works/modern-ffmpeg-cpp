// Example 02c: Decode video directly from an in-memory buffer via custom AVIOContext
// Demonstrates IByteStream -> MemoryByteStream -> FfmpegAvioVideoDecoder without passing any path to FFmpeg.

#include "mff/adapters/ffmpeg/ffmpeg_avio_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_png_sink.hpp"
#include "mff/adapters/file/memory_byte_stream.hpp"
#include "mff/domain/json_util.hpp"

#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

class CountingSink final : public mff::domain::IVideoSink {
public:
    bool on_frame(const mff::domain::VideoFrame&) override { return true; }
};

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: 02c_custom_avio <media-file> [--frames N=5] [--save-png <dir>] [--json]\n";
        return 1;
    }

    const std::filesystem::path input_path = argv[1];
    mff::domain::VideoDecodeOptions options;
    options.keyframes_only = true;
    options.max_frames = 5;

    std::filesystem::path save_png_dir;
    bool json_output = false;

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--frames" && i + 1 < argc) {
            options.max_frames = static_cast<std::size_t>(std::strtoull(argv[++i], nullptr, 10));
        } else if (arg == "--save-png" && i + 1 < argc) {
            save_png_dir = argv[++i];
        } else if (arg == "--json") {
            json_output = true;
        }
    }

    try {
        // 1. Load entire file into RAM (simulating encrypted/network/memory byte buffer)
        auto mem_stream = mff::adapters::file::MemoryByteStream::from_file(input_path);

        // 2. Decode strictly from IByteStream via custom AVIOContext (no file path passed to FFmpeg!)
        mff::adapters::ffmpeg::FfmpegAvioVideoDecoder decoder;
        mff::domain::DecodeStats stats;

        if (!save_png_dir.empty()) {
            mff::adapters::ffmpeg::FfmpegPngSink png_sink(save_png_dir);
            stats = decoder.decode_stream(mem_stream, options, png_sink);
        } else {
            CountingSink sink;
            stats = decoder.decode_stream(mem_stream, options, sink);
        }

        if (json_output) {
            std::cout << "{"
                      << "\"source\":\"memory_buffer\","
                      << "\"buffer_bytes\":" << mem_stream.size() << ","
                      << "\"backend\":\"" << mff::domain::json_escape(stats.backend_name) << "\","
                      << "\"codec\":\"" << mff::domain::json_escape(stats.codec_name) << "\","
                      << "\"width\":" << stats.width << ","
                      << "\"height\":" << stats.height << ","
                      << "\"frames\":" << stats.frames_delivered << ","
                      << "\"elapsed_ms\":" << std::fixed << std::setprecision(2) << stats.elapsed_ms
                      << "}\n";
            return 0;
        }

        std::cout << "=== Custom AVIOContext (In-Memory Stream) ===\n";
        std::cout << "Loaded into RAM : " << mem_stream.size() << " bytes\n";
        std::cout << "Backend         : " << stats.backend_name << "\n";
        std::cout << "Video           : " << stats.codec_name << " " << stats.width << "x" << stats.height << "\n";
        std::cout << "Decoded frames  : " << stats.frames_delivered << " in "
                  << std::fixed << std::setprecision(1) << stats.elapsed_ms << " ms\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
