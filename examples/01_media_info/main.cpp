// Example 01: Inspect media container & streams via Clean Architecture
// Composition root: wires FfmpegMediaProbe -> ProbeMediaUseCase (no FFmpeg headers here!)
// Supports --json for AI agents and automation pipelines.

#include "mff/adapters/ffmpeg/ffmpeg_media_probe.hpp"
#include "mff/application/probe_media.hpp"
#include "mff/domain/json_util.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

std::string format_duration(double total_sec) {
    if (total_sec < 0.0) {
        return "N/A";
    }
    const int hours   = static_cast<int>(total_sec) / 3600;
    const int minutes = (static_cast<int>(total_sec) % 3600) / 60;
    const double secs = total_sec - (hours * 3600) - (minutes * 60);

    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << hours << ":"
        << std::setw(2) << minutes << ":"
        << std::fixed << std::setprecision(2) << std::setw(5) << secs
        << " (" << std::setprecision(2) << total_sec << "s)";
    return oss.str();
}

void print_json(const mff::domain::MediaInfo& info) {
    using mff::domain::json_escape;
    std::cout << "{"
              << "\"input\":\"" << json_escape(info.input_uri) << "\","
              << "\"format\":\"" << json_escape(info.format_name) << "\","
              << "\"format_long\":\"" << json_escape(info.format_long_name) << "\","
              << "\"duration_sec\":" << std::fixed << std::setprecision(3) << info.duration_sec << ","
              << "\"bitrate\":" << info.bitrate << ","
              << "\"streams\":[";
    for (std::size_t i = 0; i < info.streams.size(); ++i) {
        const auto& s = info.streams[i];
        if (i > 0) std::cout << ",";
        std::cout << "{"
                  << "\"index\":" << s.index << ","
                  << "\"type\":\"" << mff::domain::to_string(s.type) << "\","
                  << "\"codec\":\"" << json_escape(s.codec_name) << "\","
                  << "\"bitrate\":" << s.bitrate;
        if (s.video) {
            std::cout << ",\"width\":" << s.video->width
                      << ",\"height\":" << s.video->height
                      << ",\"pix_fmt\":\"" << json_escape(s.video->pixel_format) << "\""
                      << ",\"bit_depth\":" << s.video->bit_depth
                      << ",\"color_space\":\"" << json_escape(s.video->color_space) << "\""
                      << ",\"color_range\":\"" << json_escape(s.video->color_range) << "\""
                      << ",\"color_transfer\":\"" << json_escape(s.video->color_transfer) << "\""
                      << ",\"color_primaries\":\"" << json_escape(s.video->color_primaries) << "\""
                      << ",\"profile\":\"" << json_escape(s.video->profile) << "\""
                      << ",\"level\":" << s.video->level
                      << ",\"field_order\":\"" << json_escape(s.video->field_order) << "\""
                      << ",\"fps\":" << std::fixed << std::setprecision(3) << s.video->fps
                      << ",\"r_fps\":" << std::fixed << std::setprecision(3) << s.video->r_fps
                      << ",\"avg_fps\":" << std::fixed << std::setprecision(3) << s.video->avg_fps
                      << ",\"is_vfr\":" << (s.video->is_vfr ? "true" : "false")
                      << ",\"start_time_sec\":" << std::fixed << std::setprecision(3) << s.video->start_time_sec
                      << ",\"rotation_deg\":" << std::fixed << std::setprecision(1) << s.video->rotation_deg
                      << ",\"has_hdr10_metadata\":" << (s.video->has_hdr10_metadata ? "true" : "false");
        } else if (s.audio) {
            std::cout << ",\"sample_rate\":" << s.audio->sample_rate
                      << ",\"channels\":" << s.audio->channels
                      << ",\"channel_layout\":\"" << json_escape(s.audio->channel_layout) << "\""
                      << ",\"sample_fmt\":\"" << json_escape(s.audio->sample_format) << "\"";
        }
        std::cout << "}";
    }
    std::cout << "]}\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: 01_media_info <media-file-or-url> [--json]\n";
        return 1;
    }

    bool json_output = false;
    std::string input_uri;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--json") {
            json_output = true;
        } else if (input_uri.empty()) {
            input_uri = arg;
        }
    }

    if (input_uri.empty()) {
        std::cerr << "Usage: 01_media_info <media-file-or-url> [--json]\n";
        return 1;
    }

    try {
        mff::adapters::ffmpeg::FfmpegMediaProbe probe_adapter;
        mff::application::ProbeMediaUseCase use_case(probe_adapter);

        const auto info = use_case.execute(input_uri);

        if (json_output) {
            print_json(info);
            return 0;
        }

        std::cout << "=== Container Info ===\n";
        std::cout << "Input     : " << info.input_uri << "\n";
        std::cout << "Format    : " << info.format_long_name << " (" << info.format_name << ")\n";
        std::cout << "Duration  : " << format_duration(info.duration_sec) << "\n";
        if (info.bitrate > 0) {
            std::cout << "Bitrate   : " << (info.bitrate / 1000) << " kbps\n";
        }
        std::cout << "Streams   : " << info.streams.size() << "\n";

        if (!info.metadata.empty()) {
            std::cout << "\n=== Metadata ===\n";
            for (const auto& [k, v] : info.metadata) {
                std::cout << "  " << k << " = " << v << "\n";
            }
        }

        std::cout << "\n=== Streams ===\n";
        for (const auto& s : info.streams) {
            std::cout << "Stream #" << s.index << " [" << mff::domain::to_string(s.type) << "] "
                      << "codec=" << s.codec_name;
            if (s.video) {
                std::cout << ", " << s.video->width << "x" << s.video->height
                          << ", pix_fmt=" << s.video->pixel_format
                          << " (" << s.video->bit_depth << "-bit)";
                if (s.video->fps > 0.0) {
                    std::cout << ", fps=" << std::fixed << std::setprecision(2) << s.video->fps;
                }
                if (s.video->is_vfr) {
                    std::cout << " [VFR r=" << s.video->r_fps << "/avg=" << s.video->avg_fps << "]";
                }
                std::cout << ", color=" << s.video->color_space
                          << "/" << s.video->color_range
                          << "/" << s.video->color_transfer
                          << "/" << s.video->color_primaries
                          << ", profile=" << s.video->profile
                          << ", field=" << s.video->field_order;
                if (s.video->rotation_deg != 0.0) {
                    std::cout << ", rot=" << std::fixed << std::setprecision(0) << s.video->rotation_deg << "deg";
                }
                if (s.video->has_hdr10_metadata) {
                    std::cout << " [HDR10]";
                }
            } else if (s.audio) {
                std::cout << ", " << s.audio->sample_rate << " Hz"
                          << ", layout=" << s.audio->channel_layout
                          << ", sample_fmt=" << s.audio->sample_format;
            }
            if (s.bitrate > 0) {
                std::cout << ", bitrate=" << (s.bitrate / 1000) << " kbps";
            }
            std::cout << "\n";
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
