#include "mff/adapters/ffmpeg/software_scaler.hpp"

extern "C" {
#include <libavutil/opt.h>
}

#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>
#include <string>

namespace mff::adapters::ffmpeg {

namespace {

bool is_rgb_pix_fmt(AVPixelFormat fmt) noexcept {
    const AVPixFmtDescriptor* desc = av_pix_fmt_desc_get(fmt);
    return desc != nullptr && (desc->flags & AV_PIX_FMT_FLAG_RGB) != 0;
}

bool is_hw_pix_fmt(AVPixelFormat fmt) noexcept {
    const AVPixFmtDescriptor* desc = av_pix_fmt_desc_get(fmt);
    return desc != nullptr && (desc->flags & AV_PIX_FMT_FLAG_HWACCEL) != 0;
}

std::string describe_color_space(AVColorSpace cs) {
    const char* name = av_color_space_name(cs);
    return name ? std::string(name) : "unknown";
}

std::string describe_color_range(AVColorRange cr) {
    const char* name = av_color_range_name(cr);
    return name ? std::string(name) : "unknown";
}

std::string describe_primaries(AVColorPrimaries pri) {
    const char* name = av_color_primaries_name(pri);
    return name ? std::string(name) : "unknown";
}

std::string describe_transfer(AVColorTransferCharacteristic trc) {
    const char* name = av_color_transfer_name(trc);
    return name ? std::string(name) : "unknown";
}

int to_sws_range_flag(AVColorRange range) noexcept {
    if (range == AVCOL_RANGE_JPEG) return 1;
    if (range == AVCOL_RANGE_MPEG) return 0;
    return -1;
}

void validate_spec(const ScaleSpec& spec) {
    if (spec.src_width <= 0 || spec.src_height <= 0) {
        std::ostringstream oss;
        oss << "SoftwareScaler invalid source dimensions: "
            << spec.src_width << "x" << spec.src_height << " (must be > 0)";
        throw std::invalid_argument(oss.str());
    }
    if (spec.dst_width <= 0 || spec.dst_height <= 0) {
        std::ostringstream oss;
        oss << "SoftwareScaler invalid destination dimensions: "
            << spec.dst_width << "x" << spec.dst_height << " (must be > 0)";
        throw std::invalid_argument(oss.str());
    }
    if (spec.src_format == AV_PIX_FMT_NONE) {
        throw std::invalid_argument("SoftwareScaler invalid source pixel format: AV_PIX_FMT_NONE");
    }
    if (spec.dst_format == AV_PIX_FMT_NONE) {
        throw std::invalid_argument("SoftwareScaler invalid destination pixel format: AV_PIX_FMT_NONE");
    }
    if (is_hw_pix_fmt(spec.src_format)) {
        throw std::invalid_argument(
            "SoftwareScaler cannot scale hardware pixel format '" + describe_pix_fmt(spec.src_format) +
            "' directly; call av_hwframe_transfer_data() to a CPU format first");
    }
    if (is_hw_pix_fmt(spec.dst_format)) {
        throw std::invalid_argument(
            "SoftwareScaler cannot output to hardware pixel format '" + describe_pix_fmt(spec.dst_format) + "'");
    }
    if (sws_isSupportedInput(spec.src_format) <= 0) {
        throw std::invalid_argument(
            "SoftwareScaler unsupported source pixel format for libswscale: " +
            describe_pix_fmt(spec.src_format));
    }
    if (sws_isSupportedOutput(spec.dst_format) <= 0) {
        throw std::invalid_argument(
            "SoftwareScaler unsupported destination pixel format for libswscale: " +
            describe_pix_fmt(spec.dst_format));
    }
    if (spec.flags <= 0) {
        throw std::invalid_argument("SoftwareScaler invalid scaling flags: must be > 0");
    }
}

}  // namespace

SoftwareScaler::SoftwareScaler(const ScaleSpec& spec) {
    configure(spec);
}

int SoftwareScaler::to_sws_colorspace(AVColorSpace cs) noexcept {
    switch (cs) {
        case AVCOL_SPC_BT709:       return SWS_CS_ITU709;
        case AVCOL_SPC_FCC:         return SWS_CS_FCC;
        case AVCOL_SPC_BT470BG:
        case AVCOL_SPC_SMPTE170M:   return SWS_CS_ITU601;
        case AVCOL_SPC_SMPTE240M:   return SWS_CS_SMPTE240M;
        case AVCOL_SPC_BT2020_NCL:
        case AVCOL_SPC_BT2020_CL:   return SWS_CS_BT2020;
        default:                    return -1;
    }
}

AVColorSpace SoftwareScaler::infer_colorspace_from_dimensions(int width, int height) noexcept {
    return (width >= 1280 || height >= 720) ? AVCOL_SPC_BT709 : AVCOL_SPC_SMPTE170M;
}

UnspecifiedColorPolicy SoftwareScaler::parse_unspecified_policy(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    if (lower == "strict") {
        return UnspecifiedColorPolicy::Strict;
    }
    if (lower == "hd-bt709" || lower == "hd_bt709" || lower == "heuristic") {
        return UnspecifiedColorPolicy::HdBt709Heuristic;
    }
    throw std::invalid_argument(
        "Unknown untagged color policy '" + name + "' (expected: strict|hd-bt709)");
}

const char* SoftwareScaler::describe_unspecified_policy(UnspecifiedColorPolicy policy) noexcept {
    switch (policy) {
        case UnspecifiedColorPolicy::Strict:           return "strict";
        case UnspecifiedColorPolicy::HdBt709Heuristic: return "hd-bt709";
    }
    return "strict";
}

int SoftwareScaler::parse_scaling_flags(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (lower == "fast_bilinear") return SWS_FAST_BILINEAR;
    if (lower == "bilinear")      return SWS_BILINEAR;
    if (lower == "bicubic")       return SWS_BICUBIC;
    if (lower == "lanczos")       return SWS_LANCZOS;
    if (lower == "area")          return SWS_AREA;
    if (lower == "point" || lower == "neighbor") return SWS_POINT;
    if (lower == "spline")        return SWS_SPLINE;

    throw std::invalid_argument(
        "Unknown scaling flag '" + name +
        "' (expected: fast_bilinear|bilinear|bicubic|lanczos|area|point|spline)");
}

std::string SoftwareScaler::describe_scaling_flags(int flags) {
    if (flags & SWS_LANCZOS)       return "SWS_LANCZOS";
    if (flags & SWS_BICUBIC)       return "SWS_BICUBIC";
    if (flags & SWS_AREA)          return "SWS_AREA";
    if (flags & SWS_SPLINE)        return "SWS_SPLINE";
    if (flags & SWS_POINT)         return "SWS_POINT";
    if (flags & SWS_FAST_BILINEAR) return "SWS_FAST_BILINEAR";
    if (flags & SWS_BILINEAR)      return "SWS_BILINEAR";
    return "custom(" + std::to_string(flags) + ")";
}

bool SoftwareScaler::configure(const ScaleSpec& spec) {
    validate_spec(spec);

    if (ctx_ && spec == spec_) {
        return false;
    }

    SwsContextPtr candidate(sws_alloc_context());
    if (!candidate) {
        throw std::bad_alloc();
    }

    const bool src_is_rgb = is_rgb_pix_fmt(spec.src_format);
    const bool dst_is_rgb = is_rgb_pix_fmt(spec.dst_format);
    const bool src_is_hd = (spec.src_width >= 1280 || spec.src_height >= 720);
    const bool src_matrix_untagged = !src_is_rgb && (spec.color.src_colorspace == AVCOL_SPC_UNSPECIFIED);

    AVColorSpace effective_src_cs = spec.color.src_colorspace;
    AVColorSpace effective_dst_cs = spec.color.dst_colorspace;
    bool inferred_cs = false;

    if (!(src_is_rgb && dst_is_rgb) && src_matrix_untagged &&
        spec.color.unspecified_policy == UnspecifiedColorPolicy::HdBt709Heuristic) {
        effective_src_cs = infer_colorspace_from_dimensions(spec.src_width, spec.src_height);
        inferred_cs = true;
        if (!dst_is_rgb && effective_dst_cs == AVCOL_SPC_UNSPECIFIED) {
            effective_dst_cs = effective_src_cs;
        }
    }

    const bool has_explicit_matrix =
        (effective_src_cs != AVCOL_SPC_UNSPECIFIED && effective_src_cs != AVCOL_SPC_RGB) ||
        (effective_dst_cs != AVCOL_SPC_UNSPECIFIED && effective_dst_cs != AVCOL_SPC_RGB);
    const bool has_explicit_range =
        (spec.color.src_range != AVCOL_RANGE_UNSPECIFIED) ||
        (spec.color.dst_range != AVCOL_RANGE_UNSPECIFIED);

    check(av_opt_set_int(candidate.get(), "srcw", spec.src_width, 0), "av_opt_set_int(srcw)");
    check(av_opt_set_int(candidate.get(), "srch", spec.src_height, 0), "av_opt_set_int(srch)");
    check(av_opt_set_int(candidate.get(), "src_format", spec.src_format, 0), "av_opt_set_int(src_format)");
    check(av_opt_set_int(candidate.get(), "dstw", spec.dst_width, 0), "av_opt_set_int(dstw)");
    check(av_opt_set_int(candidate.get(), "dsth", spec.dst_height, 0), "av_opt_set_int(dsth)");
    check(av_opt_set_int(candidate.get(), "dst_format", spec.dst_format, 0), "av_opt_set_int(dst_format)");
    check(av_opt_set_int(candidate.get(), "sws_flags", spec.flags, 0), "av_opt_set_int(sws_flags)");

    // Set explicit range options BEFORE sws_init_context() so FFmpeg does not pick a
    // range-ignoring fast-copy path (e.g. identical-size Limited->Full YUV420P).
    if (!(src_is_rgb && dst_is_rgb)) {
        const int req_src_range = to_sws_range_flag(spec.color.src_range);
        const int req_dst_range = to_sws_range_flag(spec.color.dst_range);
        if (req_src_range >= 0) {
            check(av_opt_set_int(candidate.get(), "src_range", req_src_range, 0), "av_opt_set_int(src_range)");
        }
        if (req_dst_range >= 0) {
            check(av_opt_set_int(candidate.get(), "dst_range", req_dst_range, 0), "av_opt_set_int(dst_range)");
        }
    }

    const int init_ret = sws_init_context(candidate.get(), nullptr, nullptr);
    if (init_ret < 0) {
        throw std::runtime_error(
            sws_context_error_message(
                "SoftwareScaler::sws_init_context",
                spec.src_width, spec.src_height, spec.src_format,
                spec.dst_width, spec.dst_height, spec.dst_format) +
            " [" + error_string(init_ret) + "]");
    }

    bool applied_cs = false;
    std::string cs_note;

    if (src_is_rgb && dst_is_rgb) {
        cs_note = "RGB->RGB scaling: YUV matrix/range details not applicable; primaries/transfer metadata preserved without gamut conversion";
    } else if (!has_explicit_matrix && !has_explicit_range) {
        if (src_is_hd && src_matrix_untagged && dst_is_rgb) {
            std::ostringstream oss;
            oss << "WARNING: Untagged HD YUV->RGB (" << spec.src_width << "x" << spec.src_height
                << ", AVCOL_SPC_UNSPECIFIED): libswscale defaulted to BT.601 matrix; pass --src-cs bt709 "
                << "or --untagged-policy hd-bt709 (UnspecifiedColorPolicy::HdBt709Heuristic) if source is BT.709 "
                << "(unspecified metadata preserved under Strict policy)";
            cs_note = oss.str();
        } else if (src_is_hd && src_matrix_untagged) {
            std::ostringstream oss;
            oss << "No explicit color matrix/range provided for untagged HD frame ("
                << spec.src_width << "x" << spec.src_height
                << ", AVCOL_SPC_UNSPECIFIED; libswscale defaults to BT.601 if matrix conversion occurs; "
                << "use --src-cs bt709 or --untagged-policy hd-bt709 if needed)";
            cs_note = oss.str();
        } else {
            cs_note = "No explicit color matrix/range provided (unspecified metadata preserved, not silently guessed; FFmpeg internal SwsContext default used)";
        }
    } else {
        int* cur_inv_table = nullptr;
        int* cur_table = nullptr;
        int cur_src_range = 0;
        int cur_dst_range = 0;
        int brightness = 0;
        int contrast = 1 << 16;
        int saturation = 1 << 16;

        const int get_ret = sws_getColorspaceDetails(
            candidate.get(),
            &cur_inv_table, &cur_src_range,
            &cur_table, &cur_dst_range,
            &brightness, &contrast, &saturation);

        if (get_ret >= 0) {
            const int mapped_src_cs = to_sws_colorspace(effective_src_cs);
            const int mapped_dst_cs = to_sws_colorspace(effective_dst_cs);

            const int* inv_table = (mapped_src_cs >= 0) ? sws_getCoefficients(mapped_src_cs) : cur_inv_table;
            const int* table = (mapped_dst_cs >= 0) ? sws_getCoefficients(mapped_dst_cs) : cur_table;

            const int req_src_range = to_sws_range_flag(spec.color.src_range);
            const int req_dst_range = to_sws_range_flag(spec.color.dst_range);
            const int new_src_range = (req_src_range >= 0) ? req_src_range : cur_src_range;
            const int new_dst_range = (req_dst_range >= 0) ? req_dst_range : cur_dst_range;

            const int set_ret = sws_setColorspaceDetails(
                candidate.get(),
                inv_table, new_src_range,
                table, new_dst_range,
                brightness, contrast, saturation);

            if (set_ret >= 0) {
                applied_cs = true;
                std::ostringstream oss;
                if (inferred_cs) {
                    oss << "Applied SwsContext matrix via HdBt709Heuristic (inferred src_cs="
                        << describe_color_space(effective_src_cs)
                        << " from " << spec.src_width << "x" << spec.src_height
                        << " for untagged input; dst_cs=" << describe_color_space(effective_dst_cs)
                        << ", src_range=" << describe_color_range(spec.color.src_range)
                        << ", dst_range=" << describe_color_range(spec.color.dst_range)
                        << "); primaries=" << describe_primaries(spec.color.primaries)
                        << " & transfer=" << describe_transfer(spec.color.transfer)
                        << " preserved as metadata only (libswscale does not convert gamut or HDR transfer)";
                } else {
                    oss << "Applied SwsContext matrix/range (src_cs=" << describe_color_space(effective_src_cs)
                        << ", dst_cs=" << describe_color_space(effective_dst_cs)
                        << ", src_range=" << describe_color_range(spec.color.src_range)
                        << ", dst_range=" << describe_color_range(spec.color.dst_range)
                        << "); primaries=" << describe_primaries(spec.color.primaries)
                        << " & transfer=" << describe_transfer(spec.color.transfer)
                        << " preserved as metadata only (libswscale does not convert gamut or HDR transfer)";
                    if (src_is_hd && src_matrix_untagged && dst_is_rgb) {
                        oss << "; WARNING: untagged HD YUV->RGB (" << spec.src_width << "x" << spec.src_height
                            << ") kept libswscale default BT.601 matrix — pass --src-cs bt709 or --untagged-policy hd-bt709 if source is BT.709";
                    }
                }
                cs_note = oss.str();
            } else {
                cs_note = "sws_setColorspaceDetails returned " + std::to_string(set_ret) +
                          " for this pixel-format pair; metadata preserved without gamut/transfer conversion";
            }
        } else {
            cs_note = "sws_getColorspaceDetails not supported for this pixel-format pair; metadata preserved as-is";
        }
    }

    // Commit atomically (strong exception guarantee)
    ctx_ = std::move(candidate);
    spec_ = spec;
    ++reinit_count_;
    colorspace_details_applied_ = applied_cs;
    colorspace_inferred_ = inferred_cs;
    effective_src_colorspace_ = effective_src_cs;
    colorspace_note_ = std::move(cs_note);
    return true;
}

int SoftwareScaler::scale(
    const uint8_t* const src_data[],
    const int src_linesize[],
    uint8_t* const dst_data[],
    const int dst_linesize[]) const {
    if (!ctx_) {
        throw std::logic_error("SoftwareScaler::scale() called before configure()");
    }
    if (!src_data || !src_linesize || !dst_data || !dst_linesize || !src_data[0] || !dst_data[0]) {
        throw std::invalid_argument("SoftwareScaler::scale() received null plane data or linesize pointer");
    }

    const int out_h = sws_scale(
        ctx_.get(),
        src_data,
        src_linesize,
        0,
        spec_.src_height,
        dst_data,
        dst_linesize);

    if (out_h <= 0) {
        std::ostringstream oss;
        oss << "sws_scale failed (returned " << out_h << ") for "
            << spec_.src_width << "x" << spec_.src_height << " " << describe_pix_fmt(spec_.src_format)
            << " -> "
            << spec_.dst_width << "x" << spec_.dst_height << " " << describe_pix_fmt(spec_.dst_format);
        throw std::runtime_error(oss.str());
    }
    return out_h;
}

ScaleReport SoftwareScaler::scale_frame(
    const AVFrame& src,
    AVFrame& dst,
    int dst_width,
    int dst_height,
    AVPixelFormat dst_format,
    int flags,
    const SwsColorConfig* explicit_color) {
    if (src.width <= 0 || src.height <= 0 || src.format == AV_PIX_FMT_NONE || !src.data[0]) {
        throw std::invalid_argument(
            "SoftwareScaler::scale_frame() received uninitialized or empty source AVFrame");
    }

    ScaleSpec desired{};
    desired.src_width = src.width;
    desired.src_height = src.height;
    desired.src_format = static_cast<AVPixelFormat>(src.format);
    desired.dst_width = dst_width;
    desired.dst_height = dst_height;
    desired.dst_format = dst_format;
    desired.flags = flags;

    if (explicit_color) {
        desired.color = *explicit_color;
        if (desired.color.primaries == AVCOL_PRI_UNSPECIFIED) {
            desired.color.primaries = src.color_primaries;
        }
        if (desired.color.transfer == AVCOL_TRC_UNSPECIFIED) {
            desired.color.transfer = src.color_trc;
        }
    } else {
        // Preserve whatever the source frame explicitly carries — never guess unspecified values.
        const bool src_is_rgb = is_rgb_pix_fmt(desired.src_format);
        const bool dst_is_rgb = is_rgb_pix_fmt(dst_format);
        desired.color.src_colorspace = src.colorspace;
        desired.color.dst_colorspace = dst_is_rgb ? AVCOL_SPC_RGB : src.colorspace;
        desired.color.src_range = src.color_range;
        desired.color.dst_range = (dst_is_rgb && !src_is_rgb) ? AVCOL_RANGE_UNSPECIFIED : src.color_range;
        desired.color.primaries = src.color_primaries;
        desired.color.transfer = src.color_trc;
    }

    const bool reinit = configure(desired);

    // Allocate or reallocate dst frame buffer when empty or mismatched
    const bool dst_needs_alloc =
        !dst.data[0] ||
        dst.width != dst_width ||
        dst.height != dst_height ||
        dst.format != static_cast<int>(dst_format);

    if (dst_needs_alloc) {
        av_frame_unref(&dst);
        dst.width = dst_width;
        dst.height = dst_height;
        dst.format = static_cast<int>(dst_format);
        check(av_frame_get_buffer(&dst, 32), "av_frame_get_buffer(SoftwareScaler)");
    }
    check(av_frame_make_writable(&dst), "av_frame_make_writable(SoftwareScaler)");

    const int slice_h = scale(
        const_cast<const uint8_t* const*>(src.data),
        src.linesize,
        dst.data,
        dst.linesize);

    // Preserve timestamps & frame flags
    dst.pts = src.pts;
    dst.pkt_dts = src.pkt_dts;
    dst.best_effort_timestamp = src.best_effort_timestamp;
    dst.flags = src.flags;
    dst.pict_type = src.pict_type;
#if LIBAVUTIL_VERSION_MAJOR >= 58
    dst.duration = src.duration;
#endif

    // Preserve or explicitly set output color metadata (never invent unspecified values)
    if (is_rgb_pix_fmt(dst_format)) {
        dst.colorspace = AVCOL_SPC_RGB;
        if (explicit_color && explicit_color->dst_range != AVCOL_RANGE_UNSPECIFIED) {
            dst.color_range = explicit_color->dst_range;
        } else if (!is_rgb_pix_fmt(desired.src_format) && src.color_range != AVCOL_RANGE_UNSPECIFIED) {
            // libswscale YUV->RGB expands limited/full YUV into full-range 0..255 RGB.
            dst.color_range = AVCOL_RANGE_JPEG;
        } else {
            dst.color_range = src.color_range;
        }
    } else {
        dst.colorspace = (desired.color.dst_colorspace != AVCOL_SPC_UNSPECIFIED)
            ? desired.color.dst_colorspace
            : src.colorspace;
        dst.color_range = (desired.color.dst_range != AVCOL_RANGE_UNSPECIFIED)
            ? desired.color.dst_range
            : src.color_range;
    }
    dst.color_primaries = desired.color.primaries;
    dst.color_trc = desired.color.transfer;

    ScaleReport report{};
    report.reinitialized = reinit;
    report.output_slice_height = slice_h;
    report.colorspace_details_applied = colorspace_details_applied_;
    report.colorspace_inferred = colorspace_inferred_;
    report.effective_src_colorspace = effective_src_colorspace_;
    report.colorspace_note = colorspace_note_;
    return report;
}

FramePtr SoftwareScaler::scale_to_new_frame(
    const AVFrame& src,
    int dst_width,
    int dst_height,
    AVPixelFormat dst_format,
    int flags,
    const SwsColorConfig* explicit_color,
    ScaleReport* out_report) {
    auto dst = make_frame();
    const auto report = scale_frame(src, *dst, dst_width, dst_height, dst_format, flags, explicit_color);
    if (out_report) {
        *out_report = report;
    }
    return dst;
}

void SoftwareScaler::reset() noexcept {
    ctx_.reset();
    spec_ = ScaleSpec{};
    colorspace_details_applied_ = false;
    colorspace_inferred_ = false;
    effective_src_colorspace_ = AVCOL_SPC_UNSPECIFIED;
    colorspace_note_.clear();
}

}  // namespace mff::adapters::ffmpeg
