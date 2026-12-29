// SPDX-FileCopyrightText: Copyright 2024 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <atomic>
#include <boost/container/set.hpp>
#include <boost/container/small_vector.hpp>
#include "common/types.h"

namespace Serialization {
struct Archive;
}

namespace Shader {

using PFN_SrtWalker = void PS4_SYSV_ABI (*)(const u32* /*user_data*/, u32* /*flat_dst*/);
PFN_SrtWalker RegisterWalkerCode(const u8* ptr, size_t size);
/// Returns a disjoint, strictly write-once clone of `gpu_walker` for background/speculative
/// threads so GPU-thread in-place patching in SrtWalkerSignalHandler can never cross-modify
/// executable bytes while another core is executing them.
PFN_SrtWalker GetImmutableSrtWalker(PFN_SrtWalker gpu_walker);
/// How often a walker has been rewritten after a fault. One generated before the last time may read zeros now.
u64 SrtWalkerPatches() noexcept;
/// The messages about offsets that cannot be flattened are written after the lock all translations share is released.
inline std::atomic<bool> srt_messages_after_lock{false};

struct PersistentSrtInfo {
    // Special case when fetch shader uses step rates.
    struct SrtSharpReservation {
        u32 sgpr_base;
        u32 dword_offset;
        u32 num_dwords;
    };

    PFN_SrtWalker walker_func{};
    size_t walker_func_size{};
    u32 flattened_bufsize_dw = 16; // NumUserDataRegs

    void Serialize(Serialization::Archive& ar) const;
    bool Deserialize(Serialization::Archive& ar);
};

} // namespace Shader
