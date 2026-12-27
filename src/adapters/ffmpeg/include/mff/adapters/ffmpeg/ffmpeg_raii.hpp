#pragma once

// Modern C++20 RAII wrappers for FFmpeg (libav* 6.1 / 7.x / 8.x)
// Zero deprecated APIs, automatic cleanup, C++-safe error formatting.

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/buffer.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/hwcontext.h>
#include <libavutil/imgutils.h>
#include <libavutil/pixdesc.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

namespace mff::adapters::ffmpeg {

// C++-safe replacement for FFmpeg's C99 av_err2str() macro
inline std::string error_string(int errnum) {
    std::array<char, AV_ERROR_MAX_STRING_SIZE> buf{};
    av_strerror(errnum, buf.data(), buf.size());
    return std::string(buf.data());
}

inline void check(int ret, const char* context) {
    if (ret < 0) {
        throw std::runtime_error(std::string(context) + ": " + error_string(ret));
    }
}

inline std::string describe_codec_id(AVCodecID codec_id) {
    const char* name = avcodec_get_name(codec_id);
    return std::string(name ? name : "unknown") +
           " (codec_id=" + std::to_string(static_cast<int>(codec_id)) + ")";
}

inline std::string describe_pix_fmt(AVPixelFormat pix_fmt) {
    const char* name = av_get_pix_fmt_name(pix_fmt);
    if (name) {
        return std::string(name);
    }
    return "unknown(" + std::to_string(static_cast<int>(pix_fmt)) + ")";
}

inline std::string sws_context_error_message(
    const char* label,
    int src_w,
    int src_h,
    AVPixelFormat src_fmt,
    int dst_w,
    int dst_h,
    AVPixelFormat dst_fmt) {
    return std::string(label) + " failed (" +
           std::to_string(src_w) + "x" + std::to_string(src_h) + " " + describe_pix_fmt(src_fmt) +
           " -> " +
           std::to_string(dst_w) + "x" + std::to_string(dst_h) + " " + describe_pix_fmt(dst_fmt) + ")";
}

struct FormatContextDeleter {
    void operator()(AVFormatContext* ctx) const noexcept {
        if (ctx) {
            avformat_close_input(&ctx);
        }
    }
};

struct CodecContextDeleter {
    void operator()(AVCodecContext* ctx) const noexcept {
        if (ctx) {
            avcodec_free_context(&ctx);
        }
    }
};

struct PacketDeleter {
    void operator()(AVPacket* pkt) const noexcept {
        if (pkt) {
            av_packet_free(&pkt);
        }
    }
};

struct FrameDeleter {
    void operator()(AVFrame* frame) const noexcept {
        if (frame) {
            av_frame_free(&frame);
        }
    }
};

struct SwsContextDeleter {
    void operator()(SwsContext* ctx) const noexcept {
        if (ctx) {
            sws_freeContext(ctx);
        }
    }
};

struct SwrContextDeleter {
    void operator()(SwrContext* ctx) const noexcept {
        if (ctx) {
            swr_free(&ctx);
        }
    }
};

struct BufferRefDeleter {
    void operator()(AVBufferRef* ref) const noexcept {
        if (ref) {
            av_buffer_unref(&ref);
        }
    }
};

struct FilterGraphDeleter {
    void operator()(AVFilterGraph* graph) const noexcept {
        if (graph) {
            avfilter_graph_free(&graph);
        }
    }
};

struct FilterInOutDeleter {
    void operator()(AVFilterInOut* io) const noexcept {
        if (io) {
            avfilter_inout_free(&io);
        }
    }
};

using FormatContextPtr = std::unique_ptr<AVFormatContext, FormatContextDeleter>;
using CodecContextPtr  = std::unique_ptr<AVCodecContext, CodecContextDeleter>;
using PacketPtr        = std::unique_ptr<AVPacket, PacketDeleter>;
using FramePtr         = std::unique_ptr<AVFrame, FrameDeleter>;
using SwsContextPtr    = std::unique_ptr<SwsContext, SwsContextDeleter>;
using SwrContextPtr    = std::unique_ptr<SwrContext, SwrContextDeleter>;
using BufferRefPtr     = std::unique_ptr<AVBufferRef, BufferRefDeleter>;
using FilterGraphPtr   = std::unique_ptr<AVFilterGraph, FilterGraphDeleter>;
using FilterInOutPtr   = std::unique_ptr<AVFilterInOut, FilterInOutDeleter>;

inline bool is_network_uri(const std::string& uri) noexcept {
    const auto pos = uri.find("://");
    if (pos == std::string::npos || pos == 0 || pos > 12) {
        return false;
    }
    std::string scheme = uri.substr(0, pos);
    for (char& ch : scheme) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return scheme == "http" || scheme == "https" || scheme == "rtsp" ||
           scheme == "rtmp" || scheme == "rtmps" || scheme == "tcp" ||
           scheme == "udp" || scheme == "rtp" || scheme == "srt" ||
           scheme == "mms" || scheme == "mmsh" || scheme == "ftp";
}

struct OpenTimeoutState {
    std::chrono::steady_clock::time_point deadline;
};

inline int open_timeout_interrupt_cb(void* opaque) noexcept {
    const auto* st = static_cast<const OpenTimeoutState*>(opaque);
    if (!st) return 0;
    return (std::chrono::steady_clock::now() >= st->deadline) ? 1 : 0;
}

inline FormatContextPtr open_input(
    const std::string& uri,
    AVDictionary** options = nullptr,
    int network_timeout_ms = 15000) {
    AVFormatContext* raw = avformat_alloc_context();
    if (!raw) {
        throw std::bad_alloc();
    }

    OpenTimeoutState timeout_state{};
    AVDictionary* local_opts = nullptr;
    AVDictionary** opts_to_use = options;
    const bool net = is_network_uri(uri);

    if (net && network_timeout_ms > 0) {
        timeout_state.deadline =
            std::chrono::steady_clock::now() + std::chrono::milliseconds(network_timeout_ms);
        raw->interrupt_callback.callback = &open_timeout_interrupt_cb;
        raw->interrupt_callback.opaque = &timeout_state;

        if (options && *options) {
            av_dict_copy(&local_opts, *options, 0);
        }
        const std::string timeout_us = std::to_string(static_cast<int64_t>(network_timeout_ms) * 1000LL);
        av_dict_set(&local_opts, "rw_timeout", timeout_us.c_str(), 0);
        av_dict_set(&local_opts, "timeout", timeout_us.c_str(), 0);
        opts_to_use = &local_opts;
    }

    const int open_ret = avformat_open_input(&raw, uri.c_str(), nullptr, opts_to_use);
    if (local_opts) {
        av_dict_free(&local_opts);
    }
    if (open_ret < 0) {
        // avformat_open_input frees raw on failure
        check(open_ret, "avformat_open_input");
    }

    FormatContextPtr ctx(raw);
    const int info_ret = avformat_find_stream_info(ctx.get(), nullptr);
    // Always detach stack-bound interrupt_callback before returning
    ctx->interrupt_callback.callback = nullptr;
    ctx->interrupt_callback.opaque = nullptr;
    check(info_ret, "avformat_find_stream_info");
    return ctx;
}

inline CodecContextPtr make_codec_context(const AVCodec* codec) {
    CodecContextPtr ctx(avcodec_alloc_context3(codec));
    if (!ctx) {
        throw std::bad_alloc();
    }
    return ctx;
}

inline PacketPtr make_packet() {
    PacketPtr pkt(av_packet_alloc());
    if (!pkt) {
        throw std::bad_alloc();
    }
    return pkt;
}

inline FramePtr make_frame() {
    FramePtr frame(av_frame_alloc());
    if (!frame) {
        throw std::bad_alloc();
    }
    return frame;
}

}  // namespace mff::adapters::ffmpeg
