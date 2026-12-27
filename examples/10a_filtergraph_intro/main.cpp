#include "mff/adapters/ffmpeg/ffmpeg_png_sink.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"
#include "mff/adapters/ffmpeg/software_scaler.hpp"
#include "mff/adapters/ffmpeg/video_filter_graph.hpp"
#include "mff/domain/frames.hpp"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) out += ' ';
                else out.push_back(static_cast<char>(c));
                break;
        }
    }
    return out;
}

const char* pix_fmt_name_safe(AVPixelFormat fmt) {
    const char* name = av_get_pix_fmt_name(fmt);
    return name ? name : "unknown";
}

mff::adapters::ffmpeg::FramePtr make_synthetic_yuv420p_frame(int width, int height, int index) {
    using namespace mff::adapters::ffmpeg;
    auto frame = make_frame();
    frame->width = width;
    frame->height = height;
    frame->format = AV_PIX_FMT_YUV420P;
    frame->color_range = AVCOL_RANGE_MPEG;
    frame->colorspace = AVCOL_SPC_BT709;
    frame->color_primaries = AVCOL_PRI_BT709;
    frame->color_trc = AVCOL_TRC_BT709;
    frame->pts = index;
    check(av_frame_get_buffer(frame.get(), 32), "synthetic av_frame_get_buffer");
    check(av_frame_make_writable(frame.get()), "synthetic av_frame_make_writable");

    // 4 moving vertical BT.709 color bars
    const uint8_t y_bars[4] = {235, 180, 120, 40};
    const uint8_t u_bars[4] = {128, 80, 200, 128};
    const uint8_t v_bars[4] = {128, 190, 90, 128};
    const int shift = (index * 16) % width;

    for (int y = 0; y < height; ++y) {
        uint8_t* row = frame->data[0] + y * frame->linesize[0];
        for (int x = 0; x < width; ++x) {
            const int bar = (((x + shift) % width) * 4) / width;
            row[x] = y_bars[bar];
        }
    }
    for (int y = 0; y < height / 2; ++y) {
        uint8_t* u_row = frame->data[1] + y * frame->linesize[1];
        uint8_t* v_row = frame->data[2] + y * frame->linesize[2];
        for (int x = 0; x < width / 2; ++x) {
            const int bar = ((((x * 2) + shift) % width) * 4) / width;
            u_row[x] = u_bars[bar];
            v_row[x] = v_bars[bar];
        }
    }
    return frame;
}

void save_avframe_as_png(const AVFrame& src,
                         const std::filesystem::path& out_dir,
                         int index,
                         mff::adapters::ffmpeg::SoftwareScaler& scaler) {
    using namespace mff::adapters::ffmpeg;
    const AVFrame* rgb_src = &src;
    FramePtr converted;
    if (src.format != AV_PIX_FMT_RGB24) {
        converted = make_frame();
        (void)scaler.scale_frame(src, *converted, src.width, src.height, AV_PIX_FMT_RGB24, SWS_BILINEAR);
        rgb_src = converted.get();
    }

    mff::domain::VideoFrame vf;
    vf.width = rgb_src->width;
    vf.height = rgb_src->height;
    vf.format = mff::domain::PixelFormat::RGB24;
    vf.stride = vf.width * 3;
    vf.frame_index = static_cast<std::size_t>(index);
    const std::size_t row_bytes = static_cast<std::size_t>(vf.stride);
    vf.data.resize(row_bytes * static_cast<std::size_t>(vf.height));
    // Always copy row-by-row using linesize[0] (never assume tightly packed buffers).
    for (int y = 0; y < vf.height; ++y) {
        std::memcpy(vf.data.data() + static_cast<std::size_t>(y) * row_bytes,
                    rgb_src->data[0] + y * rgb_src->linesize[0],
                    row_bytes);
    }

    FfmpegPngSink png_sink(out_dir);
    png_sink.on_frame(vf);
}

void print_usage(const char* prog) {
    std::cout
        << "Usage:\n"
        << "  " << prog << " <media-file> [--filter <expr>] [--max-frames <N>] [--save-png <dir>] [--json]\n"
        << "  " << prog << " --synthetic  [--filter <expr>] [--max-frames <N>] [--save-png <dir>] [--json]\n\n"
        << "Examples:\n"
        << "  " << prog << " --synthetic --filter \"scale=160:120,format=rgb24\" --json\n"
        << "  " << prog << " sample.mp4 --filter \"scale=320:-2,hflip,format=rgb24\" --save-png ./out_fg\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    using namespace mff::adapters::ffmpeg;

    bool synthetic = false;
    std::string input_path;
    std::string filter_desc = "scale=160:120,format=rgb24";
    int max_frames = 5;
    std::string save_png_dir;
    bool json_mode = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--synthetic") {
            synthetic = true;
        } else if (arg == "--filter" && i + 1 < argc) {
            filter_desc = argv[++i];
        } else if (arg == "--max-frames" && i + 1 < argc) {
            max_frames = std::stoi(argv[++i]);
        } else if (arg == "--save-png" && i + 1 < argc) {
            save_png_dir = argv[++i];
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
    if (max_frames <= 0) {
        std::cerr << "Error: --max-frames must be > 0\n";
        return 1;
    }

    try {
        const auto t0 = std::chrono::steady_clock::now();

        VideoFilterGraph graph;
        SoftwareScaler png_scaler;
        auto filtered = make_frame();

        int in_width = 0;
        int in_height = 0;
        AVPixelFormat in_fmt = AV_PIX_FMT_NONE;
        int out_width = 0;
        int out_height = 0;
        AVPixelFormat out_fmt = AV_PIX_FMT_NONE;
        int out_linesize0 = 0;
        int frames_in = 0;
        int frames_out = 0;
        int pngs_saved = 0;

        auto drain_graph = [&]() {
            while (graph.pull_frame(*filtered)) {
                out_width = filtered->width;
                out_height = filtered->height;
                out_fmt = static_cast<AVPixelFormat>(filtered->format);
                out_linesize0 = filtered->linesize[0];
                if (!save_png_dir.empty()) {
                    save_avframe_as_png(*filtered, save_png_dir, frames_out, png_scaler);
                    ++pngs_saved;
                }
                ++frames_out;
                av_frame_unref(filtered.get());
            }
        };

        if (synthetic) {
            in_width = 320;
            in_height = 240;
            in_fmt = AV_PIX_FMT_YUV420P;

            VideoFilterSpec spec;
            spec.src_width = in_width;
            spec.src_height = in_height;
            spec.src_pix_fmt = in_fmt;
            spec.time_base = AVRational{1, 30};
            spec.pixel_aspect = AVRational{1, 1};
            spec.filter_desc = filter_desc;
            graph.configure(spec);

            for (int i = 0; i < max_frames; ++i) {
                auto src = make_synthetic_yuv420p_frame(in_width, in_height, i);
                graph.push_frame(src.get());
                ++frames_in;
                drain_graph();
            }
            graph.push_frame(nullptr);
            drain_graph();
        } else {
            AVFormatContext* raw_fmt = nullptr;
            check(avformat_open_input(&raw_fmt, input_path.c_str(), nullptr, nullptr),
                  "avformat_open_input");
            FormatContextPtr fmt_ctx(raw_fmt);
            check(avformat_find_stream_info(fmt_ctx.get(), nullptr), "avformat_find_stream_info");

            const int v_idx = av_find_best_stream(fmt_ctx.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
            if (v_idx < 0) {
                throw std::runtime_error("No video stream found in: " + input_path);
            }
            AVStream* v_stream = fmt_ctx->streams[v_idx];
            const AVCodec* decoder = avcodec_find_decoder(v_stream->codecpar->codec_id);
            if (!decoder) {
                throw std::runtime_error("Unsupported video codec");
            }
            CodecContextPtr codec_ctx(avcodec_alloc_context3(decoder));
            if (!codec_ctx) throw std::runtime_error("avcodec_alloc_context3 failed");
            check(avcodec_parameters_to_context(codec_ctx.get(), v_stream->codecpar),
                  "avcodec_parameters_to_context");
            check(avcodec_open2(codec_ctx.get(), decoder, nullptr), "avcodec_open2");

            auto pkt = make_packet();
            auto raw_frame = make_frame();

            auto handle_decoded = [&]() {
                if (!graph.is_configured()) {
                    in_width = raw_frame->width;
                    in_height = raw_frame->height;
                    in_fmt = static_cast<AVPixelFormat>(raw_frame->format);
                    VideoFilterSpec spec;
                    spec.src_width = in_width;
                    spec.src_height = in_height;
                    spec.src_pix_fmt = in_fmt;
                    spec.time_base = v_stream->time_base;
                    spec.pixel_aspect = (raw_frame->sample_aspect_ratio.num > 0)
                                            ? raw_frame->sample_aspect_ratio
                                            : AVRational{1, 1};
                    spec.filter_desc = filter_desc;
                    graph.configure(spec);
                }
                graph.push_frame(raw_frame.get());
                ++frames_in;
                drain_graph();
            };

            while (frames_in < max_frames && av_read_frame(fmt_ctx.get(), pkt.get()) >= 0) {
                if (pkt->stream_index != v_idx) {
                    av_packet_unref(pkt.get());
                    continue;
                }
                check(avcodec_send_packet(codec_ctx.get(), pkt.get()), "avcodec_send_packet");
                av_packet_unref(pkt.get());

                while (frames_in < max_frames) {
                    const int r = avcodec_receive_frame(codec_ctx.get(), raw_frame.get());
                    if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
                    check(r, "avcodec_receive_frame");
                    handle_decoded();
                    av_frame_unref(raw_frame.get());
                }
            }

            if (frames_in < max_frames) {
                check(avcodec_send_packet(codec_ctx.get(), nullptr), "avcodec_send_packet(flush)");
                while (frames_in < max_frames) {
                    const int r = avcodec_receive_frame(codec_ctx.get(), raw_frame.get());
                    if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
                    check(r, "avcodec_receive_frame(flush)");
                    handle_decoded();
                    av_frame_unref(raw_frame.get());
                }
            }

            if (graph.is_configured()) {
                graph.push_frame(nullptr);
                drain_graph();
            }
        }

        const double elapsed_ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

        if (json_mode) {
            std::cout << std::fixed << std::setprecision(2)
                      << "{\"source\":\"" << json_escape(synthetic ? "synthetic" : input_path) << "\""
                      << ",\"filter\":\"" << json_escape(filter_desc) << "\""
                      << ",\"input\":{\"width\":" << in_width
                      << ",\"height\":" << in_height
                      << ",\"pixel_format\":\"" << pix_fmt_name_safe(in_fmt) << "\"}"
                      << ",\"output\":{\"width\":" << out_width
                      << ",\"height\":" << out_height
                      << ",\"pixel_format\":\"" << pix_fmt_name_safe(out_fmt) << "\""
                      << ",\"linesize0\":" << out_linesize0 << "}"
                      << ",\"frames_in\":" << frames_in
                      << ",\"frames_out\":" << frames_out
                      << ",\"pngs_saved\":" << pngs_saved
                      << ",\"elapsed_ms\":" << elapsed_ms << "}\n";
        } else {
            std::cout << "=== 10a_filtergraph_intro (libavfilter Video Graph) ===\n"
                      << "Source       : " << (synthetic ? "synthetic (320x240 YUV420P)" : input_path) << "\n"
                      << "Filter Graph : " << filter_desc << "\n"
                      << "Input Frame  : " << in_width << "x" << in_height
                      << " (" << pix_fmt_name_safe(in_fmt) << ")\n"
                      << "Output Frame : " << out_width << "x" << out_height
                      << " (" << pix_fmt_name_safe(out_fmt) << ", linesize[0]=" << out_linesize0 << ")\n"
                      << "Frames       : in=" << frames_in << ", out=" << frames_out
                      << (pngs_saved > 0 ? (", pngs_saved=" + std::to_string(pngs_saved)) : "") << "\n"
                      << "Elapsed      : " << std::fixed << std::setprecision(2) << elapsed_ms << " ms\n";
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
