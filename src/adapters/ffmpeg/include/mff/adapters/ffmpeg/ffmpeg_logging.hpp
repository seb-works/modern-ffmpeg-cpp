#pragma once

// Domain-friendly FFmpeg log-level control helper (ZERO FFmpeg headers exposed).
// Valid levels: "quiet", "panic", "fatal", "error", "warning", "info", "verbose", "debug", "trace".

#include <string>

namespace mff::adapters::ffmpeg {

// Parse a human-readable FFmpeg log level name into an AV_LOG_* integer.
// Throws std::invalid_argument on unknown level names.
int parse_ffmpeg_log_level(const std::string& level_name);

// Configure FFmpeg's internal av_log verbosity (av_log_set_level).
// Throws std::invalid_argument on unknown level names.
void set_ffmpeg_log_level(const std::string& level_name);

// Convenience helper for CLI tools: if level_override is non-empty, applies it;
// otherwise sets "verbose" when verbose==true (leaving default unchanged when false).
void configure_ffmpeg_logging(bool verbose, const std::string& level_override = "");

}  // namespace mff::adapters::ffmpeg
