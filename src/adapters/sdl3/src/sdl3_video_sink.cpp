#include "mff/adapters/sdl3/sdl3_video_sink.hpp"
#include "mff/domain/version.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace mff::adapters::sdl3 {

namespace {

std::string format_time(double sec) {
    if (sec < 0.0) {
        return "--:--.--";
    }
    const int total_centis = static_cast<int>(std::llround(sec * 100.0));
    const int minutes = total_centis / 6000;
    const int seconds = (total_centis / 100) % 60;
    const int centis = total_centis % 100;
    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << minutes << ":"
        << std::setw(2) << seconds << "."
        << std::setw(2) << centis;
    return oss.str();
}

std::string format_bitrate(double kbps) {
    std::ostringstream oss;
    if (kbps >= 1000.0) {
        oss << std::fixed << std::setprecision(2) << (kbps / 1000.0) << " Mbps";
    } else {
        oss << std::fixed << std::setprecision(0) << kbps << " kbps";
    }
    return oss.str();
}

std::vector<std::string> build_osd_lines(const domain::PlaybackTelemetry& t) {
    std::vector<std::string> lines;
    lines.reserve(9);

    lines.push_back(
        std::string("modern-ffmpeg-cpp v") + domain::kVersion +
        " | [Tab/I] OSD  [Space] Pause  [Left/Right] Seek  [Esc] Quit");

    {
        std::ostringstream oss;
        oss << "Decode  : " << t.decode_backend
            << " | Container: " << t.container_format;
        lines.push_back(oss.str());
    }
    {
        std::ostringstream oss;
        oss << "Codecs  : Video=" << t.video_codec
            << " | Audio=" << t.audio_codec;
        lines.push_back(oss.str());
    }
    {
        std::ostringstream oss;
        oss << "Video   : " << t.width << "x" << t.height
            << " | FPS: " << std::fixed << std::setprecision(2) << t.render_fps
            << " (src " << t.source_fps << ")"
            << " | GOP: " << (t.gop_length > 0 ? std::to_string(t.gop_length) : "measuring");
        lines.push_back(oss.str());
    }
    {
        std::ostringstream oss;
        oss << "Bitrate : Live " << format_bitrate(t.live_bitrate_kbps)
            << " | Avg " << format_bitrate(t.avg_bitrate_kbps);
        lines.push_back(oss.str());
    }
    {
        std::ostringstream oss;
        oss << "Format  : " << t.color.pixel_format
            << " (" << t.color.bit_depth << "-bit)"
            << " | Range: " << t.color.color_range;
        lines.push_back(oss.str());
    }
    {
        std::ostringstream oss;
        oss << "Color   : Space=" << t.color.color_space
            << " | TRC=" << t.color.color_transfer
            << " | Primaries=" << t.color.color_primaries;
        lines.push_back(oss.str());
    }
    {
        std::ostringstream oss;
        oss << "Sync    : PTS " << format_time(t.pts_sec)
            << " / " << format_time(t.duration_sec)
            << " | Clock " << format_time(t.master_clock_sec)
            << " | Drift " << std::showpos << std::fixed << std::setprecision(1) << t.av_drift_ms << " ms";
        lines.push_back(oss.str());
    }
    {
        std::ostringstream oss;
        oss << "Stats   : Frames " << t.frames_rendered
            << " | Dropped " << t.dropped_frames
            << " | Seeks " << t.seek_count
            << " | State: " << (t.paused ? "PAUSED" : "PLAYING");
        lines.push_back(oss.str());
    }

    return lines;
}

SDL_Colorspace resolve_sdl_colorspace(
    domain::PixelFormat fmt,
    const domain::ColorInfo& color,
    int height) noexcept {
    if (fmt != domain::PixelFormat::YUV420P) {
        return SDL_COLORSPACE_SRGB;
    }

    const bool is_full = (color.color_range == "pc" || color.color_range == "full");
    if (color.color_space == "bt709") {
        return is_full ? SDL_COLORSPACE_BT709_FULL : SDL_COLORSPACE_BT709_LIMITED;
    }
    if (color.color_space == "bt2020nc" || color.color_space == "bt2020c") {
        return is_full ? SDL_COLORSPACE_BT2020_FULL : SDL_COLORSPACE_BT2020_LIMITED;
    }
    if (color.color_space == "bt470bg" || color.color_space == "smpte170m") {
        return is_full ? SDL_COLORSPACE_BT601_FULL : SDL_COLORSPACE_BT601_LIMITED;
    }
    // Industry standard fallback for unspecified color space: HD (>=720p) -> BT.709, SD -> BT.601
    if (height >= 720) {
        return is_full ? SDL_COLORSPACE_BT709_FULL : SDL_COLORSPACE_BT709_LIMITED;
    }
    return is_full ? SDL_COLORSPACE_BT601_FULL : SDL_COLORSPACE_BT601_LIMITED;
}

}  // namespace

struct Sdl3VideoSink::Impl {
    bool sdl_video_inited = false;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    int tex_w = 0;
    int tex_h = 0;
    SDL_PixelFormat tex_fmt = SDL_PIXELFORMAT_UNKNOWN;
    SDL_Colorspace tex_colorspace = SDL_COLORSPACE_UNKNOWN;
    bool osd_visible = true;

    void ensure_texture(int w, int h, domain::PixelFormat fmt, const domain::ColorInfo& color) {
        SDL_PixelFormat sdl_fmt = SDL_PIXELFORMAT_IYUV;
        if (fmt == domain::PixelFormat::RGB24) {
            sdl_fmt = SDL_PIXELFORMAT_RGB24;
        } else if (fmt == domain::PixelFormat::RGBA32) {
            sdl_fmt = SDL_PIXELFORMAT_RGBA32;
        }
        const SDL_Colorspace sdl_cs = resolve_sdl_colorspace(fmt, color, h);

        if (texture && tex_w == w && tex_h == h && tex_fmt == sdl_fmt && tex_colorspace == sdl_cs) {
            return;
        }

        if (texture) {
            SDL_DestroyTexture(texture);
            texture = nullptr;
        }

        SDL_PropertiesID props = SDL_CreateProperties();
        if (props == 0) {
            throw std::runtime_error(std::string("SDL_CreateProperties failed: ") + SDL_GetError());
        }
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_COLORSPACE_NUMBER, static_cast<Sint64>(sdl_cs));
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, static_cast<Sint64>(sdl_fmt));
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, static_cast<Sint64>(SDL_TEXTUREACCESS_STREAMING));
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, static_cast<Sint64>(w));
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, static_cast<Sint64>(h));

        texture = SDL_CreateTextureWithProperties(renderer, props);
        SDL_DestroyProperties(props);
        if (!texture) {
            throw std::runtime_error(std::string("SDL_CreateTextureWithProperties failed: ") + SDL_GetError());
        }
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
        tex_w = w;
        tex_h = h;
        tex_fmt = sdl_fmt;
        tex_colorspace = sdl_cs;
    }

    void draw_osd(const domain::PlaybackTelemetry& telemetry) {
        const auto lines = build_osd_lines(telemetry);
        constexpr float pad_x = 12.0f;
        constexpr float pad_y = 10.0f;
        constexpr float line_h = 14.0f;
        constexpr float char_w = 8.0f;

        std::size_t max_chars = 0;
        for (const auto& s : lines) {
            max_chars = std::max(max_chars, s.size());
        }

        const float box_w = static_cast<float>(max_chars) * char_w + pad_x * 2.0f;
        const float box_h = static_cast<float>(lines.size()) * line_h + pad_y * 2.0f;
        const SDL_FRect bg_rect{ 12.0f, 12.0f, box_w, box_h };

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 10, 14, 22, 200);
        SDL_RenderFillRect(renderer, &bg_rect);

        SDL_SetRenderDrawColor(renderer, 78, 168, 222, 220);
        SDL_RenderRect(renderer, &bg_rect);

        float y = bg_rect.y + pad_y;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            if (i == 0) {
                SDL_SetRenderDrawColor(renderer, 125, 226, 255, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 238, 244, 250, 255);
            }
            SDL_RenderDebugText(renderer, bg_rect.x + pad_x, y, lines[i].c_str());
            y += line_h;
        }
    }

    void cleanup() noexcept {
        if (texture) {
            SDL_DestroyTexture(texture);
            texture = nullptr;
        }
        if (renderer) {
            SDL_DestroyRenderer(renderer);
            renderer = nullptr;
        }
        if (window) {
            SDL_DestroyWindow(window);
            window = nullptr;
        }
        if (sdl_video_inited) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
            sdl_video_inited = false;
        }
        tex_w = 0;
        tex_h = 0;
        tex_fmt = SDL_PIXELFORMAT_UNKNOWN;
        tex_colorspace = SDL_COLORSPACE_UNKNOWN;
    }
};

Sdl3VideoSink::Sdl3VideoSink() : impl_(std::make_unique<Impl>()) {}
Sdl3VideoSink::~Sdl3VideoSink() { close(); }

void Sdl3VideoSink::open(const std::string& title, int width, int height) {
    close();

    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        throw std::runtime_error(std::string("SDL_InitSubSystem(VIDEO) failed: ") + SDL_GetError());
    }
    impl_->sdl_video_inited = true;

    int win_w = width > 0 ? width : 640;
    int win_h = height > 0 ? height : 360;
    constexpr int kMaxInitW = 1280;
    constexpr int kMaxInitH = 720;
    if (win_w > kMaxInitW || win_h > kMaxInitH) {
        const double sx = static_cast<double>(kMaxInitW) / static_cast<double>(win_w);
        const double sy = static_cast<double>(kMaxInitH) / static_cast<double>(win_h);
        const double s = std::min(sx, sy);
        win_w = std::max(320, static_cast<int>(std::lround(static_cast<double>(win_w) * s)));
        win_h = std::max(180, static_cast<int>(std::lround(static_cast<double>(win_h) * s)));
    }

    impl_->window = SDL_CreateWindow(title.c_str(), win_w, win_h, SDL_WINDOW_RESIZABLE);
    if (!impl_->window) {
        close();
        throw std::runtime_error(std::string("SDL_CreateWindow failed: ") + SDL_GetError());
    }

    impl_->renderer = SDL_CreateRenderer(impl_->window, nullptr);
    if (!impl_->renderer) {
        close();
        throw std::runtime_error(std::string("SDL_CreateRenderer failed: ") + SDL_GetError());
    }
}

void Sdl3VideoSink::present(
    const domain::VideoFrame& frame,
    const domain::PlaybackTelemetry& telemetry) {
    if (!impl_->renderer || frame.width <= 0 || frame.height <= 0) {
        return;
    }

    impl_->ensure_texture(frame.width, frame.height, frame.format, frame.color);

    if (frame.format == domain::PixelFormat::YUV420P) {
        if (!SDL_UpdateYUVTexture(
                impl_->texture,
                nullptr,
                frame.data.data(),
                frame.stride,
                frame.u_data.data(),
                frame.u_stride,
                frame.v_data.data(),
                frame.v_stride)) {
            throw std::runtime_error(std::string("SDL_UpdateYUVTexture failed: ") + SDL_GetError());
        }
    } else {
        if (!SDL_UpdateTexture(impl_->texture, nullptr, frame.data.data(), frame.stride)) {
            throw std::runtime_error(std::string("SDL_UpdateTexture failed: ") + SDL_GetError());
        }
    }

    SDL_SetRenderDrawColor(impl_->renderer, 0, 0, 0, 255);
    SDL_RenderClear(impl_->renderer);

    // Aspect-preserving letterbox/pillarbox destination rectangle
    int out_w = 0;
    int out_h = 0;
    SDL_GetCurrentRenderOutputSize(impl_->renderer, &out_w, &out_h);
    SDL_FRect dst{ 0.0f, 0.0f, static_cast<float>(out_w), static_cast<float>(out_h) };
    if (out_w > 0 && out_h > 0) {
        const float src_aspect = static_cast<float>(frame.width) / static_cast<float>(frame.height);
        const float dst_aspect = static_cast<float>(out_w) / static_cast<float>(out_h);
        if (dst_aspect > src_aspect) {
            dst.h = static_cast<float>(out_h);
            dst.w = dst.h * src_aspect;
            dst.x = (static_cast<float>(out_w) - dst.w) * 0.5f;
            dst.y = 0.0f;
        } else {
            dst.w = static_cast<float>(out_w);
            dst.h = dst.w / src_aspect;
            dst.x = 0.0f;
            dst.y = (static_cast<float>(out_h) - dst.h) * 0.5f;
        }
    }

    SDL_RenderTexture(impl_->renderer, impl_->texture, nullptr, &dst);

    if (impl_->osd_visible && telemetry.osd_visible) {
        impl_->draw_osd(telemetry);
    }

    SDL_RenderPresent(impl_->renderer);
}

std::vector<domain::PlayerEvent> Sdl3VideoSink::poll_events() {
    std::vector<domain::PlayerEvent> events;
    if (!impl_->sdl_video_inited) {
        return events;
    }

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) {
            events.push_back(domain::PlayerEvent::Quit);
        } else if (ev.type == SDL_EVENT_KEY_DOWN) {
            switch (ev.key.key) {
                case SDLK_ESCAPE:
                case SDLK_Q:
                    events.push_back(domain::PlayerEvent::Quit);
                    break;
                case SDLK_TAB:
                case SDLK_I:
                    events.push_back(domain::PlayerEvent::ToggleOsd);
                    break;
                case SDLK_SPACE:
                    events.push_back(domain::PlayerEvent::TogglePause);
                    break;
                case SDLK_PERIOD:
                    events.push_back(domain::PlayerEvent::StepForward);
                    break;
                case SDLK_LEFT:
                    events.push_back(domain::PlayerEvent::SeekBackward);
                    break;
                case SDLK_RIGHT:
                    events.push_back(domain::PlayerEvent::SeekForward);
                    break;
                default:
                    break;
            }
        }
    }
    return events;
}

void Sdl3VideoSink::set_osd_visible(bool visible) {
    impl_->osd_visible = visible;
}

bool Sdl3VideoSink::is_osd_visible() const noexcept {
    return impl_->osd_visible;
}

void Sdl3VideoSink::close() noexcept {
    if (impl_) {
        impl_->cleanup();
    }
}

}  // namespace mff::adapters::sdl3
