#include "mff/adapters/ffmpeg/ffmpeg_quality_analyzer.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

void print_usage(const char* prog) {
    std::cout
        << "Usage:\n"
        << "  " << prog << " <media-file> [--max-sec <S>] [--csv <out.csv>] [--json]\n"
        << "  " << prog << " --synthetic  [--csv <out.csv>] [--json]\n\n"
        << "Runs libavfilter video/audio quality analysis:\n"
        << "  Video: signalstats (Y/SAT/BRNG), scdet, blackdetect, freezedetect\n"
        << "  Audio: silencedetect, ebur128 (Integrated LUFS, LRA, True Peak dBTP)\n"
        << "  QC   : Baseline PASS/WARN/FAIL evaluation (schema_version 1.0)\n";
}

void write_frame_csv(const std::string& path, const mff::domain::MediaQualityReport& report) {
    std::ofstream ofs(path);
    if (!ofs) {
        throw std::runtime_error("Cannot open CSV path for writing: " + path);
    }
    ofs << "frame_index,pts_sec,yavg,ymin,ymax,satavg,brng,scene_score,is_scene_cut\n";
    ofs << std::fixed;
    for (const auto& s : report.video.samples) {
        ofs << s.index << ","
            << std::setprecision(4) << s.pts_sec << ","
            << std::setprecision(2) << s.yavg << ","
            << s.ymin << ","
            << s.ymax << ","
            << s.satavg << ","
            << std::setprecision(4) << s.brng << ","
            << std::setprecision(3) << s.scene_score << ","
            << (s.is_scene_cut ? 1 : 0) << "\n";
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    bool synthetic = false;
    std::string input_path;
    std::string csv_path;
    bool json_mode = false;

    mff::adapters::ffmpeg::QualityAnalyzeOptions opts;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--synthetic") {
            synthetic = true;
        } else if (arg == "--max-sec" && i + 1 < argc) {
            opts.max_duration_sec = std::stod(argv[++i]);
        } else if (arg == "--csv" && i + 1 < argc) {
            csv_path = argv[++i];
            opts.collect_frame_samples = true;
        } else if (arg == "--json") {
            json_mode = true;
        } else if (!arg.empty() && arg[0] != '-' && input_path.empty()) {
            input_path = arg;
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            print_usage(argv[0]);
            return 1;
        }
    }

    if (!synthetic && input_path.empty()) {
        print_usage(argv[0]);
        return 1;
    }

    try {
        mff::adapters::ffmpeg::FfmpegQualityAnalyzer analyzer;
        const auto report = synthetic ? analyzer.analyze_synthetic(opts)
                                      : analyzer.analyze(input_path, opts);

        if (!csv_path.empty()) {
            write_frame_csv(csv_path, report);
        }

        if (json_mode) {
            std::cout << mff::domain::format_quality_report_json(report) << "\n";
        } else {
            std::cout << "=== 10b_filtergraph_analysis (Baseline Quality & QC Report) ===\n"
                      << "Source         : " << report.uri << "\n"
                      << "Overall QC     : [" << mff::domain::to_string(report.overall_status) << "]\n"
                      << "Elapsed        : " << std::fixed << std::setprecision(2) << report.elapsed_ms << " ms\n\n"
                      << "[Video Metrics]\n"
                      << "  Frames       : " << report.video.frames_analyzed
                      << " (" << std::setprecision(2) << report.video.duration_sec << " s)\n"
                      << "  Luma Y       : avg=" << report.video.mean_yavg
                      << ", min=" << report.video.min_ymin
                      << ", max=" << report.video.max_ymax << "\n"
                      << "  Saturation   : avg=" << report.video.mean_satavg
                      << ", BRNG=" << std::setprecision(2) << (report.video.mean_brng * 100.0) << "%\n"
                      << "  Scene Cuts   : " << report.video.scene_cuts_sec.size() << "\n"
                      << "  Black        : " << report.video.black_segments.size() << " seg(s), "
                      << report.video.black_total_sec << " s (" << (report.video.black_ratio * 100.0) << "%)\n"
                      << "  Freeze       : " << report.video.freeze_segments.size() << " seg(s), "
                      << report.video.freeze_total_sec << " s (" << (report.video.freeze_ratio * 100.0) << "%)\n\n"
                      << "[Audio Metrics]\n"
                      << "  Present      : " << (report.audio.present ? "yes" : "no") << "\n";
            if (report.audio.present) {
                std::cout << "  Duration     : " << report.audio.duration_sec << " s\n"
                          << "  Loudness     : I=" << report.audio.integrated_lufs << " LUFS"
                          << ", LRA=" << report.audio.loudness_range_lu << " LU"
                          << ", TruePeak=" << report.audio.true_peak_dbtp << " dBTP\n"
                          << "  Silence      : " << report.audio.silence_segments.size() << " seg(s), "
                          << report.audio.silence_total_sec << " s (" << (report.audio.silence_ratio * 100.0) << "%)\n";
            }
            std::cout << "\n[Baseline QC Checks]\n";
            for (const auto& c : report.checks) {
                std::cout << "  [" << mff::domain::to_string(c.status) << "] "
                          << c.id << " = " << c.measured
                          << "  (" << c.message << ")\n";
            }
            if (!csv_path.empty()) {
                std::cout << "\nSaved per-frame CSV (" << report.video.samples.size() << " rows): " << csv_path << "\n";
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
