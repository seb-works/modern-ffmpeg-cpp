#pragma once

// Modern C++20 RAII audio filter graph (libavfilter: abuffer -> filters -> aformat -> abuffersink).
// Supports 5.1 -> Stereo/Mono downmix, volume, atempo, loudnorm, and custom filter chains
// with zero deprecated FFmpeg APIs and zero global mutable state.

#include "mff/domain/ports.hpp"

#include <cstddef>
#include <memory>
#include <string>

struct AVFrame;

namespace mff::adapters::ffmpeg {

struct AudioFilterSpec {
    int src_sample_rate = 48000;
    std::string src_sample_fmt = "s16";
    std::string src_channel_layout = "stereo";

    // Optional libavfilter audio filter chain (e.g. "volume=0.8,atempo=1.25,loudnorm=I=-16:TP=-1.5:LRA=11")
    std::string filter_desc;

    int dst_sample_rate = 48000;
    int dst_channels = 2;  // 1 (mono) or 2 (stereo)
};

class AudioFilterPipeline {
public:
    AudioFilterPipeline();
    ~AudioFilterPipeline();

    AudioFilterPipeline(const AudioFilterPipeline&) = delete;
    AudioFilterPipeline& operator=(const AudioFilterPipeline&) = delete;
    AudioFilterPipeline(AudioFilterPipeline&&) noexcept;
    AudioFilterPipeline& operator=(AudioFilterPipeline&&) noexcept;

    // Validate and build the AVFilterGraph (strong exception safety).
    void configure(const AudioFilterSpec& spec);

    // Push an input audio AVFrame into abuffer, or nullptr to signal EOF flush.
    void push_frame(const AVFrame* src_frame);

    // Pull one filtered S16LE AVFrame from abuffersink; returns false on EAGAIN or EOF.
    bool pull_frame(AVFrame& dst_frame);

    const std::string& resolved_filter_chain() const noexcept;
    bool is_configured() const noexcept;
    void reset() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

struct AudioFilterFileOptions {
    int target_sample_rate = 48000;
    int target_channels = 2;
    int stream_index = -1;
    double start_sec = 0.0;
    double max_duration_sec = 0.0;
    std::string filter_desc;  // e.g. "volume=0.8,atempo=1.25,loudnorm=I=-16:TP=-1.5:LRA=11"
};

struct AudioFilterStats {
    std::string codec_name;
    int source_sample_rate = 0;
    int source_channels = 0;
    std::string source_channel_layout;
    int output_sample_rate = 0;
    int output_channels = 0;
    std::string filter_chain;
    std::size_t total_samples_per_channel = 0;
    double duration_sec = 0.0;
    double elapsed_ms = 0.0;
};

// High-level file processor: decodes an audio stream, applies libavfilter chain (including
// 5.1 -> Stereo/Mono downmix & format conversion), and streams S16LE PCM to IAudioSink.
class FfmpegAudioFilterProcessor {
public:
    AudioFilterStats process_file(
        const std::string& uri,
        const AudioFilterFileOptions& options,
        domain::IAudioSink& sink);
};

}  // namespace mff::adapters::ffmpeg
