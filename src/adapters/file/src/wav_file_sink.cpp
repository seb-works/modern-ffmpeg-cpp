#include "mff/adapters/file/wav_file_sink.hpp"

#include <limits>
#include <stdexcept>

namespace mff::adapters::file {

WavFileSink::WavFileSink(std::filesystem::path output_path)
    : output_path_(std::move(output_path)) {
    if (output_path_.has_parent_path()) {
        std::filesystem::create_directories(output_path_.parent_path());
    }
    ofs_.open(output_path_, std::ios::binary | std::ios::trunc);
    if (!ofs_) {
        throw std::runtime_error("Failed to open WAV output file: " + output_path_.string());
    }
}

WavFileSink::~WavFileSink() {
    if (!finished_ && ofs_.is_open()) {
        try {
            finish();
        } catch (...) {
        }
    }
}

void WavFileSink::write_u16_le(std::ofstream& ofs, std::uint16_t v) {
    const char bytes[2] = {
        static_cast<char>(v & 0xFFu),
        static_cast<char>((v >> 8) & 0xFFu),
    };
    ofs.write(bytes, 2);
}

void WavFileSink::write_u32_le(std::ofstream& ofs, std::uint32_t v) {
    const char bytes[4] = {
        static_cast<char>(v & 0xFFu),
        static_cast<char>((v >> 8) & 0xFFu),
        static_cast<char>((v >> 16) & 0xFFu),
        static_cast<char>((v >> 24) & 0xFFu),
    };
    ofs.write(bytes, 4);
}

void WavFileSink::write_header(int sample_rate, int channels) {
    constexpr std::uint16_t kBitsPerSample = 16;
    const auto num_channels = static_cast<std::uint16_t>(channels);
    const auto sr = static_cast<std::uint32_t>(sample_rate);
    const auto block_align = static_cast<std::uint16_t>(num_channels * (kBitsPerSample / 8));
    const auto byte_rate = sr * block_align;

    ofs_.write("RIFF", 4);
    write_u32_le(ofs_, 36);  // placeholder chunk size
    ofs_.write("WAVE", 4);

    ofs_.write("fmt ", 4);
    write_u32_le(ofs_, 16);  // PCM fmt chunk size
    write_u16_le(ofs_, 1);   // PCM format
    write_u16_le(ofs_, num_channels);
    write_u32_le(ofs_, sr);
    write_u32_le(ofs_, byte_rate);
    write_u16_le(ofs_, block_align);
    write_u16_le(ofs_, kBitsPerSample);

    ofs_.write("data", 4);
    write_u32_le(ofs_, 0);   // placeholder data size
    header_written_ = true;
}

bool WavFileSink::on_audio(const domain::AudioBuffer& buffer) {
    if (buffer.pcm_s16.empty()) {
        return true;
    }
    if (!header_written_) {
        write_header(buffer.sample_rate, buffer.channels);
    }
    const std::size_t bytes = buffer.pcm_s16.size() * sizeof(std::int16_t);
    ofs_.write(reinterpret_cast<const char*>(buffer.pcm_s16.data()),
               static_cast<std::streamsize>(bytes));
    if (!ofs_) {
        throw std::runtime_error("Failed writing PCM data to WAV: " + output_path_.string());
    }
    data_bytes_ += bytes;
    return true;
}

void WavFileSink::finish() {
    if (finished_ || !ofs_.is_open()) {
        return;
    }
    if (!header_written_) {
        write_header(48000, 2);
    }
    const auto max_u32 = static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max() - 36);
    const auto clamped = (data_bytes_ > max_u32) ? static_cast<std::uint32_t>(max_u32)
                                                 : static_cast<std::uint32_t>(data_bytes_);

    ofs_.seekp(4, std::ios::beg);
    write_u32_le(ofs_, 36u + clamped);
    ofs_.seekp(40, std::ios::beg);
    write_u32_le(ofs_, clamped);
    ofs_.flush();
    ofs_.close();
    finished_ = true;
}

}  // namespace mff::adapters::file
