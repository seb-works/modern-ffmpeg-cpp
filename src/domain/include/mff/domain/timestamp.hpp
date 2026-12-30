#pragma once

#include <cstdint>
#include <limits>
#include <numeric>

namespace mff::domain {

// Sentinel matching FFmpeg's AV_NOPTS_VALUE (INT64_MIN) without including any FFmpeg header.
inline constexpr std::int64_t kNoPts = std::numeric_limits<std::int64_t>::min();

// Exact rational time_base (num / den), mirroring AVRational in pure C++20.
struct Rational {
    std::int64_t num = 0;
    std::int64_t den = 1;

    constexpr bool valid() const noexcept { return num > 0 && den > 0; }
    constexpr double to_double() const noexcept {
        return (den != 0) ? (static_cast<double>(num) / static_cast<double>(den)) : 0.0;
    }
    constexpr bool operator==(const Rational&) const noexcept = default;
};

// Overflow-safe integer rescaling: round-to-nearest (val * src_tb / dst_tb).
// Equivalent to av_rescale_q() in pure C++20 (zero FFmpeg dependency).
inline std::int64_t rescale_timestamp(
    std::int64_t val,
    Rational src_tb,
    Rational dst_tb) noexcept {
    if (val == kNoPts || !src_tb.valid() || !dst_tb.valid()) {
        return kNoPts;
    }
    if (src_tb == dst_tb) {
        return val;
    }

    const std::int64_t mul = src_tb.num * dst_tb.den;
    const std::int64_t div = src_tb.den * dst_tb.num;
    if (div == 0) {
        return kNoPts;
    }
    const std::int64_t g = std::gcd(mul < 0 ? -mul : mul, div < 0 ? -div : div);
    const std::int64_t a = mul / g;
    const std::int64_t b = div / g;

    const std::uint64_t ua = static_cast<std::uint64_t>(a);
    const std::uint64_t ub = static_cast<std::uint64_t>(b);
    const bool neg = (val < 0);
    const std::uint64_t uval = neg
        ? (static_cast<std::uint64_t>(-(val + 1)) + 1ULL)
        : static_cast<std::uint64_t>(val);

    // Pure ISO C++20 overflow-safe exact rescale: (uval * ua + ub/2) / ub = (uval/ub)*ua + ((uval%ub)*ua + ub/2)/ub
    const std::uint64_t q = uval / ub;
    const std::uint64_t r = uval % ub;
    std::uint64_t mag = 0;
    if (ua == 0 || r <= (std::numeric_limits<std::uint64_t>::max() - (ub / 2)) / ua) {
        mag = q * ua + (r * ua + (ub / 2)) / ub;
    } else {
        const long double scaled =
            (static_cast<long double>(uval) * static_cast<long double>(ua)) /
            static_cast<long double>(ub);
        mag = static_cast<std::uint64_t>(scaled + 0.5L);
    }
    return neg ? -static_cast<std::int64_t>(mag) : static_cast<std::int64_t>(mag);
}

// Frame-accurate integer timestamp model (PTS / DTS / duration + rational time_base).
// Eliminates floating-point drift on VFR / B-frame / long-duration streams while keeping
// convenient pts_sec() / dts_sec() helpers for UI, OSD, and JSON telemetry.
struct Timestamp {
    std::int64_t pts = kNoPts;
    std::int64_t dts = kNoPts;
    std::int64_t duration = 0;
    Rational time_base{0, 1};

    constexpr bool has_pts() const noexcept { return pts != kNoPts; }
    constexpr bool has_dts() const noexcept { return dts != kNoPts; }
    constexpr bool has_time_base() const noexcept { return time_base.valid(); }

    constexpr double pts_sec() const noexcept {
        return (has_pts() && has_time_base())
            ? (static_cast<double>(pts) * time_base.to_double())
            : 0.0;
    }

    constexpr double dts_sec() const noexcept {
        return (has_dts() && has_time_base())
            ? (static_cast<double>(dts) * time_base.to_double())
            : 0.0;
    }

    constexpr double duration_sec() const noexcept {
        return (duration > 0 && has_time_base())
            ? (static_cast<double>(duration) * time_base.to_double())
            : 0.0;
    }

    std::int64_t rescale_pts(Rational dst_tb) const noexcept {
        return rescale_timestamp(pts, time_base, dst_tb);
    }

    std::int64_t rescale_dts(Rational dst_tb) const noexcept {
        return rescale_timestamp(dts, time_base, dst_tb);
    }

    constexpr bool operator==(const Timestamp&) const noexcept = default;
};

}  // namespace mff::domain
