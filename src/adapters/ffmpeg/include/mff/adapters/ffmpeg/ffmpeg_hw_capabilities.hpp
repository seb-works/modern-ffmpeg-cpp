#pragma once

#include <string>
#include <vector>

namespace mff::adapters::ffmpeg {

struct CodecHwSupport {
    std::string codec_name;
    std::string decoder_name;
    std::vector<std::string> decoder_hw_backends;
    std::vector<std::string> hw_encoders;
};

struct HwCapabilitiesReport {
    std::vector<std::string> compiled_hw_device_types;
    std::vector<CodecHwSupport> codecs;
};

// Enumerates FFmpeg's compiled hardware device types and per-codec HW decoder/encoder support.
// Passing empty codec_filter inspects standard codecs: h264, hevc, av1, vp9.
HwCapabilitiesReport inspect_hw_capabilities(const std::string& codec_filter = "");

}  // namespace mff::adapters::ffmpeg
