#include "mff/adapters/file/memory_byte_stream.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace mff::adapters::file {

MemoryByteStream::MemoryByteStream(std::vector<std::uint8_t> bytes) noexcept
    : data_(std::move(bytes)), pos_(0) {}

MemoryByteStream MemoryByteStream::from_file(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        throw std::runtime_error("Failed to open file into memory: " + path.string());
    }
    const auto end_pos = ifs.tellg();
    if (end_pos < 0) {
        throw std::runtime_error("Failed to determine file size: " + path.string());
    }
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(end_pos));
    ifs.seekg(0, std::ios::beg);
    if (!buf.empty()) {
        ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
        if (!ifs) {
            throw std::runtime_error("Failed to read file into memory: " + path.string());
        }
    }
    return MemoryByteStream(std::move(buf));
}

int MemoryByteStream::read(std::uint8_t* dst, int max_bytes) {
    if (max_bytes <= 0) {
        return 0;
    }
    const std::int64_t total = static_cast<std::int64_t>(data_.size());
    if (pos_ >= total) {
        return 0;  // EOF
    }
    const std::int64_t remaining = total - pos_;
    const int to_copy = static_cast<int>(std::min<std::int64_t>(remaining, max_bytes));
    std::memcpy(dst, data_.data() + pos_, static_cast<std::size_t>(to_copy));
    pos_ += to_copy;
    return to_copy;
}

std::int64_t MemoryByteStream::seek(std::int64_t offset, domain::SeekOrigin origin) {
    const std::int64_t total = static_cast<std::int64_t>(data_.size());
    std::int64_t next_pos = 0;
    switch (origin) {
        case domain::SeekOrigin::Begin:   next_pos = offset; break;
        case domain::SeekOrigin::Current: next_pos = pos_ + offset; break;
        case domain::SeekOrigin::End:     next_pos = total + offset; break;
    }
    if (next_pos < 0 || next_pos > total) {
        return -1;
    }
    pos_ = next_pos;
    return pos_;
}

}  // namespace mff::adapters::file
