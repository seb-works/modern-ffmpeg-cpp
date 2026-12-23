#include "mff/adapters/ffmpeg/ffmpeg_logging.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_playback_source.hpp"
#include "mff/adapters/sdl3/sdl3_audio_sink.hpp"
#include "mff/adapters/sdl3/sdl3_video_sink.hpp"
#include "mff/application/playback_engine.hpp"

#include <iostream>
#include <string>

namespace {

mff::domain::HwAccelMode parse_hw_mode(const std::string& val) {
    if (val == "none" || val == "sw") return mff::domain::HwAccelMode::None;
    if (val == "d3d11va") return mff::domain::HwAccelMode::D3D11VA;
    if (val == "cuda") return mff::domain::HwAccelMode::CUDA;
    if (val == "vaapi") return mff::domain::HwAccelMode::VAAPI;
    if (val == "videotoolbox") return mff::domain::HwAccelMode::VideoToolbox;
    return mff::domain::HwAccelMode::Auto;
}

void print_usage() {
    std::cerr << "Usage: 06_sdl3_av_sync <media_path> [options]\n"
              << "Options:\n"
              << "  --hw <auto|none|d3d11va|cuda|vaapi|videotoolbox>  Decode mode (default: auto)\n"
              << "  --hw-device <path-or-index>                       Explicit HW device (e.g. /dev/dri/renderD128)\n"
              << "  --verbose                                         Enable verbose FFmpeg & HW fallback diagnostics\n"
              << "  --ffmpeg-log <level>                              FFmpeg av_log level (quiet|error|warning|info|verbose|debug)\n"
              << "  --no-osd                                          Start with OSD hidden (Tab/I toggles)\n"
              << "  --max-frames <N>                                  Stop after N rendered frames\n"
              << "  --max-sec <SEC>                                   Stop after SEC seconds\n"
              << "  --fast                                            Disable real-time pacing (headless QA)\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    const std::string uri = argv[1];
    mff::application::PlaybackEngineOptions opts;
    opts.enable_video = true;
    opts.enable_audio = true;
    opts.enable_av_sync = true;
    opts.enable_seek = false;
    opts.window_title = "06_sdl3_av_sync — Audio Master Clock A/V Sync";

    bool verbose = false;
    std::string ffmpeg_log_level;

    try {
        for (int i = 2; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--hw" && i + 1 < argc) {
                opts.hw_accel = parse_hw_mode(argv[++i]);
            } else if (arg == "--hw-device" && i + 1 < argc) {
                opts.hw_device = argv[++i];
            } else if (arg == "--verbose") {
                verbose = true;
            } else if (arg == "--ffmpeg-log" && i + 1 < argc) {
                ffmpeg_log_level = argv[++i];
            } else if (arg == "--no-osd") {
                opts.start_osd_visible = false;
            } else if (arg == "--max-frames" && i + 1 < argc) {
                opts.max_frames = static_cast<std::size_t>(std::stoull(argv[++i]));
            } else if (arg == "--max-sec" && i + 1 < argc) {
                opts.max_duration_sec = std::stod(argv[++i]);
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

        mff::adapters::ffmpeg::configure_ffmpeg_logging(verbose, ffmpeg_log_level);

        mff::adapters::ffmpeg::FfmpegPlaybackSource source;
        mff::adapters::sdl3::Sdl3VideoSink display;
        mff::adapters::sdl3::Sdl3AudioSink audio;
        mff::application::PlaybackEngine engine(source, &display, &audio);

        const auto summary = engine.run(uri, opts);
        std::cout << "[06_sdl3_av_sync] Done | backend=" << summary.decode_backend
                  << (summary.fell_back_to_sw ? " (fallback)" : "")
                  << " | rendered=" << summary.frames_rendered
                  << " | dropped=" << summary.dropped_frames
                  << " | audio_chunks=" << summary.audio_chunks_played
                  << " | drift=" << summary.last_av_drift_ms << "ms\n";
        if (!summary.hw_attempts.empty() && (summary.fell_back_to_sw || verbose)) {
            for (const auto& a : summary.hw_attempts) {
                std::cerr << "  [hw-diag] backend=" << a.backend
                          << " stage=" << a.stage
                          << " err=" << a.error_code
                          << " reason=" << a.reason << "\n";
            }
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
