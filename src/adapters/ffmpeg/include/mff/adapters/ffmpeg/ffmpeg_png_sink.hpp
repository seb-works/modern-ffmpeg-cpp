#pragma once

#include "mff/domain/ports.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace mff::adapters::ffmpeg {

// Encodes incoming domain::VideoFrame (RGB24 / RGBA32) to individual PNG files
// using FFmpeg's built-in LGPL PNG encoder (zero extra third-party image deps).
class FfmpegPngSink final : public domain::IVideoSink {
public:
    explicit FfmpegPngSink(std::filesystem::path output_dir);

    bool on_frame(const domain::VideoFrame& frame) override;

    const std::vector<std::filesystem::path>& saved_files() const noexcept {
        return saved_files_;
    }

private:
    std::filesystem::path output_dir_;
    std::vector<std::filesystem::path> saved_files_;
};

}  // namespace mff::adapters::ffmpeg
