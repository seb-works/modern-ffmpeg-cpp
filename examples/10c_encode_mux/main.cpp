#include "mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp"
#include "mff/domain/json_util.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

using namespace mff::adapters::ffmpeg;

std::string report_to_json(const EncodeMuxReport& r) {
    using mff::domain::json_escape;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "{\"output_path\":\"" << json_escape(r.output_path) << "\""
        << ",\"container\":\"" << json_escape(r.container_format) << "\""
        << ",\"encoder\":\"" << json_escape(r.encoder_name) << "\""
        << ",\"used_hw_encoder\":" << (r.used_hw_encoder ? "true" : "false")
        << ",\"fell_back_to_sw\":" << (r.fell_back_to_sw ? "true" : "false")
        << ",\"width\":" << r.width
        << ",\"height\":" << r.height
        << ",\"fps\":" << r.fps
        << ",\"bitrate_bps\":" << r.bitrate_bps
        << ",\"gop_size\":" << r.gop_size
        << ",\"frames_encoded\":" << r.frames_encoded
        << ",\"packets_written\":" << r.packets_written
        << ",\"output_bytes\":" << r.output_bytes
        << ",\"duration_sec\":" << std::setprecision(3) << r.duration_sec
        << ",\"encode_fps\":" << std::setprecision(2) << r.encode_fps
        << ",\"elapsed_ms\":" << r.elapsed_ms
        << ",\"codec_time_base\":\"" << r.codec_time_base.num << "/" << r.codec_time_base.den << "\""
        << ",\"stream_time_base\":\"" << r.stream_time_base.num << "/" << r.stream_time_base.den << "\""
        << ",\"hw_attempts\":[";
    for (std::size_t i = 0; i < r.hw_attempts.size(); ++i) {
        const auto& a = r.hw_attempts[i];
        if (i > 0) oss << ",";
        oss << "{\"backend\":\"" << json_escape(a.backend) << "\""
            << ",\"stage\":\"" << json_escape(a.stage) << "\""
            << ",\"error_code\":" << a.error_code
            << ",\"reason\":\"" << json_escape(a.reason) << "\"}";
    }
    oss << "]}";
    return oss.str();
}

void print_report_text(const std::string& label, const EncodeMuxReport& r) {
    std::cout << "=== " << label << " ===\n"
              << "Output       : " << r.output_path << " (" << r.container_format << ", " << r.output_bytes << " bytes)\n"
              << "Encoder      : " << r.encoder_name
              << (r.used_hw_encoder ? " [HW]" : (r.fell_back_to_sw ? " [SW fallback]" : " [SW]")) << "\n"
              << "Video Params : " << r.width << "x" << r.height << " @ " << r.fps << " fps"
              << " | bitrate=" << (r.bitrate_bps / 1000) << " kbps | GOP=" << r.gop_size << "\n"
              << "Timestamps   : codec_tb=" << r.codec_time_base.num << "/" << r.codec_time_base.den
              << " -> stream_tb=" << r.stream_time_base.num << "/" << r.stream_time_base.den << "\n"
              << "Result       : frames=" << r.frames_encoded
              << ", packets=" << r.packets_written
              << ", duration=" << std::fixed << std::setprecision(2) << r.duration_sec << "s"
              << ", speed=" << r.encode_fps << " fps (" << r.elapsed_ms << " ms)\n";
    for (const auto& a : r.hw_attempts) {
        std::cout << "  [hw-enc-diag] backend=" << a.backend
                  << " stage=" << a.stage
                  << " err=" << a.error_code
                  << " reason=" << a.reason << "\n";
    }
}

void print_usage(const char* prog) {
    std::cout
        << "Usage:\n"
        << "  " << prog << " --synthetic <out.mp4> [options]\n"
        << "  " << prog << " <input-video> <out.mp4> [options]\n\n"
        << "Options:\n"
        << "  --width <W>                 Output width (even, default: 320)\n"
        << "  --height <H>                Output height (even, default: 240)\n"
        << "  --fps <N>                   Frame rate (default: 30)\n"
        << "  --frames <N>                Number of frames to encode (default: 60)\n"
        << "  --bitrate <BPS>             Target bitrate in bps (default: 800000)\n"
        << "  --gop <N>                   Keyframe interval / GOP size (default: 15)\n"
        << "  --codec <name>              SW codec preference: auto|mpeg4|h264 (default: auto)\n"
        << "  --hw-encoder <mode>         HW encoder: none|auto|nvenc|vaapi|videotoolbox (default: none)\n"
        << "  --hw-device <dev>           Optional HW device path (e.g. /dev/dri/renderD128)\n"
        << "  --compare-hw                Run both SW and HW (with SW fallback trace) and compare speed\n"
        << "  --json                      Print JSON report\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    bool synthetic = false;
    bool compare_hw = false;
    bool json_mode = false;
    std::string input_path;
    EncodeMuxOptions opts;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--synthetic") {
            synthetic = true;
        } else if (arg == "--compare-hw") {
            compare_hw = true;
        } else if (arg == "--json") {
            json_mode = true;
        } else if (arg == "--width" && i + 1 < argc) {
            opts.width = std::stoi(argv[++i]);
        } else if (arg == "--height" && i + 1 < argc) {
            opts.height = std::stoi(argv[++i]);
        } else if (arg == "--fps" && i + 1 < argc) {
            opts.fps = std::stoi(argv[++i]);
        } else if (arg == "--frames" && i + 1 < argc) {
            opts.frame_count = std::stoi(argv[++i]);
        } else if (arg == "--bitrate" && i + 1 < argc) {
            opts.bitrate_bps = std::stoll(argv[++i]);
        } else if (arg == "--gop" && i + 1 < argc) {
            opts.gop_size = std::stoi(argv[++i]);
        } else if (arg == "--codec" && i + 1 < argc) {
            opts.codec = argv[++i];
        } else if (arg == "--hw-encoder" && i + 1 < argc) {
            opts.hw_encoder = argv[++i];
        } else if (arg == "--hw-device" && i + 1 < argc) {
            opts.hw_device = argv[++i];
        } else if (!arg.empty() && arg[0] != '-') {
            if (synthetic) {
                if (opts.output_path.empty()) opts.output_path = arg;
            } else {
                if (input_path.empty()) input_path = arg;
                else if (opts.output_path.empty()) opts.output_path = arg;
            }
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            print_usage(argv[0]);
            return 1;
        }
    }

    if (opts.output_path.empty() || (!synthetic && input_path.empty())) {
        print_usage(argv[0]);
        return 1;
    }

    try {
        FfmpegVideoMuxEncoder encoder;
        if (compare_hw) {
            const std::string sw_out = opts.output_path;
            const std::string hw_out = opts.output_path + ".hw.mp4";
            const auto cmp = encoder.compare_sw_vs_hw(opts, sw_out, hw_out);
            if (json_mode) {
                std::cout << "{\"mode\":\"compare_sw_vs_hw\",\"sw\":" << report_to_json(cmp.sw)
                          << ",\"hw\":" << report_to_json(cmp.hw)
                          << ",\"hw_vs_sw_speedup\":" << std::fixed << std::setprecision(2)
                          << cmp.hw_vs_sw_speedup << "}\n";
            } else {
                print_report_text("10c_encode_mux — SW Baseline", cmp.sw);
                print_report_text("10c_encode_mux — HW Attempt / Comparison", cmp.hw);
                std::cout << "Speed Ratio (SW_ms / HW_ms): " << std::fixed << std::setprecision(2)
                          << cmp.hw_vs_sw_speedup << "x\n";
            }
        } else {
            const auto rep = synthetic ? encoder.encode_synthetic(opts)
                                       : encoder.transcode_video(input_path, opts);
            if (json_mode) {
                std::cout << report_to_json(rep) << "\n";
            } else {
                print_report_text("10c_encode_mux (Encode & Mux)", rep);
            }
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
