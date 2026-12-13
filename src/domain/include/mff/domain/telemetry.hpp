#pragma once

#include "mff/domain/frames.hpp"

#include <cstddef>
#include <deque>
#include <string>

namespace mff::domain {

struct PlaybackTelemetry {
    std::string container_format = "unknown";
    std::string video_codec = "none";
    std::string audio_codec = "none";
    std::string decode_backend = "SW (cpu)";
    int width = 0;
    int height = 0;
    double source_fps = 0.0;
    double duration_sec = -1.0;
    ColorInfo color;

    double render_fps = 0.0;
    int gop_length = 0;
    double avg_bitrate_kbps = 0.0;
    double live_bitrate_kbps = 0.0;

    double pts_sec = 0.0;
    double master_clock_sec = 0.0;
    double av_drift_ms = 0.0;
    std::size_t dropped_frames = 0;
    std::size_t frames_rendered = 0;
    std::size_t seek_count = 0;
    bool paused = false;
    bool osd_visible = true;
};

// Pure C++20 sliding-window tracker for live render FPS, GOP length,
// live bitrate (kbps), and A/V drift telemetry.
class TelemetryTracker {
public:
    void init(const PlaybackTelemetry& base) {
        telemetry_ = base;
        reset_live_windows();
    }

    void reset_after_seek(std::size_t seek_count) {
        telemetry_.seek_count = seek_count;
        reset_live_windows();
    }

    const PlaybackTelemetry& on_video_frame_presented(
        const VideoFrame& frame,
        double monotonic_now_sec,
        double master_clock_sec,
        bool paused,
        bool osd_visible,
        std::size_t dropped_frames) {
        ++telemetry_.frames_rendered;
        telemetry_.pts_sec = frame.pts_sec;
        telemetry_.master_clock_sec = master_clock_sec;
        telemetry_.av_drift_ms = (frame.pts_sec - master_clock_sec) * 1000.0;
        telemetry_.dropped_frames = dropped_frames;
        telemetry_.paused = paused;
        telemetry_.osd_visible = osd_visible;
        if (frame.width > 0 && frame.height > 0) {
            telemetry_.width = frame.width;
            telemetry_.height = frame.height;
        }
        if (frame.color.pixel_format != "unknown") {
            telemetry_.color = frame.color;
        }

        // Track GOP length (distance between consecutive keyframes)
        if (frame.is_keyframe) {
            if (seen_first_keyframe_ && frames_since_keyframe_ > 0) {
                telemetry_.gop_length = frames_since_keyframe_;
            }
            seen_first_keyframe_ = true;
            frames_since_keyframe_ = 1;
        } else if (seen_first_keyframe_) {
            ++frames_since_keyframe_;
            if (telemetry_.gop_length == 0) {
                telemetry_.gop_length = frames_since_keyframe_;
            }
        }

        // Sliding 1.0-second window for live FPS & bitrate
        window_.push_back(Sample{ monotonic_now_sec, frame.packet_bytes });
        window_bytes_ += frame.packet_bytes;
        while (window_.size() > 2 &&
               (monotonic_now_sec - window_.front().time_sec) > 1.0) {
            window_bytes_ -= window_.front().packet_bytes;
            window_.pop_front();
        }

        if (window_.size() >= 2) {
            const double span = window_.back().time_sec - window_.front().time_sec;
            if (span > 0.05) {
                telemetry_.render_fps = static_cast<double>(window_.size() - 1) / span;
                telemetry_.live_bitrate_kbps = (static_cast<double>(window_bytes_) * 8.0) / (span * 1000.0);
            }
        }

        return telemetry_;
    }

    const PlaybackTelemetry& current() const noexcept { return telemetry_; }

private:
    struct Sample {
        double time_sec = 0.0;
        std::size_t packet_bytes = 0;
    };

    void reset_live_windows() {
        window_.clear();
        window_bytes_ = 0;
        seen_first_keyframe_ = false;
        frames_since_keyframe_ = 0;
    }

    PlaybackTelemetry telemetry_;
    std::deque<Sample> window_;
    std::size_t window_bytes_ = 0;
    bool seen_first_keyframe_ = false;
    int frames_since_keyframe_ = 0;
};

}  // namespace mff::domain
