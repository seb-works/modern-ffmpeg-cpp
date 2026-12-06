#pragma once

#include "mff/domain/ports.hpp"

#include <cstddef>

namespace mff::adapters::ffmpeg {

// Decodes video directly from any domain::IByteStream via custom FFmpeg AVIOContext
// without requiring a filesystem path or URL.
class FfmpegAvioVideoDecoder final : public domain::ICustomIoVideoDecoder {
public:
    explicit FfmpegAvioVideoDecoder(std::size_t io_buffer_size = 32 * 1024) noexcept
        : io_buffer_size_(io_buffer_size) {}

    domain::DecodeStats decode_stream(
        domain::IByteStream& stream,
        const domain::VideoDecodeOptions& options,
        domain::IVideoSink& sink) override;

private:
    std::size_t io_buffer_size_;
};

}  // namespace mff::adapters::ffmpeg
