#include "mff/adapters/ffmpeg/ffmpeg_timeline_inspector.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

void write_packets_csv(const std::string& path, const mff::domain::TimelineReport& r) {
    std::ofstream ofs(path);
    if (!ofs) throw std::runtime_error("Cannot open packets CSV: " + path);
    ofs << "index,stream_index,media_type,pts,dts,duration,time_base,pts_sec,size_bytes,is_keyframe\n";
    ofs << std::fixed << std::setprecision(4);
    for (const auto& p : r.packets) {
        ofs << p.index << ","
            << p.stream_index << ","
            << p.media_type << ","
            << (p.timestamp.has_pts() ? std::to_string(p.timestamp.pts) : "") << ","
            << (p.timestamp.has_dts() ? std::to_string(p.timestamp.dts) : "") << ","
            << p.timestamp.duration << ","
            << p.timestamp.time_base.num << "/" << p.timestamp.time_base.den << ","
            << p.timestamp.pts_sec() << ","
            << p.size_bytes << ","
            << (p.is_keyframe ? 1 : 0) << "\n";
    }
}

void write_gops_csv(const std::string& path, const mff::domain::TimelineReport& r) {
    std::ofstream ofs(path);
    if (!ofs) throw std::runtime_error("Cannot open GOP CSV: " + path);
    ofs << "gop_index,start_packet_index,start_pts_sec,duration_sec,frame_count,total_bytes,bitrate_kbps\n";
    ofs << std::fixed;
    for (const auto& g : r.gops) {
        ofs << g.gop_index << ","
            << g.start_packet_index << ","
            << std::setprecision(4) << g.start_pts_sec << ","
            << g.duration_sec << ","
            << g.frame_count << ","
            << g.total_bytes << ","
            << std::setprecision(2) << g.bitrate_kbps << "\n";
    }
}

void print_usage(const char* prog) {
    std::cout
        << "Usage:\n"
        << "  " << prog << " <media-file> [--max-packets <N>] [--max-sec <S>] [--video-only] [--csv <pkts.csv>] [--gop-csv <gops.csv>] [--json]\n"
        << "  " << prog << " --synthetic  [--csv <pkts.csv>] [--gop-csv <gops.csv>] [--json]\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    bool synthetic = false;
    bool json_mode = false;
    std::string input_path;
    std::string csv_path;
    std::string gop_csv_path;
    mff::adapters::ffmpeg::TimelineInspectOptions opts;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--synthetic") {
            synthetic = true;
        } else if (arg == "--video-only") {
            opts.video_only = true;
        } else if (arg == "--max-packets" && i + 1 < argc) {
            opts.max_packets = std::stoi(argv[++i]);
        } else if (arg == "--max-sec" && i + 1 < argc) {
            opts.max_duration_sec = std::stod(argv[++i]);
        } else if (arg == "--csv" && i + 1 < argc) {
            csv_path = argv[++i];
        } else if (arg == "--gop-csv" && i + 1 < argc) {
            gop_csv_path = argv[++i];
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
        mff::adapters::ffmpeg::FfmpegTimelineInspector inspector;
        const auto rep = synthetic ? inspector.inspect_synthetic(opts)
                                   : inspector.inspect(input_path, opts);

        if (!csv_path.empty()) write_packets_csv(csv_path, rep);
        if (!gop_csv_path.empty()) write_gops_csv(gop_csv_path, rep);

        if (json_mode) {
            std::cout << mff::domain::format_timeline_report_json(rep, true) << "\n";
        } else {
            std::cout << "=== 10d_timeline_inspect (Packet / GOP / Bitrate & Side Data) ===\n"
                      << "Source        : " << rep.uri << " (" << rep.container_format << ")\n"
                      << "Video TB      : " << rep.video_time_base.num << "/" << rep.video_time_base.den
                      << " | Duration: " << std::fixed << std::setprecision(2) << rep.duration_sec << " s\n"
                      << "Packets       : total=" << rep.total_packets
                      << " (video=" << rep.video_packets << ", audio=" << rep.audio_packets
                      << ", keyframes=" << rep.keyframe_count << ")\n"
                      << "Integrity     : dts_monotonic=" << (rep.dts_monotonic ? "yes" : "NO")
                      << " | b_frames=" << (rep.has_b_frames ? "yes" : "no")
                      << " | vfr=" << (rep.vfr_detected ? "yes" : "no") << "\n"
                      << "GOPs          : count=" << rep.gops.size()
                      << " (min=" << rep.min_gop_frames << ", avg=" << rep.avg_gop_frames
                      << ", max=" << rep.max_gop_frames << " frames)\n"
                      << "Bitrate       : avg=" << rep.avg_video_bitrate_kbps
                      << " kbps | peak_gop=" << rep.peak_gop_bitrate_kbps << " kbps\n"
                      << "Side Data     : " << rep.side_data.size() << " entry(s)\n";
            for (const auto& sd : rep.side_data) {
                std::cout << "  [stream " << sd.stream_index << "] " << sd.type << " (" << sd.detail << ")\n";
            }
            if (!csv_path.empty()) std::cout << "Saved packets CSV: " << csv_path << "\n";
            if (!gop_csv_path.empty()) std::cout << "Saved GOP CSV    : " << gop_csv_path << "\n";
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
