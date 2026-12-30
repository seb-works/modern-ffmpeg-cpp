#pragma once

#include "mff/domain/json_util.hpp"
#include "mff/domain/timestamp.hpp"

#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace mff::domain {

struct PacketTimelineEntry {
    int index = 0;
    int stream_index = -1;
    std::string media_type = "other";  // "video" | "audio" | "subtitle" | "other"
    Timestamp timestamp{};
    int size_bytes = 0;
    bool is_keyframe = false;
    std::int64_t pos = -1;
};

struct GopSummary {
    int gop_index = 0;
    int start_packet_index = 0;
    double start_pts_sec = 0.0;
    double duration_sec = 0.0;
    int frame_count = 0;
    std::uint64_t total_bytes = 0;
    double bitrate_kbps = 0.0;
};

struct SideDataEntry {
    int stream_index = -1;
    std::string source;  // "stream_coded_side_data" | "packet_side_data"
    std::string type;
    std::string detail;
};

struct TimelineReport {
    std::string schema_version = "1.0";
    std::string uri;
    std::string container_format = "unknown";
    double duration_sec = 0.0;
    Rational video_time_base{0, 1};
    int total_packets = 0;
    int video_packets = 0;
    int audio_packets = 0;
    int keyframe_count = 0;
    bool dts_monotonic = true;
    bool has_b_frames = false;
    bool vfr_detected = false;
    int min_gop_frames = 0;
    int max_gop_frames = 0;
    double avg_gop_frames = 0.0;
    double avg_video_bitrate_kbps = 0.0;
    double peak_gop_bitrate_kbps = 0.0;
    double elapsed_ms = 0.0;
    std::vector<SideDataEntry> side_data;
    std::vector<GopSummary> gops;
    std::vector<PacketTimelineEntry> packets;
};

inline std::string format_timeline_report_json(
    const TimelineReport& r,
    bool include_packets = true) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3)
        << "{\"schema_version\":\"" << json_escape(r.schema_version) << "\""
        << ",\"uri\":\"" << json_escape(r.uri) << "\""
        << ",\"container\":\"" << json_escape(r.container_format) << "\""
        << ",\"duration_sec\":" << r.duration_sec
        << ",\"video_time_base\":\"" << r.video_time_base.num << "/" << r.video_time_base.den << "\""
        << ",\"summary\":{"
        << "\"total_packets\":" << r.total_packets
        << ",\"video_packets\":" << r.video_packets
        << ",\"audio_packets\":" << r.audio_packets
        << ",\"keyframe_count\":" << r.keyframe_count
        << ",\"dts_monotonic\":" << (r.dts_monotonic ? "true" : "false")
        << ",\"has_b_frames\":" << (r.has_b_frames ? "true" : "false")
        << ",\"vfr_detected\":" << (r.vfr_detected ? "true" : "false")
        << ",\"gop_count\":" << r.gops.size()
        << ",\"min_gop_frames\":" << r.min_gop_frames
        << ",\"max_gop_frames\":" << r.max_gop_frames
        << ",\"avg_gop_frames\":" << std::setprecision(2) << r.avg_gop_frames
        << ",\"avg_video_bitrate_kbps\":" << r.avg_video_bitrate_kbps
        << ",\"peak_gop_bitrate_kbps\":" << r.peak_gop_bitrate_kbps
        << "},\"elapsed_ms\":" << std::setprecision(2) << r.elapsed_ms
        << ",\"side_data\":[";

    for (std::size_t i = 0; i < r.side_data.size(); ++i) {
        const auto& sd = r.side_data[i];
        if (i > 0) oss << ",";
        oss << "{\"stream_index\":" << sd.stream_index
            << ",\"source\":\"" << json_escape(sd.source) << "\""
            << ",\"type\":\"" << json_escape(sd.type) << "\""
            << ",\"detail\":\"" << json_escape(sd.detail) << "\"}";
    }

    oss << "],\"gops\":[";
    for (std::size_t i = 0; i < r.gops.size(); ++i) {
        const auto& g = r.gops[i];
        if (i > 0) oss << ",";
        oss << "{\"gop_index\":" << g.gop_index
            << ",\"start_packet_index\":" << g.start_packet_index
            << ",\"start_pts_sec\":" << std::setprecision(3) << g.start_pts_sec
            << ",\"duration_sec\":" << g.duration_sec
            << ",\"frame_count\":" << g.frame_count
            << ",\"total_bytes\":" << g.total_bytes
            << ",\"bitrate_kbps\":" << std::setprecision(2) << g.bitrate_kbps << "}";
    }

    oss << "]";
    if (include_packets) {
        oss << ",\"packets\":[";
        for (std::size_t i = 0; i < r.packets.size(); ++i) {
            const auto& p = r.packets[i];
            if (i > 0) oss << ",";
            oss << "{\"index\":" << p.index
                << ",\"stream_index\":" << p.stream_index
                << ",\"media_type\":\"" << json_escape(p.media_type) << "\""
                << ",\"pts\":" << (p.timestamp.has_pts() ? std::to_string(p.timestamp.pts) : "null")
                << ",\"dts\":" << (p.timestamp.has_dts() ? std::to_string(p.timestamp.dts) : "null")
                << ",\"duration\":" << p.timestamp.duration
                << ",\"pts_sec\":" << std::setprecision(4) << p.timestamp.pts_sec()
                << ",\"size_bytes\":" << p.size_bytes
                << ",\"is_keyframe\":" << (p.is_keyframe ? "true" : "false") << "}";
        }
        oss << "]";
    }
    oss << "}";
    return oss.str();
}

}  // namespace mff::domain
