// SPDX-License-Identifier: GPL-2.0-or-later
// Mouse control settings (NM-5A/5B): the rules for the keys runtime.ini holds, shared by the
// settings loader, the F1 Controls tab and the tests. Platform-independent, no I/O.
//
// Keys (runtime.ini, the state folder):
//   mouse_sensitivity      10..500 percent, default 100 (both mouse modes; existing key)
//   mouse_invert_y         0/1, default 0 (both mouse modes; existing key)
//   native_mouse           0/1, default 0 = legacy (the public default; existing key-less builds)
//   mouse_ads_sensitivity  10..200 percent of normal while aiming, default 60 (native mode)
// A value that is not a whole number keeps the default; a number outside the range is clamped.
#pragma once
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <string>

namespace Ps4MouseSettings {

inline constexpr int kSensitivityMin = 10, kSensitivityMax = 500, kSensitivityDefault = 100,
                     kSensitivityStep = 5;
inline constexpr int kAdsMin = 10, kAdsMax = 200, kAdsDefault = 60, kAdsStep = 5;
/// The developer variable ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY keeps its NM-4 range.
inline constexpr double kAdsEnvMin = 0.05, kAdsEnvMax = 20.0;

/// A whole decimal number (surrounding blanks allowed), or false.
inline bool ParseWhole(const std::string& text, long& out) {
    const char* begin = text.c_str();
    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(begin, &end, 10);
    if (end == begin || errno == ERANGE) return false;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end) return false;
    out = value;
    return true;
}

inline int Sensitivity(const std::string& text) {
    long v;
    return ParseWhole(text, v) ? int(std::clamp<long>(v, kSensitivityMin, kSensitivityMax)) : kSensitivityDefault;
}
inline int AdsPercent(const std::string& text) {
    long v;
    return ParseWhole(text, v) ? int(std::clamp<long>(v, kAdsMin, kAdsMax)) : kAdsDefault;
}
/// native_mouse: 1 native, 0 legacy, anything else -1 (keep what was there).
inline int NativeFlag(const std::string& text) {
    long v;
    return ParseWhole(text, v) && (v == 0 || v == 1) ? int(v) : -1;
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
