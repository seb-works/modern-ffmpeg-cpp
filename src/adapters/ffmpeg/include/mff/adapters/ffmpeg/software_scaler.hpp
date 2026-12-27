#pragma once

// Modern C++20 RAII wrapper around FFmpeg's libswscale (SwsContext).
//
// Design goals:
// - Explicit input/output dimensions, AVPixelFormat, and scaling flags (default: SWS_BILINEAR).
// - Safe lazy reinitialization with strong exception safety when any parameter changes.
// - No global mutable state or singletons (multi-instance safe).
// - Accurate stride/linesize handling for padded rows and multi-planar formats.
// - Color metadata discipline: Strict by default (NEVER silently guess unspecified color
//   matrix or range; emits an explicit warning on untagged HD YUV->RGB where libswscale
//   defaults to BT.601). Callers can opt into UnspecifiedColorPolicy::HdBt709Heuristic
//   to explicitly apply BT.709 for untagged HD (>= 1280x? or >= ?x720) and SMPTE170M
//   (BT.601) for untagged SD via sws_setColorspaceDetails(), recorded in ScaleReport.
//
// IMPORTANT LIMITATION (libswscale scope):
//   sws_setColorspaceDetails() configures YUV<->RGB / YUV<->YUV matrix coefficients
//   (BT.601 / BT.709 / BT.2020) and Limited(tv) <-> Full(pc) range scaling.
//   libswscale does NOT perform full color-primaries gamut conversion (e.g. BT.2020 -> BT.709
//   chromaticity remapping) or EOTF/OETF transfer / HDR tone mapping (PQ/HLG -> SDR).
//   SoftwareScaler preserves color_primaries and color_trc metadata honestly and reports
//   what was applied via ScaleReport::colorspace_note. For primaries/HDR tone mapping,
//   use libavfilter (zscale/tonemap) or GPU shaders (planned for v0.5.x).

#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace mff::adapters::ffmpeg {

enum class UnspecifiedColorPolicy {
    // Default: never silently guess AVCOL_SPC_UNSPECIFIED. Preserves unspecified metadata
    // and emits an explicit warning when untagged HD YUV->RGB falls back to FFmpeg's BT.601 default.
    Strict,
    // Opt-in resolution heuristic: when source matrix is AVCOL_SPC_UNSPECIFIED, explicitly
    // configure sws_setColorspaceDetails() with BT.709 for HD (width >= 1280 || height >= 720)
    // and SMPTE170M (BT.601) for SD, recording colorspace_inferred = true in ScaleReport.
    HdBt709Heuristic,
};

struct SwsColorConfig {
    // AVCOL_SPC_UNSPECIFIED means "not tagged by source / caller".
    AVColorSpace src_colorspace = AVCOL_SPC_UNSPECIFIED;
    AVColorSpace dst_colorspace = AVCOL_SPC_UNSPECIFIED;

    // AVCOL_RANGE_UNSPECIFIED means "not tagged by source / caller".
    AVColorRange src_range = AVCOL_RANGE_UNSPECIFIED;
    AVColorRange dst_range = AVCOL_RANGE_UNSPECIFIED;

    // Policy applied ONLY when src_colorspace == AVCOL_SPC_UNSPECIFIED on non-RGB input.
    UnspecifiedColorPolicy unspecified_policy = UnspecifiedColorPolicy::Strict;

    // Preserved metadata only — NOT converted by libswscale.
    AVColorPrimaries primaries = AVCOL_PRI_UNSPECIFIED;
    AVColorTransferCharacteristic transfer = AVCOL_TRC_UNSPECIFIED;

    bool operator==(const SwsColorConfig&) const noexcept = default;
};

struct ScaleSpec {
    int src_width = 0;
    int src_height = 0;
    AVPixelFormat src_format = AV_PIX_FMT_NONE;

    int dst_width = 0;
    int dst_height = 0;
    AVPixelFormat dst_format = AV_PIX_FMT_NONE;

    int flags = SWS_BILINEAR;
    SwsColorConfig color{};

    bool operator==(const ScaleSpec&) const noexcept = default;
};

struct ScaleReport {
    bool reinitialized = false;
    int output_slice_height = 0;
    bool colorspace_details_applied = false;
    bool colorspace_inferred = false;
    AVColorSpace effective_src_colorspace = AVCOL_SPC_UNSPECIFIED;
    std::string colorspace_note;
};

class SoftwareScaler {
public:
    SoftwareScaler() = default;
    explicit SoftwareScaler(const ScaleSpec& spec);
    ~SoftwareScaler() = default;

    SoftwareScaler(const SoftwareScaler&) = delete;
    SoftwareScaler& operator=(const SoftwareScaler&) = delete;
    SoftwareScaler(SoftwareScaler&&) noexcept = default;
    SoftwareScaler& operator=(SoftwareScaler&&) noexcept = default;

    // Validate spec and (re)create SwsContext only when spec differs from cached config.
    // Returns true if SwsContext was created/reinitialized, false if reused.
    // Strong exception guarantee: on failure, any previously valid context remains intact.
    bool configure(const ScaleSpec& spec);

    // Scale raw plane pointers using caller-provided linesizes (supports arbitrary row padding).
    // Requires configure() to have been called first.
    int scale(
        const uint8_t* const src_data[],
        const int src_linesize[],
        uint8_t* const dst_data[],
        const int dst_linesize[]) const;

    // High-level AVFrame -> AVFrame scaling & pixel-format conversion.
    // - Auto-configures / safely reinitializes when src/dst parameters or color config change.
    // - Allocates dst buffer (32-byte aligned) if dst is empty or has different size/format.
    // - Preserves timestamps (pts, pkt_dts, best_effort_timestamp, duration, flags, pict_type)
    //   and color metadata without silently guessing unspecified fields.
    ScaleReport scale_frame(
        const AVFrame& src,
        AVFrame& dst,
        int dst_width,
        int dst_height,
        AVPixelFormat dst_format,
        int flags = SWS_BILINEAR,
        const SwsColorConfig* explicit_color = nullptr);

    // Convenience helper allocating and returning a new RAII FramePtr.
    FramePtr scale_to_new_frame(
        const AVFrame& src,
        int dst_width,
        int dst_height,
        AVPixelFormat dst_format,
        int flags = SWS_BILINEAR,
        const SwsColorConfig* explicit_color = nullptr,
        ScaleReport* out_report = nullptr);

    const ScaleSpec& spec() const noexcept { return spec_; }
    bool is_configured() const noexcept { return ctx_ != nullptr; }
    std::size_t reinit_count() const noexcept { return reinit_count_; }
    bool colorspace_details_applied() const noexcept { return colorspace_details_applied_; }
    bool colorspace_inferred() const noexcept { return colorspace_inferred_; }
    AVColorSpace effective_src_colorspace() const noexcept { return effective_src_colorspace_; }
    const std::string& last_colorspace_note() const noexcept { return colorspace_note_; }

    void reset() noexcept;

    // Parse human-readable scaling algorithm flag name (case-insensitive):
    // "fast_bilinear", "bilinear", "bicubic", "lanczos", "area", "point", "spline"
    static int parse_scaling_flags(const std::string& name);
    static std::string describe_scaling_flags(int flags);

    // Resolution heuristic helper: width >= 1280 || height >= 720 -> BT.709, else SMPTE170M (BT.601).
    static AVColorSpace infer_colorspace_from_dimensions(int width, int height) noexcept;

    // Parse/describe UnspecifiedColorPolicy: "strict" | "hd-bt709" (aliases: "hd_bt709", "heuristic")
    static UnspecifiedColorPolicy parse_unspecified_policy(const std::string& name);
    static const char* describe_unspecified_policy(UnspecifiedColorPolicy policy) noexcept;

    // Map AVColorSpace to libswscale SWS_CS_* constant, or -1 if unspecified/unsupported.
    static int to_sws_colorspace(AVColorSpace cs) noexcept;

private:
    SwsContextPtr ctx_;
    ScaleSpec spec_{};
    std::size_t reinit_count_ = 0;
    bool colorspace_details_applied_ = false;
    bool colorspace_inferred_ = false;
    AVColorSpace effective_src_colorspace_ = AVCOL_SPC_UNSPECIFIED;
    std::string colorspace_note_;
};

}  // namespace mff::adapters::ffmpeg
