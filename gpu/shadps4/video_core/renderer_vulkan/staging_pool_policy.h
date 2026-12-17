// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "common/types.h"

namespace Vulkan {

enum class StagingMemoryKind : size_t {
    DeviceLocal = 0,
    HostUncached = 1,
    HostCached = 2,
    Count = 3,
};

enum class StagingPressureLevel : u8 {
    Normal = 0,
    Elevated = 1,
    Critical = 2,
};

struct StagingTypePolicy {
    size_t ring_keep_blocks{};
    size_t ring_max_blocks{};
    u64 ring_idle_frames{};
    u64 ring_excess_idle_frames{};
    u64 large_keep_bytes{};
    u64 large_idle_frames{};
    u64 large_excess_idle_frames{};
    /// Most large buffers released by one trim pass (oldest first); the rest wait for later passes.
    /// Destroying a buffer costs ~0.1 ms, and a TTL wave of ~300 readback buffers took 33 ms in one pass.
    size_t large_max_trims_per_pass = ~size_t{0};
};

struct StagingBudgetInput {
    u64 dev_usage{};
    u64 dev_budget{};
    u64 total_memory_budget{};
    u64 dev_staging_bytes{};
    u64 forced_budget{};
    bool can_report_memory_usage{};
    bool is_integrated{};
};

struct StagingPressureTracker {
    static constexpr u64 DOWNGRADE_HOLD_FRAMES = 180;

    StagingPressureLevel level = StagingPressureLevel::Normal;
    u64 last_change_frame = 0;

    StagingPressureLevel Update(const StagingBudgetInput& input, u64 frame) noexcept {
        const StagingPressureLevel desired = EvaluateDesiredLevel(input);
        if (desired == level) {
            return level;
        }
        if (desired > level) {
            // Escalate immediately when memory tightens so OOM/pressure trimming has zero lag.
            level = desired;
            last_change_frame = frame;
            return level;
        }
        // Hold current tier across a cooldown window before relaxing to avoid boundary thrashing.
        if (frame >= last_change_frame && (frame - last_change_frame) >= DOWNGRADE_HOLD_FRAMES) {
            level = desired;
            last_change_frame = frame;
        }
        return level;
    }

private:
    StagingPressureLevel EvaluateDesiredLevel(const StagingBudgetInput& input) const noexcept {
        if (input.can_report_memory_usage || input.forced_budget != 0) {
            const u64 effective_budget =
                input.forced_budget != 0
                    ? input.forced_budget
                    : (input.dev_budget != 0 ? input.dev_budget : input.total_memory_budget);
            if (effective_budget == 0) {
                return StagingPressureLevel::Normal;
            }
            const u64 usage_pct = (input.dev_usage * 100) / effective_budget;
            const bool small_budget = effective_budget <= 6500_MB;
            const u64 elevate_enter = small_budget ? 65 : 72;
            const u64 elevate_exit = small_budget ? 58 : 64;
            const u64 critical_enter = small_budget ? 85 : 86;
            const u64 critical_exit = small_budget ? 78 : 80;

            if (usage_pct >= critical_enter ||
                (level == StagingPressureLevel::Critical && usage_pct >= critical_exit)) {
                return StagingPressureLevel::Critical;
            }
            if (usage_pct >= elevate_enter ||
                (level != StagingPressureLevel::Normal && usage_pct >= elevate_exit)) {
                return StagingPressureLevel::Elevated;
            }
            return StagingPressureLevel::Normal;
        }

        // Fallback when VK_EXT_memory_budget is unsupported: scale conservatively off
        // total_memory_budget and live DeviceLocal staging residency without ever stalling.
        const u64 fallback_budget = input.total_memory_budget;
        if (fallback_budget == 0) {
            return StagingPressureLevel::Elevated;
        }
        const StagingPressureLevel min_floor =
            fallback_budget <= 4608_MB ? StagingPressureLevel::Elevated
                                       : StagingPressureLevel::Normal;
        const u64 staging_pct = (input.dev_staging_bytes * 100) / fallback_budget;
        const u64 critical_enter = fallback_budget <= 4608_MB ? 12 : 18;
        const u64 critical_exit = fallback_budget <= 4608_MB ? 9 : 14;
        const u64 elevate_enter = 10;
        const u64 elevate_exit = 7;

        StagingPressureLevel target = min_floor;
        if (staging_pct >= critical_enter ||
            (level == StagingPressureLevel::Critical && staging_pct >= critical_exit)) {
            target = StagingPressureLevel::Critical;
        } else if (staging_pct >= elevate_enter ||
                   (level != StagingPressureLevel::Normal && staging_pct >= elevate_exit)) {
            target = std::max(target, StagingPressureLevel::Elevated);
        }
        return target;
    }
};

inline StagingTypePolicy GetStagingTypePolicy(StagingMemoryKind kind, StagingPressureLevel level,
                                              std::optional<size_t> keep_blocks_override =
                                                  std::nullopt) noexcept {
    // Rows: [DeviceLocal, HostUncached, HostCached]
    // Normal / Elevated / Critical keep sensible warm working sets (never blind 0 in Normal).
    static constexpr std::array<std::array<StagingTypePolicy, 3>, 3> TABLE = {{
        // StagingPressureLevel::Normal
        {{
            // DeviceLocal (TileManager <=16 MiB ring + >16 MiB detile/CopyColorAndDepth)
            {4, 12, 600, 60, 64_MB, 600, 60, 4},
            // HostUncached (CPU->GPU streaming upload ring; preserves 8-block / 128 MiB prewarm)
            {8, 16, 900, 120, 64_MB, 900, 120, 4},
            // HostCached (GPU->CPU readbacks & deferred batches). PROP-02b: large (deferred readback)
            // buffers keep PROP-01 retention - no byte cap, 3000 idle flips. The 64 MiB cap / 120-flip
            // excess window freed ~300 x 320 KiB buffers between readback bursts ~300 flips apart and
            // re-created them every burst (AMM-3b ORDER1886_STAGING_LOG, ~7 creates/s).
            // AMM-4: at most 4 released per pass (a TTL wave of 335 took one 33 ms pass).
            {1, 4, 900, 120, ~u64{0}, 3000, 3000, 4},
        }},
        // StagingPressureLevel::Elevated
        {{
            {2, 6, 180, 15, 16_MB, 180, 15, 8},
            {4, 10, 240, 30, 32_MB, 240, 30, 8},
            {1, 2, 240, 30, 32_MB, 240, 30, 8},
        }},
        // StagingPressureLevel::Critical (large releases unbounded: memory first under pressure)
        {{
            {1, 2, 30, 4, 0, 30, 4},
            {2, 4, 60, 8, 0, 60, 8},
            {0, 1, 60, 8, 0, 60, 8},
        }},
    }};

    const size_t t = static_cast<size_t>(kind);
    const size_t p = static_cast<size_t>(level);
    StagingTypePolicy policy = TABLE[p][t];
    if (keep_blocks_override.has_value()) {
        // ORDER1886_STAGING_KEEP_MB sets the ring floor in every tier (AMM-3 review F2): a value
        // above the table restores HEAD's pinned rings (e.g. 512 -> 32 blocks), the rollback lever.
        policy.ring_keep_blocks = *keep_blocks_override;
        policy.ring_max_blocks = *keep_blocks_override == 0
                                     ? std::min<size_t>(policy.ring_max_blocks, 2)
                                     : std::max(policy.ring_max_blocks, *keep_blocks_override);
    }
    return policy;
}

/// ORDER1886_STAGING_ADAPTIVE=0 (rollback): PROP-01 retention for every type and tier. Rings keep
/// `keep_blocks` (ORDER1886_STAGING_KEEP_MB, default 512 MiB) and drop blocks idle >= 3000 flips;
/// large buffers drop after 3000 idle flips; no caps, no pressure tiers.
inline StagingTypePolicy LegacyStagingPolicy(size_t keep_blocks) noexcept {
    constexpr u64 IDLE_FRAMES = 3000;
    constexpr u64 NEVER = ~u64{0};
    return {.ring_keep_blocks = keep_blocks,
            .ring_max_blocks = ~size_t{0},
            .ring_idle_frames = IDLE_FRAMES,
            .ring_excess_idle_frames = NEVER,
            .large_keep_bytes = NEVER,
            .large_idle_frames = IDLE_FRAMES,
            .large_excess_idle_frames = NEVER};
}

/// One ring block or large buffer as the trim selection sees it. `gpu_free` is the caller's
/// Scheduler::IsFree(tick) answer: frame age alone never releases memory the GPU may still use.
struct StagingEntryState {
    u64 last_used_frame{};
    u64 bytes{};
    bool held{};     ///< deferred large allocation still owned by a pending transfer
    bool gpu_free{}; ///< timeline says the last GPU use completed
};

inline u64 StagingIdleFrames(u64 frame, u64 last_used_frame) noexcept {
    return frame >= last_used_frame ? frame - last_used_frame : 0;
}

namespace detail {
inline bool StagingEvictable(const StagingEntryState& e, u64 frame, u64 min_idle) noexcept {
    return !e.held && e.gpu_free && StagingIdleFrames(frame, e.last_used_frame) >= min_idle;
}

/// Oldest evictable entry not yet marked, or nullopt.
inline std::optional<size_t> OldestEvictable(std::span<const StagingEntryState> entries,
                                             const std::vector<bool>& marked, u64 frame,
                                             u64 min_idle) noexcept {
    std::optional<size_t> oldest;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (!marked[i] && StagingEvictable(entries[i], frame, min_idle) &&
            (!oldest || entries[i].last_used_frame < entries[*oldest].last_used_frame)) {
            oldest = i;
        }
    }
    return oldest;
}
} // namespace detail

/// Ring blocks to release this step (PROP-02): idle >= ring_idle_frames while above the keep
/// floor, then the oldest blocks idle >= ring_excess_idle_frames while above ring_max_blocks.
inline std::vector<bool> SelectRingTrims(std::span<const StagingEntryState> blocks, u64 frame,
                                         const StagingTypePolicy& policy) {
    std::vector<bool> marked(blocks.size());
    size_t live = blocks.size();
    for (size_t i = blocks.size(); i-- > 0 && live > policy.ring_keep_blocks;) {
        if (detail::StagingEvictable(blocks[i], frame, policy.ring_idle_frames)) {
            marked[i] = true;
            --live;
        }
    }
    while (live > policy.ring_max_blocks && live > policy.ring_keep_blocks) {
        const auto oldest =
            detail::OldestEvictable(blocks, marked, frame, policy.ring_excess_idle_frames);
        if (!oldest) {
            break;
        }
        marked[*oldest] = true;
        --live;
    }
    return marked;
}

/// Large buffers to release this step (PROP-02): idle >= large_idle_frames, then the oldest idle
/// >= large_excess_idle_frames while unheld bytes exceed large_keep_bytes; at most
/// large_max_trims_per_pass of them, oldest first (AMM-4 bounded reclamation).
inline std::vector<bool> SelectLargeTrims(std::span<const StagingEntryState> entries, u64 frame,
                                          const StagingTypePolicy& policy) {
    std::vector<bool> marked(entries.size());
    u64 idle_bytes = 0;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (detail::StagingEvictable(entries[i], frame, policy.large_idle_frames)) {
            marked[i] = true;
        } else if (!entries[i].held) {
            idle_bytes += entries[i].bytes;
        }
    }
    while (idle_bytes > policy.large_keep_bytes) {
        const auto oldest =
            detail::OldestEvictable(entries, marked, frame, policy.large_excess_idle_frames);
        if (!oldest) {
            break;
        }
        marked[*oldest] = true;
        idle_bytes -= entries[*oldest].bytes;
    }
    // Bounded reclamation: keep the oldest large_max_trims_per_pass marks; later passes take the rest.
    std::vector<size_t> picked;
    for (size_t i = 0; i < marked.size(); ++i) {
        if (marked[i]) {
            picked.push_back(i);
        }
    }
    if (picked.size() > policy.large_max_trims_per_pass) {
        std::ranges::stable_sort(picked, {}, [&](size_t i) { return entries[i].last_used_frame; });
        for (size_t k = policy.large_max_trims_per_pass; k < picked.size(); ++k) {
            marked[picked[k]] = false;
        }
    }
    return marked;
}

} // namespace Vulkan
