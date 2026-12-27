#include "mff/adapters/ffmpeg/video_filter_graph.hpp"

#include <sstream>
#include <stdexcept>

namespace mff::adapters::ffmpeg {

void VideoFilterGraph::reset() noexcept {
    graph_.reset();
    buffersrc_ = nullptr;
    buffersink_ = nullptr;
    spec_ = {};
}

AVRational VideoFilterGraph::output_time_base() const noexcept {
    if (!buffersink_) return AVRational{1, 1};
    return av_buffersink_get_time_base(buffersink_);
}

void VideoFilterGraph::configure(const VideoFilterSpec& spec) {
    if (spec.src_width <= 0 || spec.src_height <= 0) {
        throw std::runtime_error(
            "VideoFilterGraph: invalid source dimensions (" +
            std::to_string(spec.src_width) + "x" + std::to_string(spec.src_height) + ")");
    }
    if (spec.src_pix_fmt == AV_PIX_FMT_NONE) {
        throw std::runtime_error("VideoFilterGraph: src_pix_fmt is AV_PIX_FMT_NONE");
    }
    const AVPixFmtDescriptor* pix_desc = av_pix_fmt_desc_get(spec.src_pix_fmt);
    if (!pix_desc) {
        throw std::runtime_error(
            "VideoFilterGraph: unknown src_pix_fmt (" +
            std::to_string(static_cast<int>(spec.src_pix_fmt)) + ")");
    }
    if ((pix_desc->flags & AV_PIX_FMT_FLAG_HWACCEL) != 0) {
        throw std::runtime_error(
            std::string("VideoFilterGraph: hardware pixel format '") +
            (pix_desc->name ? pix_desc->name : "unknown") +
            "' cannot enter CPU buffer source directly; call av_hwframe_transfer_data() first.");
    }
    if (spec.time_base.num <= 0 || spec.time_base.den <= 0) {
        throw std::runtime_error("VideoFilterGraph: invalid time_base");
    }

    FilterGraphPtr new_graph(avfilter_graph_alloc());
    if (!new_graph) {
        throw std::runtime_error("VideoFilterGraph: avfilter_graph_alloc failed");
    }

    const AVFilter* buffersrc_filter = avfilter_get_by_name("buffer");
    const AVFilter* buffersink_filter = avfilter_get_by_name("buffersink");
    if (!buffersrc_filter || !buffersink_filter) {
        throw std::runtime_error(
            "VideoFilterGraph: libavfilter buffer/buffersink not available in this FFmpeg build");
    }

    const AVRational sar = (spec.pixel_aspect.num > 0 && spec.pixel_aspect.den > 0)
                               ? spec.pixel_aspect
                               : AVRational{1, 1};

    std::ostringstream args;
    args << "video_size=" << spec.src_width << "x" << spec.src_height
         << ":pix_fmt=" << static_cast<int>(spec.src_pix_fmt)
         << ":time_base=" << spec.time_base.num << "/" << spec.time_base.den
         << ":pixel_aspect=" << sar.num << "/" << sar.den;

    AVFilterContext* src_ctx = nullptr;
    const std::string src_ctx_err = "VideoFilterGraph: create buffer source (" + args.str() + ")";
    check(avfilter_graph_create_filter(
              &src_ctx, buffersrc_filter, "in", args.str().c_str(), nullptr, new_graph.get()),
          src_ctx_err.c_str());

    AVFilterContext* sink_ctx = nullptr;
    check(avfilter_graph_create_filter(
              &sink_ctx, buffersink_filter, "out", nullptr, nullptr, new_graph.get()),
          "VideoFilterGraph: create buffersink");

    FilterInOutPtr outputs(avfilter_inout_alloc());
    FilterInOutPtr inputs(avfilter_inout_alloc());
    if (!outputs || !inputs) {
        throw std::runtime_error("VideoFilterGraph: avfilter_inout_alloc failed");
    }

    outputs->name = av_strdup("in");
    outputs->filter_ctx = src_ctx;
    outputs->pad_idx = 0;
    outputs->next = nullptr;

    inputs->name = av_strdup("out");
    inputs->filter_ctx = sink_ctx;
    inputs->pad_idx = 0;
    inputs->next = nullptr;

    if (!outputs->name || !inputs->name) {
        throw std::runtime_error("VideoFilterGraph: av_strdup failed");
    }

    const std::string expr = spec.filter_desc.empty() ? "null" : spec.filter_desc;
    AVFilterInOut* raw_inputs = inputs.release();
    AVFilterInOut* raw_outputs = outputs.release();
    const int parse_ret = avfilter_graph_parse_ptr(
        new_graph.get(), expr.c_str(), &raw_inputs, &raw_outputs, nullptr);
    inputs.reset(raw_inputs);
    outputs.reset(raw_outputs);
    const std::string parse_err = "VideoFilterGraph: avfilter_graph_parse_ptr('" + expr + "')";
    check(parse_ret, parse_err.c_str());

    check(avfilter_graph_config(new_graph.get(), nullptr),
          "VideoFilterGraph: avfilter_graph_config");

    // Strong exception safety: commit only after full validation & configuration succeed.
    graph_ = std::move(new_graph);
    buffersrc_ = src_ctx;
    buffersink_ = sink_ctx;
    spec_ = spec;
}

void VideoFilterGraph::push_frame(const AVFrame* frame) {
    if (!buffersrc_) {
        throw std::runtime_error("VideoFilterGraph::push_frame called before configure()");
    }
    check(av_buffersrc_add_frame_flags(
              buffersrc_, const_cast<AVFrame*>(frame), AV_BUFFERSRC_FLAG_KEEP_REF),
          frame ? "VideoFilterGraph: av_buffersrc_add_frame_flags"
                : "VideoFilterGraph: av_buffersrc_add_frame_flags (EOF flush)");
}

bool VideoFilterGraph::pull_frame(AVFrame& out_frame) {
    if (!buffersink_) {
        throw std::runtime_error("VideoFilterGraph::pull_frame called before configure()");
    }
    av_frame_unref(&out_frame);
    const int ret = av_buffersink_get_frame(buffersink_, &out_frame);
    if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
        return false;
    }
    check(ret, "VideoFilterGraph: av_buffersink_get_frame");
    return true;
}

}  // namespace mff::adapters::ffmpeg
