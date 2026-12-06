#include "mff/adapters/ffmpeg/ffmpeg_media_probe.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <array>
#include <string>

namespace mff::adapters::ffmpeg {

namespace {

domain::MediaType to_media_type(AVMediaType av_type) noexcept {
    switch (av_type) {
        case AVMEDIA_TYPE_VIDEO:    return domain::MediaType::Video;
        case AVMEDIA_TYPE_AUDIO:    return domain::MediaType::Audio;
        case AVMEDIA_TYPE_SUBTITLE: return domain::MediaType::Subtitle;
        case AVMEDIA_TYPE_DATA:     return domain::MediaType::Data;
        default:                    return domain::MediaType::Unknown;
    }
}

std::string describe_channel_layout(const AVChannelLayout& layout) {
    std::array<char, 64> buf{};
    if (av_channel_layout_describe(&layout, buf.data(), buf.size()) >= 0) {
        return std::string(buf.data());
    }
    return std::to_string(layout.nb_channels) + "ch";
}

}  // namespace

domain::MediaInfo FfmpegMediaProbe::probe(const std::string& uri) {
    auto fmt_ctx = open_input(uri);

    domain::MediaInfo info;
    info.input_uri = uri;
    info.format_name = fmt_ctx->iformat->name ? fmt_ctx->iformat->name : "unknown";
    info.format_long_name = fmt_ctx->iformat->long_name ? fmt_ctx->iformat->long_name : info.format_name;
    if (fmt_ctx->duration != AV_NOPTS_VALUE && fmt_ctx->duration >= 0) {
        info.duration_sec = static_cast<double>(fmt_ctx->duration) / AV_TIME_BASE;
    }
    info.bitrate = fmt_ctx->bit_rate;

    if (fmt_ctx->metadata) {
        const AVDictionaryEntry* tag = nullptr;
        while ((tag = av_dict_get(fmt_ctx->metadata, "", tag, AV_DICT_IGNORE_SUFFIX)) != nullptr) {
            info.metadata.emplace_back(tag->key, tag->value);
        }
    }

    info.streams.reserve(fmt_ctx->nb_streams);
    for (unsigned int i = 0; i < fmt_ctx->nb_streams; ++i) {
        AVStream* stream = fmt_ctx->streams[i];
        const AVCodecParameters* par = stream->codecpar;

        domain::StreamInfo s;
        s.index = static_cast<int>(i);
        s.type = to_media_type(par->codec_type);
        const char* codec_name = avcodec_get_name(par->codec_id);
        s.codec_name = codec_name ? codec_name : "unknown";
        s.bitrate = par->bit_rate;

        if (par->codec_type == AVMEDIA_TYPE_VIDEO) {
            domain::VideoStreamInfo v;
            v.width = par->width;
            v.height = par->height;
            const char* pix_fmt = av_get_pix_fmt_name(static_cast<AVPixelFormat>(par->format));
            v.pixel_format = pix_fmt ? pix_fmt : "unknown";
            const AVRational fps = av_guess_frame_rate(fmt_ctx.get(), stream, nullptr);
            if (fps.num > 0 && fps.den > 0) {
                v.fps = av_q2d(fps);
            }
            s.video = std::move(v);
        } else if (par->codec_type == AVMEDIA_TYPE_AUDIO) {
            domain::AudioStreamInfo a;
            a.sample_rate = par->sample_rate;
            a.channels = par->ch_layout.nb_channels;
            a.channel_layout = describe_channel_layout(par->ch_layout);
            const char* sample_fmt = av_get_sample_fmt_name(static_cast<AVSampleFormat>(par->format));
            a.sample_format = sample_fmt ? sample_fmt : "unknown";
            s.audio = std::move(a);
        }

        info.streams.push_back(std::move(s));
    }

    return info;
}

}  // namespace mff::adapters::ffmpeg
