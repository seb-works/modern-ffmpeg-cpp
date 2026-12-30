#pragma once

#include "mff/domain/timestamp.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mff::domain {

enum class PixelFormat {
    RGB24,
    RGBA32,
    YUV420P,
};

struct ColorInfo {
    std::string pixel_format = "unknown";
    int bit_depth = 8;
    std::string color_space = "unknown";
    std::string color_range = "unknown";
    std::string color_transfer = "unknown";
    std::string color_primaries = "unknown";
};

enum class HwAccelMode {
    None,          // Force software (CPU) decoding
    Auto,          // Auto-select platform GPU backend, fallback to SW on failure
    D3D11VA,       // Windows Direct3D 11 Video Acceleration
    CUDA,          // NVIDIA NVDEC / CUDA
    VAAPI,         // Linux VA-API
    VideoToolbox,  // macOS VideoToolbox
};

inline const char* to_string(HwAccelMode mode) noexcept {
    switch (mode) {
        case HwAccelMode::None:         return "none";
        case HwAccelMode::Auto:         return "auto";
        case HwAccelMode::D3D11VA:      return "d3d11va";
        case HwAccelMode::CUDA:         return "cuda";
        case HwAccelMode::VAAPI:        return "vaapi";
        case HwAccelMode::VideoToolbox: return "videotoolbox";
    }
    return "none";
}

struct VideoFrame {
    int width = 0;
    int height = 0;
    PixelFormat format = PixelFormat::RGB24;
    int stride = 0;  // Packed row stride (RGB24/RGBA32) or Y-plane stride (YUV420P)
    double pts_sec = 0.0;
    double duration_sec = 0.0;
    Timestamp timestamp{};  // Exact integer PTS/DTS/duration + rational time_base (v0.4.0)
    std::size_t frame_index = 0;

    constexpr double exact_pts_sec() const noexcept {
        return (timestamp.has_pts() && timestamp.has_time_base()) ? timestamp.pts_sec() : pts_sec;
    }
    std::size_t packet_bytes = 0;
    bool is_keyframe = false;
    std::uint64_t serial = 0;
    ColorInfo color;
    std::vector<std::uint8_t> data;  // Packed pixels or Y plane
    int u_stride = 0;
    int v_stride = 0;
    std::vector<std::uint8_t> u_data;  // U plane (YUV420P)
    std::vector<std::uint8_t> v_data;  // V plane (YUV420P)
};

struct HwInitAttempt {
    std::string backend;   // e.g. "d3d11va", "cuda", "vaapi", "videotoolbox"
    std::string stage;     // e.g. "hw_config", "hwdevice_ctx_create", "parameters_to_context", "hw_device_ref", "avcodec_open2"
    int error_code = 0;    // FFmpeg AVERROR (0 if capability not listed by decoder)
    std::string reason;    // Human-readable diagnostic explanation / av_strerror
};

struct VideoDecodeOptions {
    PixelFormat output_format = PixelFormat::RGB24;
    HwAccelMode hw_accel = HwAccelMode::None;
    std::string hw_device;               // Optional explicit HW device (e.g. "/dev/dri/renderD128" or CUDA index "0")
    bool keyframes_only = true;
    std::size_t max_frames = 5;  // 0 means unlimited

    // v0.1.1 flexible extraction & seek parameters:
    std::vector<double> timestamps_sec;  // Explicit seek points (e.g. {10.0, 20.0, 30.0})
    double start_sec = 0.0;              // Range start in seconds (>= 0)
    double end_sec = 0.0;                // Range end in seconds (0 = full duration)
    double interval_sec = 0.0;           // Fixed step sampling in seconds (> 0)
    bool even_spread = false;            // Evenly sample max_frames across [start_sec, end_sec]
    int max_width = 0;                   // Aspect-preserving downscale limit (0 = original width)
};

struct DecodeStats {
    std::size_t frames_delivered = 0;
    bool used_hw_accel = false;
    bool fell_back_to_sw = false;
    std::string backend_name = "SW (cpu)";
    std::vector<HwInitAttempt> hw_attempts;  // Diagnostic trace of failed HW initialization attempts
    std::string codec_name;
    int width = 0;
    int height = 0;
    double elapsed_ms = 0.0;
};

// Interleaved 16-bit signed PCM audio chunk (domain-neutral)
struct AudioBuffer {
    int sample_rate = 0;
    int channels = 0;
    int num_samples_per_channel = 0;
    double pts_sec = 0.0;
    Timestamp timestamp{};  // Exact integer PTS/DTS/duration + rational time_base (v0.4.0)
    std::uint64_t serial = 0;
    std::vector<std::int16_t> pcm_s16;

    constexpr double exact_pts_sec() const noexcept {
        return (timestamp.has_pts() && timestamp.has_time_base()) ? timestamp.pts_sec() : pts_sec;
    }
};

struct AudioDecodeOptions {
    int target_sample_rate = 48000;  // e.g. 48000 (standard) or 16000 (speech AI)
    int target_channels = 2;         // 1 (mono) or 2 (stereo)
    int stream_index = -1;           // -1 = auto-select best audio stream
    double start_sec = 0.0;          // v0.1.1: seek start position in seconds (>= 0)
    double max_duration_sec = 0.0;   // 0.0 = full stream
};

struct AudioDecodeStats {
    std::string codec_name;
    int source_sample_rate = 0;
    int source_channels = 0;
    int output_sample_rate = 0;
    int output_channels = 0;
    std::size_t total_samples_per_channel = 0;
    double duration_sec = 0.0;
    double elapsed_ms = 0.0;
};

}  // namespace mff::domain
