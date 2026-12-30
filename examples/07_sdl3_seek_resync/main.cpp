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
    std::cerr << "Usage: 07_sdl3_seek_resync <media_path> [options]\n"
              << "Hotkeys:\n"
              << "  Left / Right       Seek -/+ step seconds (default: 5s)\n"
              << "  Space              Pause / Resume\n"
              << "  . (Period)         Frame Step Forward (pauses and advances 1 frame)\n"
              << "  Tab / I            Toggle Real-time Telemetry OSD\n"
              << "  Esc / Q            Quit\n"
              << "Options:\n"
              << "  --hw <mode>              Decode mode (auto|none|d3d11va|cuda|vaapi|videotoolbox)\n"
              << "  --hw-device <dev>        Explicit HW device (e.g. /dev/dri/renderD128 or CUDA index)\n"
              << "  --verbose                Enable verbose FFmpeg & HW fallback diagnostics\n"
              << "  --ffmpeg-log <level>     FFmpeg av_log level (quiet|error|warning|info|verbose|debug)\n"
              << "  --start <SEC>            Initial start timestamp in seconds\n"
              << "  --seek-step <SEC>        Arrow key seek step in seconds (default: 5.0)\n"
              << "  --no-osd                 Start with OSD hidden\n"
              << "  --max-frames <N>         Stop after N rendered frames\n"
              << "  --auto-seek-after <N>    Trigger automatic seek after N frames (QA/CI)\n"
              << "  --auto-seek-to <SEC>     Target timestamp for --auto-seek-after\n"
              << "  --auto-step-after <N>    Pause and step forward after N frames (QA/CI)\n"
              << "  --auto-step-count <K>    Number of single-frame steps (default: 0)\n"
              << "  --fast                   Disable real-time pacing (headless QA)\n";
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
    opts.enable_seek = true;
    opts.window_title = "07_sdl3_seek_resync — Interactive Player (Left/Right Seek, Space Pause, Tab/I OSD)";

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
            } else if (arg == "--start" && i + 1 < argc) {
                opts.start_sec = std::stod(argv[++i]);
            } else if (arg == "--seek-step" && i + 1 < argc) {
                opts.seek_step_sec = std::stod(argv[++i]);
            } else if (arg == "--no-osd") {
                opts.start_osd_visible = false;
            } else if (arg == "--max-frames" && i + 1 < argc) {
                opts.max_frames = static_cast<std::size_t>(std::stoull(argv[++i]));
            } else if (arg == "--auto-seek-after" && i + 1 < argc) {
                opts.auto_seek_after_frames = static_cast<std::size_t>(std::stoull(argv[++i]));
            } else if (arg == "--auto-seek-to" && i + 1 < argc) {
                opts.auto_seek_target_sec = std::stod(argv[++i]);
            } else if (arg == "--auto-step-after" && i + 1 < argc) {
                opts.auto_step_after_frames = static_cast<std::size_t>(std::stoull(argv[++i]));
            } else if (arg == "--auto-step-count" && i + 1 < argc) {
                opts.auto_step_count = static_cast<std::size_t>(std::stoull(argv[++i]));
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
        std::cout << "[07_sdl3_seek_resync] Done | backend=" << summary.decode_backend
                  << (summary.fell_back_to_sw ? " (fallback)" : "")
                  << " | rendered=" << summary.frames_rendered
                  << " | dropped=" << summary.dropped_frames
                  << " | seeks=" << summary.seek_count
                  << " | steps=" << summary.step_count
                  << " | last_pts=" << summary.last_pts_sec << "s\n";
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
