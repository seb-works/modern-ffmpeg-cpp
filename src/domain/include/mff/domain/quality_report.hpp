#pragma once

#include "mff/domain/json_util.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace mff::domain {

enum class QcStatus {
    Pass,
    Warn,
    Fail,
};

inline const char* to_string(QcStatus status) noexcept {
    switch (status) {
        case QcStatus::Pass: return "PASS";
        case QcStatus::Warn: return "WARN";
        case QcStatus::Fail: return "FAIL";
    }
    return "FAIL";
}

inline QcStatus worst_status(QcStatus a, QcStatus b) noexcept {
    if (a == QcStatus::Fail || b == QcStatus::Fail) return QcStatus::Fail;
    if (a == QcStatus::Warn || b == QcStatus::Warn) return QcStatus::Warn;
    return QcStatus::Pass;
}

struct TimeSegment {
    double start_sec = 0.0;
    double end_sec = 0.0;
    double duration_sec = 0.0;
};

struct FrameQualitySample {
    int index = 0;
    double pts_sec = 0.0;
    double yavg = 0.0;
    double ymin = 0.0;
    double ymax = 0.0;
    double satavg = 0.0;
    double brng = 0.0;
    double scene_score = 0.0;
    bool is_scene_cut = false;
};

struct VideoQualityMetrics {
    bool present = false;
    int frames_analyzed = 0;
    double duration_sec = 0.0;
    double mean_yavg = 0.0;
    double min_ymin = 0.0;
    double max_ymax = 0.0;
    double mean_satavg = 0.0;
    double mean_brng = 0.0;
    std::vector<double> scene_cuts_sec;
    std::vector<TimeSegment> black_segments;
    std::vector<TimeSegment> freeze_segments;
    double black_total_sec = 0.0;
    double freeze_total_sec = 0.0;
    double black_ratio = 0.0;
    double freeze_ratio = 0.0;
    std::vector<FrameQualitySample> samples;
};

struct AudioQualityMetrics {
    bool present = false;
    int frames_analyzed = 0;
    double duration_sec = 0.0;
    double integrated_lufs = -70.0;
    double loudness_range_lu = 0.0;
    double true_peak_dbtp = -120.0;
    std::vector<TimeSegment> silence_segments;
    double silence_total_sec = 0.0;
    double silence_ratio = 0.0;
};

struct QualityMetricCheck {
    std::string id;
    QcStatus status = QcStatus::Pass;
    std::string measured;
    std::string threshold;
    std::string message;
};

struct MediaQualityReport {
    std::string schema_version = "1.0";
    std::string uri;
    QcStatus overall_status = QcStatus::Pass;
    double elapsed_ms = 0.0;
    VideoQualityMetrics video;
    AudioQualityMetrics audio;
    std::vector<QualityMetricCheck> checks;
};

inline std::string fmt_fixed(double v, int prec = 2) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(prec) << v;
    return oss.str();
}

// Baseline rule-based QC evaluator (pure C++20, zero FFmpeg dependencies).
// Applies transparent baseline checks and computes MediaQualityReport::overall_status.
inline void evaluate_baseline_qc(MediaQualityReport& report) {
    report.checks.clear();
    QcStatus overall = QcStatus::Pass;

    auto add_check = [&](std::string id,
                         QcStatus st,
                         std::string measured,
                         std::string threshold,
                         std::string msg) {
        overall = worst_status(overall, st);
        report.checks.push_back(QualityMetricCheck{
            std::move(id), st, std::move(measured), std::move(threshold), std::move(msg)});
    };

    if (!report.video.present || report.video.frames_analyzed <= 0) {
        add_check("video_stream_present",
                  QcStatus::Fail,
                  "0 frames",
                  ">= 1 frame",
                  "No decodable video frames were analyzed.");
    } else {
        add_check("video_stream_present",
                  QcStatus::Pass,
                  std::to_string(report.video.frames_analyzed) + " frames",
                  ">= 1 frame",
                  "Video stream decoded and analyzed cleanly.");

        const double br = report.video.black_ratio;
        const QcStatus black_st = (br > 0.50) ? QcStatus::Fail
                                  : (br >= 0.10) ? QcStatus::Warn
                                                 : QcStatus::Pass;
        add_check("video_black_ratio",
                  black_st,
                  fmt_fixed(br * 100.0, 1) + "% (" + fmt_fixed(report.video.black_total_sec, 2) + "s)",
                  "PASS < 10%, WARN <= 50%, FAIL > 50%",
                  black_st == QcStatus::Pass
                      ? "Black frame duration is within baseline bounds."
                      : "Extended black segment(s) detected.");

        const double fr = report.video.freeze_ratio;
        const QcStatus freeze_st = (fr > 0.60) ? QcStatus::Fail
                                   : (fr >= 0.15) ? QcStatus::Warn
                                                  : QcStatus::Pass;
        add_check("video_freeze_ratio",
                  freeze_st,
                  fmt_fixed(fr * 100.0, 1) + "% (" + fmt_fixed(report.video.freeze_total_sec, 2) + "s)",
                  "PASS < 15%, WARN <= 60%, FAIL > 60%",
                  freeze_st == QcStatus::Pass
                      ? "Frozen frame duration is within baseline bounds."
                      : "Static/frozen segment(s) detected.");

        const double brng = report.video.mean_brng;
        const QcStatus brng_st = (brng >= 0.05) ? QcStatus::Warn : QcStatus::Pass;
        add_check("video_broadcast_range",
                  brng_st,
                  fmt_fixed(brng * 100.0, 2) + "% pixels out-of-range",
                  "PASS < 5.0%",
                  brng_st == QcStatus::Pass
                      ? "Luma/chroma samples stay within broadcast range baseline."
                      : "Significant out-of-broadcast-range pixels detected (check limited vs full range).");
    }

    if (report.audio.present && report.audio.frames_analyzed > 0) {
        const double lufs = report.audio.integrated_lufs;
        QcStatus loud_st = QcStatus::Pass;
        if (lufs < -40.0 || lufs > -6.0) {
            loud_st = QcStatus::Fail;
        } else if (lufs < -26.0 || lufs > -10.0) {
            loud_st = QcStatus::Warn;
        }
        add_check("audio_loudness_integrated",
                  loud_st,
                  fmt_fixed(lufs, 2) + " LUFS",
                  "PASS -26..-10 LUFS, WARN -40..-6, FAIL outside",
                  loud_st == QcStatus::Pass
                      ? "Integrated loudness is within general web/media baseline."
                      : (lufs < -40.0 ? "Audio integrated loudness is near-silent."
                                      : "Integrated loudness is outside baseline range."));

        const double tp = report.audio.true_peak_dbtp;
        const QcStatus tp_st = (tp > 0.0) ? QcStatus::Fail
                               : (tp > -1.0) ? QcStatus::Warn
                                             : QcStatus::Pass;
        add_check("audio_true_peak",
                  tp_st,
                  fmt_fixed(tp, 2) + " dBTP",
                  "PASS <= -1.0 dBTP, WARN <= 0.0, FAIL > 0.0",
                  tp_st == QcStatus::Pass
                      ? "True peak is safely below clipping threshold."
                      : "Audio true peak approaches or exceeds 0 dBTP clipping.");

        const double sr = report.audio.silence_ratio;
        const QcStatus sil_st = (sr > 0.80) ? QcStatus::Fail
                                : (sr >= 0.25) ? QcStatus::Warn
                                               : QcStatus::Pass;
        add_check("audio_silence_ratio",
                  sil_st,
                  fmt_fixed(sr * 100.0, 1) + "% (" + fmt_fixed(report.audio.silence_total_sec, 2) + "s)",
                  "PASS < 25%, WARN <= 80%, FAIL > 80%",
                  sil_st == QcStatus::Pass
                      ? "Silence duration is within baseline bounds."
                      : "Extended silent audio segment(s) detected.");
    } else {
        add_check("audio_stream_present",
                  QcStatus::Warn,
                  "none",
                  "audio stream expected for A/V media",
                  "No audio stream was analyzed (video-only input).");
    }

    report.overall_status = overall;
}

inline std::string format_quality_report_json(const MediaQualityReport& report) {
    auto write_segments = [](std::ostringstream& oss, const std::vector<TimeSegment>& segs) {
        oss << "[";
        for (std::size_t i = 0; i < segs.size(); ++i) {
            if (i > 0) oss << ",";
            oss << "{\"start_sec\":" << std::fixed << std::setprecision(3) << segs[i].start_sec
                << ",\"end_sec\":" << segs[i].end_sec
                << ",\"duration_sec\":" << segs[i].duration_sec << "}";
        }
        oss << "]";
    };

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3)
        << "{\"schema_version\":\"" << json_escape(report.schema_version) << "\""
        << ",\"uri\":\"" << json_escape(report.uri) << "\""
        << ",\"overall_status\":\"" << to_string(report.overall_status) << "\""
        << ",\"elapsed_ms\":" << std::setprecision(2) << report.elapsed_ms
        << ",\"video\":{"
        << "\"present\":" << (report.video.present ? "true" : "false")
        << ",\"frames_analyzed\":" << report.video.frames_analyzed
        << ",\"duration_sec\":" << std::setprecision(3) << report.video.duration_sec
        << ",\"mean_yavg\":" << std::setprecision(2) << report.video.mean_yavg
        << ",\"min_ymin\":" << report.video.min_ymin
        << ",\"max_ymax\":" << report.video.max_ymax
        << ",\"mean_satavg\":" << report.video.mean_satavg
        << ",\"mean_brng\":" << std::setprecision(4) << report.video.mean_brng
        << ",\"scene_cut_count\":" << report.video.scene_cuts_sec.size()
        << ",\"scene_cuts_sec\":[";
    for (std::size_t i = 0; i < report.video.scene_cuts_sec.size(); ++i) {
        if (i > 0) oss << ",";
        oss << std::setprecision(3) << report.video.scene_cuts_sec[i];
    }
    oss << "],\"black_total_sec\":" << std::setprecision(3) << report.video.black_total_sec
        << ",\"black_ratio\":" << std::setprecision(4) << report.video.black_ratio
        << ",\"black_segments\":";
    write_segments(oss, report.video.black_segments);
    oss << ",\"freeze_total_sec\":" << std::setprecision(3) << report.video.freeze_total_sec
        << ",\"freeze_ratio\":" << std::setprecision(4) << report.video.freeze_ratio
        << ",\"freeze_segments\":";
    write_segments(oss, report.video.freeze_segments);

    oss << "},\"audio\":{"
        << "\"present\":" << (report.audio.present ? "true" : "false")
        << ",\"frames_analyzed\":" << report.audio.frames_analyzed
        << ",\"duration_sec\":" << std::setprecision(3) << report.audio.duration_sec
        << ",\"integrated_lufs\":" << std::setprecision(2) << report.audio.integrated_lufs
        << ",\"loudness_range_lu\":" << report.audio.loudness_range_lu
        << ",\"true_peak_dbtp\":" << report.audio.true_peak_dbtp
        << ",\"silence_total_sec\":" << std::setprecision(3) << report.audio.silence_total_sec
        << ",\"silence_ratio\":" << std::setprecision(4) << report.audio.silence_ratio
        << ",\"silence_segments\":";
    write_segments(oss, report.audio.silence_segments);

    oss << "},\"checks\":[";
    for (std::size_t i = 0; i < report.checks.size(); ++i) {
        const auto& c = report.checks[i];
        if (i > 0) oss << ",";
        oss << "{\"id\":\"" << json_escape(c.id) << "\""
            << ",\"status\":\"" << to_string(c.status) << "\""
            << ",\"measured\":\"" << json_escape(c.measured) << "\""
            << ",\"threshold\":\"" << json_escape(c.threshold) << "\""
            << ",\"message\":\"" << json_escape(c.message) << "\"}";
    }
    oss << "]}";
    return oss.str();
}

}  // namespace mff::domain
