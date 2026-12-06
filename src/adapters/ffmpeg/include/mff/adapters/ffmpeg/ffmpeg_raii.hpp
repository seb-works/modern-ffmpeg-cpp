#pragma once

// Modern C++20 RAII wrappers for FFmpeg (libav* 6.1 / 7.x / 8.x)
// Zero deprecated APIs, automatic cleanup, C++-safe error formatting.

#include <array>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>

extern "C" {
#include <libavcodec/avcodec.h>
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

using FormatContextPtr = std::unique_ptr<AVFormatContext, FormatContextDeleter>;
using CodecContextPtr  = std::unique_ptr<AVCodecContext, CodecContextDeleter>;
using PacketPtr        = std::unique_ptr<AVPacket, PacketDeleter>;
using FramePtr         = std::unique_ptr<AVFrame, FrameDeleter>;
using SwsContextPtr    = std::unique_ptr<SwsContext, SwsContextDeleter>;
using SwrContextPtr    = std::unique_ptr<SwrContext, SwrContextDeleter>;
using BufferRefPtr     = std::unique_ptr<AVBufferRef, BufferRefDeleter>;

inline FormatContextPtr open_input(const std::string& uri, AVDictionary** options = nullptr) {
    AVFormatContext* raw = nullptr;
    check(avformat_open_input(&raw, uri.c_str(), nullptr, options), "avformat_open_input");
    FormatContextPtr ctx(raw);
    check(avformat_find_stream_info(ctx.get(), nullptr), "avformat_find_stream_info");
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
