#pragma once

#include "mff/domain/ports.hpp"

#include <cstddef>
#include <string>

namespace mff::application {

class DecodeVideoUseCase {
public:
    DecodeVideoUseCase(domain::IVideoDecoder& decoder, domain::IVideoSink& sink) noexcept
        : decoder_(decoder), sink_(sink) {}

    domain::DecodeStats execute_with_stats(
        const std::string& uri,
        const domain::VideoDecodeOptions& options = {}) {
        return decoder_.decode_with_stats(uri, options, sink_);
    }

    std::size_t execute(
        const std::string& uri,
        const domain::VideoDecodeOptions& options = {}) {
        return execute_with_stats(uri, options).frames_delivered;
    }

private:
    domain::IVideoDecoder& decoder_;
    domain::IVideoSink& sink_;
};

}  // namespace mff::application
