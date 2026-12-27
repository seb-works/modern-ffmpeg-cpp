// Example 08: Software Scaling & Color Metadata Discipline (libswscale RAII)
//
// Demonstrates:
//   1. Decoding a real video frame (or synthesizing a BT.709 YUV420P color-bar frame)
//   2. Scaling & converting pixel formats with mff::adapters::ffmpeg::SoftwareScaler
//   3. Inspecting before/after dimensions, pixel format, padded linesizes, timestamps,
//      and color metadata (matrix, range, primaries, transfer)
//   4. Preserving or explicitly configuring matrix/range without silently guessing,
//      and reporting libswscale's gamut/HDR limitations honestly
//   5. Optional PNG export (handling padded AVFrame::linesize safely) & --demo-errors

#include "mff/adapters/ffmpeg/ffmpeg_png_sink.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"
#include "mff/adapters/ffmpeg/software_scaler.hpp"
#include "mff/domain/json_util.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace mff::adapters::ffmpeg;

std::string safe_str(const char* s, const char* fallback = "unknown") {
    return s ? std::string(s) : std::string(fallback);
}

AVPixelFormat parse_pixel_format(const std::string& name) {
    if (name == "rgb24")   return AV_PIX_FMT_RGB24;
    if (name == "rgba")    return AV_PIX_FMT_RGBA;
    if (name == "bgr24")   return AV_PIX_FMT_BGR24;
    if (name == "yuv420p") return AV_PIX_FMT_YUV420P;
    if (name == "nv12")    return AV_PIX_FMT_NV12;
    if (name == "gray" || name == "gray8") return AV_PIX_FMT_GRAY8;
    throw std::invalid_argument(
        "Unknown pixel format '" + name +
        "' (expected: rgb24|rgba|bgr24|yuv420p|nv12|gray)");
}

AVColorSpace parse_colorspace_opt(const std::string& name, bool& is_auto) {
    is_auto = false;
    if (name == "auto")        { is_auto = true; return AVCOL_SPC_UNSPECIFIED; }
    if (name == "unspecified") return AVCOL_SPC_UNSPECIFIED;
    if (name == "bt601")       return AVCOL_SPC_SMPTE170M;
    if (name == "bt709")       return AVCOL_SPC_BT709;
    if (name == "bt2020")      return AVCOL_SPC_BT2020_NCL;
    throw std::invalid_argument(
        "Unknown colorspace '" + name + "' (expected: auto|unspecified|bt601|bt709|bt2020)");
}

AVColorRange parse_range_opt(const std::string& name, bool& is_auto) {
    is_auto = false;
    if (name == "auto")        { is_auto = true; return AVCOL_RANGE_UNSPECIFIED; }
    if (name == "unspecified") return AVCOL_RANGE_UNSPECIFIED;
    if (name == "limited" || name == "tv") return AVCOL_RANGE_MPEG;
    if (name == "full" || name == "pc")    return AVCOL_RANGE_JPEG;
    throw std::invalid_argument(
        "Unknown color range '" + name + "' (expected: auto|unspecified|limited|full)");
}

std::string format_linesizes(const AVFrame& f) {
    std::ostringstream oss;
    oss << "[";
    bool first = true;
    for (int i = 0; i < AV_NUM_DATA_POINTERS; ++i) {
        if (f.linesize[i] == 0) continue;
        if (!first) oss << ", ";
        oss << f.linesize[i];
        first = false;
    }
    oss << "]";
    return oss.str();
}

// Synthesize a planar YUV420P color-bar frame (optionally tagged BT.709 Limited or untagged).
FramePtr make_synthetic_frame(int width = 320, int height = 240, bool tagged_bt709 = true) {
    auto frame = make_frame();
    frame->width = width;
    frame->height = height;
    frame->format = AV_PIX_FMT_YUV420P;
    check(av_frame_get_buffer(frame.get(), 32), "av_frame_get_buffer(synthetic)");
    check(av_frame_make_writable(frame.get()), "av_frame_make_writable(synthetic)");

    // 4 vertical bars in BT.709 Limited (Y: 16..235, U/V: 16..240)
    constexpr std::array<std::array<uint8_t, 3>, 4> kBars = {{
        { 235, 128, 128 },  // White
        { 173,  42,  26 },  // Green
        {  63, 102, 240 },  // Red
        {  32, 240, 118 }   // Blue
    }};

    for (int y = 0; y < height; ++y) {
        uint8_t* row = frame->data[0] + y * frame->linesize[0];
        for (int x = 0; x < width; ++x) {
            const int bar = (x * 4) / width;
            row[x] = kBars[static_cast<std::size_t>(bar)][0];
        }
    }
    for (int y = 0; y < height / 2; ++y) {
        uint8_t* u_row = frame->data[1] + y * frame->linesize[1];
        uint8_t* v_row = frame->data[2] + y * frame->linesize[2];
        for (int x = 0; x < width / 2; ++x) {
            const int bar = (x * 4) / (width / 2);
            u_row[x] = kBars[static_cast<std::size_t>(bar)][1];
            v_row[x] = kBars[static_cast<std::size_t>(bar)][2];
        }
    }

    frame->pts = 1000;
    frame->best_effort_timestamp = 1000;
    frame->flags = AV_FRAME_FLAG_KEY;
    if (tagged_bt709) {
        frame->colorspace = AVCOL_SPC_BT709;
        frame->color_range = AVCOL_RANGE_MPEG;
        frame->color_primaries = AVCOL_PRI_BT709;
        frame->color_trc = AVCOL_TRC_BT709;
    } else {
        frame->colorspace = AVCOL_SPC_UNSPECIFIED;
        frame->color_range = AVCOL_RANGE_UNSPECIFIED;
        frame->color_primaries = AVCOL_PRI_UNSPECIFIED;
        frame->color_trc = AVCOL_TRC_UNSPECIFIED;
    }
    return frame;
}

// Decode the very first video frame from a media file using FFmpeg RAII helpers.
FramePtr decode_first_video_frame(const std::string& uri) {
    auto fmt_ctx = open_input(uri);

    const int video_idx = av_find_best_stream(fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (video_idx < 0) {
        throw std::runtime_error("No video stream found in: " + uri);
    }

    AVStream* st = fmt_ctx->streams[video_idx];
    const AVCodec* decoder = avcodec_find_decoder(st->codecpar->codec_id);
    if (!decoder) {
        throw std::runtime_error("Unsupported video codec: " + describe_codec_id(st->codecpar->codec_id));
    }

    auto codec_ctx = make_codec_context(decoder);
    check(avcodec_parameters_to_context(codec_ctx.get(), st->codecpar), "avcodec_parameters_to_context");
    check(avcodec_open2(codec_ctx.get(), decoder, nullptr), "avcodec_open2");

    auto pkt = make_packet();
    auto frame = make_frame();

    while (av_read_frame(fmt_ctx.get(), pkt.get()) >= 0) {
        if (pkt->stream_index != video_idx) {
            av_packet_unref(pkt.get());
            continue;
        }
        const int send_ret = avcodec_send_packet(codec_ctx.get(), pkt.get());
        av_packet_unref(pkt.get());
        check(send_ret, "avcodec_send_packet");

        const int recv_ret = avcodec_receive_frame(codec_ctx.get(), frame.get());
        if (recv_ret == 0) {
            return frame;
        }
        if (recv_ret != AVERROR(EAGAIN) && recv_ret != AVERROR_EOF) {
            check(recv_ret, "avcodec_receive_frame");
        }
    }

    // Flush decoder for single-frame / short clips
    check(avcodec_send_packet(codec_ctx.get(), nullptr), "avcodec_send_packet(flush)");
    const int flush_ret = avcodec_receive_frame(codec_ctx.get(), frame.get());
    if (flush_ret == 0) {
        return frame;
    }
    throw std::runtime_error("Could not decode any video frame from: " + uri);
}

void run_beginner_error_demos() {
    std::cout << "\n=== Beginner Failure Demos (safely caught by SoftwareScaler) ===\n";
    SoftwareScaler demo_scaler;

    auto try_case = [](const char* label, const auto& fn) {
        try {
            fn();
            std::cout << "  [UNEXPECTED] " << label << " did not throw\n";
        } catch (const std::exception& ex) {
            std::cout << "  [CAUGHT] " << label << " -> " << ex.what() << "\n";
        }
    };

    try_case("1. Invalid 0x0 destination dimensions", [&]() {
        ScaleSpec s{ 320, 240, AV_PIX_FMT_YUV420P, 0, 0, AV_PIX_FMT_RGB24, SWS_BILINEAR, {} };
        demo_scaler.configure(s);
    });
    try_case("2. AV_PIX_FMT_NONE source format", [&]() {
        ScaleSpec s{ 320, 240, AV_PIX_FMT_NONE, 160, 120, AV_PIX_FMT_RGB24, SWS_BILINEAR, {} };
        demo_scaler.configure(s);
    });
    try_case("3. Direct GPU/HW pixel format (CUDA) without av_hwframe_transfer_data", [&]() {
        ScaleSpec s{ 320, 240, AV_PIX_FMT_CUDA, 160, 120, AV_PIX_FMT_RGB24, SWS_BILINEAR, {} };
        demo_scaler.configure(s);
    });
    try_case("4. Unknown scaling flag name 'nearest'", [&]() {
        (void)SoftwareScaler::parse_scaling_flags("nearest");
    });
}

void print_usage(const char* argv0) {
    std::cout
        << "Usage: " << argv0 << " [<media-file> | --synthetic] [options]\n"
        << "\nOptions:\n"
        << "  --synthetic                 Use a 320x240 BT.709 YUV420P color-bar frame (no media file needed)\n"
        << "  --synthetic-untagged-hd     Use an untagged 1280x720 YUV420P frame (AVCOL_SPC_UNSPECIFIED) to demo HD BT.601 vs BT.709\n"
        << "  --width <W>                 Destination width  (default: half of source width, rounded even)\n"
        << "  --height <H>                Destination height (default: half of source height, rounded even)\n"
        << "  --format <fmt>              Output format: rgb24|rgba|bgr24|yuv420p|nv12|gray (default: rgb24)\n"
        << "  --flags <algo>              Scaling filter: fast_bilinear|bilinear|bicubic|lanczos|area|point|spline\n"
        << "  --src-cs <cs>               Source matrix: auto|unspecified|bt601|bt709|bt2020 (default: auto)\n"
        << "  --dst-cs <cs>               Dest matrix:   auto|unspecified|bt601|bt709|bt2020 (default: auto)\n"
        << "  --src-range <r>             Source range:  auto|unspecified|limited|full (default: auto)\n"
        << "  --dst-range <r>             Dest range:    auto|unspecified|limited|full (default: auto)\n"
        << "  --untagged-policy <policy>  Policy for untagged source matrix: strict|hd-bt709 (default: strict)\n"
        << "  --save-png <dir>            Save scaled RGB24/RGBA output as PNG (demonstrates linesize-safe copy)\n"
        << "  --demo-errors               Run 4 beginner failure cases safely caught by SoftwareScaler\n"
        << "  --json                      Print structured JSON report\n"
        << "  --help                      Show this help message\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        std::string input_uri;
        bool use_synthetic = false;
        bool use_synthetic_untagged_hd = false;
        int dst_w = 0;
        int dst_h = 0;
        std::string fmt_name = "rgb24";
        std::string flags_name = "bilinear";
        std::string src_cs_name = "auto";
        std::string dst_cs_name = "auto";
        std::string src_range_name = "auto";
        std::string dst_range_name = "auto";
        std::string untagged_policy_name = "strict";
        std::string save_png_dir;
        bool demo_errors = false;
        bool json_out = false;

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            auto require_val = [&](const char* opt) -> std::string {
                if (i + 1 >= argc) {
                    throw std::invalid_argument(std::string("Missing value after ") + opt);
                }
                return argv[++i];
            };

            if (arg == "--help" || arg == "-h") {
                print_usage(argv[0]);
                return 0;
            } else if (arg == "--synthetic") {
                use_synthetic = true;
            } else if (arg == "--synthetic-untagged-hd") {
                use_synthetic = true;
                use_synthetic_untagged_hd = true;
            } else if (arg == "--width") {
                dst_w = std::stoi(require_val("--width"));
            } else if (arg == "--height") {
                dst_h = std::stoi(require_val("--height"));
            } else if (arg == "--format") {
                fmt_name = require_val("--format");
            } else if (arg == "--flags") {
                flags_name = require_val("--flags");
            } else if (arg == "--src-cs") {
                src_cs_name = require_val("--src-cs");
            } else if (arg == "--dst-cs") {
                dst_cs_name = require_val("--dst-cs");
            } else if (arg == "--src-range") {
                src_range_name = require_val("--src-range");
            } else if (arg == "--dst-range") {
                dst_range_name = require_val("--dst-range");
            } else if (arg == "--untagged-policy") {
                untagged_policy_name = require_val("--untagged-policy");
            } else if (arg == "--save-png") {
                save_png_dir = require_val("--save-png");
            } else if (arg == "--demo-errors") {
                demo_errors = true;
            } else if (arg == "--json") {
                json_out = true;
            } else if (!arg.empty() && arg[0] != '-' && input_uri.empty()) {
                input_uri = arg;
            } else {
                throw std::invalid_argument("Unknown argument: " + arg);
            }
        }

        if (input_uri.empty() && !use_synthetic) {
            print_usage(argv[0]);
            return 1;
        }

        const AVPixelFormat dst_fmt = parse_pixel_format(fmt_name);
        const int sws_flags = SoftwareScaler::parse_scaling_flags(flags_name);
        const UnspecifiedColorPolicy untagged_policy =
            SoftwareScaler::parse_unspecified_policy(untagged_policy_name);

        bool src_cs_auto = true, dst_cs_auto = true, src_rng_auto = true, dst_rng_auto = true;
        const AVColorSpace req_src_cs = parse_colorspace_opt(src_cs_name, src_cs_auto);
        const AVColorSpace req_dst_cs = parse_colorspace_opt(dst_cs_name, dst_cs_auto);
        const AVColorRange req_src_rng = parse_range_opt(src_range_name, src_rng_auto);
        const AVColorRange req_dst_rng = parse_range_opt(dst_range_name, dst_rng_auto);

        FramePtr src = use_synthetic
            ? (use_synthetic_untagged_hd ? make_synthetic_frame(1280, 720, false) : make_synthetic_frame(320, 240, true))
            : decode_first_video_frame(input_uri);

        if (dst_w <= 0) dst_w = std::max(2, (src->width / 2) & ~1);
        if (dst_h <= 0) dst_h = std::max(2, (src->height / 2) & ~1);

        const bool dst_is_rgb = (dst_fmt == AV_PIX_FMT_RGB24 || dst_fmt == AV_PIX_FMT_RGBA || dst_fmt == AV_PIX_FMT_BGR24);
        const bool has_override = !src_cs_auto || !dst_cs_auto || !src_rng_auto || !dst_rng_auto ||
                                  (untagged_policy != UnspecifiedColorPolicy::Strict);
        SwsColorConfig explicit_color{};
        if (has_override) {
            explicit_color.src_colorspace = src_cs_auto ? src->colorspace : req_src_cs;
            explicit_color.dst_colorspace = dst_cs_auto ? (dst_is_rgb ? AVCOL_SPC_RGB : src->colorspace) : req_dst_cs;
            explicit_color.src_range = src_rng_auto ? src->color_range : req_src_rng;
            explicit_color.dst_range = dst_rng_auto ? (dst_is_rgb ? AVCOL_RANGE_UNSPECIFIED : src->color_range) : req_dst_rng;
            explicit_color.unspecified_policy = untagged_policy;
            explicit_color.primaries = src->color_primaries;
            explicit_color.transfer = src->color_trc;
        }

        SoftwareScaler scaler;
        ScaleReport report{};
        FramePtr dst = scaler.scale_to_new_frame(
            *src, dst_w, dst_h, dst_fmt, sws_flags,
            has_override ? &explicit_color : nullptr,
            &report);

        std::string saved_png_path;
        if (!save_png_dir.empty()) {
            if (dst_fmt != AV_PIX_FMT_RGB24 && dst_fmt != AV_PIX_FMT_RGBA) {
                throw std::invalid_argument("--save-png requires --format rgb24 or --format rgba");
            }
            const int bpp = (dst_fmt == AV_PIX_FMT_RGBA) ? 4 : 3;
            mff::domain::VideoFrame vf{};
            vf.width = dst->width;
            vf.height = dst->height;
            vf.stride = dst->width * bpp;
            vf.format = (dst_fmt == AV_PIX_FMT_RGBA)
                ? mff::domain::PixelFormat::RGBA32
                : mff::domain::PixelFormat::RGB24;
            vf.data.resize(static_cast<std::size_t>(vf.stride) * static_cast<std::size_t>(vf.height));
            // Always copy row-by-row using dst->linesize[0], never assume packed rows!
            for (int y = 0; y < dst->height; ++y) {
                std::memcpy(
                    vf.data.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(vf.stride),
                    dst->data[0] + static_cast<std::size_t>(y) * static_cast<std::size_t>(dst->linesize[0]),
                    static_cast<std::size_t>(vf.stride));
            }
            FfmpegPngSink png_sink(save_png_dir);
            png_sink.on_frame(vf);
            if (!png_sink.saved_files().empty()) {
                saved_png_path = png_sink.saved_files().front().string();
            }
        }

        const auto src_fmt_name = describe_pix_fmt(static_cast<AVPixelFormat>(src->format));
        const auto dst_fmt_name = describe_pix_fmt(static_cast<AVPixelFormat>(dst->format));
        const auto algo_name = SoftwareScaler::describe_scaling_flags(sws_flags);

        if (json_out) {
            using mff::domain::json_escape;
            std::cout
                << "{\n"
                << "  \"source\": \"" << json_escape(use_synthetic ? (use_synthetic_untagged_hd ? "synthetic-untagged-hd" : "synthetic") : input_uri) << "\",\n"
                << "  \"before\": {\n"
                << "    \"width\": " << src->width << ", \"height\": " << src->height << ",\n"
                << "    \"pixel_format\": \"" << json_escape(src_fmt_name) << "\",\n"
                << "    \"linesizes\": " << format_linesizes(*src) << ",\n"
                << "    \"pts\": " << src->pts << ", \"best_effort_timestamp\": " << src->best_effort_timestamp << ",\n"
                << "    \"colorspace\": \"" << json_escape(safe_str(av_color_space_name(src->colorspace))) << "\",\n"
                << "    \"color_range\": \"" << json_escape(safe_str(av_color_range_name(src->color_range))) << "\",\n"
                << "    \"color_primaries\": \"" << json_escape(safe_str(av_color_primaries_name(src->color_primaries))) << "\",\n"
                << "    \"color_trc\": \"" << json_escape(safe_str(av_color_transfer_name(src->color_trc))) << "\"\n"
                << "  },\n"
                << "  \"after\": {\n"
                << "    \"width\": " << dst->width << ", \"height\": " << dst->height << ",\n"
                << "    \"pixel_format\": \"" << json_escape(dst_fmt_name) << "\",\n"
                << "    \"linesizes\": " << format_linesizes(*dst) << ",\n"
                << "    \"pts\": " << dst->pts << ", \"best_effort_timestamp\": " << dst->best_effort_timestamp << ",\n"
                << "    \"colorspace\": \"" << json_escape(safe_str(av_color_space_name(dst->colorspace))) << "\",\n"
                << "    \"color_range\": \"" << json_escape(safe_str(av_color_range_name(dst->color_range))) << "\",\n"
                << "    \"color_primaries\": \"" << json_escape(safe_str(av_color_primaries_name(dst->color_primaries))) << "\",\n"
                << "    \"color_trc\": \"" << json_escape(safe_str(av_color_transfer_name(dst->color_trc))) << "\"\n"
                << "  },\n"
                << "  \"scaling\": {\n"
                << "    \"flags\": \"" << json_escape(algo_name) << "\",\n"
                << "    \"output_slice_height\": " << report.output_slice_height << ",\n"
                << "    \"reinitialized\": " << (report.reinitialized ? "true" : "false") << ",\n"
                << "    \"reinit_count\": " << scaler.reinit_count() << ",\n"
                << "    \"untagged_policy\": \"" << SoftwareScaler::describe_unspecified_policy(untagged_policy) << "\",\n"
                << "    \"colorspace_details_applied\": " << (report.colorspace_details_applied ? "true" : "false") << ",\n"
                << "    \"colorspace_inferred\": " << (report.colorspace_inferred ? "true" : "false") << ",\n"
                << "    \"effective_src_colorspace\": \"" << json_escape(safe_str(av_color_space_name(report.effective_src_colorspace))) << "\",\n"
                << "    \"colorspace_note\": \"" << json_escape(report.colorspace_note) << "\"\n"
                << "  }";
            if (!saved_png_path.empty()) {
                std::cout << ",\n  \"saved_png\": \"" << json_escape(saved_png_path) << "\"";
            }
            std::cout << "\n}\n";
        } else {
            std::cout << "=== 08_sw_scale_colorspace ===\n";
            std::cout << "Source      : "
                      << (use_synthetic
                              ? (use_synthetic_untagged_hd
                                     ? "synthetic 1280x720 UNTAGGED (AVCOL_SPC_UNSPECIFIED) YUV420P color bars"
                                     : "synthetic 320x240 BT.709 YUV420P color bars")
                              : input_uri)
                      << "\n";
            std::cout << "Policy      : untagged=" << SoftwareScaler::describe_unspecified_policy(untagged_policy)
                      << " (inferred=" << (report.colorspace_inferred ? "yes" : "no")
                      << ", effective_src_cs=" << safe_str(av_color_space_name(report.effective_src_colorspace)) << ")\n";
            std::cout << "Algorithm   : " << algo_name
                      << " (reinit=" << (report.reinitialized ? "yes" : "no")
                      << ", slice_h=" << report.output_slice_height << ")\n\n";
            std::cout << "[Before] " << src->width << "x" << src->height
                      << "  fmt=" << src_fmt_name
                      << "  linesizes=" << format_linesizes(*src)
                      << "  pts=" << src->pts << "\n"
                      << "         color: space=" << safe_str(av_color_space_name(src->colorspace))
                      << " range=" << safe_str(av_color_range_name(src->color_range))
                      << " primaries=" << safe_str(av_color_primaries_name(src->color_primaries))
                      << " trc=" << safe_str(av_color_transfer_name(src->color_trc)) << "\n";
            std::cout << "[After ] " << dst->width << "x" << dst->height
                      << "  fmt=" << dst_fmt_name
                      << "  linesizes=" << format_linesizes(*dst)
                      << "  pts=" << dst->pts << "\n"
                      << "         color: space=" << safe_str(av_color_space_name(dst->colorspace))
                      << " range=" << safe_str(av_color_range_name(dst->color_range))
                      << " primaries=" << safe_str(av_color_primaries_name(dst->color_primaries))
                      << " trc=" << safe_str(av_color_transfer_name(dst->color_trc)) << "\n\n";
            std::cout << "Color Note  : " << report.colorspace_note << "\n";
            if (!saved_png_path.empty()) {
                std::cout << "Saved PNG   : " << saved_png_path << "\n";
            }
            if (demo_errors) {
                run_beginner_error_demos();
            }
        }

        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[ERROR] " << ex.what() << "\n";
        return 1;
    }
}
