#pragma once

#include <chrono>
#include <functional>
#include <mutex>

namespace mff::domain {

class IClock {
public:
    virtual ~IClock() = default;
    virtual double now_sec() const = 0;
    virtual void set_sec(double pts_sec) = 0;
    virtual void set_paused(bool paused) = 0;
    virtual bool is_paused() const = 0;
    virtual void reset(double pts_sec = 0.0) = 0;
};

// Thread-safe playback clock (usable as Audio Master Clock or System Clock).
// Accepts an optional monotonic time source for deterministic unit testing.
class PlaybackClock final : public IClock {
public:
    using MonotonicNowFn = std::function<double()>;

    explicit PlaybackClock(MonotonicNowFn now_fn = default_monotonic_now)
        : now_fn_(std::move(now_fn)),
          base_time_sec_(now_fn_()) {}

    double now_sec() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (paused_) {
            return paused_pts_sec_;
        }
        const double elapsed = now_fn_() - base_time_sec_;
        return base_pts_sec_ + (elapsed > 0.0 ? elapsed : 0.0);
    }

    void set_sec(double pts_sec) override {
        std::lock_guard<std::mutex> lock(mutex_);
        const double clamped = (pts_sec >= 0.0) ? pts_sec : 0.0;
        base_pts_sec_ = clamped;
        base_time_sec_ = now_fn_();
        if (paused_) {
            paused_pts_sec_ = clamped;
        }
    }

    void set_paused(bool paused) override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (paused == paused_) {
            return;
        }
        const double mono = now_fn_();
        if (paused) {
            const double elapsed = mono - base_time_sec_;
            paused_pts_sec_ = base_pts_sec_ + (elapsed > 0.0 ? elapsed : 0.0);
            paused_ = true;
        } else {
            base_pts_sec_ = paused_pts_sec_;
            base_time_sec_ = mono;
            paused_ = false;
        }
    }

    bool is_paused() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return paused_;
    }

    void reset(double pts_sec = 0.0) override {
        std::lock_guard<std::mutex> lock(mutex_);
        const double clamped = (pts_sec >= 0.0) ? pts_sec : 0.0;
        base_pts_sec_ = clamped;
        paused_pts_sec_ = clamped;
        base_time_sec_ = now_fn_();
    }

    static double default_monotonic_now() {
        using Clock = std::chrono::steady_clock;
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            Clock::now().time_since_epoch()).count();
        return static_cast<double>(ns) * 1e-9;
    }

private:
    MonotonicNowFn now_fn_;
    mutable std::mutex mutex_;
    double base_pts_sec_ = 0.0;
    double paused_pts_sec_ = 0.0;
    double base_time_sec_ = 0.0;
    bool paused_ = false;
};

}  // namespace mff::domain
