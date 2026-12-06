#pragma once

#include "mff/domain/frames.hpp"
#include "mff/domain/media_info.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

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

}  // namespace mff::domain
