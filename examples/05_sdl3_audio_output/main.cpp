#include "mff/adapters/ffmpeg/ffmpeg_playback_source.hpp"
#include "mff/adapters/sdl3/sdl3_audio_sink.hpp"
#include "mff/application/playback_engine.hpp"

#include <iostream>
#include <string>

namespace {

void print_usage() {
    std::cerr << "Usage: 05_sdl3_audio_output <media_path> [options]\n"
              << "Options:\n"
              << "  --start <SEC>      Start playback at timestamp (default: 0)\n"
              << "  --max-sec <SEC>    Stop after SEC seconds of audio\n"
              << "  --rate <HZ>        Target PCM sample rate (default: 48000)\n"
              << "  --mono             Downmix to 1 channel mono (default: stereo)\n"
              << "  --fast             Disable real-time queue pacing (headless QA)\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    const std::string uri = argv[1];
    mff::application::PlaybackEngineOptions opts;
    opts.enable_video = false;
    opts.enable_audio = true;
    opts.enable_av_sync = false;
    opts.enable_seek = false;

    try {
        for (int i = 2; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--start" && i + 1 < argc) {
                opts.start_sec = std::stod(argv[++i]);
            } else if (arg == "--max-sec" && i + 1 < argc) {
                opts.max_duration_sec = std::stod(argv[++i]);
            } else if (arg == "--rate" && i + 1 < argc) {
                opts.audio_sample_rate = std::stoi(argv[++i]);
            } else if (arg == "--mono") {
                opts.audio_channels = 1;
            } else if (arg == "--fast") {
                opts.realtime_pacing = false;
            } else if (arg == "--help" || arg == "-h") {
                print_usage();
                return 0;
            } else {
                std::cerr << "Unknown argument: " << arg << "\n";
                print_usage();
                return 1;
            }
        }

        mff::adapters::ffmpeg::FfmpegPlaybackSource source;
        mff::adapters::sdl3::Sdl3AudioSink audio;
        mff::application::PlaybackEngine engine(source, nullptr, &audio);

        const auto summary = engine.run(uri, opts);
        std::cout << "[05_sdl3_audio_output] Done | codec=" << summary.audio_codec
                  << " | chunks=" << summary.audio_chunks_played
                  << " | last_pts=" << summary.last_pts_sec << "s\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
