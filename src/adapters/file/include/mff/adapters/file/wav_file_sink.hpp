#pragma once

#include "mff/domain/ports.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>

namespace mff::adapters::file {

// Pure C++20 RIFF/WAVE (PCM S16LE) writer implementing IAudioSink (zero FFmpeg deps).
class WavFileSink final : public domain::IAudioSink {
public:
    explicit WavFileSink(std::filesystem::path output_path);
    ~WavFileSink() override;

    bool on_audio(const domain::AudioBuffer& buffer) override;
    void finish() override;

    const std::filesystem::path& output_path() const noexcept { return output_path_; }
    std::uint64_t bytes_written() const noexcept { return data_bytes_; }

private:
    void write_header(int sample_rate, int channels);
    static void write_u16_le(std::ofstream& ofs, std::uint16_t v);
    static void write_u32_le(std::ofstream& ofs, std::uint32_t v);

    std::filesystem::path output_path_;
    std::ofstream ofs_;
    bool header_written_ = false;
    bool finished_ = false;
    std::uint64_t data_bytes_ = 0;
};

}  // namespace mff::adapters::file
