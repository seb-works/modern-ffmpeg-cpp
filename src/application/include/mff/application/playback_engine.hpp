#pragma once

#include "mff/domain/clock.hpp"
#include "mff/domain/ports.hpp"
#include "mff/domain/telemetry.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace mff::application {

// Thread-safe bounded queue with generation serial tagging for lock-step seek flushing.
template <typename T>
class BoundedSerialQueue {
public:
    explicit BoundedSerialQueue(std::size_t capacity)
        : capacity_(capacity > 0 ? capacity : 1) {}

    bool push(T item, std::uint64_t expected_serial) {
        std::unique_lock<std::mutex> lock(mutex_);
        not_full_.wait(lock, [&]() {
            return aborted_ || serial_ != expected_serial || queue_.size() < capacity_;
        });
        if (aborted_ || serial_ != expected_serial) {
            return false;
        }
        queue_.push_back(std::move(item));
        not_empty_.notify_one();
        return true;
    }

    // Pop next item matching current serial, or return std::nullopt when closed/aborted and empty.
    std::optional<T> pop(std::uint64_t& out_serial, std::chrono::milliseconds timeout = std::chrono::milliseconds(15)) {
        std::unique_lock<std::mutex> lock(mutex_);
        not_empty_.wait_for(lock, timeout, [&]() {
            return aborted_ || eof_ || !queue_.empty();
        });
        if (aborted_ || queue_.empty()) {
            out_serial = serial_;
            return std::nullopt;
        }
        T item = std::move(queue_.front());
        queue_.pop_front();
        out_serial = serial_;
        not_full_.notify_one();
        return item;
    }

    bool is_finished() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return (aborted_ || eof_) && queue_.empty();
    }

    std::uint64_t flush_and_bump_serial() {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.clear();
        eof_ = false;
        ++serial_;
        not_full_.notify_all();
        not_empty_.notify_all();
        return serial_;
    }

    void mark_eof() {
        std::lock_guard<std::mutex> lock(mutex_);
        eof_ = true;
        not_empty_.notify_all();
    }

    void abort() {
        std::lock_guard<std::mutex> lock(mutex_);
        aborted_ = true;
        queue_.clear();
        not_full_.notify_all();
        not_empty_.notify_all();
    }

    std::uint64_t serial() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return serial_;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }

private:
    std::size_t capacity_ = 16;
    mutable std::mutex mutex_;
    std::condition_variable not_full_;
    std::condition_variable not_empty_;
    std::deque<T> queue_;
    std::uint64_t serial_ = 1;
    bool eof_ = false;
    bool aborted_ = false;
};

struct PlaybackEngineOptions {
    domain::HwAccelMode hw_accel = domain::HwAccelMode::Auto;
    std::string hw_device;  // Optional explicit HW device (e.g. "/dev/dri/renderD128" or "0")
    bool enable_video = true;
    bool enable_audio = true;
    bool enable_av_sync = true;
    bool enable_seek = true;
    bool start_osd_visible = true;
    int audio_sample_rate = 48000;
    int audio_channels = 2;
    double start_sec = 0.0;
    double seek_step_sec = 5.0;
    std::size_t max_frames = 0;        // 0 = unlimited
    double max_duration_sec = 0.0;     // 0.0 = unlimited
    std::size_t auto_seek_after_frames = 0;  // Optional deterministic seek trigger for QA/headless tests
    double auto_seek_target_sec = 0.0;
    std::size_t auto_step_after_frames = 0;  // Optional deterministic frame-step trigger for QA/headless tests
    std::size_t auto_step_count = 0;
    bool realtime_pacing = true;       // Set false for fast deterministic unit/smoke checks
    std::shared_ptr<domain::IClock> external_clock;  // Injectable shared master clock for multi-instance sync (v0.4.0)
    bool external_clock_is_follower = false;         // When true, follow external_clock without overwriting its PTS
    std::string window_title = "modern-ffmpeg-cpp — SDL3 Native Player";
};

struct PlaybackSummary {
    std::string container_format;
    std::string video_codec;
    std::string audio_codec;
    std::string decode_backend = "SW (cpu)";
    bool fell_back_to_sw = false;
    std::vector<domain::HwInitAttempt> hw_attempts;
    int width = 0;
    int height = 0;
    double duration_sec = -1.0;
    std::size_t frames_rendered = 0;
    std::size_t dropped_frames = 0;
    std::size_t audio_chunks_played = 0;
    std::size_t seek_count = 0;
    std::size_t step_count = 0;
    double last_pts_sec = 0.0;
    double last_av_drift_ms = 0.0;
};

// Pure C++20 Clean Architecture playback orchestrator (ZERO FFmpeg / SDL3 headers).
// Coordinates producer demux/decode, serial-tagged bounded queues, audio master clock,
// A/V sync pacing/dropping, real-time OSD telemetry, and seek/flush resynchronization.
class PlaybackEngine {
public:
    PlaybackEngine(
        domain::IPlaybackSource& source,
        domain::IVideoDisplay* display,
        domain::IAudioOutput* audio_output)
        : source_(source),
          display_(display),
          audio_output_(audio_output) {}

    PlaybackSummary run(const std::string& uri, const PlaybackEngineOptions& options = {}) {
        if (options.start_sec < 0.0) {
            throw std::invalid_argument("Invalid start_sec: must be >= 0");
        }
        if (options.max_duration_sec < 0.0) {
            throw std::invalid_argument("Invalid max_duration_sec: must be >= 0");
        }
        if (options.seek_step_sec <= 0.0) {
            throw std::invalid_argument("Invalid seek_step_sec: must be > 0");
        }

        domain::PlaybackSourceOptions src_opts;
        src_opts.hw_accel = options.hw_accel;
        src_opts.hw_device = options.hw_device;
        src_opts.enable_video = options.enable_video && (display_ != nullptr);
        src_opts.enable_audio = options.enable_audio && (audio_output_ != nullptr);
        src_opts.audio_sample_rate = options.audio_sample_rate;
        src_opts.audio_channels = options.audio_channels;
        src_opts.start_sec = options.start_sec;

        const auto meta = source_.open(uri, src_opts);

        const bool use_video = src_opts.enable_video && meta.has_video;
        const bool use_audio = src_opts.enable_audio && meta.has_audio;
        if (!use_video && !use_audio) {
            source_.close();
            throw std::runtime_error("No enabled playable video or audio stream found in media");
        }

        if (use_video) {
            display_->open(options.window_title, meta.width > 0 ? meta.width : 640, meta.height > 0 ? meta.height : 360);
            display_->set_osd_visible(options.start_osd_visible);
        }
        if (use_audio) {
            audio_output_->open(
                meta.audio_sample_rate > 0 ? meta.audio_sample_rate : options.audio_sample_rate,
                meta.audio_channels > 0 ? meta.audio_channels : options.audio_channels);
        }

        domain::PlaybackTelemetry base_tel;
        base_tel.container_format = meta.container_format;
        base_tel.video_codec = meta.video_codec;
        base_tel.audio_codec = meta.audio_codec;
        base_tel.decode_backend = meta.decode_backend;
        base_tel.width = meta.width;
        base_tel.height = meta.height;
        base_tel.source_fps = meta.source_fps;
        base_tel.duration_sec = meta.duration_sec;
        base_tel.avg_bitrate_kbps = meta.avg_bitrate_kbps;
        base_tel.color = meta.color;
        base_tel.osd_visible = options.start_osd_visible;

        domain::TelemetryTracker tracker;
        tracker.init(base_tel);

        domain::PlaybackClock owned_clock;
        domain::IClock& master_clock = options.external_clock
            ? *options.external_clock
            : static_cast<domain::IClock&>(owned_clock);
        const bool owns_clock_updates = !options.external_clock || !options.external_clock_is_follower;
        if (owns_clock_updates) {
            master_clock.reset(options.start_sec);
        }

        BoundedSerialQueue<domain::VideoFrame> video_q(12);
        BoundedSerialQueue<domain::AudioBuffer> audio_q(48);

        std::atomic<bool> quit_requested{ false };
        std::atomic<bool> paused{ false };
        std::atomic<std::size_t> audio_chunks_played{ 0 };
        std::atomic<std::size_t> seek_count{ 0 };
        std::size_t step_count = 0;
        std::size_t pending_step_frames = 0;
        bool auto_step_triggered = false;
        bool auto_step_active = false;

        std::mutex seek_mutex;
        std::optional<double> pending_seek_target;
        double seek_anchor_pts = options.start_sec;
        std::atomic<bool> pause_seek_preview_pending{ false };

        std::mutex err_mutex;
        std::exception_ptr worker_error;

        auto clamp_seek_sec = [&](double target_sec) -> double {
            double clamped = target_sec < 0.0 ? 0.0 : target_sec;
            if (meta.duration_sec > 0.0 && clamped > meta.duration_sec - 0.1) {
                clamped = std::max(0.0, meta.duration_sec - 0.1);
            }
            return clamped;
        };

        auto request_seek = [&](double target_sec) {
            if (!options.enable_seek) return;
            const double clamped = clamp_seek_sec(target_sec);
            {
                std::lock_guard<std::mutex> lock(seek_mutex);
                pending_seek_target = clamped;
                seek_anchor_pts = clamped;
            }
            if (paused.load()) {
                pause_seek_preview_pending.store(true);
            }
            // Bump serials immediately to unblock any full queues
            video_q.flush_and_bump_serial();
            audio_q.flush_and_bump_serial();
        };

        auto request_seek_relative = [&](double delta_sec) {
            if (!options.enable_seek) return;
            double clamped = 0.0;
            {
                std::lock_guard<std::mutex> lock(seek_mutex);
                const double base = pending_seek_target.value_or(seek_anchor_pts);
                clamped = clamp_seek_sec(base + delta_sec);
                pending_seek_target = clamped;
                seek_anchor_pts = clamped;
            }
            if (paused.load()) {
                pause_seek_preview_pending.store(true);
            }
            video_q.flush_and_bump_serial();
            audio_q.flush_and_bump_serial();
        };

        // Producer thread: single owner of IPlaybackSource (no FFmpeg thread races)
        std::thread producer([&]() {
            try {
                while (!quit_requested.load()) {
                    std::optional<double> seek_target;
                    {
                        std::lock_guard<std::mutex> lock(seek_mutex);
                        if (pending_seek_target.has_value()) {
                            seek_target = pending_seek_target;
                            pending_seek_target.reset();
                        }
                    }

                    if (seek_target.has_value()) {
                        const double actual_pts = source_.seek(*seek_target);
                        video_q.flush_and_bump_serial();
                        audio_q.flush_and_bump_serial();
                        if (use_audio) {
                            audio_output_->flush();
                        }
                        if (owns_clock_updates) {
                            master_clock.reset(actual_pts);
                        }
                        seek_count.fetch_add(1);
                        continue;
                    }

                    const std::uint64_t current_v_serial = video_q.serial();
                    const std::uint64_t current_a_serial = audio_q.serial();
                    auto item = source_.read_next();

                    if (item.kind == domain::DecodedItem::Kind::Video) {
                        if (use_video) {
                            item.video.serial = current_v_serial;
                            video_q.push(std::move(item.video), current_v_serial);
                        }
                    } else if (item.kind == domain::DecodedItem::Kind::Audio) {
                        if (use_audio) {
                            item.audio.serial = current_a_serial;
                            audio_q.push(std::move(item.audio), current_a_serial);
                        }
                    } else {
                        video_q.mark_eof();
                        audio_q.mark_eof();
                        // Wait briefly in case a seek arrives right after EOF, otherwise exit
                        if (!options.enable_seek || quit_requested.load()) {
                            break;
                        }
                        if (video_q.is_finished() && audio_q.is_finished()) {
                            break;
                        }
                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    }
                }
            } catch (...) {
                std::lock_guard<std::mutex> lock(err_mutex);
                if (!worker_error) {
                    worker_error = std::current_exception();
                }
                quit_requested.store(true);
                video_q.abort();
                audio_q.abort();
            }
        });

        // Audio consumer thread: feeds IAudioOutput and anchors Audio Master Clock
        std::thread audio_thread;
        if (use_audio) {
            audio_thread = std::thread([&]() {
                try {
                    while (!quit_requested.load()) {
                        if (paused.load()) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(10));
                            continue;
                        }

                        // Throttle audio queue fill to ~250ms ahead for responsive pause/seek
                        if (options.realtime_pacing && audio_output_->queued_duration_sec() > 0.25) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(5));
                            continue;
                        }

                        std::uint64_t pop_serial = 0;
                        auto maybe_buf = audio_q.pop(pop_serial, std::chrono::milliseconds(15));
                        if (!maybe_buf.has_value()) {
                            if (audio_q.is_finished()) {
                                // Drain queued audio if audio-only mode
                                if (!use_video && options.realtime_pacing) {
                                    while (!quit_requested.load() && audio_output_->queued_duration_sec() > 0.01) {
                                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
                                    }
                                }
                                break;
                            }
                            continue;
                        }

                        if (maybe_buf->serial != pop_serial || maybe_buf->serial != audio_q.serial()) {
                            continue;
                        }

                        if (options.max_duration_sec > 0.0 &&
                            (maybe_buf->pts_sec - options.start_sec) >= options.max_duration_sec) {
                            if (!use_video) {
                                quit_requested.store(true);
                                audio_q.abort();
                                break;
                            }
                        }

                        audio_output_->enqueue(*maybe_buf);
                        audio_chunks_played.fetch_add(1);

                        const double queued_sec = audio_output_->queued_duration_sec();
                        const double audio_clock_pts = std::max(0.0, maybe_buf->exact_pts_sec() - queued_sec);
                        if (owns_clock_updates) {
                            master_clock.set_sec(audio_clock_pts);
                        }
                    }
                } catch (...) {
                    std::lock_guard<std::mutex> lock(err_mutex);
                    if (!worker_error) {
                        worker_error = std::current_exception();
                    }
                    quit_requested.store(true);
                    video_q.abort();
                    audio_q.abort();
                }
            });
        }

        // Main thread: video presentation, OSD telemetry, and UI event handling
        std::size_t dropped_frames = 0;
        std::size_t observed_seeks = 0;
        bool auto_seek_triggered = false;
        double last_pts_sec = options.start_sec;
        const double run_start_mono = domain::PlaybackClock::default_monotonic_now();

        if (use_video) {
            bool osd_visible = options.start_osd_visible;
            std::optional<domain::VideoFrame> last_presented_frame;
            std::optional<domain::VideoFrame> held_frame;
            std::uint64_t held_frame_serial = 0;
            bool just_seeked = false;

            while (!quit_requested.load()) {
                for (const auto ev : display_->poll_events()) {
                    switch (ev) {
                        case domain::PlayerEvent::Quit:
                            quit_requested.store(true);
                            break;
                        case domain::PlayerEvent::ToggleOsd:
                            osd_visible = !osd_visible;
                            display_->set_osd_visible(osd_visible);
                            if (last_presented_frame.has_value()) {
                                auto tel = tracker.current();
                                tel.osd_visible = osd_visible;
                                tel.paused = paused.load();
                                display_->present(*last_presented_frame, tel);
                            }
                            break;
                        case domain::PlayerEvent::TogglePause: {
                            const bool next_paused = !paused.load();
                            paused.store(next_paused);
                            if (!next_paused) {
                                pause_seek_preview_pending.store(false);
                                pending_step_frames = 0;
                            }
                            if (owns_clock_updates) {
                                master_clock.set_paused(next_paused);
                            }
                            if (use_audio) {
                                audio_output_->set_paused(next_paused);
                            }
                            if (last_presented_frame.has_value()) {
                                auto tel = tracker.current();
                                tel.paused = next_paused;
                                tel.osd_visible = osd_visible;
                                display_->present(*last_presented_frame, tel);
                            }
                            break;
                        }
                        case domain::PlayerEvent::StepForward: {
                            if (!paused.load()) {
                                paused.store(true);
                                if (owns_clock_updates) {
                                    master_clock.set_paused(true);
                                }
                                if (use_audio) {
                                    audio_output_->set_paused(true);
                                }
                            }
                            ++pending_step_frames;
                            break;
                        }
                        case domain::PlayerEvent::SeekBackward:
                            held_frame.reset();
                            request_seek_relative(-options.seek_step_sec);
                            break;
                        case domain::PlayerEvent::SeekForward:
                            held_frame.reset();
                            request_seek_relative(options.seek_step_sec);
                            break;
                        case domain::PlayerEvent::None:
                            break;
                    }
                }

                if (quit_requested.load()) {
                    break;
                }

                const bool is_paused = paused.load();
                const bool want_pause_preview = is_paused && pause_seek_preview_pending.load();
                const bool want_frame_step = is_paused && !want_pause_preview && (pending_step_frames > 0);
                if (is_paused && !want_pause_preview && !want_frame_step) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    continue;
                }

                // When paused and waiting for seek preview, wait until producer finishes all queued seeks
                if (want_pause_preview) {
                    bool still_pending = false;
                    {
                        std::lock_guard<std::mutex> lock(seek_mutex);
                        still_pending = pending_seek_target.has_value();
                    }
                    if (still_pending || seek_count.load() == observed_seeks) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                        continue;
                    }
                }

                if (!held_frame.has_value()) {
                    std::uint64_t pop_serial = 0;
                    auto maybe_frame = video_q.pop(pop_serial, std::chrono::milliseconds(10));
                    if (!maybe_frame.has_value()) {
                        if (video_q.is_finished()) {
                            break;
                        }
                        continue;
                    }

                    if (maybe_frame->serial != pop_serial || maybe_frame->serial != video_q.serial()) {
                        continue;
                    }

                    held_frame = std::move(*maybe_frame);
                    held_frame_serial = pop_serial;
                }

                if (held_frame->serial != held_frame_serial || held_frame->serial != video_q.serial()) {
                    held_frame.reset();
                    continue;
                }

                const std::size_t cur_seeks = seek_count.load();
                if (cur_seeks != observed_seeks) {
                    observed_seeks = cur_seeks;
                    tracker.reset_after_seek(cur_seeks);
                    just_seeked = true;
                }

                // A/V Sync pacing against Master Clock (skip pacing on paused seek preview or frame step)
                if (!want_pause_preview && !want_frame_step && options.enable_av_sync && options.realtime_pacing) {
                    const double drift_sec = held_frame->exact_pts_sec() - master_clock.now_sec();

                    // Drop significantly late frames, except the very first frame or immediately after a seek
                    if (!just_seeked && tracker.current().frames_rendered > 0 && drift_sec < -0.10) {
                        ++dropped_frames;
                        last_pts_sec = held_frame->exact_pts_sec();
                        held_frame.reset();
                        continue;
                    }

                    // Yield back to top of loop every <=10ms so UI events remain immediately responsive
                    if (drift_sec > 0.005) {
                        const double wait_sec = std::min(drift_sec, 0.010);
                        std::this_thread::sleep_for(std::chrono::duration<double>(wait_sec));
                        continue;
                    }
                }

                auto frame_to_present = std::move(*held_frame);
                held_frame.reset();
                just_seeked = false;

                if (want_frame_step) {
                    --pending_step_frames;
                    ++step_count;
                    if (owns_clock_updates) {
                        master_clock.set_sec(frame_to_present.exact_pts_sec());
                    }
                    // In deterministic QA auto-step mode, resume playback once all requested steps complete
                    // so --max-frames > (auto_step_after_frames + auto_step_count) never stalls while paused.
                    if (auto_step_active && pending_step_frames == 0) {
                        auto_step_active = false;
                        paused.store(false);
                        if (owns_clock_updates) {
                            master_clock.set_paused(false);
                        }
                        if (use_audio) {
                            audio_output_->set_paused(false);
                        }
                    }
                }

                const double mono_now = domain::PlaybackClock::default_monotonic_now();
                const double clock_now = master_clock.now_sec();
                const auto& tel = tracker.on_video_frame_presented(
                    frame_to_present,
                    mono_now,
                    clock_now,
                    is_paused,
                    osd_visible,
                    dropped_frames);

                display_->present(frame_to_present, tel);
                last_pts_sec = frame_to_present.exact_pts_sec();
                {
                    std::lock_guard<std::mutex> lock(seek_mutex);
                    if (!pending_seek_target.has_value()) {
                        seek_anchor_pts = last_pts_sec;
                    }
                }
                last_presented_frame = std::move(frame_to_present);

                if (want_pause_preview) {
                    pause_seek_preview_pending.store(false);
                }

                if (options.auto_step_after_frames > 0 &&
                    options.auto_step_count > 0 &&
                    !auto_step_triggered &&
                    tel.frames_rendered >= options.auto_step_after_frames) {
                    auto_step_triggered = true;
                    auto_step_active = true;
                    paused.store(true);
                    if (owns_clock_updates) {
                        master_clock.set_paused(true);
                    }
                    if (use_audio) {
                        audio_output_->set_paused(true);
                    }
                    pending_step_frames += options.auto_step_count;
                }

                if (options.auto_seek_after_frames > 0 &&
                    !auto_seek_triggered &&
                    tel.frames_rendered >= options.auto_seek_after_frames) {
                    auto_seek_triggered = true;
                    held_frame.reset();
                    request_seek(options.auto_seek_target_sec);
                }

                if (options.max_frames > 0 && tel.frames_rendered >= options.max_frames) {
                    quit_requested.store(true);
                    break;
                }
                if (options.max_duration_sec > 0.0) {
                    const double elapsed = mono_now - run_start_mono;
                    if (elapsed >= options.max_duration_sec ||
                        (!options.realtime_pacing && (last_pts_sec - options.start_sec) >= options.max_duration_sec)) {
                        quit_requested.store(true);
                        break;
                    }
                }
            }
        } else {
            // Audio-only mode: wait for audio consumer to finish
            if (audio_thread.joinable()) {
                audio_thread.join();
            }
            last_pts_sec = master_clock.now_sec();
        }

        quit_requested.store(true);
        video_q.abort();
        audio_q.abort();

        if (producer.joinable()) {
            producer.join();
        }
        if (audio_thread.joinable()) {
            audio_thread.join();
        }
        if (use_audio) {
            audio_output_->close();
        }
        if (use_video) {
            display_->close();
        }
        source_.close();

        if (worker_error) {
            std::rethrow_exception(worker_error);
        }

        PlaybackSummary summary;
        summary.container_format = meta.container_format;
        summary.video_codec = meta.video_codec;
        summary.audio_codec = meta.audio_codec;
        summary.decode_backend = meta.decode_backend;
        summary.fell_back_to_sw = meta.fell_back_to_sw;
        summary.hw_attempts = meta.hw_attempts;
        summary.width = meta.width;
        summary.height = meta.height;
        summary.duration_sec = meta.duration_sec;
        summary.frames_rendered = tracker.current().frames_rendered;
        summary.dropped_frames = dropped_frames;
        summary.audio_chunks_played = audio_chunks_played.load();
        summary.seek_count = seek_count.load();
        summary.step_count = step_count;
        summary.last_pts_sec = last_pts_sec;
        summary.last_av_drift_ms = tracker.current().av_drift_ms;
        return summary;
    }

private:
    domain::IPlaybackSource& source_;
    domain::IVideoDisplay* display_ = nullptr;
    domain::IAudioOutput* audio_output_ = nullptr;
};

}  // namespace mff::application
