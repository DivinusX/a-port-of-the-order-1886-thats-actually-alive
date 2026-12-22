// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <cstdlib>

namespace Shader {

/// CLARITY-02 (Native by Necessity): decode UNORM 4x8 with explicit arithmetic. Default ON;
/// ORDER1886_UNORM8_DECODE_N1=0 restores the packed instruction.
/// One function for the emitter and the shader cache folder, so the two can never disagree.
[[nodiscard]] inline bool UnormDecodeN1Enabled() noexcept {
    const char* s = std::getenv("ORDER1886_UNORM8_DECODE_N1");
    return !s || !(*s == '0' || *s == 'n' || *s == 'N' || *s == 'f' || *s == 'F');
}

} // namespace Shader
