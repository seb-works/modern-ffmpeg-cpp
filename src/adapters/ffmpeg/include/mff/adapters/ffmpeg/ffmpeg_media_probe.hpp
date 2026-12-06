#pragma once

#include "mff/domain/ports.hpp"

#include <string>

namespace mff::adapters::ffmpeg {

class FfmpegMediaProbe final : public domain::IMediaProbe {
public:
    domain::MediaInfo probe(const std::string& uri) override;
};

}  // namespace mff::adapters::ffmpeg
