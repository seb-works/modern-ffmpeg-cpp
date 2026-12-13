#pragma once

#include "mff/domain/ports.hpp"

#include <memory>
#include <string>
#include <vector>

namespace mff::adapters::sdl3 {

// SDL3 hardware-accelerated YUV420P video renderer with zero-dependency real-time OSD
// telemetry overlay (SDL_RenderDebugText, toggled via Tab / I) and keyboard event polling.
class Sdl3VideoSink final : public domain::IVideoDisplay {
public:
    Sdl3VideoSink();
    ~Sdl3VideoSink() override;

    Sdl3VideoSink(const Sdl3VideoSink&) = delete;
    Sdl3VideoSink& operator=(const Sdl3VideoSink&) = delete;

    void open(const std::string& title, int width, int height) override;
    void present(const domain::VideoFrame& frame, const domain::PlaybackTelemetry& telemetry) override;
    std::vector<domain::PlayerEvent> poll_events() override;
    void set_osd_visible(bool visible) override;
    bool is_osd_visible() const noexcept override;
    void close() noexcept override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace mff::adapters::sdl3
