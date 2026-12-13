// SPDX-License-Identifier: GPL-2.0-or-later
// Mouse control settings (NM-5A/5B): the rules for the keys runtime.ini holds, shared by the
// settings loader, the F1 Controls tab and the tests. Platform-independent, no I/O.
//
// Keys (runtime.ini, the state folder):
//   mouse_sensitivity      10..500 percent, default 100 (both mouse modes; existing key)
//   mouse_invert_y         0/1, default 0 (both mouse modes; existing key)
//   native_mouse           0/1, default 0 = legacy (the public default; existing key-less builds)
//   mouse_ads_sensitivity  10..200 percent of normal while aiming, default 60 (native mode)
//   aim_assist             0 Off, 1 Auto (default), 2 On: conventional Aim Assist (NM-5AB-R4A)
// A value that is not a whole number keeps the default; a number outside the range is clamped
// (aim_assist: any other value keeps Auto).
#pragma once
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <string>

namespace Ps4MouseSettings {

#define MOUSE_CONTROL(Name, key, low, high, value, step, kind, reset) \
    inline constexpr int k##Name##Min = low, k##Name##Max = high, k##Name##Default = value, k##Name##Step = step;
#define MOUSE_ADS_OVERRIDE(low, high) inline constexpr double kAdsEnvMin = low, kAdsEnvMax = high;
#include "../../scripts/order1886_mouse_controls.def"
#undef MOUSE_ADS_OVERRIDE
#undef MOUSE_CONTROL

/// A whole decimal number (surrounding blanks allowed), or false.
inline bool ParseWhole(const std::string& text, std::int64_t& out) {
    const char* begin = text.c_str();
    char* end = nullptr;
    errno = 0;
    const auto value = std::strtoll(begin, &end, 10);
    if (end == begin || errno == ERANGE) return false;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end) return false;
    out = value;
    return true;
}

inline int Sensitivity(const std::string& text) {
    std::int64_t v;
    return ParseWhole(text, v) ? int(std::clamp<std::int64_t>(v, kSensitivityMin, kSensitivityMax)) : kSensitivityDefault;
}
inline int AdsPercent(const std::string& text) {
    std::int64_t v;
    return ParseWhole(text, v) ? int(std::clamp<std::int64_t>(v, kAdsMin, kAdsMax)) : kAdsDefault;
}
inline bool Boolean(const std::string& text, bool fallback) {
    std::int64_t value;
    return ParseWhole(text, value) ? value != 0 : fallback;
}
/// native_mouse: 1 native, 0 legacy, anything else -1 (keep what was there).
inline int NativeFlag(const std::string& text) {
    std::int64_t v;
    return ParseWhole(text, v) && (v == 0 || v == 1) ? int(v) : -1;
}
/// Aim Assist (NM-5AB-R4A, runtime_aim_assist.h): Off, Auto or On; anything else Auto.
inline constexpr int kAimAssistOff = kAimAssistMin, kAimAssistAuto = kAimAssistDefault, kAimAssistOn = kAimAssistMax;
inline int AimAssistMode(const std::string& text) {
    std::int64_t v;
    return ParseWhole(text, v) && v >= kAimAssistOff && v <= kAimAssistOn ? int(v) : kAimAssistDefault;
}
inline const char* AimAssistName(int mode) {
    return mode == kAimAssistOff ? "Off" : mode == kAimAssistOn ? "On" : "Auto";
}
/// What the game's assistance does while aiming a weapon: true when the F1 mode leaves it on.
/// Mirrors aim_assist_disabled (runtime_aim_assist.c) for an in-scope update.
inline bool AimAssistWhileAiming(int mode, bool stock_on, bool native_owns) {
    if (mode == kAimAssistOff) return false;
    if (mode == kAimAssistOn) return true;
    return stock_on && !native_owns;
}
/// The developer ADS variable: a multiplier in [0.05, 20], or a negative value when unusable.
inline double AdsEnv(const char* text) {
    if (!text || !*text) return -1.0;
    char* end = nullptr;
    const double v = std::strtod(text, &end);
    return *end || !std::isfinite(v) || v < kAdsEnvMin || v > kAdsEnvMax ? -1.0 : v;
}
/// The startup mouse mode the runtime requests: ORDER1886_NATIVE_MOUSE when set (1 or trace
/// native, any other value legacy), else the saved native_mouse. Mirrors runtime_camera.c.
inline bool NativeRequested(const char* env, bool saved) {
    if (env && *env) return std::string(env) == "1" || std::string(env) == "trace";
    return saved;
}

/// Slider positions (F1): index <-> value, clamped and snapped to the step.
inline int Steps(int min, int max, int step) { return (max - min) / step + 1; }
inline int ToIndex(int value, int min, int max, int step) {
    return (std::clamp(value, min, max) - min + step / 2) / step;
}
inline int FromIndex(int index, int min, int max, int step) {
    return std::clamp(min + std::clamp(index, 0, Steps(min, max, step) - 1) * step, min, max);
}
/// Percent of the default angle while aiming: sensitivity x multiplier (100% x 0.60 = 60%).
inline int EffectiveAdsPercent(int sensitivity, double ads) {
    return int(std::lround(std::clamp(sensitivity, kSensitivityMin, kSensitivityMax) * ads));
}

} // namespace Ps4MouseSettings
