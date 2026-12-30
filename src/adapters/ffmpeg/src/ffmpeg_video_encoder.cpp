#include "mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp"

#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"
#include "mff/adapters/ffmpeg/software_scaler.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace mff::adapters::ffmpeg {

namespace {

struct OutputFormatContextDeleter {
    void operator()(AVFormatContext* ctx) const noexcept {
        if (!ctx) return;
        if (ctx->oformat && !(ctx->oformat->flags & AVFMT_NOFILE) && ctx->pb) {
            avio_closep(&ctx->pb);
        }
        avformat_free_context(ctx);
    }
};
using OutputFormatContextPtr = std::unique_ptr<AVFormatContext, OutputFormatContextDeleter>;

struct EncoderOpenResult {
    CodecContextPtr codec_ctx;
    BufferRefPtr hw_device_ctx;
    BufferRefPtr hw_frames_ctx;
    std::string encoder_name;
    bool used_hw = false;
    bool fell_back_to_sw = false;
    bool needs_hw_frame_upload = false;
    AVPixelFormat sw_input_fmt = AV_PIX_FMT_YUV420P;
    std::vector<domain::HwInitAttempt> hw_attempts;
};

std::vector<std::pair<std::string, std::string>> hw_encoder_candidates(const std::string& hw_encoder) {
    if (hw_encoder == "none" || hw_encoder == "sw" || hw_encoder.empty()) {
        return {};
    }
    if (hw_encoder == "nvenc") {
        return { {"nvenc", "h264_nvenc"} };
    }
    if (hw_encoder == "vaapi") {
        return { {"vaapi", "h264_vaapi"} };
    }
    if (hw_encoder == "videotoolbox") {
        return { {"videotoolbox", "h264_videotoolbox"} };
    }
    // "auto": platform-ordered probe
#if defined(_WIN32)
    return { {"nvenc", "h264_nvenc"}, {"qsv", "h264_qsv"}, {"amf", "h264_amf"} };
#elif defined(__APPLE__)
    return { {"videotoolbox", "h264_videotoolbox"} };
#else
    return { {"vaapi", "h264_vaapi"}, {"nvenc", "h264_nvenc"} };
#endif
}

const AVCodec* find_sw_encoder(const std::string& codec_pref) {
    if (codec_pref == "h264") {
        for (const char* name : {"libopenh264", "libx264", "mpeg4"}) {
            if (const AVCodec* c = avcodec_find_encoder_by_name(name)) return c;
        }
    }
    if (codec_pref == "mpeg4" || codec_pref == "auto" || codec_pref.empty()) {
        if (const AVCodec* c = avcodec_find_encoder(AV_CODEC_ID_MPEG4)) return c;
    }
    if (const AVCodec* c = avcodec_find_encoder_by_name(codec_pref.c_str())) {
        return c;
    }
    return avcodec_find_encoder(AV_CODEC_ID_MPEG4);
}

void configure_common_codec_params(AVCodecContext* ctx,
                                   const EncodeMuxOptions& opts,
                                   bool global_header,
                                   AVPixelFormat pix_fmt) {
    ctx->width = opts.width;
    ctx->height = opts.height;
    ctx->time_base = AVRational{1, opts.fps};
    ctx->framerate = AVRational{opts.fps, 1};
    ctx->bit_rate = opts.bitrate_bps;
    ctx->gop_size = opts.gop_size;
    ctx->max_b_frames = opts.max_b_frames;
    ctx->pix_fmt = pix_fmt;
    if (opts.tag_bt709) {
        ctx->colorspace = AVCOL_SPC_BT709;
        ctx->color_primaries = AVCOL_PRI_BT709;
        ctx->color_trc = AVCOL_TRC_BT709;
        ctx->color_range = AVCOL_RANGE_MPEG;
    }
    if (global_header) {
        ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
}

EncoderOpenResult open_video_encoder(const EncodeMuxOptions& opts, bool global_header) {
    EncoderOpenResult res;
    const auto hw_list = hw_encoder_candidates(opts.hw_encoder);
    const bool want_hw = !hw_list.empty();

    for (const auto& [backend, enc_name] : hw_list) {
        const AVCodec* enc = avcodec_find_encoder_by_name(enc_name.c_str());
        if (!enc) {
            res.hw_attempts.push_back(domain::HwInitAttempt{
                backend, "find_encoder", AVERROR_ENCODER_NOT_FOUND,
                "Encoder '" + enc_name + "' not compiled into this FFmpeg build"});
            continue;
        }

        if (backend == "vaapi") {
            AVBufferRef* raw_dev = nullptr;
            const char* dev_arg = opts.hw_device.empty() ? nullptr : opts.hw_device.c_str();
            const int dev_ret = av_hwdevice_ctx_create(&raw_dev, AV_HWDEVICE_TYPE_VAAPI, dev_arg, nullptr, 0);
            if (dev_ret < 0) {
                res.hw_attempts.push_back(domain::HwInitAttempt{
                    backend, "hwdevice_ctx_create", dev_ret, error_string(dev_ret)});
                continue;
            }
            BufferRefPtr dev_ctx(raw_dev);
            BufferRefPtr frames_ref(av_hwframe_ctx_alloc(dev_ctx.get()));
            if (!frames_ref) {
                res.hw_attempts.push_back(domain::HwInitAttempt{
                    backend, "hwframe_ctx_alloc", AVERROR(ENOMEM), "av_hwframe_ctx_alloc failed"});
                continue;
            }
            auto* fc = reinterpret_cast<AVHWFramesContext*>(frames_ref->data);
            fc->format = AV_PIX_FMT_VAAPI;
            fc->sw_format = AV_PIX_FMT_NV12;
            fc->width = opts.width;
            fc->height = opts.height;
            fc->initial_pool_size = 8;
            const int finit = av_hwframe_ctx_init(frames_ref.get());
            if (finit < 0) {
                res.hw_attempts.push_back(domain::HwInitAttempt{
                    backend, "hwframe_ctx_init", finit, error_string(finit)});
                continue;
            }
            auto ctx = make_codec_context(enc);
            configure_common_codec_params(ctx.get(), opts, global_header, AV_PIX_FMT_VAAPI);
            ctx->hw_frames_ctx = av_buffer_ref(frames_ref.get());
            const int open_ret = avcodec_open2(ctx.get(), enc, nullptr);
            if (open_ret < 0) {
                res.hw_attempts.push_back(domain::HwInitAttempt{
                    backend, "avcodec_open2", open_ret, error_string(open_ret)});
                continue;
            }
            res.codec_ctx = std::move(ctx);
            res.hw_device_ctx = std::move(dev_ctx);
            res.hw_frames_ctx = std::move(frames_ref);
            res.encoder_name = enc_name;
            res.used_hw = true;
            res.needs_hw_frame_upload = true;
            res.sw_input_fmt = AV_PIX_FMT_NV12;
            return res;
        } else {
            auto ctx = make_codec_context(enc);
            configure_common_codec_params(ctx.get(), opts, global_header, AV_PIX_FMT_NV12);
            const int open_ret = avcodec_open2(ctx.get(), enc, nullptr);
            if (open_ret < 0) {
                // Retry once with YUV420P if NV12 wasn't accepted
                ctx = make_codec_context(enc);
                configure_common_codec_params(ctx.get(), opts, global_header, AV_PIX_FMT_YUV420P);
                const int open_ret2 = avcodec_open2(ctx.get(), enc, nullptr);
                if (open_ret2 < 0) {
                    res.hw_attempts.push_back(domain::HwInitAttempt{
                        backend, "avcodec_open2", open_ret2, error_string(open_ret2)});
                    continue;
                }
                res.sw_input_fmt = AV_PIX_FMT_YUV420P;
            } else {
                res.sw_input_fmt = AV_PIX_FMT_NV12;
            }
            res.codec_ctx = std::move(ctx);
            res.encoder_name = enc_name;
            res.used_hw = true;
            return res;
        }
    }

    if (want_hw) {
        res.fell_back_to_sw = true;
    }

    const AVCodec* sw_enc = find_sw_encoder(opts.codec);
    if (!sw_enc) {
        throw std::runtime_error("No software video encoder found for codec: " + opts.codec);
    }
    auto ctx = make_codec_context(sw_enc);
    configure_common_codec_params(ctx.get(), opts, global_header, AV_PIX_FMT_YUV420P);
    check(avcodec_open2(ctx.get(), sw_enc, nullptr), "FfmpegVideoMuxEncoder: avcodec_open2(SW)");
    res.codec_ctx = std::move(ctx);
    res.encoder_name = sw_enc->name ? sw_enc->name : "sw";
    res.used_hw = false;
    res.sw_input_fmt = AV_PIX_FMT_YUV420P;
    return res;
}

FramePtr make_synthetic_bar_frame(int width, int height, int index, bool tag_bt709) {
    auto frame = make_frame();
    frame->width = width;
    frame->height = height;
    frame->format = AV_PIX_FMT_YUV420P;
    frame->pts = index;
    if (tag_bt709) {
        frame->colorspace = AVCOL_SPC_BT709;
        frame->color_primaries = AVCOL_PRI_BT709;
        frame->color_trc = AVCOL_TRC_BT709;
        frame->color_range = AVCOL_RANGE_MPEG;
    }
    check(av_frame_get_buffer(frame.get(), 32), "encode_synthetic av_frame_get_buffer");
    check(av_frame_make_writable(frame.get()), "encode_synthetic av_frame_make_writable");

    constexpr std::array<std::array<uint8_t, 3>, 4> kBars = {{
        { 235, 128, 128 },
        { 173,  42,  26 },
        {  63, 102, 240 },
        {  32, 240, 118 }
    }};
    const int shift = (index * 8) % std::max(1, width);
    for (int y = 0; y < height; ++y) {
        uint8_t* row = frame->data[0] + y * frame->linesize[0];
        for (int x = 0; x < width; ++x) {
            row[x] = kBars[static_cast<std::size_t>((((x + shift) % width) * 4) / width)][0];
        }
    }
    for (int y = 0; y < height / 2; ++y) {
        uint8_t* ur = frame->data[1] + y * frame->linesize[1];
        uint8_t* vr = frame->data[2] + y * frame->linesize[2];
        for (int x = 0; x < width / 2; ++x) {
            const auto b = static_cast<std::size_t>(((((x * 2) + shift) % width) * 4) / width);
            ur[x] = kBars[b][1];
            vr[x] = kBars[b][2];
        }
    }
    return frame;
}

void validate_encode_opts(const EncodeMuxOptions& opts) {
    if (opts.output_path.empty()) {
        throw std::invalid_argument("EncodeMuxOptions: output_path is empty");
    }
    if (opts.width <= 0 || opts.height <= 0 || (opts.width % 2) != 0 || (opts.height % 2) != 0) {
        throw std::invalid_argument("EncodeMuxOptions: width and height must be positive even integers");
    }
    if (opts.fps <= 0 || opts.frame_count <= 0 || opts.bitrate_bps <= 0 || opts.gop_size <= 0) {
        throw std::invalid_argument("EncodeMuxOptions: fps, frame_count, bitrate_bps, and gop_size must be > 0");
    }
}

void drain_encoded_packets(AVCodecContext* enc_ctx,
                           AVFormatContext* out_fmt,
                           AVStream* out_stream,
                           AVPacket* pkt,
                           int& packets_written) {
    while (true) {
        const int r = avcodec_receive_packet(enc_ctx, pkt);
        if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
            break;
        }
        check(r, "FfmpegVideoMuxEncoder: avcodec_receive_packet");
        // Rescale exact integer timestamps from encoder time_base to muxer stream time_base
        av_packet_rescale_ts(pkt, enc_ctx->time_base, out_stream->time_base);
        pkt->stream_index = out_stream->index;
        check(av_interleaved_write_frame(out_fmt, pkt), "FfmpegVideoMuxEncoder: av_interleaved_write_frame");
        av_packet_unref(pkt);
        ++packets_written;
    }
}

void send_cpu_frame_to_encoder(const AVFrame& src_cpu,
                               EncoderOpenResult& enc,
                               SoftwareScaler& scaler,
                               AVFrame& converted_sw,
                               AVFrame& hw_upload_frame,
                               AVFormatContext* out_fmt,
                               AVStream* out_stream,
                               AVPacket* pkt,
                               int64_t pts_index,
                               int& packets_written) {
    const AVFrame* sw_ready = &src_cpu;
    if (src_cpu.width != enc.codec_ctx->width ||
        src_cpu.height != enc.codec_ctx->height ||
        static_cast<AVPixelFormat>(src_cpu.format) != enc.sw_input_fmt) {
        scaler.scale_frame(
            src_cpu, converted_sw,
            enc.codec_ctx->width, enc.codec_ctx->height,
            enc.sw_input_fmt, SWS_BILINEAR);
        converted_sw.pts = pts_index;
        sw_ready = &converted_sw;
    }

    if (enc.needs_hw_frame_upload) {
        av_frame_unref(&hw_upload_frame);
        check(av_hwframe_get_buffer(enc.codec_ctx->hw_frames_ctx, &hw_upload_frame, 0),
              "FfmpegVideoMuxEncoder: av_hwframe_get_buffer");
        check(av_hwframe_transfer_data(&hw_upload_frame, sw_ready, 0),
              "FfmpegVideoMuxEncoder: av_hwframe_transfer_data(upload)");
        hw_upload_frame.pts = pts_index;
        check(avcodec_send_frame(enc.codec_ctx.get(), &hw_upload_frame),
              "FfmpegVideoMuxEncoder: avcodec_send_frame(HW)");
    } else {
        check(avcodec_send_frame(enc.codec_ctx.get(), sw_ready),
              "FfmpegVideoMuxEncoder: avcodec_send_frame");
    }
    drain_encoded_packets(enc.codec_ctx.get(), out_fmt, out_stream, pkt, packets_written);
}

}  // namespace

EncodeMuxReport FfmpegVideoMuxEncoder::encode_synthetic(const EncodeMuxOptions& opts) const {
    validate_encode_opts(opts);
    const auto t0 = std::chrono::steady_clock::now();

    if (const auto parent = std::filesystem::path(opts.output_path).parent_path(); !parent.empty()) {
        std::filesystem::create_directories(parent);
    }

    AVFormatContext* raw_out = nullptr;
    check(avformat_alloc_output_context2(&raw_out, nullptr, nullptr, opts.output_path.c_str()),
          "FfmpegVideoMuxEncoder: avformat_alloc_output_context2");
    OutputFormatContextPtr out_fmt(raw_out);

    const bool global_header = (out_fmt->oformat->flags & AVFMT_GLOBALHEADER) != 0;
    auto enc = open_video_encoder(opts, global_header);

    AVStream* out_stream = avformat_new_stream(out_fmt.get(), nullptr);
    if (!out_stream) throw std::runtime_error("FfmpegVideoMuxEncoder: avformat_new_stream failed");
    out_stream->time_base = enc.codec_ctx->time_base;
    check(avcodec_parameters_from_context(out_stream->codecpar, enc.codec_ctx.get()),
          "FfmpegVideoMuxEncoder: avcodec_parameters_from_context");

    if (!(out_fmt->oformat->flags & AVFMT_NOFILE)) {
        check(avio_open(&out_fmt->pb, opts.output_path.c_str(), AVIO_FLAG_WRITE),
              "FfmpegVideoMuxEncoder: avio_open");
    }
    check(avformat_write_header(out_fmt.get(), nullptr), "FfmpegVideoMuxEncoder: avformat_write_header");

    SoftwareScaler scaler;
    auto converted_sw = make_frame();
    auto hw_upload = make_frame();
    auto pkt = make_packet();
    int packets_written = 0;

    for (int i = 0; i < opts.frame_count; ++i) {
        auto frame = make_synthetic_bar_frame(opts.width, opts.height, i, opts.tag_bt709);
        send_cpu_frame_to_encoder(
            *frame, enc, scaler, *converted_sw, *hw_upload,
            out_fmt.get(), out_stream, pkt.get(), i, packets_written);
    }

    // Flush encoder at EOF before writing container trailer
    check(avcodec_send_frame(enc.codec_ctx.get(), nullptr), "FfmpegVideoMuxEncoder: avcodec_send_frame(flush)");
    drain_encoded_packets(enc.codec_ctx.get(), out_fmt.get(), out_stream, pkt.get(), packets_written);
    check(av_write_trailer(out_fmt.get()), "FfmpegVideoMuxEncoder: av_write_trailer");

    const domain::Rational codec_tb{enc.codec_ctx->time_base.num, enc.codec_ctx->time_base.den};
    const domain::Rational stream_tb{out_stream->time_base.num, out_stream->time_base.den};
    const std::string container_name = (out_fmt->oformat && out_fmt->oformat->name) ? out_fmt->oformat->name : "unknown";
    out_fmt.reset();  // close file before querying file_size

    const double elapsed_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

    EncodeMuxReport rep;
    rep.output_path = opts.output_path;
    rep.container_format = container_name;
    rep.encoder_name = enc.encoder_name;
    rep.used_hw_encoder = enc.used_hw;
    rep.fell_back_to_sw = enc.fell_back_to_sw;
    rep.hw_attempts = std::move(enc.hw_attempts);
    rep.width = opts.width;
    rep.height = opts.height;
    rep.fps = opts.fps;
    rep.bitrate_bps = opts.bitrate_bps;
    rep.gop_size = opts.gop_size;
    rep.frames_encoded = opts.frame_count;
    rep.packets_written = packets_written;
    std::error_code ec;
    rep.output_bytes = std::filesystem::file_size(opts.output_path, ec);
    rep.duration_sec = static_cast<double>(opts.frame_count) / static_cast<double>(opts.fps);
    rep.elapsed_ms = elapsed_ms;
    rep.encode_fps = (elapsed_ms > 0.0) ? (static_cast<double>(opts.frame_count) / (elapsed_ms / 1000.0)) : 0.0;
    rep.codec_time_base = codec_tb;
    rep.stream_time_base = stream_tb;
    return rep;
}

EncodeMuxReport FfmpegVideoMuxEncoder::transcode_video(
    const std::string& input_uri,
    const EncodeMuxOptions& opts) const {
    validate_encode_opts(opts);
    const auto t0 = std::chrono::steady_clock::now();

    auto in_fmt = open_input(input_uri);
    const int v_idx = av_find_best_stream(in_fmt.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (v_idx < 0) throw std::runtime_error("No video stream found in: " + input_uri);
    AVStream* in_stream = in_fmt->streams[v_idx];
    const AVCodec* dec = avcodec_find_decoder(in_stream->codecpar->codec_id);
    if (!dec) throw std::runtime_error("Unsupported input video codec");
    auto dec_ctx = make_codec_context(dec);
    check(avcodec_parameters_to_context(dec_ctx.get(), in_stream->codecpar), "transcode parameters_to_context");
    check(avcodec_open2(dec_ctx.get(), dec, nullptr), "transcode avcodec_open2");

    if (const auto parent = std::filesystem::path(opts.output_path).parent_path(); !parent.empty()) {
        std::filesystem::create_directories(parent);
    }
    AVFormatContext* raw_out = nullptr;
    check(avformat_alloc_output_context2(&raw_out, nullptr, nullptr, opts.output_path.c_str()),
          "transcode avformat_alloc_output_context2");
    OutputFormatContextPtr out_fmt(raw_out);

    const bool global_header = (out_fmt->oformat->flags & AVFMT_GLOBALHEADER) != 0;
    auto enc = open_video_encoder(opts, global_header);

    AVStream* out_stream = avformat_new_stream(out_fmt.get(), nullptr);
    if (!out_stream) throw std::runtime_error("transcode avformat_new_stream failed");
    out_stream->time_base = enc.codec_ctx->time_base;
    check(avcodec_parameters_from_context(out_stream->codecpar, enc.codec_ctx.get()),
          "transcode avcodec_parameters_from_context");
    if (!(out_fmt->oformat->flags & AVFMT_NOFILE)) {
        check(avio_open(&out_fmt->pb, opts.output_path.c_str(), AVIO_FLAG_WRITE), "transcode avio_open");
    }
    check(avformat_write_header(out_fmt.get(), nullptr), "transcode avformat_write_header");

    SoftwareScaler scaler;
    auto in_pkt = make_packet();
    auto out_pkt = make_packet();
    auto raw_frame = make_frame();
    auto converted_sw = make_frame();
    auto hw_upload = make_frame();

    int frames_encoded = 0;
    int packets_written = 0;

    auto drain_decoded = [&]() {
        while (frames_encoded < opts.frame_count) {
            const int r = avcodec_receive_frame(dec_ctx.get(), raw_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
            check(r, "transcode receive_frame");
            send_cpu_frame_to_encoder(
                *raw_frame, enc, scaler, *converted_sw, *hw_upload,
                out_fmt.get(), out_stream, out_pkt.get(), frames_encoded, packets_written);
            ++frames_encoded;
            av_frame_unref(raw_frame.get());
        }
    };

    while (frames_encoded < opts.frame_count && av_read_frame(in_fmt.get(), in_pkt.get()) >= 0) {
        if (in_pkt->stream_index == v_idx) {
            check(avcodec_send_packet(dec_ctx.get(), in_pkt.get()), "transcode send_packet");
            drain_decoded();
        }
        av_packet_unref(in_pkt.get());
    }
    if (frames_encoded < opts.frame_count) {
        avcodec_send_packet(dec_ctx.get(), nullptr);
        drain_decoded();
    }

    check(avcodec_send_frame(enc.codec_ctx.get(), nullptr), "transcode avcodec_send_frame(flush)");
    drain_encoded_packets(enc.codec_ctx.get(), out_fmt.get(), out_stream, out_pkt.get(), packets_written);
    check(av_write_trailer(out_fmt.get()), "transcode av_write_trailer");

    const domain::Rational codec_tb{enc.codec_ctx->time_base.num, enc.codec_ctx->time_base.den};
    const domain::Rational stream_tb{out_stream->time_base.num, out_stream->time_base.den};
    const std::string container_name = (out_fmt->oformat && out_fmt->oformat->name) ? out_fmt->oformat->name : "unknown";
    out_fmt.reset();

    const double elapsed_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

    EncodeMuxReport rep;
    rep.output_path = opts.output_path;
    rep.container_format = container_name;
    rep.encoder_name = enc.encoder_name;
    rep.used_hw_encoder = enc.used_hw;
    rep.fell_back_to_sw = enc.fell_back_to_sw;
    rep.hw_attempts = std::move(enc.hw_attempts);
    rep.width = opts.width;
    rep.height = opts.height;
    rep.fps = opts.fps;
    rep.bitrate_bps = opts.bitrate_bps;
    rep.gop_size = opts.gop_size;
    rep.frames_encoded = frames_encoded;
    rep.packets_written = packets_written;
    std::error_code ec;
    rep.output_bytes = std::filesystem::file_size(opts.output_path, ec);
    rep.duration_sec = static_cast<double>(frames_encoded) / static_cast<double>(opts.fps);
    rep.elapsed_ms = elapsed_ms;
    rep.encode_fps = (elapsed_ms > 0.0) ? (static_cast<double>(frames_encoded) / (elapsed_ms / 1000.0)) : 0.0;
    rep.codec_time_base = codec_tb;
    rep.stream_time_base = stream_tb;
    return rep;
}

EncodeCompareReport FfmpegVideoMuxEncoder::compare_sw_vs_hw(
    const EncodeMuxOptions& base_opts,
    const std::string& sw_output_path,
    const std::string& hw_output_path) const {
    EncodeMuxOptions sw_opts = base_opts;
    sw_opts.output_path = sw_output_path;
    sw_opts.hw_encoder = "none";

    EncodeMuxOptions hw_opts = base_opts;
    hw_opts.output_path = hw_output_path;
    if (hw_opts.hw_encoder == "none" || hw_opts.hw_encoder.empty()) {
        hw_opts.hw_encoder = "auto";
    }

    EncodeCompareReport cmp;
    cmp.sw = encode_synthetic(sw_opts);
    cmp.hw = encode_synthetic(hw_opts);
    if (cmp.hw.elapsed_ms > 0.0) {
        cmp.hw_vs_sw_speedup = cmp.sw.elapsed_ms / cmp.hw.elapsed_ms;
    }
    return cmp;
}

}  // namespace mff::adapters::ffmpeg
