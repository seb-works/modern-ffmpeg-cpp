#pragma once

#include "mff/domain/ports.hpp"

#include <string>

namespace mff::application {

class ExtractAudioUseCase {
public:
    ExtractAudioUseCase(domain::IAudioDecoder& decoder, domain::IAudioSink& sink) noexcept
        : decoder_(decoder), sink_(sink) {}

    domain::AudioDecodeStats execute(
        const std::string& uri,
        const domain::AudioDecodeOptions& options = {}) {
        auto stats = decoder_.decode_audio(uri, options, sink_);
        sink_.finish();
        return stats;
    }

private:
    domain::IAudioDecoder& decoder_;
    domain::IAudioSink& sink_;
};

}  // namespace mff::application
