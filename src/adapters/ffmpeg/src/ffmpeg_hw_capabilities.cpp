#include "mff/adapters/ffmpeg/ffmpeg_hw_capabilities.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_raii.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <string>
#include <vector>

namespace mff::adapters::ffmpeg {

namespace {

std::string to_lower_copy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

AVCodecID parse_codec_id(const std::string& name) {
    const std::string lower = to_lower_copy(name);
    if (lower == "h264" || lower == "avc")   return AV_CODEC_ID_H264;
    if (lower == "hevc" || lower == "h265")  return AV_CODEC_ID_HEVC;
    if (lower == "av1")                      return AV_CODEC_ID_AV1;
    if (lower == "vp9")                      return AV_CODEC_ID_VP9;
    if (lower == "mpeg4")                    return AV_CODEC_ID_MPEG4;
    if (const AVCodec* dec = avcodec_find_decoder_by_name(lower.c_str())) {
        return dec->id;
    }
    return AV_CODEC_ID_NONE;
}

CodecHwSupport inspect_single_codec(const std::string& label, AVCodecID codec_id) {
    CodecHwSupport out;
    out.codec_name = label;

    if (const AVCodec* dec = avcodec_find_decoder(codec_id)) {
        out.decoder_name = dec->name ? dec->name : label;
        std::set<std::string> seen;
        for (int i = 0;; ++i) {
            const AVCodecHWConfig* cfg = avcodec_get_hw_config(dec, i);
            if (!cfg) break;
            if ((cfg->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) == 0) continue;
            if (const char* tname = av_hwdevice_get_type_name(cfg->device_type)) {
                if (seen.insert(tname).second) {
                    out.decoder_hw_backends.emplace_back(tname);
                }
            }
        }
    }

    // Enumerate HW-related encoders for this codec ID
    void* iter = nullptr;
    std::set<std::string> enc_seen;
    while (const AVCodec* c = av_codec_iterate(&iter)) {
        if (!av_codec_is_encoder(c) || c->id != codec_id || !c->name) continue;
        const std::string n = c->name;
        const bool is_hw =
            n.find("nvenc") != std::string::npos ||
            n.find("vaapi") != std::string::npos ||
            n.find("videotoolbox") != std::string::npos ||
            n.find("qsv") != std::string::npos ||
            n.find("amf") != std::string::npos ||
            n.find("mf") != std::string::npos ||
            n.find("vulkan") != std::string::npos;
        if (is_hw && enc_seen.insert(n).second) {
            out.hw_encoders.push_back(n);
        }
    }
    return out;
}

}  // namespace

HwCapabilitiesReport inspect_hw_capabilities(const std::string& codec_filter) {
    HwCapabilitiesReport report;

    AVHWDeviceType type = AV_HWDEVICE_TYPE_NONE;
    while ((type = av_hwdevice_iterate_types(type)) != AV_HWDEVICE_TYPE_NONE) {
        if (const char* name = av_hwdevice_get_type_name(type)) {
            report.compiled_hw_device_types.emplace_back(name);
        }
    }

    if (!codec_filter.empty()) {
        const AVCodecID cid = parse_codec_id(codec_filter);
        if (cid != AV_CODEC_ID_NONE) {
            report.codecs.push_back(inspect_single_codec(to_lower_copy(codec_filter), cid));
        }
        return report;
    }

    report.codecs.push_back(inspect_single_codec("h264", AV_CODEC_ID_H264));
    report.codecs.push_back(inspect_single_codec("hevc", AV_CODEC_ID_HEVC));
    report.codecs.push_back(inspect_single_codec("av1", AV_CODEC_ID_AV1));
    report.codecs.push_back(inspect_single_codec("vp9", AV_CODEC_ID_VP9));
    return report;
}

}  // namespace mff::adapters::ffmpeg
