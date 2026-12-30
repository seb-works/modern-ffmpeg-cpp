#pragma once

#include "mff/domain/frames.hpp"
#include "mff/domain/timestamp.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace mff::adapters::ffmpeg {

struct EncodeMuxOptions {
    std::string output_path;
    int width = 320;
    int height = 240;
    int fps = 30;
    int frame_count = 60;
    std::int64_t bitrate_bps = 800000;
    int gop_size = 15;
    int max_b_frames = 0;
    // "auto" / "mpeg4" (LGPL built-in everywhere) or "h264" (uses HW/libopenh264/libx264, falls back cleanly)
    std::string codec = "auto";
    // "none" (SW only), "auto", "nvenc", "vaapi", "videotoolbox"
    std::string hw_encoder = "none";
    std::string hw_device;
    bool tag_bt709 = true;
};

struct EncodeMuxReport {
    std::string output_path;
    std::string container_format;
    std::string encoder_name;
    bool used_hw_encoder = false;
    bool fell_back_to_sw = false;
    std::vector<domain::HwInitAttempt> hw_attempts;
    int width = 0;
    int height = 0;
    int fps = 0;
    std::int64_t bitrate_bps = 0;
    int gop_size = 0;
    int frames_encoded = 0;
    int packets_written = 0;
    std::uint64_t output_bytes = 0;
    double duration_sec = 0.0;
    double encode_fps = 0.0;
    double elapsed_ms = 0.0;
    domain::Rational codec_time_base{0, 1};
    domain::Rational stream_time_base{0, 1};
};

struct EncodeCompareReport {
    EncodeMuxReport sw;
    EncodeMuxReport hw;
    double hw_vs_sw_speedup = 0.0;
};

// Beginner-friendly, zero-global-state RAII video encoder + container muxer:
//   avformat_alloc_output_context2 -> avcodec_open2 (SW or HW nvenc/vaapi/videotoolbox)
//   -> avformat_write_header -> avcodec_send_frame / avcodec_receive_packet
//   -> av_packet_rescale_ts (integer timestamps) -> av_interleaved_write_frame
//   -> EOF flush -> av_write_trailer
class FfmpegVideoMuxEncoder {
public:
    // Encode synthetic moving BT.709 color bars into output_path (MP4/MKV/MOV).
    [[nodiscard]] EncodeMuxReport encode_synthetic(const EncodeMuxOptions& opts) const;

    // Transcode up to opts.frame_count video frames from input_uri into opts.output_path.
    [[nodiscard]] EncodeMuxReport transcode_video(
        const std::string& input_uri,
        const EncodeMuxOptions& opts) const;

    // Run SW encoding and HW (auto or requested backend) encoding on identical synthetic frames.
    [[nodiscard]] EncodeCompareReport compare_sw_vs_hw(
        const EncodeMuxOptions& base_opts,
        const std::string& sw_output_path,
        const std::string& hw_output_path) const;
};

}  // namespace mff::adapters::ffmpeg
