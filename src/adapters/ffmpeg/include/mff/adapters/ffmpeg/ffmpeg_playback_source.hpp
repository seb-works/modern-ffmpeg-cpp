#pragma once

#include "mff/domain/ports.hpp"

#include <memory>
#include <string>

namespace mff::adapters::ffmpeg {

// Streaming FFmpeg demux + video (YUV420P, optional HWAccel + SW fallback) + audio (S16LE)
// source implementing domain::IPlaybackSource with backward seeking & color metadata extraction.
class FfmpegPlaybackSource final : public domain::IPlaybackSource {
public:
    FfmpegPlaybackSource();
    ~FfmpegPlaybackSource() override;

    FfmpegPlaybackSource(const FfmpegPlaybackSource&) = delete;
    FfmpegPlaybackSource& operator=(const FfmpegPlaybackSource&) = delete;

    domain::PlaybackStreamMeta open(
        const std::string& uri,
        const domain::PlaybackSourceOptions& options) override;

    domain::DecodedItem read_next() override;

    double seek(double target_sec) override;

    void close() noexcept override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace mff::adapters::ffmpeg
