#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace mff::domain {

enum class MediaType {
    Video,
    Audio,
    Subtitle,
    Data,
    Unknown,
};

struct VideoStreamInfo {
    int width = 0;
    int height = 0;
    std::string pixel_format;
    int bit_depth = 8;
    std::string color_space = "unknown";
    std::string color_range = "unknown";
    std::string color_transfer = "unknown";
    std::string color_primaries = "unknown";
    std::string profile = "unknown";
    int level = -1;
    std::string field_order = "unknown";
    double fps = 0.0;
    double r_fps = 0.0;
    double avg_fps = 0.0;
    bool is_vfr = false;
    double start_time_sec = 0.0;
    double rotation_deg = 0.0;
    bool has_hdr10_metadata = false;
};

struct AudioStreamInfo {
    int sample_rate = 0;
    int channels = 0;
    std::string channel_layout;
    std::string sample_format;
};

struct StreamInfo {
    int index = -1;
    MediaType type = MediaType::Unknown;
    std::string codec_name;
    int64_t bitrate = 0;
    std::optional<VideoStreamInfo> video;
    std::optional<AudioStreamInfo> audio;
};

struct MediaInfo {
    std::string input_uri;
    std::string format_name;
    std::string format_long_name;
    double duration_sec = -1.0;
    int64_t bitrate = 0;
    std::vector<std::pair<std::string, std::string>> metadata;
    std::vector<StreamInfo> streams;
};

inline const char* to_string(MediaType type) noexcept {
    switch (type) {
        case MediaType::Video:    return "video";
        case MediaType::Audio:    return "audio";
        case MediaType::Subtitle: return "subtitle";
        case MediaType::Data:     return "data";
        case MediaType::Unknown:  return "unknown";
    }
    return "unknown";
}

}  // namespace mff::domain
