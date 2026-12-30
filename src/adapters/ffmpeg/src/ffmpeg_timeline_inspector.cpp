#include "mff/adapters/ffmpeg/ffmpeg_timeline_inspector.hpp"

#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp"

extern "C" {
#include <libavutil/display.h>
#include <libavutil/mastering_display_metadata.h>
}

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <set>
#include <sstream>

namespace mff::adapters::ffmpeg {

namespace {

std::string media_type_str(AVMediaType t) {
    switch (t) {
        case AVMEDIA_TYPE_VIDEO:    return "video";
        case AVMEDIA_TYPE_AUDIO:    return "audio";
        case AVMEDIA_TYPE_SUBTITLE: return "subtitle";
        default:                    return "other";
    }
}

std::string describe_side_data_detail(const AVPacketSideData& sd) {
    std::ostringstream oss;
    if (sd.type == AV_PKT_DATA_DISPLAYMATRIX && sd.size >= 9 * sizeof(std::int32_t)) {
        const double rot = av_display_rotation_get(reinterpret_cast<const std::int32_t*>(sd.data));
        oss << "rotation=" << std::fixed << std::setprecision(1) << rot << " deg";
        return oss.str();
    }
    if (sd.type == AV_PKT_DATA_MASTERING_DISPLAY_METADATA &&
        sd.size >= sizeof(AVMasteringDisplayMetadata)) {
        const auto* md = reinterpret_cast<const AVMasteringDisplayMetadata*>(sd.data);
        oss << "has_primaries=" << (md->has_primaries ? "true" : "false")
            << ", has_luminance=" << (md->has_luminance ? "true" : "false");
        if (md->has_luminance) {
            oss << ", max_nits=" << std::fixed << std::setprecision(1) << av_q2d(md->max_luminance)
                << ", min_nits=" << std::setprecision(4) << av_q2d(md->min_luminance);
        }
        return oss.str();
    }
    if (sd.type == AV_PKT_DATA_CONTENT_LIGHT_LEVEL &&
        sd.size >= sizeof(AVContentLightMetadata)) {
        const auto* cll = reinterpret_cast<const AVContentLightMetadata*>(sd.data);
        oss << "MaxCLL=" << cll->MaxCLL << " nits, MaxFALL=" << cll->MaxFALL << " nits";
        return oss.str();
    }
    oss << sd.size << " bytes";
    return oss.str();
}

}  // namespace

domain::TimelineReport FfmpegTimelineInspector::inspect(
    const std::string& uri,
    const TimelineInspectOptions& opts) const {
    const auto t0 = std::chrono::steady_clock::now();

    auto fmt_ctx = open_input(uri);

    domain::TimelineReport rep;
    rep.uri = uri;
    rep.container_format = (fmt_ctx->iformat && fmt_ctx->iformat->name) ? fmt_ctx->iformat->name : "unknown";
    if (fmt_ctx->duration != AV_NOPTS_VALUE && fmt_ctx->duration > 0) {
        rep.duration_sec = static_cast<double>(fmt_ctx->duration) / static_cast<double>(AV_TIME_BASE);
    }

    const int video_idx = av_find_best_stream(fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (video_idx >= 0) {
        const AVStream* vs = fmt_ctx->streams[video_idx];
        rep.video_time_base = domain::Rational{vs->time_base.num, vs->time_base.den};
    }

    // Collect stream-level coded_side_data (rotation DisplayMatrix, HDR10 MasteringDisplay, ContentLightLevel)
    for (unsigned int i = 0; i < fmt_ctx->nb_streams; ++i) {
        const AVStream* st = fmt_ctx->streams[i];
        if (!st || !st->codecpar) continue;
        for (int s = 0; s < st->codecpar->nb_coded_side_data; ++s) {
            const AVPacketSideData& sd = st->codecpar->coded_side_data[s];
            const char* name = av_packet_side_data_name(sd.type);
            rep.side_data.push_back(domain::SideDataEntry{
                static_cast<int>(i),
                "stream_coded_side_data",
                name ? name : "unknown",
                describe_side_data_detail(sd)});
        }
    }

    auto pkt = make_packet();
    int64_t prev_video_dts = domain::kNoPts;
    std::set<int64_t> unique_video_durations;
    std::set<std::string> seen_packet_sd;

    // GOP accumulation state
    bool in_gop = false;
    domain::GopSummary cur_gop{};
    double cur_gop_last_end_sec = 0.0;
    std::uint64_t total_video_bytes = 0;
    double first_video_pts_sec = std::numeric_limits<double>::quiet_NaN();
    double last_video_end_sec = 0.0;

    auto flush_gop = [&]() {
        if (!in_gop || cur_gop.frame_count <= 0) return;
        cur_gop.duration_sec = std::max(0.0, cur_gop_last_end_sec - cur_gop.start_pts_sec);
        if (cur_gop.duration_sec > 0.0) {
            cur_gop.bitrate_kbps = (static_cast<double>(cur_gop.total_bytes) * 8.0) / (cur_gop.duration_sec * 1000.0);
        }
        rep.gops.push_back(cur_gop);
        in_gop = false;
    };

    int pkt_index = 0;
    while (av_read_frame(fmt_ctx.get(), pkt.get()) >= 0) {
        if (opts.max_packets > 0 && rep.total_packets >= opts.max_packets) {
            av_packet_unref(pkt.get());
            break;
        }

        const int s_idx = pkt->stream_index;
        const AVStream* st = (s_idx >= 0 && static_cast<unsigned int>(s_idx) < fmt_ctx->nb_streams)
                                 ? fmt_ctx->streams[s_idx]
                                 : nullptr;
        const AVMediaType mtype = (st && st->codecpar) ? st->codecpar->codec_type : AVMEDIA_TYPE_UNKNOWN;
        if (opts.video_only && s_idx != video_idx) {
            av_packet_unref(pkt.get());
            continue;
        }

        domain::Timestamp ts{};
        if (st) {
            ts.time_base = domain::Rational{st->time_base.num, st->time_base.den};
        }
        ts.pts = (pkt->pts != AV_NOPTS_VALUE) ? pkt->pts : domain::kNoPts;
        ts.dts = (pkt->dts != AV_NOPTS_VALUE) ? pkt->dts : domain::kNoPts;
        ts.duration = pkt->duration;

        const double pts_sec = ts.has_pts() ? ts.pts_sec() : ts.dts_sec();
        if (opts.max_duration_sec > 0.0 && s_idx == video_idx && pts_sec >= opts.max_duration_sec) {
            av_packet_unref(pkt.get());
            break;
        }

        // Record unique packet-level side data types
        for (int s = 0; s < pkt->side_data_elems; ++s) {
            const AVPacketSideData& sd = pkt->side_data[s];
            const char* name = av_packet_side_data_name(sd.type);
            const std::string key = std::to_string(s_idx) + ":" + (name ? name : "unknown");
            if (seen_packet_sd.insert(key).second) {
                rep.side_data.push_back(domain::SideDataEntry{
                    s_idx,
                    "packet_side_data",
                    name ? name : "unknown",
                    describe_side_data_detail(sd)});
            }
        }

        const bool is_key = (pkt->flags & AV_PKT_FLAG_KEY) != 0;
        ++rep.total_packets;
        if (mtype == AVMEDIA_TYPE_VIDEO && s_idx == video_idx) {
            ++rep.video_packets;
            total_video_bytes += static_cast<std::uint64_t>(std::max(0, pkt->size));

            if (ts.has_dts()) {
                if (prev_video_dts != domain::kNoPts && ts.dts < prev_video_dts) {
                    rep.dts_monotonic = false;
                }
                prev_video_dts = ts.dts;
            }
            if (ts.has_pts() && ts.has_dts() && ts.pts != ts.dts) {
                rep.has_b_frames = true;
            }
            if (ts.duration > 0) {
                unique_video_durations.insert(ts.duration);
            }

            const double dur_sec = ts.duration_sec();
            const double end_sec = pts_sec + (dur_sec > 0.0 ? dur_sec : 0.0);
            if (std::isnan(first_video_pts_sec)) first_video_pts_sec = pts_sec;
            last_video_end_sec = std::max(last_video_end_sec, end_sec);

            if (is_key) {
                ++rep.keyframe_count;
                flush_gop();
                in_gop = true;
                cur_gop = domain::GopSummary{};
                cur_gop.gop_index = static_cast<int>(rep.gops.size());
                cur_gop.start_packet_index = pkt_index;
                cur_gop.start_pts_sec = pts_sec;
                cur_gop_last_end_sec = end_sec;
            } else if (!in_gop) {
                in_gop = true;
                cur_gop = domain::GopSummary{};
                cur_gop.gop_index = static_cast<int>(rep.gops.size());
                cur_gop.start_packet_index = pkt_index;
                cur_gop.start_pts_sec = pts_sec;
                cur_gop_last_end_sec = end_sec;
            }

            ++cur_gop.frame_count;
            cur_gop.total_bytes += static_cast<std::uint64_t>(std::max(0, pkt->size));
            cur_gop_last_end_sec = std::max(cur_gop_last_end_sec, end_sec);
        } else if (mtype == AVMEDIA_TYPE_AUDIO) {
            ++rep.audio_packets;
        }

        if (opts.include_packets) {
            rep.packets.push_back(domain::PacketTimelineEntry{
                pkt_index,
                s_idx,
                media_type_str(mtype),
                ts,
                pkt->size,
                is_key,
                pkt->pos});
        }

        ++pkt_index;
        av_packet_unref(pkt.get());
    }

    flush_gop();

    // Finalize GOP & bitrate aggregates
    if (unique_video_durations.size() > 1) {
        rep.vfr_detected = true;
    }
    if (!rep.gops.empty()) {
        int min_f = std::numeric_limits<int>::max();
        int max_f = 0;
        int sum_f = 0;
        double peak_br = 0.0;
        for (const auto& g : rep.gops) {
            min_f = std::min(min_f, g.frame_count);
            max_f = std::max(max_f, g.frame_count);
            sum_f += g.frame_count;
            peak_br = std::max(peak_br, g.bitrate_kbps);
        }
        rep.min_gop_frames = min_f;
        rep.max_gop_frames = max_f;
        rep.avg_gop_frames = static_cast<double>(sum_f) / static_cast<double>(rep.gops.size());
        rep.peak_gop_bitrate_kbps = peak_br;
    }

    const double span_sec = (!std::isnan(first_video_pts_sec) && last_video_end_sec > first_video_pts_sec)
                                ? (last_video_end_sec - first_video_pts_sec)
                                : rep.duration_sec;
    if (span_sec > 0.0 && total_video_bytes > 0) {
        rep.avg_video_bitrate_kbps = (static_cast<double>(total_video_bytes) * 8.0) / (span_sec * 1000.0);
    }

    rep.elapsed_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return rep;
}

domain::TimelineReport FfmpegTimelineInspector::inspect_synthetic(
    const TimelineInspectOptions& opts) const {
    const auto tmp_dir = std::filesystem::temp_directory_path() / "mff_timeline_synthetic";
    std::filesystem::create_directories(tmp_dir);
    const auto mp4_path = (tmp_dir / "timeline_sample.mp4").string();

    EncodeMuxOptions enc_opts;
    enc_opts.output_path = mp4_path;
    enc_opts.width = 320;
    enc_opts.height = 240;
    enc_opts.fps = 30;
    enc_opts.frame_count = 60;
    enc_opts.bitrate_bps = 600000;
    enc_opts.gop_size = 15;
    enc_opts.max_b_frames = 0;

    FfmpegVideoMuxEncoder encoder;
    (void)encoder.encode_synthetic(enc_opts);

    domain::TimelineReport rep;
    try {
        rep = inspect(mp4_path, opts);
        rep.uri = "synthetic://timeline-60f-gop15";
    } catch (...) {
        std::error_code ec;
        std::filesystem::remove_all(tmp_dir, ec);
        throw;
    }
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    return rep;
}

}  // namespace mff::adapters::ffmpeg
