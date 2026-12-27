#include "mff/adapters/ffmpeg/ffmpeg_media_probe.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

extern "C" {
#include <libavutil/display.h>
}

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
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

std::string describe_field_order(AVFieldOrder order) {
    switch (order) {
        case AV_FIELD_PROGRESSIVE: return "progressive";
        case AV_FIELD_TT:          return "tt";
        case AV_FIELD_BB:          return "bb";
        case AV_FIELD_TB:          return "tb";
        case AV_FIELD_BT:          return "bt";
        default:                   return "unknown";
    }
}

std::string safe_cstr(const char* s, const char* fallback = "unknown") {
    return s ? std::string(s) : std::string(fallback);
}

double rational_fps(AVRational q) noexcept {
    if (q.num > 0 && q.den > 0) {
        return av_q2d(q);
    }
    return 0.0;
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
            const auto pix_fmt = static_cast<AVPixelFormat>(par->format);
            v.pixel_format = safe_cstr(av_get_pix_fmt_name(pix_fmt));
            if (const AVPixFmtDescriptor* desc = av_pix_fmt_desc_get(pix_fmt)) {
                if (desc->nb_components > 0 && desc->comp[0].depth > 0) {
                    v.bit_depth = desc->comp[0].depth;
                }
            }
            v.color_space = safe_cstr(av_color_space_name(par->color_space));
            v.color_range = safe_cstr(av_color_range_name(par->color_range));
            v.color_transfer = safe_cstr(av_color_transfer_name(par->color_trc));
            v.color_primaries = safe_cstr(av_color_primaries_name(par->color_primaries));
            v.profile = safe_cstr(avcodec_profile_name(par->codec_id, par->profile));
            v.level = par->level;
            v.field_order = describe_field_order(par->field_order);

            v.fps = rational_fps(av_guess_frame_rate(fmt_ctx.get(), stream, nullptr));
            v.r_fps = rational_fps(stream->r_frame_rate);
            v.avg_fps = rational_fps(stream->avg_frame_rate);
            if (v.r_fps > 0.0 && v.avg_fps > 0.0) {
                const double denom = std::max(v.r_fps, v.avg_fps);
                v.is_vfr = (std::abs(v.r_fps - v.avg_fps) / denom) > 0.02;
            }
            if (stream->start_time != AV_NOPTS_VALUE && stream->time_base.den > 0) {
                v.start_time_sec = static_cast<double>(stream->start_time) * av_q2d(stream->time_base);
            }

            if (par->coded_side_data && par->nb_coded_side_data > 0) {
                if (const AVPacketSideData* dm = av_packet_side_data_get(
                        par->coded_side_data, par->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX)) {
                    if (dm->data && dm->size >= 9 * sizeof(int32_t)) {
                        double rot = av_display_rotation_get(reinterpret_cast<const int32_t*>(dm->data));
                        if (std::isnan(rot) || std::abs(rot) < 1e-6) {
                            rot = 0.0;
                        }
                        v.rotation_deg = rot;
                    }
                }
                const bool has_mdm = av_packet_side_data_get(
                    par->coded_side_data, par->nb_coded_side_data,
                    AV_PKT_DATA_MASTERING_DISPLAY_METADATA) != nullptr;
                const bool has_cll = av_packet_side_data_get(
                    par->coded_side_data, par->nb_coded_side_data,
                    AV_PKT_DATA_CONTENT_LIGHT_LEVEL) != nullptr;
                v.has_hdr10_metadata = has_mdm || has_cll;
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
