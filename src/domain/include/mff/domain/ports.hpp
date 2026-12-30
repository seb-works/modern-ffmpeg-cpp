#pragma once

#include "mff/domain/frames.hpp"
#include "mff/domain/media_info.hpp"
#include "mff/domain/telemetry.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mff::domain {

enum class SeekOrigin {
    Begin,
    Current,
    End,
};

// Abstract readable/seekable byte stream for custom AVIOContext sources
// (in-memory buffers, encrypted blobs, custom network streams).
class IByteStream {
public:
    virtual ~IByteStream() = default;
    // Returns number of bytes read, or 0 on EOF, or < 0 on error.
    virtual int read(std::uint8_t* dst, int max_bytes) = 0;
    // Returns new byte offset, or < 0 on error.
    virtual std::int64_t seek(std::int64_t offset, SeekOrigin origin) = 0;
    virtual std::int64_t size() const noexcept = 0;
};

class IMediaProbe {
public:
    virtual ~IMediaProbe() = default;
    virtual MediaInfo probe(const std::string& uri) = 0;
};

class IVideoSink {
public:
    virtual ~IVideoSink() = default;
    // Return false to stop decoding early.
    virtual bool on_frame(const VideoFrame& frame) = 0;
};

class IVideoDecoder {
public:
    virtual ~IVideoDecoder() = default;
    virtual DecodeStats decode_with_stats(
        const std::string& uri,
        const VideoDecodeOptions& options,
        IVideoSink& sink) = 0;

    std::size_t decode(
        const std::string& uri,
        const VideoDecodeOptions& options,
        IVideoSink& sink) {
        return decode_with_stats(uri, options, sink).frames_delivered;
    }
};

class ICustomIoVideoDecoder {
public:
    virtual ~ICustomIoVideoDecoder() = default;
    virtual DecodeStats decode_stream(
        IByteStream& stream,
        const VideoDecodeOptions& options,
        IVideoSink& sink) = 0;
};

class IAudioSink {
public:
    virtual ~IAudioSink() = default;
    // Return false to stop decoding early.
    virtual bool on_audio(const AudioBuffer& buffer) = 0;
    virtual void finish() {}
};

class IAudioDecoder {
public:
    virtual ~IAudioDecoder() = default;
    virtual AudioDecodeStats decode_audio(
        const std::string& uri,
        const AudioDecodeOptions& options,
        IAudioSink& sink) = 0;
};

// ============================================================================
// Release v0.2.0 — Real-time Playback, OSD Display, Audio Output & Seeking
// ============================================================================

enum class PlayerEvent {
    None,
    Quit,
    ToggleOsd,
    TogglePause,
    StepForward,
    SeekBackward,
    SeekForward,
};

struct PlaybackSourceOptions {
    HwAccelMode hw_accel = HwAccelMode::Auto;
    std::string hw_device;  // Optional explicit HW device (e.g. "/dev/dri/renderD128" or "0")
    bool enable_video = true;
    bool enable_audio = true;
    int audio_sample_rate = 48000;
    int audio_channels = 2;
    double start_sec = 0.0;
};

struct PlaybackStreamMeta {
    std::string container_format = "unknown";
    std::string video_codec = "none";
    std::string audio_codec = "none";
    std::string decode_backend = "SW (cpu)";
    bool fell_back_to_sw = false;
    std::vector<HwInitAttempt> hw_attempts;  // Diagnostic trace of failed HW initialization attempts
    int width = 0;
    int height = 0;
    double source_fps = 0.0;
    double duration_sec = -1.0;
    double avg_bitrate_kbps = 0.0;
    bool has_video = false;
    bool has_audio = false;
    int audio_sample_rate = 0;
    int audio_channels = 0;
    ColorInfo color;
};

struct DecodedItem {
    enum class Kind {
        Video,
        Audio,
        Eof,
    };

    Kind kind = Kind::Eof;
    VideoFrame video;
    AudioBuffer audio;
};

// Streaming demux+decode source supporting real-time playback and backward seeking.
class IPlaybackSource {
public:
    virtual ~IPlaybackSource() = default;
    virtual PlaybackStreamMeta open(
        const std::string& uri,
        const PlaybackSourceOptions& options) = 0;
    virtual DecodedItem read_next() = 0;
    // Seeks to target_sec (backward keyframe + flush + fast-forward) and returns actual PTS.
    virtual double seek(double target_sec) = 0;
    virtual void close() noexcept = 0;
};

// Real-time video renderer port (e.g., SDL3 YUV420P texture + OSD overlay).
class IVideoDisplay {
public:
    virtual ~IVideoDisplay() = default;
    virtual void open(const std::string& title, int width, int height) = 0;
    virtual void present(const VideoFrame& frame, const PlaybackTelemetry& telemetry) = 0;
    virtual std::vector<PlayerEvent> poll_events() = 0;
    virtual void set_osd_visible(bool visible) = 0;
    virtual bool is_osd_visible() const noexcept = 0;
    virtual void close() noexcept = 0;
};

// Real-time audio playback port (e.g., SDL3 SDL_AudioStream).
class IAudioOutput {
public:
    virtual ~IAudioOutput() = default;
    virtual void open(int sample_rate, int channels) = 0;
    virtual void enqueue(const AudioBuffer& buffer) = 0;
    virtual double queued_duration_sec() const = 0;
    virtual void set_paused(bool paused) = 0;
    virtual void flush() = 0;
    virtual void close() noexcept = 0;
};

}  // namespace mff::domain
