// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <cassert>
#include <cstdio>

#include "video_core/frame_cadence.h"
#include "video_core/texture_cache/texture_cache_budget.h"

int main() {
    using namespace VideoCore;

    constexpr s64 DEFAULT_PRESSURE = 1_GB + 512_MB;
    constexpr s64 DEFAULT_CRITICAL = 3_GB;
    constexpr s64 TARGET = 8_GB;

    // 1. 4 GB discrete GPU (RX 580 4GB): ~3.5 GiB startup budget, ~3.4 GiB live budget.
    const auto rx580_startup = ComputeStartupTextureCacheGcThresholds(
        3500_MB, TARGET, DEFAULT_PRESSURE, DEFAULT_CRITICAL);
    const auto rx580_live = RefineTextureCacheGcThresholds(rx580_startup, 3400_MB, false, 0);
    assert(rx580_live.trigger <= 3400_MB * 70 / 100);
    assert(rx580_live.pressure <= 3400_MB * 82 / 100);
    assert(rx580_live.critical <= 3400_MB * 90 / 100);
    // Leaves >= 340 MiB headroom below live budget for driver pipeline compilations.
    assert(3400_MB - rx580_live.critical >= 340_MB);

    // 2. If another app drops live budget to 2.8 GiB, discrete GPU thresholds tighten dynamically,
    //    and recover when live budget returns to 3.8 GiB (because startup baseline is preserved).
    const auto squeezed = RefineTextureCacheGcThresholds(rx580_startup, 2800_MB, false, 0);
    assert(squeezed.critical == 2800_MB * 90 / 100);
    const auto recovered = RefineTextureCacheGcThresholds(rx580_startup, 3800_MB, false, 0);
    assert(recovered.critical == rx580_startup.critical);

    // 2b. 8 GB discrete GPU (RX 6600, issue #71): ~6.3 GiB post-reserve budget, 7.2 GiB live.
    //     4.2 GiB active VRAM must NOT trigger continuous pressured GC.
    const auto rx6600_startup = ComputeStartupTextureCacheGcThresholds(
        6300_MB, TARGET, DEFAULT_PRESSURE, DEFAULT_CRITICAL);
    const auto rx6600_live = RefineTextureCacheGcThresholds(rx6600_startup, 7200_MB, false, 0);
    assert(rx6600_live.trigger > 4200_MB);
    assert(rx6600_live.pressure > 5000_MB);
    assert(rx6600_live.critical <= 7200_MB * 90 / 100);

    // 3. Large discrete GPU (16 GB): normal startup thresholds are unaffected when VRAM is ample.
    const auto gpu16g_startup = ComputeStartupTextureCacheGcThresholds(
        14_GB, TARGET, DEFAULT_PRESSURE, DEFAULT_CRITICAL);
    const auto gpu16g_live = RefineTextureCacheGcThresholds(gpu16g_startup, 15_GB, false, 0);
    assert(gpu16g_live.trigger == gpu16g_startup.trigger);
    assert(gpu16g_live.pressure == gpu16g_startup.pressure);
    assert(gpu16g_live.critical == gpu16g_startup.critical);

    // 4. Integrated GPU and forced budget preserve 70% / 85% / 95% policy.
    const auto igpu = RefineTextureCacheGcThresholds(rx580_startup, 6_GB, true, 0);
    assert(igpu.trigger == 6_GB / 10 * 7);
    assert(igpu.pressure == 6_GB / 100 * 85);
    assert(igpu.critical == 6_GB / 100 * 95);

    const auto forced = RefineTextureCacheGcThresholds(gpu16g_startup, 15_GB, false, 3600_MB);
    assert(forced.trigger == 3600_MB / 10 * 7);
    assert(forced.pressure == 3600_MB / 100 * 85);
    assert(forced.critical == 3600_MB / 100 * 95);

    // 5. GC pass age window shrinks (never grows) as pressure rises, and (PROP-01: gc_tick now
    //    advances once per guest flip, 30-120 FPS) gives >=120 / >=30 frames of grace below
    //    critical so active textures are not churned; critical keeps a 2-frame window.
    const auto normal = SelectTextureCacheGcPass(false, false, 500);
    const auto pressured = SelectTextureCacheGcPass(true, false, 500);
    const auto critical = SelectTextureCacheGcPass(true, true, 500);
    assert(normal.ticks_to_destroy > pressured.ticks_to_destroy);
    assert(pressured.ticks_to_destroy > critical.ticks_to_destroy);
    assert(critical.ticks_to_destroy == 2);
    assert(critical.max_deletions > pressured.max_deletions);
    assert(pressured.max_deletions > normal.max_deletions);
    assert(normal.ticks_to_destroy >= 120);
    assert(pressured.ticks_to_destroy >= 30);

    // Clamps safely when gc_tick is tiny.
    const auto early = SelectTextureCacheGcPass(false, false, 1);
    assert(early.ticks_to_destroy == 1);

    // 6. FrameCadence runs once per frame across 80-submit bursts, with fallback when stationary.
    FrameCadence cadence{};
    int steps = 0;
    for (int sub = 0; sub < 80; ++sub) {
        if (cadence.Step(1)) {
            ++steps;
        }
    }
    assert(steps == 1);
    assert(cadence.Step(2));
    assert(!cadence.Step(2));
    int fallback_steps = 0;
    for (int sub = 0; sub < 256; ++sub) {
        if (cadence.Step(2)) {
            ++fallback_steps;
        }
    }
    assert(fallback_steps == 2);

    // 7. Simulated flip cadence with 65 submits/frame steps exactly once per flip, for 300 flips.
    FrameCadence fps_cadence{};
    u64 frame_steps = 0;
    for (u64 f = 1; f <= 300; ++f) {
        for (int sub = 0; sub < 65; ++sub) {
            if (fps_cadence.Step(f)) {
                ++frame_steps;
            }
        }
    }
    assert(frame_steps == 300);

    // 8. AdvanceFrameClock (the GC gc_tick and staging frame clocks): on a cadence step the clock
    //    advances by the flips elapsed since the previous step (no missed age when several flips
    //    pass between steps), by exactly 1 on a submission-fallback step (counter unchanged:
    //    loading/menus), and never runs backwards or double-counts flips after fallback steps.
    u64 clock = 0, last = 0;
    AdvanceFrameClock(clock, last, 1);
    assert(clock == 1 && last == 1);
    AdvanceFrameClock(clock, last, 4); // three flips elapsed between two steps
    assert(clock == 4 && last == 4);
    AdvanceFrameClock(clock, last, 4); // fallback step: no flip since
    AdvanceFrameClock(clock, last, 4);
    assert(clock == 6 && last == 4);
    AdvanceFrameClock(clock, last, 5); // the next flip still advances the clock (no catch-up stall)
    assert(clock == 7 && last == 5);
    AdvanceFrameClock(clock, last, 3); // a stale (lower) counter value never moves it backwards
    assert(clock == 8 && last == 5);
    // A first step after a long uncounted stretch advances by the real elapsed flips only once.
    u64 c2 = 10, l2 = 0;
    AdvanceFrameClock(c2, l2, 1000);
    assert(c2 == 1010 && l2 == 1000);
    AdvanceFrameClock(c2, l2, 1000);
    assert(c2 == 1011);

    std::puts("texture-cache-budget-test: OK");
    return 0;
}
