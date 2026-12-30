#pragma once

#include "mff/domain/timeline_report.hpp"

#include <string>

namespace mff::adapters::ffmpeg {

struct TimelineInspectOptions {
    int max_packets = 1000;      // 0 = unlimited
    double max_duration_sec = 0.0;
    bool video_only = false;
    bool include_packets = true;
};

// Fast packet/GOP/bitrate timeline & stream/packet side-data inspector built on
// integer Timestamp + Rational time_base (zero decoding overhead).
class FfmpegTimelineInspector {
public:
    [[nodiscard]] domain::TimelineReport inspect(
        const std::string& uri,
        const TimelineInspectOptions& opts = {}) const;

    // Synthesize a temporary 2-second MP4 (GOP=15, 60 frames) and inspect its timeline.
    [[nodiscard]] domain::TimelineReport inspect_synthetic(
        const TimelineInspectOptions& opts = {}) const;
};

}  // namespace mff::adapters::ffmpeg
