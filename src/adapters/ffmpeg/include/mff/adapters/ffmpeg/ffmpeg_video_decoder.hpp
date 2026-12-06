#pragma once

#include "mff/domain/ports.hpp"

#include <string>

namespace mff::adapters::ffmpeg {

class FfmpegVideoDecoder final : public domain::IVideoDecoder {
public:
    domain::DecodeStats decode_with_stats(
        const std::string& uri,
        const domain::VideoDecodeOptions& options,
        domain::IVideoSink& sink) override;
};

}  // namespace mff::adapters::ffmpeg
