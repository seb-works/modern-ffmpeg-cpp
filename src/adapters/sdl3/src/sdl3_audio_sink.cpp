#include "mff/adapters/sdl3/sdl3_audio_sink.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <stdexcept>
#include <string>

namespace mff::adapters::sdl3 {

struct Sdl3AudioSink::Impl {
    bool sdl_audio_inited = false;
    SDL_AudioStream* stream = nullptr;
    int sample_rate = 48000;
    int channels = 2;

    void cleanup() noexcept {
        if (stream) {
            SDL_DestroyAudioStream(stream);
            stream = nullptr;
        }
        if (sdl_audio_inited) {
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            sdl_audio_inited = false;
        }
    }
};

Sdl3AudioSink::Sdl3AudioSink() : impl_(std::make_unique<Impl>()) {}
Sdl3AudioSink::~Sdl3AudioSink() { close(); }

void Sdl3AudioSink::open(int sample_rate, int channels) {
    close();

    if (sample_rate <= 0 || channels <= 0) {
        throw std::invalid_argument("Invalid SDL3 audio parameters: sample_rate and channels must be > 0");
    }

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        throw std::runtime_error(std::string("SDL_InitSubSystem(AUDIO) failed: ") + SDL_GetError());
    }
    impl_->sdl_audio_inited = true;

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_S16;
    spec.channels = channels;
    spec.freq = sample_rate;

    impl_->stream = SDL_OpenAudioDeviceStream(
        SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
        &spec,
        nullptr,
        nullptr);
    if (!impl_->stream) {
        close();
        throw std::runtime_error(std::string("SDL_OpenAudioDeviceStream failed: ") + SDL_GetError());
    }

    impl_->sample_rate = sample_rate;
    impl_->channels = channels;

    if (!SDL_ResumeAudioStreamDevice(impl_->stream)) {
        close();
        throw std::runtime_error(std::string("SDL_ResumeAudioStreamDevice failed: ") + SDL_GetError());
    }
}

void Sdl3AudioSink::enqueue(const domain::AudioBuffer& buffer) {
    if (!impl_->stream || buffer.pcm_s16.empty()) {
        return;
    }
    const int byte_len = static_cast<int>(buffer.pcm_s16.size() * sizeof(std::int16_t));
    if (!SDL_PutAudioStreamData(impl_->stream, buffer.pcm_s16.data(), byte_len)) {
        throw std::runtime_error(std::string("SDL_PutAudioStreamData failed: ") + SDL_GetError());
    }
}

double Sdl3AudioSink::queued_duration_sec() const {
    if (!impl_->stream || impl_->sample_rate <= 0 || impl_->channels <= 0) {
        return 0.0;
    }
    const int queued_bytes = SDL_GetAudioStreamQueued(impl_->stream);
    if (queued_bytes <= 0) {
        return 0.0;
    }
    const double bytes_per_sec = static_cast<double>(impl_->sample_rate) *
                                 static_cast<double>(impl_->channels) *
                                 static_cast<double>(sizeof(std::int16_t));
    return static_cast<double>(queued_bytes) / bytes_per_sec;
}

void Sdl3AudioSink::set_paused(bool paused) {
    if (!impl_->stream) return;
    if (paused) {
        SDL_PauseAudioStreamDevice(impl_->stream);
    } else {
        SDL_ResumeAudioStreamDevice(impl_->stream);
    }
}

void Sdl3AudioSink::flush() {
    if (!impl_->stream) return;
    SDL_ClearAudioStream(impl_->stream);
}

void Sdl3AudioSink::close() noexcept {
    if (impl_) {
        impl_->cleanup();
    }
}

}  // namespace mff::adapters::sdl3
