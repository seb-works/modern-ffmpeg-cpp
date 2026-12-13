#pragma once

#include "mff/domain/ports.hpp"

#include <memory>

namespace mff::adapters::sdl3 {

// Real-time PCM audio output adapter using SDL3 SDL_AudioStream.
class Sdl3AudioSink final : public domain::IAudioOutput {
public:
    Sdl3AudioSink();
    ~Sdl3AudioSink() override;

    Sdl3AudioSink(const Sdl3AudioSink&) = delete;
    Sdl3AudioSink& operator=(const Sdl3AudioSink&) = delete;

    void open(int sample_rate, int channels) override;
    void enqueue(const domain::AudioBuffer& buffer) override;
    double queued_duration_sec() const override;
    void set_paused(bool paused) override;
    void flush() override;
    void close() noexcept override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace mff::adapters::sdl3
