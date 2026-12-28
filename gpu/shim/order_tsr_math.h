// SPDX-License-Identifier: GPL-2.0-or-later
// Pure arithmetic of the temporal super resolution path (vk_order_tsr.h), kept apart for tests.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace OrderTsrMath {

/// Radical inverse of `index` in `base`, in [0, 1).
constexpr float Halton(uint32_t index, uint32_t base) {
    float f = 1.0f, result = 0.0f;
    for (; index; index /= base) {
        f /= float(base);
        result += f * float(index % base);
    }
    return result;
}

/// Jitter phases: 8 samples per output pixel (AMD and NVIDIA guides).
constexpr uint32_t PhaseCount(uint32_t render_width, uint32_t output_width) {
    const float ratio = float(output_width) / float(std::max(render_width, 1u));
    return std::max(8u, uint32_t(8.0f * ratio * ratio + 0.5f));
}

/// Jitter of frame `frame` in render pixels, strictly inside (-0.5, 0.5).
constexpr std::array<float, 2> Jitter(uint64_t frame, uint32_t phases) {
    const uint32_t index = uint32_t(frame % phases) + 1;
    return {Halton(index, 2) - 0.5f, Halton(index, 3) - 0.5f};
}

/// Texture LOD bias that brings back the mip level of the output size.
inline float LodBias(uint32_t render_width, uint32_t output_width) {
    return output_width > render_width ? std::log2(float(render_width) / float(output_width)) : 0.0f;
}

/// An image of the game scaled to the output width, keeping its shape.
constexpr std::array<uint32_t, 2> Output(uint32_t w, uint32_t h, uint32_t output_width) {
    return {output_width, uint32_t((uint64_t(h) * output_width + w / 2) / std::max(w, 1u))};
}

/// Render width of quality mode 0-4 (Ps4Settings::Preset) for an output width: a multiple of 16, at
/// least the 1280 the game can do. order1886.py super_resolution() has the same rule.
inline int RenderWidth(int output_width, int mode) {
    constexpr double ratios[] = {1.0, 1.5, 1.7, 2.0, 3.0};
    const double ratio = ratios[std::clamp(mode, 0, 4)];
    return std::max(1280, int(std::nearbyint(output_width / ratio / 16.0)) * 16);
}

} // namespace OrderTsrMath
