#include "mff/adapters/ffmpeg/ffmpeg_logging.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>

extern "C" {
#include <libavutil/log.h>
}

namespace mff::adapters::ffmpeg {

int parse_ffmpeg_log_level(const std::string& level_name) {
    std::string lower = level_name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (lower == "quiet")   return AV_LOG_QUIET;
    if (lower == "panic")   return AV_LOG_PANIC;
    if (lower == "fatal")   return AV_LOG_FATAL;
    if (lower == "error")   return AV_LOG_ERROR;
    if (lower == "warning") return AV_LOG_WARNING;
    if (lower == "info")    return AV_LOG_INFO;
    if (lower == "verbose") return AV_LOG_VERBOSE;
    if (lower == "debug")   return AV_LOG_DEBUG;
    if (lower == "trace")   return AV_LOG_TRACE;

    throw std::invalid_argument(
        "Unknown FFmpeg log level '" + level_name +
        "' (expected: quiet|panic|fatal|error|warning|info|verbose|debug|trace)");
}

void set_ffmpeg_log_level(const std::string& level_name) {
    av_log_set_level(parse_ffmpeg_log_level(level_name));
}

void configure_ffmpeg_logging(bool verbose, const std::string& level_override) {
    if (!level_override.empty()) {
        set_ffmpeg_log_level(level_override);
    } else if (verbose) {
        av_log_set_level(AV_LOG_VERBOSE);
    }
}

}  // namespace mff::adapters::ffmpeg
