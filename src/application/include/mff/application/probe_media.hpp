#pragma once

#include "mff/domain/ports.hpp"

#include <string>

namespace mff::application {

class ProbeMediaUseCase {
public:
    explicit ProbeMediaUseCase(domain::IMediaProbe& probe) noexcept
        : probe_(probe) {}

    domain::MediaInfo execute(const std::string& uri) {
        return probe_.probe(uri);
    }

private:
    domain::IMediaProbe& probe_;
};

}  // namespace mff::application
