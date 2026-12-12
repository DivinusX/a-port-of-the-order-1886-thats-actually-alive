// SPDX-License-Identifier: GPL-2.0-or-later
// Native mouse camera core (Issue #109, NM-4, experimental, off by default).
//
// Platform-independent: no SDL, no OS calls. The window thread (producer) adds relative mouse
// counts; the guest camera adapter (consumer, guest thread) takes them once per camera update and
// turns them into an angle. Lock-free: two atomic fixed-point accumulators exchanged to zero, so a
// count is applied exactly once whichever side runs first, and nothing is allocated.
//
// What it deliberately does not do: no dead zone, no stick saturation, no acceleration, no
// smoothing, no frame-time scaling (mouse counts are already a displacement).
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace Ps4NativeMouse {

/// Radians per mouse count at launcher sensitivity 100 (0.066 deg/count: 52.8 deg per inch at
/// 800 counts per inch). Developer tuning: yaw_scale / pitch_scale in mouse-tuning.ini.
inline constexpr double kBaseRadPerCount = 0.066 * 3.14159265358979323846 / 180.0;
/// Motion older than this is stale (the camera did not update: loading, menus, cinematics) and is
/// discarded instead of being replayed when the camera resumes.
inline constexpr double kMaxGapSeconds = 0.25;
/// One take larger than this (counts per axis) is treated as junk (a warp, a driver glitch) and
/// discarded whole rather than turning the camera by an absurd angle.
inline constexpr double kMaxCountsPerTake = 20000.0;
inline constexpr double kFixedOne = 65536.0; // counts are stored as 16.16 fixed point

struct Settings {
    double yaw_rad_per_count{kBaseRadPerCount};
    double pitch_rad_per_count{kBaseRadPerCount};
    bool invert_y{};

    /// sensitivity: the launcher's mouse sensitivity (10..500, 100 = default).
    static Settings From(int sensitivity, bool invert_y, double yaw_scale = 1.0, double pitch_scale = 1.0) {
        const double s = std::clamp(sensitivity, 10, 500) / 100.0;
        const auto scale = [](double v) { return std::isfinite(v) ? std::clamp(v, 0.05, 20.0) : 1.0; };
        return {kBaseRadPerCount * s * scale(yaw_scale), kBaseRadPerCount * s * scale(pitch_scale), invert_y};
    }
};

/// Angle for the guest: yaw positive = turn right (as the right stick to the right), pitch
/// positive = look down (as the right stick pulled down), matching the legacy mouse mapping.
struct Angles {
    float yaw{}, pitch{};
    bool valid{}; ///< false: nothing to apply (disarmed, stale, junk, or zero)
};

class Accumulator {
public:
    /// Producer (window thread). armed = native mouse look wanted and the mouse captured. Disarming
    /// (focus loss, F1 menu, release with Esc/F6, capture failure) discards pending motion.
    void SetArmed(bool value) {
        if (armed_producer == value) return;
        armed_producer = value;
        x.store(0, std::memory_order_relaxed);
        y.store(0, std::memory_order_relaxed);
        epoch.fetch_add(1, std::memory_order_acq_rel);
        armed.store(value, std::memory_order_release);
    }
    /// Producer: relative motion in mouse counts (SDL xrel/yrel). Ignored while disarmed.
    void Motion(float dx, float dy) {
        if (!armed_producer || !std::isfinite(dx) || !std::isfinite(dy)) return;
        if (std::fabs(dx) > kMaxCountsPerTake || std::fabs(dy) > kMaxCountsPerTake) return;
        x.fetch_add(static_cast<std::int64_t>(std::llround(dx * kFixedOne)), std::memory_order_relaxed);
        y.fetch_add(static_cast<std::int64_t>(std::llround(dy * kFixedOne)), std::memory_order_relaxed);
    }
    bool Armed() const { return armed.load(std::memory_order_acquire); }

    /// Consumer (guest thread): everything accumulated since the last take, converted to angles.
    /// allowed = the game currently accepts look input at this camera update; when false the
    /// motion is taken and discarded, never queued. now = seconds, any monotonic clock.
    Angles Take(double now, bool allowed, const Settings& s) {
        const std::int64_t fx = x.exchange(0, std::memory_order_acq_rel);
        const std::int64_t fy = y.exchange(0, std::memory_order_acq_rel);
        const std::uint32_t e = epoch.load(std::memory_order_acquire);
        const bool stale = last_take < 0 || !(now - last_take <= kMaxGapSeconds) || now < last_take;
        const bool rearmed = e != seen_epoch;
        last_take = now;
        seen_epoch = e;
        if (!allowed || stale || rearmed || !Armed()) return {};
        const double cx = fx / kFixedOne, cy = fy / kFixedOne;
        if (std::fabs(cx) > kMaxCountsPerTake || std::fabs(cy) > kMaxCountsPerTake) return {};
        if (fx == 0 && fy == 0) return {};
        const double yaw = cx * s.yaw_rad_per_count;
        const double pitch = cy * s.pitch_rad_per_count * (s.invert_y ? -1.0 : 1.0);
        if (!std::isfinite(yaw) || !std::isfinite(pitch)) return {};
        return {static_cast<float>(yaw), static_cast<float>(pitch), true};
    }
    /// Consumer: forget the timing history (a new camera owner, a checkpoint load).
    void ResetConsumer() { last_take = -1; }

private:
    std::atomic<std::int64_t> x{0}, y{0};
    std::atomic<std::uint32_t> epoch{0};
    std::atomic<bool> armed{false};
    bool armed_producer{}; // producer thread only
    double last_take{-1};  // consumer thread only
    std::uint32_t seen_epoch{0};
};

/// Process-wide state: the window thread produces into it, the runtime's adapter consumes.
inline Accumulator accumulator;
/// Set by the runtime once its guest camera adapter passed verification and is installed.
inline std::atomic<bool> adapter_installed{false};
/// The adapter turns the camera now: installed and native mode chosen (NM-5A: F1 can switch it
/// live between native and legacy; the hooks stay, only who consumes the mouse changes).
inline std::atomic<bool> adapter_live{false};
/// Why native mode is not running although it was requested at startup (the executable check
/// or install failed), or nullptr. Points to storage that lives for the process.
inline std::atomic<const char*> unavailable{nullptr};
/// Measurement only: arm the accumulator so the trace can record what native mode would add,
/// while the legacy stick path keeps the mouse (active() stays false).
inline std::atomic<bool> observe{false};
/// Developer tuning (ORDER1886_NATIVE_MOUSE_YAW_SCALE / _PITCH_SCALE), 1.0 by default.
inline std::atomic<double> yaw_scale{1.0}, pitch_scale{1.0};

} // namespace Ps4NativeMouse
