// SPDX-License-Identifier: GPL-2.0-or-later
// WP-02C: the F1 "Cinematic framing" preview pictures, embedded into libps4gpu at build time
// (gpu/CMakeLists.txt generates the arrays from shim/assets/framing-*.png) so Linux and Windows
// ship them without separate files. Real gameplay captures of one Whitechapel scene: Original
// keeps its exact 2.40:1 band inside the black bars, Vert+ (PR #78 by Oreo81) is full-frame 16:9.
// Both are 384x216 PNGs, decoded once by Ps4Png when the row is first shown.

#pragma once

#include <cstddef>

namespace Ps4FramingPreview {

extern const unsigned char kOriginal[];
extern const size_t kOriginalSize;
extern const unsigned char kVertPlus[];
extern const size_t kVertPlusSize;

constexpr int kWidth = 384;
constexpr int kHeight = 216;

} // namespace Ps4FramingPreview
