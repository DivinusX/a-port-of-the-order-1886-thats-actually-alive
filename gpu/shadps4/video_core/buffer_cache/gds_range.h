// SPDX-FileCopyrightText: Copyright 2026 The Order 1886 port contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <cstdint>

namespace VideoCore {

/// Byte range of a command-processor GDS access after it is limited to the emulated GDS.
struct GdsSpan {
    std::uint64_t offset;    ///< First byte inside the GDS (equals the request offset).
    std::uint64_t size;      ///< Bytes inside the GDS; 0 when nothing of the request fits.
    std::uint64_t requested; ///< Bytes the guest asked for.
    bool clipped;            ///< True when size < requested.
};

/// GAP-17: the part of [offset, offset + size) that lies inside a GDS of `capacity` bytes.
///
/// GDS on the guest GPU is 64 KiB and shader DS instructions cannot address past it (M0 holds a
/// 16-bit base and a 16-bit size). Command-processor packets carry larger byte counts: The
/// Order: 1886 clears one dword per 16x16 screen tile, which is 96,000 bytes at 3840x1600.
/// Passing such a range to vkCmdFillBuffer/vkCmdCopyBuffer on the 64 KiB GDS buffer writes past
/// the buffer (VUID-vkCmdFillBuffer-size-00027) and faults the GPU. The bytes beyond the GDS do
/// not exist on the guest either, so only the part inside it is performed; the caller reports
/// every clipped request. Computed in 64 bits, so offset + size never wraps.
constexpr GdsSpan ClipGdsSpan(std::uint64_t offset, std::uint64_t size,
                              std::uint64_t capacity) noexcept {
    if (offset >= capacity) {
        return {offset, 0, size, size != 0};
    }
    const std::uint64_t room = capacity - offset;
    const std::uint64_t kept = size < room ? size : room;
    return {offset, kept, size, kept != size};
}

/// Bytes of a copy that can be performed when either side (or both) is GDS: the common prefix
/// that lies inside the GDS on every GDS side. Each side is checked against its own offset. A
/// non-GDS side is guest memory and is not limited here.
constexpr std::uint64_t ClipGdsCopy(std::uint64_t dst, std::uint64_t src, std::uint64_t size,
                                    bool dst_gds, bool src_gds, std::uint64_t capacity) noexcept {
    std::uint64_t kept = size;
    if (dst_gds) {
        const std::uint64_t d = ClipGdsSpan(dst, size, capacity).size;
        kept = d < kept ? d : kept;
    }
    if (src_gds) {
        const std::uint64_t s = ClipGdsSpan(src, size, capacity).size;
        kept = s < kept ? s : kept;
    }
    return kept;
}

/// True when the dword at `offset` lies wholly inside the GDS (EVENT_WRITE_EOS GdsStore).
constexpr bool GdsDwordReadable(std::uint64_t offset, std::uint64_t capacity) noexcept {
    return offset < capacity && capacity - offset >= 4;
}

/// True when a GDS byte range may be given to Vulkan: inside the buffer and, for fills, with
/// offset and size multiples of 4 (VUID-vkCmdFillBuffer-dstOffset-00025 / size-00028).
constexpr bool GdsSpanValid(std::uint64_t offset, std::uint64_t size, std::uint64_t capacity,
                            bool is_fill) noexcept {
    if (size == 0 || offset >= capacity || size > capacity - offset) {
        return false;
    }
    return !is_fill || (offset % 4 == 0 && size % 4 == 0);
}

} // namespace VideoCore
