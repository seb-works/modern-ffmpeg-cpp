#pragma once

#include "mff/domain/quality_report.hpp"

#include <string>

namespace mff::adapters::ffmpeg {

struct QualityAnalyzeOptions {
    double max_duration_sec = 30.0;  // 0 = analyze entire file
    bool collect_frame_samples = false;
    double black_min_duration = 0.2;
    double black_pix_th = 0.10;
    double freeze_noise = 0.003;
    double freeze_min_duration = 0.5;
    double scene_threshold = 10.0;
    double silence_noise_db = -50.0;
    double silence_min_duration = 0.3;
};

// Runs libavfilter video + audio quality analysis:
//   Video: format=yuv420p,signalstats=stat=brng,scdet,blackdetect,freezedetect
//   Audio: silencedetect,ebur128=metadata=1:peak=true
// Evaluates baseline PASS/WARN/FAIL checks via mff::domain::evaluate_baseline_qc().
class FfmpegQualityAnalyzer {
public:
    [[nodiscard]] domain::MediaQualityReport analyze(
        const std::string& uri,
        const QualityAnalyzeOptions& opts = {}) const;

    // Zero-external-file synthetic 2.0s A/V test clip:
    //   0.0s..0.5s: black frames + silence
    //   0.5s..2.0s: moving BT.709 color bars + 440 Hz tone
    [[nodiscard]] domain::MediaQualityReport analyze_synthetic(
        const QualityAnalyzeOptions& opts = {}) const;
};

}  // namespace mff::adapters::ffmpeg
