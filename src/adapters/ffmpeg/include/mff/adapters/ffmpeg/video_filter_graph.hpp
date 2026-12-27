#pragma once

#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <string>

namespace mff::adapters::ffmpeg {

struct VideoFilterSpec {
    int src_width = 0;
    int src_height = 0;
    AVPixelFormat src_pix_fmt = AV_PIX_FMT_NONE;
    AVRational time_base{1, 30};
    AVRational pixel_aspect{1, 1};
    // Filter description passed to avfilter_graph_parse_ptr, e.g.:
    // "scale=160:120,format=rgb24" or "hflip,format=yuv420p"
    std::string filter_desc = "scale=160:120,format=rgb24";
};

// Reusable RAII wrapper around libavfilter AVFilterGraph for CPU video frames:
//   buffer (buffersrc) -> filter_desc -> buffersink
// Zero global mutable state; strong exception safety on configure().
class VideoFilterGraph {
public:
    VideoFilterGraph() = default;
    ~VideoFilterGraph() = default;

    VideoFilterGraph(const VideoFilterGraph&) = delete;
    VideoFilterGraph& operator=(const VideoFilterGraph&) = delete;
    VideoFilterGraph(VideoFilterGraph&&) noexcept = default;
    VideoFilterGraph& operator=(VideoFilterGraph&&) noexcept = default;

    void configure(const VideoFilterSpec& spec);
    void reset() noexcept;

    [[nodiscard]] bool is_configured() const noexcept { return graph_ != nullptr; }
    [[nodiscard]] const VideoFilterSpec& spec() const noexcept { return spec_; }
    [[nodiscard]] AVRational output_time_base() const noexcept;

    // Pass nullptr to flush EOF through stateful filters (e.g. fps, freezedetect, scdet).
    void push_frame(const AVFrame* frame);

    // Returns true if a filtered frame was written into out_frame; false on EAGAIN or EOF.
    [[nodiscard]] bool pull_frame(AVFrame& out_frame);

private:
    FilterGraphPtr graph_;
    AVFilterContext* buffersrc_ = nullptr;   // owned by graph_
    AVFilterContext* buffersink_ = nullptr;  // owned by graph_
    VideoFilterSpec spec_{};
};

}  // namespace mff::adapters::ffmpeg
