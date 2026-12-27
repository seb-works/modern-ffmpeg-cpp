// Example 09: Audio Filter Graph & Conversion (libavfilter: 5.1->Stereo, volume, atempo, loudnorm)
// Supports real media files OR --synthetic (2s 48kHz stereo sine wave) -> filtered RIFF/WAVE.

#include "mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"
#include "mff/adapters/file/wav_file_sink.hpp"
#include "mff/domain/json_util.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace mff::adapters::ffmpeg;

void print_usage(const char* argv0) {
    std::cout
        << "Usage: " << argv0 << " [<media-file> | --synthetic] <output.wav> [options]\n"
        << "\nOptions:\n"
        << "  --synthetic            Generate a 2s 48kHz stereo 440Hz sine wave (no media file needed)\n"
        << "  --volume <gain>        Apply volume gain (e.g. 0.5, 1.5, -3dB)\n"
        << "  --atempo <speed>       Apply tempo change without pitch shift (0.5 .. 2.0)\n"
        << "  --loudnorm             Apply EBU R128 loudness normalization (I=-16:TP=-1.5:LRA=11)\n"
        << "  --filter <chain>       Custom libavfilter audio filter string (appended after presets)\n"
        << "  --16k-mono             Output 16000 Hz Mono (speech AI ready)\n"
        << "  --rate <Hz>            Output sample rate (default: 48000)\n"
        << "  --channels <1|2>       Output channels (default: 2 = stereo)\n"
        << "  --start <sec>          Seek start time in seconds\n"
        << "  --max-sec <sec>        Limit output duration in seconds\n"
        << "  --stream <index>       Explicit audio stream index\n"
        << "  --json                 Print structured JSON summary\n";
}

AudioFilterStats run_synthetic(
    const AudioFilterFileOptions& opts,
    mff::adapters::file::WavFileSink& wav_sink) {
    const auto start_tp = std::chrono::steady_clock::now();
    constexpr int kSrcRate = 48000;
    constexpr int kSrcChannels = 2;
    constexpr double kDurationSec = 2.0;
    constexpr int kChunkSamples = 1024;
    const int total_in_samples = static_cast<int>(kSrcRate * kDurationSec);

    AudioFilterSpec spec;
    spec.src_sample_rate = kSrcRate;
    spec.src_sample_fmt = "s16";
    spec.src_channel_layout = "stereo";
    spec.filter_desc = opts.filter_desc;
    spec.dst_sample_rate = opts.target_sample_rate;
    spec.dst_channels = opts.target_channels;

    AudioFilterPipeline pipeline;
    pipeline.configure(spec);

    auto in_frame = make_frame();
    auto out_frame = make_frame();
    std::size_t total_out_samples = 0;
    int64_t pts = 0;

    auto drain = [&]() {
        while (pipeline.pull_frame(*out_frame)) {
            mff::domain::AudioBuffer buf;
            buf.sample_rate = opts.target_sample_rate;
            buf.channels = opts.target_channels;
            buf.num_samples_per_channel = out_frame->nb_samples;
            buf.pcm_s16.resize(static_cast<std::size_t>(out_frame->nb_samples) * static_cast<std::size_t>(opts.target_channels));
            std::memcpy(buf.pcm_s16.data(), out_frame->data[0], buf.pcm_s16.size() * sizeof(std::int16_t));
            total_out_samples += static_cast<std::size_t>(out_frame->nb_samples);
            wav_sink.on_audio(buf);
            av_frame_unref(out_frame.get());
        }
    };

    constexpr double kTwoPi = 6.28318530717958647692;
    for (int offset = 0; offset < total_in_samples; offset += kChunkSamples) {
        const int n = std::min(kChunkSamples, total_in_samples - offset);
        av_frame_unref(in_frame.get());
        in_frame->format = AV_SAMPLE_FMT_S16;
        in_frame->sample_rate = kSrcRate;
        in_frame->nb_samples = n;
        av_channel_layout_default(&in_frame->ch_layout, kSrcChannels);
        check(av_frame_get_buffer(in_frame.get(), 0), "av_frame_get_buffer(synthetic_audio)");
        check(av_frame_make_writable(in_frame.get()), "av_frame_make_writable(synthetic_audio)");

        auto* pcm = reinterpret_cast<std::int16_t*>(in_frame->data[0]);
        for (int i = 0; i < n; ++i) {
            const double t = static_cast<double>(offset + i) / static_cast<double>(kSrcRate);
            const auto sample = static_cast<std::int16_t>(16000.0 * std::sin(kTwoPi * 440.0 * t));
            pcm[i * 2] = sample;
            pcm[i * 2 + 1] = sample;
        }
        in_frame->pts = pts;
        pts += n;
        pipeline.push_frame(in_frame.get());
        drain();
    }

    pipeline.push_frame(nullptr);
    drain();
    wav_sink.finish();

    AudioFilterStats stats;
    stats.codec_name = "synthetic_sine_440hz";
    stats.source_sample_rate = kSrcRate;
    stats.source_channels = kSrcChannels;
    stats.source_channel_layout = "stereo";
    stats.output_sample_rate = opts.target_sample_rate;
    stats.output_channels = opts.target_channels;
    stats.filter_chain = pipeline.resolved_filter_chain();
    stats.total_samples_per_channel = total_out_samples;
    stats.duration_sec = static_cast<double>(total_out_samples) / static_cast<double>(opts.target_sample_rate);
    stats.elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start_tp).count();
    return stats;
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        bool use_synthetic = false;
        std::string input_uri;
        std::string output_wav;
        std::vector<std::string> filters;
        AudioFilterFileOptions opts;
        bool json_out = false;

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            auto require_val = [&](const char* opt) -> std::string {
                if (i + 1 >= argc) throw std::invalid_argument(std::string("Missing value after ") + opt);
                return argv[++i];
            };
            if (arg == "--help" || arg == "-h") {
                print_usage(argv[0]);
                return 0;
            } else if (arg == "--synthetic") {
                use_synthetic = true;
            } else if (arg == "--volume") {
                filters.push_back("volume=" + require_val("--volume"));
            } else if (arg == "--atempo") {
                filters.push_back("atempo=" + require_val("--atempo"));
            } else if (arg == "--loudnorm") {
                filters.push_back("loudnorm=I=-16:TP=-1.5:LRA=11");
            } else if (arg == "--filter") {
                filters.push_back(require_val("--filter"));
            } else if (arg == "--16k-mono") {
                opts.target_sample_rate = 16000;
                opts.target_channels = 1;
            } else if (arg == "--rate") {
                opts.target_sample_rate = std::stoi(require_val("--rate"));
            } else if (arg == "--channels") {
                opts.target_channels = std::stoi(require_val("--channels"));
            } else if (arg == "--start") {
                opts.start_sec = std::stod(require_val("--start"));
            } else if (arg == "--max-sec") {
                opts.max_duration_sec = std::stod(require_val("--max-sec"));
            } else if (arg == "--stream") {
                opts.stream_index = std::stoi(require_val("--stream"));
            } else if (arg == "--json") {
                json_out = true;
            } else if (!arg.empty() && arg[0] != '-') {
                if (use_synthetic) {
                    if (output_wav.empty()) output_wav = arg;
                } else if (input_uri.empty()) {
                    input_uri = arg;
                } else if (output_wav.empty()) {
                    output_wav = arg;
                }
            } else {
                throw std::invalid_argument("Unknown argument: " + arg);
            }
        }

        if (output_wav.empty() || (!use_synthetic && input_uri.empty())) {
            print_usage(argv[0]);
            return 1;
        }

        std::ostringstream chain;
        for (std::size_t i = 0; i < filters.size(); ++i) {
            if (i > 0) chain << ",";
            chain << filters[i];
        }
        opts.filter_desc = chain.str();

        mff::adapters::file::WavFileSink wav_sink(output_wav);
        AudioFilterStats stats{};
        if (use_synthetic) {
            stats = run_synthetic(opts, wav_sink);
        } else {
            FfmpegAudioFilterProcessor proc;
            stats = proc.process_file(input_uri, opts, wav_sink);
        }

        if (json_out) {
            using mff::domain::json_escape;
            std::cout
                << "{"
                << "\"source\":\"" << json_escape(use_synthetic ? "synthetic" : input_uri) << "\","
                << "\"output_wav\":\"" << json_escape(std::filesystem::absolute(wav_sink.output_path()).string()) << "\","
                << "\"codec\":\"" << json_escape(stats.codec_name) << "\","
                << "\"source_sample_rate\":" << stats.source_sample_rate << ","
                << "\"source_channels\":" << stats.source_channels << ","
                << "\"source_channel_layout\":\"" << json_escape(stats.source_channel_layout) << "\","
                << "\"output_sample_rate\":" << stats.output_sample_rate << ","
                << "\"output_channels\":" << stats.output_channels << ","
                << "\"filter_chain\":\"" << json_escape(stats.filter_chain) << "\","
                << "\"duration_sec\":" << std::fixed << std::setprecision(3) << stats.duration_sec << ","
                << "\"pcm_bytes\":" << wav_sink.bytes_written() << ","
                << "\"elapsed_ms\":" << std::fixed << std::setprecision(2) << stats.elapsed_ms
                << "}\n";
        } else {
            std::cout << "=== 09_audio_filter_convert ===\n";
            std::cout << "Source       : " << (use_synthetic ? "synthetic 48kHz stereo 440Hz sine (2.0s)" : input_uri) << "\n";
            std::cout << "Input Audio  : " << stats.codec_name << ", " << stats.source_sample_rate
                      << " Hz, " << stats.source_channel_layout << "\n";
            std::cout << "Filter Chain : " << stats.filter_chain << "\n";
            std::cout << "Output WAV   : " << wav_sink.output_path().string()
                      << " (" << stats.output_sample_rate << " Hz, " << stats.output_channels
                      << "ch, " << std::fixed << std::setprecision(2) << stats.duration_sec
                      << "s, " << wav_sink.bytes_written() << " PCM bytes)\n";
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[ERROR] " << ex.what() << "\n";
        return 1;
    }
}
