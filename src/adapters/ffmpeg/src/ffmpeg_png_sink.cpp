#include "mff/adapters/ffmpeg/ffmpeg_png_sink.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace mff::adapters::ffmpeg {

namespace {

AVPixelFormat to_png_pix_fmt(domain::PixelFormat fmt) {
    switch (fmt) {
        case domain::PixelFormat::RGB24:   return AV_PIX_FMT_RGB24;
        case domain::PixelFormat::RGBA32:  return AV_PIX_FMT_RGBA;
        case domain::PixelFormat::YUV420P:
            throw std::invalid_argument("FfmpegPngSink requires RGB24 or RGBA32 frames (not YUV420P)");
    }
    return AV_PIX_FMT_RGB24;
}

}  // namespace

FfmpegPngSink::FfmpegPngSink(std::filesystem::path output_dir)
    : output_dir_(std::move(output_dir)) {
    std::filesystem::create_directories(output_dir_);
}

bool FfmpegPngSink::on_frame(const domain::VideoFrame& frame) {
    const AVCodec* encoder = avcodec_find_encoder(AV_CODEC_ID_PNG);
    if (!encoder) {
        throw std::runtime_error("FFmpeg PNG encoder (AV_CODEC_ID_PNG) not available");
    }

    auto enc_ctx = make_codec_context(encoder);
    enc_ctx->width = frame.width;
    enc_ctx->height = frame.height;
    enc_ctx->pix_fmt = to_png_pix_fmt(frame.format);
    enc_ctx->time_base = AVRational{1, 25};
    check(avcodec_open2(enc_ctx.get(), encoder, nullptr), "avcodec_open2(png)");

    auto av_frame = make_frame();
    av_frame->width = frame.width;
    av_frame->height = frame.height;
    av_frame->format = enc_ctx->pix_fmt;
    av_frame->pts = static_cast<int64_t>(frame.frame_index);
    check(av_frame_get_buffer(av_frame.get(), 0), "av_frame_get_buffer");
    check(av_frame_make_writable(av_frame.get()), "av_frame_make_writable");

    const std::size_t row_bytes = static_cast<std::size_t>(frame.stride);
    for (int y = 0; y < frame.height; ++y) {
        const uint8_t* src_row = frame.data.data() + static_cast<std::size_t>(y) * row_bytes;
        uint8_t* dst_row = av_frame->data[0] + static_cast<std::size_t>(y) * static_cast<std::size_t>(av_frame->linesize[0]);
        std::memcpy(dst_row, src_row, row_bytes);
    }

    auto pkt = make_packet();
    check(avcodec_send_frame(enc_ctx.get(), av_frame.get()), "avcodec_send_frame(png)");
    check(avcodec_receive_packet(enc_ctx.get(), pkt.get()), "avcodec_receive_packet(png)");

    std::ostringstream name;
    name << (frame.is_keyframe ? "keyframe_" : "frame_")
         << std::setfill('0') << std::setw(4) << (frame.frame_index + 1)
         << "_" << std::fixed << std::setprecision(2) << frame.pts_sec << "s.png";

    const auto out_path = output_dir_ / name.str();
    std::ofstream ofs(out_path, std::ios::binary);
    if (!ofs) {
        throw std::runtime_error("Failed to open output PNG file: " + out_path.string());
    }
    ofs.write(reinterpret_cast<const char*>(pkt->data), pkt->size);
    if (!ofs) {
        throw std::runtime_error("Failed to write PNG data: " + out_path.string());
    }

    saved_files_.push_back(out_path);
    return true;
}

}  // namespace mff::adapters::ffmpeg
