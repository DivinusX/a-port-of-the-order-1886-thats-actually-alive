// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>

#include "video_core/renderer_vulkan/staging_pool_policy.h"

int main() {
    using namespace Vulkan;

    // 1. DeviceLocal vs HostUncached vs HostCached separation at Normal pressure:
    //    HostUncached preserves 8-block (128 MiB) prewarm floor; DeviceLocal tightens to 4 (64 MiB).
    const auto dev_norm = GetStagingTypePolicy(StagingMemoryKind::DeviceLocal, StagingPressureLevel::Normal);
    const auto unc_norm = GetStagingTypePolicy(StagingMemoryKind::HostUncached, StagingPressureLevel::Normal);
    const auto cac_norm = GetStagingTypePolicy(StagingMemoryKind::HostCached, StagingPressureLevel::Normal);
    assert(dev_norm.ring_keep_blocks == 4);
    assert(unc_norm.ring_keep_blocks == 8);
    assert(cac_norm.ring_keep_blocks == 1);
    assert(dev_norm.ring_keep_blocks < dev_norm.ring_max_blocks);
    assert(unc_norm.ring_keep_blocks < unc_norm.ring_max_blocks);
    assert(dev_norm.large_keep_bytes == 64_MB);
    assert(unc_norm.large_keep_bytes == 64_MB);
    assert(cac_norm.large_keep_bytes == ~u64{0}); // PROP-02b: readback buffers uncapped in Normal (§10)

    // 2. Pressure tier progression retains warm floor in Elevated/Normal and >=16 MiB in Critical
    //    for DeviceLocal while accelerating idle reclamation and dropping large cache soft cap to 0.
    const auto dev_elev = GetStagingTypePolicy(StagingMemoryKind::DeviceLocal, StagingPressureLevel::Elevated);
    const auto dev_crit = GetStagingTypePolicy(StagingMemoryKind::DeviceLocal, StagingPressureLevel::Critical);
    assert(dev_elev.ring_keep_blocks == 2 && dev_elev.ring_max_blocks == 6);
    assert(dev_elev.ring_idle_frames < dev_norm.ring_idle_frames);
    assert(dev_crit.ring_keep_blocks == 1 && dev_crit.ring_max_blocks == 2);
    assert(dev_crit.large_keep_bytes == 0);
    assert(dev_crit.large_idle_frames < dev_elev.large_idle_frames);

    // 3. Hysteresis & cooldown: upgrades are immediate, downgrades require dropping below exit band
    //    AND waiting DOWNGRADE_HOLD_FRAMES.
    StagingPressureTracker tracker{};
    assert(tracker.Update({
               .dev_usage = 5_GB,
               .dev_budget = 14_GB,
               .total_memory_budget = 14_GB,
               .can_report_memory_usage = true,
           },
           10) == StagingPressureLevel::Normal);

    // 75% usage triggers Elevated immediately on 14 GB budget.
    assert(tracker.Update({
               .dev_usage = 10500_MB,
               .dev_budget = 14_GB,
               .total_memory_budget = 14_GB,
               .can_report_memory_usage = true,
           },
           20) == StagingPressureLevel::Elevated);

    // Oscillating in the hysteresis band (68% < 72% enter, >= 64% exit) holds Elevated even late.
    assert(tracker.Update({
               .dev_usage = 9600_MB,
               .dev_budget = 14_GB,
               .total_memory_budget = 14_GB,
               .can_report_memory_usage = true,
           },
           500) == StagingPressureLevel::Elevated);

    // Dropping well below exit threshold (50%) still holds during DOWNGRADE_HOLD_FRAMES.
    assert(tracker.Update({
               .dev_usage = 7_GB,
               .dev_budget = 14_GB,
               .total_memory_budget = 14_GB,
               .can_report_memory_usage = true,
           },
           100) == StagingPressureLevel::Elevated);

    // After cooldown expires, returns cleanly to Normal.
    assert(tracker.Update({
               .dev_usage = 7_GB,
               .dev_budget = 14_GB,
               .total_memory_budget = 14_GB,
               .can_report_memory_usage = true,
           },
           20 + StagingPressureTracker::DOWNGRADE_HOLD_FRAMES) == StagingPressureLevel::Normal);

    // Immediate jump to Critical at >= 86% (12400 MiB / 14336 MiB = 86.5%).
    assert(tracker.Update({
               .dev_usage = 12400_MB,
               .dev_budget = 14_GB,
               .total_memory_budget = 14_GB,
               .can_report_memory_usage = true,
           },
           210) == StagingPressureLevel::Critical);

    // 4. Forced budget override (ORDER1886_GC_BUDGET_MB=4096) triggers Elevated >= 65% and Critical >= 85%.
    StagingPressureTracker forced_tracker{};
    assert(forced_tracker.Update({
               .dev_usage = 2700_MB,
               .dev_budget = 14_GB,
               .total_memory_budget = 14_GB,
               .forced_budget = 4096_MB,
               .can_report_memory_usage = true,
           },
           1) == StagingPressureLevel::Elevated);
    assert(forced_tracker.Update({
               .dev_usage = 3500_MB,
               .dev_budget = 14_GB,
               .total_memory_budget = 14_GB,
               .forced_budget = 4096_MB,
               .can_report_memory_usage = true,
           },
           2) == StagingPressureLevel::Critical);

    // 5. Fallback when VK_EXT_memory_budget is unsupported (can_report_memory_usage == false):
    //    4 GB discrete GPU starts conservatively at Elevated, escalates to Critical on high staging.
    StagingPressureTracker fallback_4g{};
    assert(fallback_4g.Update({
               .total_memory_budget = 3500_MB,
               .dev_staging_bytes = 64_MB,
               .can_report_memory_usage = false,
           },
           1) == StagingPressureLevel::Elevated);
    assert(fallback_4g.Update({
               .total_memory_budget = 3500_MB,
               .dev_staging_bytes = 512_MB,
               .can_report_memory_usage = false,
           },
           2) == StagingPressureLevel::Critical);

    // 16 GB discrete GPU without VK_EXT_memory_budget stays Normal until staging >= 10% of budget.
    StagingPressureTracker fallback_16g{};
    assert(fallback_16g.Update({
               .total_memory_budget = 14_GB,
               .dev_staging_bytes = 128_MB,
               .can_report_memory_usage = false,
           },
           1) == StagingPressureLevel::Normal);

    // 6. ORDER1886_STAGING_KEEP_MB override cleanly clamps keep floor (including 0).
    const auto ov_64 = GetStagingTypePolicy(StagingMemoryKind::HostUncached, StagingPressureLevel::Normal, 4);
    assert(ov_64.ring_keep_blocks == 4);
    const auto ov_0 = GetStagingTypePolicy(StagingMemoryKind::DeviceLocal, StagingPressureLevel::Normal, 0);
    assert(ov_0.ring_keep_blocks == 0 && ov_0.ring_max_blocks <= 2);
    // Raising it (512 MiB = 32 blocks) is the rollback lever: floor and cap cover 32 in every tier,
    // so a pinned 32-block upload ring is never trimmed, even in Critical.
    for (const auto level : {StagingPressureLevel::Normal, StagingPressureLevel::Critical}) {
        const auto ov_512 = GetStagingTypePolicy(StagingMemoryKind::HostUncached, level, 32);
        assert(ov_512.ring_keep_blocks == 32 && ov_512.ring_max_blocks >= 32);
        std::vector<StagingEntryState> pinned(32, {.last_used_frame = 0, .bytes = 16_MB, .gpu_free = true});
        const auto mask = SelectRingTrims(pinned, 1'000'000, ov_512);
        assert(std::count(mask.begin(), mask.end(), true) == 0);
    }

    // 7. Ring selection (AMM-3 §9). Policy rows used: Normal HostUncached keep 8 / max 16,
    //    idle 900, excess idle 120.
    const auto unc = GetStagingTypePolicy(StagingMemoryKind::HostUncached, StagingPressureLevel::Normal);
    const auto count = [](const std::vector<bool>& m) { return std::count(m.begin(), m.end(), true); };
    {
        // Age progression: a block becomes eligible exactly at ring_idle_frames, never before.
        std::vector<StagingEntryState> b(10, {.last_used_frame = 100, .bytes = 16_MB, .gpu_free = true});
        assert(count(SelectRingTrims(b, 100 + unc.ring_idle_frames - 1, unc)) == 0);
        // Cleanup eligibility + keep floor: all 10 idle, only 2 above the 8-block floor go.
        assert(count(SelectRingTrims(b, 100 + unc.ring_idle_frames, unc)) == 2);
        // GPU completion / in-flight: blocks the timeline has not freed are never selected.
        for (auto& e : b) e.gpu_free = false;
        assert(count(SelectRingTrims(b, 1'000'000, unc)) == 0);
    }
    {
        // Reuse/steady streaming: 20 blocks all used this frame stay, even above ring_max (no churn).
        std::vector<StagingEntryState> b(20, {.last_used_frame = 5000, .bytes = 16_MB, .gpu_free = true});
        assert(count(SelectRingTrims(b, 5000, unc)) == 0);
        // Bursts closer than ring_excess_idle_frames apart keep the over-cap blocks.
        assert(count(SelectRingTrims(b, 5000 + unc.ring_excess_idle_frames - 1, unc)) == 0);
        // Past the excess window: over-cap blocks trimmed oldest first down to ring_max only.
        b[3].last_used_frame = 4000; // oldest
        b[7].last_used_frame = 4500;
        const auto m = SelectRingTrims(b, 5000 + unc.ring_excess_idle_frames, unc);
        assert(count(m) == 20 - static_cast<long>(unc.ring_max_blocks));
        assert(m[3] && m[7]);
        // An in-flight block is skipped; the next oldest goes instead and nothing drops below max.
        b[3].gpu_free = false;
        const auto m2 = SelectRingTrims(b, 5000 + unc.ring_excess_idle_frames, unc);
        assert(!m2[3] && m2[7] && count(m2) == 20 - static_cast<long>(unc.ring_max_blocks));
    }

    // 8. Large selection: retention under the byte cap, held (pending transfer) never released,
    //    over-cap oldest first, GPU-busy skipped. Normal DeviceLocal: keep 64 MiB, idle 600/60.
    const auto dev = GetStagingTypePolicy(StagingMemoryKind::DeviceLocal, StagingPressureLevel::Normal);
    {
        // Large retention: 48 MiB idle under the 64 MiB cap stays until large_idle_frames.
        std::vector<StagingEntryState> l{{.last_used_frame = 0, .bytes = 32_MB, .gpu_free = true},
                                         {.last_used_frame = 0, .bytes = 16_MB, .gpu_free = true}};
        assert(count(SelectLargeTrims(l, dev.large_idle_frames - 1, dev)) == 0);
        assert(count(SelectLargeTrims(l, dev.large_idle_frames, dev)) == 2);
        // Premature destruction: a held deferred buffer survives any age; so does a GPU-busy one.
        l[0].held = true;
        l[1].gpu_free = false;
        assert(count(SelectLargeTrims(l, 1'000'000, dev)) == 0);
    }
    {
        // 3 x 48 MiB idle (144 MiB > 64 MiB cap), ages 100/80/70 frames: oldest two go -> 48 MiB.
        std::vector<StagingEntryState> l{{.last_used_frame = 900, .bytes = 48_MB, .gpu_free = true},
                                         {.last_used_frame = 920, .bytes = 48_MB, .gpu_free = true},
                                         {.last_used_frame = 930, .bytes = 48_MB, .gpu_free = true}};
        const auto m = SelectLargeTrims(l, 1000, dev);
        assert(m[0] && m[1] && !m[2]);
        // Just-used buffers (inside large_excess_idle_frames) are kept even over the cap (no churn).
        for (auto& e : l) e.last_used_frame = 1000 - dev.large_excess_idle_frames + 1;
        assert(count(SelectLargeTrims(l, 1000, dev)) == 0);
    }

    // 9. Pressure + repeated alloc/reclaim: escalation shrinks the retained set immediately, and a
    //    steady 4-block working set used every frame is never trimmed across 10'000 frames.
    {
        const auto crit = GetStagingTypePolicy(StagingMemoryKind::HostUncached, StagingPressureLevel::Critical);
        std::vector<StagingEntryState> b(12, {.last_used_frame = 0, .bytes = 16_MB, .gpu_free = true});
        assert(count(SelectRingTrims(b, crit.ring_idle_frames, crit)) == 12 - static_cast<long>(crit.ring_keep_blocks));
        std::vector<StagingEntryState> ws(4, {.bytes = 16_MB, .gpu_free = true});
        long trims = 0;
        for (u64 f = 1; f <= 10'000; ++f) {
            for (auto& e : ws) e.last_used_frame = f;
            trims += count(SelectRingTrims(ws, f, unc));
        }
        assert(trims == 0);
    }

    // 10. PROP-02b (AMM-3b, measured churn): deferred readbacks keep ~300 x 320 KiB HostCached
    //     buffers that are reused in bursts ~300 flips apart (ORDER1886_STAGING_LOG, P02D-on r1:
    //     6983/6986 creates while a same-size entry was held or in flight; trims at 120 idle flips,
    //     re-created 275-331 flips later). In Normal the whole working set must survive the gaps.
    const auto cac = GetStagingTypePolicy(StagingMemoryKind::HostCached, StagingPressureLevel::Normal);
    {
        std::vector<StagingEntryState> ws(300, {.bytes = 320_KB, .gpu_free = true});
        long trims = 0;
        for (u64 burst = 0; burst < 20; ++burst) {
            const u64 f = 1000 + burst * 330;
            for (auto& e : ws) e.last_used_frame = f;               // burst reuses every buffer
            for (u64 g = f; g < f + 330; g += 30) {                  // trim steps across the gap
                const auto m = SelectLargeTrims(ws, g, cac);
                trims += std::count(m.begin(), m.end(), true);
            }
        }
        assert(trims == 0);
        // Genuinely inactive readback capacity is still reclaimed after the PROP-01 TTL, in bounded
        // passes (§12).
        assert(std::ranges::count(SelectLargeTrims(ws, 1000 + 19 * 330 + cac.large_idle_frames - 1, cac), true) == 0);
        assert(static_cast<size_t>(std::ranges::count(SelectLargeTrims(ws, 1000 + 19 * 330 + cac.large_idle_frames, cac), true)) == cac.large_max_trims_per_pass);
        // Sustained pressure still permits reclamation of the same set (Elevated caps idle bytes).
        const auto cac_el = GetStagingTypePolicy(StagingMemoryKind::HostCached, StagingPressureLevel::Elevated);
        assert(std::ranges::count(SelectLargeTrims(ws, 1000 + 19 * 330 + cac_el.large_excess_idle_frames, cac_el), true) > 0);
    }
    // DeviceLocal / HostUncached Normal rows keep their PROP-02 limits (no measured churn there).
    assert(dev.large_keep_bytes == 64_MB && unc.large_keep_bytes == 64_MB);

    // 11. Rollback: LegacyStagingPolicy == PROP-01 (ORDER1886_STAGING_ADAPTIVE=0). Rings keep the
    //     floor and trim only after 3000 idle flips; large buffers likewise; no caps.
    {
        const auto legacy = LegacyStagingPolicy(32);
        std::vector<StagingEntryState> ring(40, {.last_used_frame = 0, .bytes = 16_MB, .gpu_free = true});
        assert(std::ranges::count(SelectRingTrims(ring, 2999, legacy), true) == 0);
        assert(std::ranges::count(SelectRingTrims(ring, 3000, legacy), true) == 8);
        std::vector<StagingEntryState> large(50, {.last_used_frame = 0, .bytes = 64_MB, .gpu_free = true});
        assert(std::ranges::count(SelectLargeTrims(large, 2999, legacy), true) == 0);
        assert(std::ranges::count(SelectLargeTrims(large, 3000, legacy), true) == 50);
        large[0].held = true;
        large[1].gpu_free = false;
        assert(std::ranges::count(SelectLargeTrims(large, 1'000'000, legacy), true) == 48);
    }

    // 12. AMM-4 bounded reclamation (reclamation-cost counters, P02BRC-on r1): ~50 s after each load
    //     the readback burst's buffers reach the TTL together; one pass destroyed 335 of them in
    //     33 ms (52 ms frame). Normal releases at most large_max_trims_per_pass per pass, oldest first;
    //     the backlog drains over the next passes; Critical and the legacy rollback stay unbounded.
    {
        std::vector<StagingEntryState> expired(335, {.last_used_frame = 0, .bytes = 320_KB, .gpu_free = true});
        for (size_t i = 0; i < expired.size(); ++i) {
            expired[i].last_used_frame = i; // entry 0 is the oldest
        }
        const u64 now = 10'000;
        const auto m = SelectLargeTrims(expired, now, cac);
        assert(cac.large_max_trims_per_pass > 0 && cac.large_max_trims_per_pass <= 8);
        assert(static_cast<size_t>(std::ranges::count(m, true)) == cac.large_max_trims_per_pass);
        for (size_t i = 0; i < cac.large_max_trims_per_pass; ++i) {
            assert(m[i]); // the oldest go first
        }
        // Drains completely, a bounded amount per pass, without new eligibility rules.
        auto left = expired;
        size_t passes = 0;
        while (!left.empty()) {
            const auto mask = SelectLargeTrims(left, now + passes, cac);
            const auto n = static_cast<size_t>(std::ranges::count(mask, true));
            assert(n >= 1 && n <= cac.large_max_trims_per_pass);
            std::vector<StagingEntryState> next;
            for (size_t i = 0; i < left.size(); ++i) {
                if (!mask[i]) next.push_back(left[i]);
            }
            left = std::move(next);
            ++passes;
        }
        assert(passes == (335 + cac.large_max_trims_per_pass - 1) / cac.large_max_trims_per_pass);
        // Critical pressure and the PROP-01 rollback release everything eligible at once.
        const auto cac_crit = GetStagingTypePolicy(StagingMemoryKind::HostCached, StagingPressureLevel::Critical);
        assert(std::ranges::count(SelectLargeTrims(expired, now, cac_crit), true) == 335);
        assert(std::ranges::count(SelectLargeTrims(expired, now, LegacyStagingPolicy(32)), true) == 335);
        // The bound never makes an in-flight or held buffer eligible.
        expired[0].gpu_free = false;
        expired[1].held = true;
        const auto m2 = SelectLargeTrims(expired, now, cac);
        assert(!m2[0] && !m2[1] && m2[2]);
    }

    std::puts("staging-pool-policy-test: OK");
    return 0;
}
