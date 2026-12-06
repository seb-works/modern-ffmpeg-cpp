#pragma once

#include "mff/domain/ports.hpp"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace mff::adapters::file {

// Pure C++20 in-memory IByteStream implementation (zero FFmpeg dependencies).
class MemoryByteStream final : public domain::IByteStream {
public:
    explicit MemoryByteStream(std::vector<std::uint8_t> bytes) noexcept;
    static MemoryByteStream from_file(const std::filesystem::path& path);

    int read(std::uint8_t* dst, int max_bytes) override;
    std::int64_t seek(std::int64_t offset, domain::SeekOrigin origin) override;
    std::int64_t size() const noexcept override {
        return static_cast<std::int64_t>(data_.size());
    }

private:
    std::vector<std::uint8_t> data_;
    std::int64_t pos_ = 0;
};

}  // namespace mff::adapters::file
