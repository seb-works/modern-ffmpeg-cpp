#pragma once

#include "mff/domain/ports.hpp"

#include <string>

namespace mff::adapters::ffmpeg {

// Decodes audio streams and resamples to normalized S16 interleaved PCM
// via modern libswresample (swr_alloc_set_opts2 + AVChannelLayout).
class FfmpegAudioDecoder final : public domain::IAudioDecoder {
public:
    domain::AudioDecodeStats decode_audio(
        const std::string& uri,
        const domain::AudioDecodeOptions& options,
        domain::IAudioSink& sink) override;
};

}  // namespace mff::adapters::ffmpeg
