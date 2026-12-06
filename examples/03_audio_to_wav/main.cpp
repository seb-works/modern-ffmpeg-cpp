// Example 03: Extract & resample audio stream to a standalone RIFF/WAVE file
// v0.1.1: Added --start <sec> seek support and strict boundary validation.

#include "mff/adapters/ffmpeg/ffmpeg_audio_decoder.hpp"
#include "mff/adapters/file/wav_file_sink.hpp"
#include "mff/application/extract_audio.hpp"
#include "mff/domain/json_util.hpp"

#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: 03_audio_to_wav <media-file> [output.wav] [--16k-mono]\n"
                  << "       [--rate Hz] [--channels 1|2] [--stream idx] [--start S] [--max-sec N] [--json]\n";
        return 1;
    }

    const std::string input_uri = argv[1];
    std::filesystem::path output_wav = "out_audio.wav";

    mff::domain::AudioDecodeOptions options;
    options.target_sample_rate = 48000;
    options.target_channels = 2;

    bool json_output = false;
    bool output_set = false;

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--16k-mono") {
            options.target_sample_rate = 16000;
            options.target_channels = 1;
        } else if (arg == "--rate" && i + 1 < argc) {
            options.target_sample_rate = std::atoi(argv[++i]);
        } else if (arg == "--channels" && i + 1 < argc) {
            options.target_channels = std::atoi(argv[++i]);
        } else if (arg == "--stream" && i + 1 < argc) {
            options.stream_index = std::atoi(argv[++i]);
        } else if (arg == "--start" && i + 1 < argc) {
            options.start_sec = std::atof(argv[++i]);
        } else if (arg == "--max-sec" && i + 1 < argc) {
            options.max_duration_sec = std::atof(argv[++i]);
        } else if (arg == "--json") {
            json_output = true;
        } else if (!output_set && !arg.starts_with("--")) {
            output_wav = arg;
            output_set = true;
        }
    }

    try {
        mff::adapters::ffmpeg::FfmpegAudioDecoder decoder;
        mff::adapters::file::WavFileSink wav_sink(output_wav);
        mff::application::ExtractAudioUseCase use_case(decoder, wav_sink);

        const auto stats = use_case.execute(input_uri, options);
        const auto abs_out = std::filesystem::absolute(wav_sink.output_path()).string();

        if (json_output) {
            std::cout << "{"
                      << "\"input\":\"" << mff::domain::json_escape(input_uri) << "\","
                      << "\"output_wav\":\"" << mff::domain::json_escape(abs_out) << "\","
                      << "\"codec\":\"" << mff::domain::json_escape(stats.codec_name) << "\","
                      << "\"source_sample_rate\":" << stats.source_sample_rate << ","
                      << "\"source_channels\":" << stats.source_channels << ","
                      << "\"output_sample_rate\":" << stats.output_sample_rate << ","
                      << "\"output_channels\":" << stats.output_channels << ","
                      << "\"start_sec\":" << std::fixed << std::setprecision(3) << options.start_sec << ","
                      << "\"duration_sec\":" << std::fixed << std::setprecision(3) << stats.duration_sec << ","
                      << "\"pcm_bytes\":" << wav_sink.bytes_written() << ","
                      << "\"elapsed_ms\":" << std::fixed << std::setprecision(2) << stats.elapsed_ms
                      << "}\n";
            return 0;
        }

        std::cout << "=== Audio Extraction to WAV ===\n";
        std::cout << "Input    : " << input_uri << "\n";
        std::cout << "Output   : " << abs_out << "\n";
        std::cout << "Source   : " << stats.codec_name << ", " << stats.source_sample_rate
                  << " Hz, " << stats.source_channels << " ch\n";
        std::cout << "Resampled: PCM S16LE, " << stats.output_sample_rate
                  << " Hz, " << stats.output_channels << " ch (start=" << options.start_sec << "s)\n";
        std::cout << "Duration : " << std::fixed << std::setprecision(2) << stats.duration_sec
                  << "s (" << (wav_sink.bytes_written() / 1024) << " KB PCM) in "
                  << std::setprecision(1) << stats.elapsed_ms << " ms\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
