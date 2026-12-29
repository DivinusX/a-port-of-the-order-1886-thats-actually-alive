# FR-CP-002 — Staged Implementation Roadmap

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Date:** 2026-12-28  
**Base:** `research/forge2-renderer`  
**Status:** Awaiting owner approval of FR-CP-001 / FR-CP-002 before any code or game launch.

---

## Phase 0 — Baseline Qualification & Safety Hardening (Prerequisite Gate)

**Goal:** Resolve the two remaining unknowns before touching renderer hot paths, and close the DLSS shutdown safety gap.
1. **Authorized `BENCH-CH06-S01-OTH` baseline run** (`BENCHMARK_OH_THE_HUMANITY.md §5`):
   - 4 alternating 60 s legs (`DLSS OFF` vs `DLSS Ultra Performance`) on `preview.8`, plus 1 diagnostic leg with `ORDER1886_FRAME_STATS`.
   - **Exit gate:** Confirms OTH Stage A / Stage B / GPU shares and whether `OrderTsr::AfterDraw` causes the DLSS UP delta.
2. **Deterministic Shutdown State Machine (`FR-CP-003-SAFETY`):**
   - Implement re-entrancy-safe `g_shutting_down.exchange(true)` teardown (stop new guest frames, let in-flight `DrawPipe` finish on Stage A/B without cross-thread `Drain()`, wait on `CurrentTick() - 1` + `vkDeviceWaitIdle()` under `submit_mutex`, thread-identity self-wait guard) across window close, guest `exit()`, and `exit(23)`; add `Scheduler::submit_mutex` lock to `gpu/upscalers/fsr4/order1886_fsr4.cpp:398`.
   - **Complexity:** Low (~100–150 LOC, 2–3 files). **Risk:** Low.

---

## Phase 1 — Smallest Meaningful First Prototype (`FR-CP-004`, Behind `ORDER1886_FORGE_RENDERER=1`)

**Goal:** Simultaneously cut both Stage A and Stage B with the smallest, highest-ROI, zero-speculation change set.
1. **Stage A — `ShaderBinaryCache`:** Stage-A-local `(code_ptr -> {bininfo_offset, hash, length})` memo with O(1) `BinaryInfo` header validation on every hit + clear on `UnmapMemory`/`ForgetMemory` (targets **14.2% of Stage A**, immune to in-place guest shader pool reuse).
2. **Stage A — `RegDirty` word-bitmask + conditional `HashRegisterPacket`:** Replace Windows/libc++ 1-bit `std::bitset` loop with `u64` `std::countr_zero` (targets **5.7% of Stage A** on Windows) and skip `HashRegisterPacket` when `draw_prep` workers == 0.
3. **Stage B — Revive `TextureSetMemo` (`BindTexturesFromSet`) without speculative workers:** Compute T# sharps/hashes from Stage A's validated `FlatUserData()`, pass stack-local arrays out on miss (no double-fetch), and remove the `if (!prepared)` dead-code gate (targets **31% of Stage B**, net **-7% to -12%** of B).

- **Estimated Complexity:** Low–Medium (~250–400 LOC across 5–6 files + unit tests).
- **Expected Gain:** **-5% to -9% frame time** (high confidence of clearing the ≥3% bar on first prototype).
- **Stop / Gate:** Native + Python tests, VVL 0 errors, pixel-identical screenshots, controlled OTH + street A/B, independent AI review.

---

## Phase 2 — Stage A Constant Ring & Incremental Key + Stage B Descriptor Templates (`FR-CP-005`)

**Goal:** Attack the next two largest measured costs on Stage A and Stage B.
1. **Stage A — `CollectRingBindings` constant dedup + atomic `RegionManager::gpu` `RegionBits`:** Deduplicate repeated read-only constant copies within an epoch and harden Stage A's unlocked `RegionBits` reads with atomic ops (targets **21.1% of Stage A**).
2. **Stage A — Dirty-group incremental `GraphicsPipelineKey`:** Skip rebuilding unchanged register groups in `RefreshGraphicsKey` (targets **10.7% of Stage A**).
3. **Stage B — Vulkan 1.1 `VkDescriptorUpdateTemplate`:** Use `vkUpdateDescriptorSetWithTemplate` / `vkCmdPushDescriptorSetWithTemplateKHR` in `Pipeline::BindResources` (targets **10.0% of Stage B**).

- **Estimated Complexity:** Medium (~500–800 LOC across 6–8 files + unit tests).
- **Expected Cumulative Gain:** **-10% to -15% frame time**.
- **Stop / Gate:** Same focused validation matrix + 8-thread scaling check + independent AI review.

---

## Phase 3 — TSR HUD Replay Optimization (`FR-CP-006`, Conditional on Phase 0 OTH Evidence)

**Goal:** Eliminate per-HUD-draw `EndRendering()` + `eAllCommands` `MemoryBarrier2` ping-ponging in `OrderTsr::AfterDraw` / `ReplayTsrDraw` via either guest R-sized draw elision for pure post-tonemap HUD draws (Option 4A) or deferred `OwnImage` replay batching (Option 4B), preserving stencil-mask clears (`vkCmdClearDepthStencilImage` outside render passes), attachment-set changes, and offscreen HUD barriers.
- **Trigger condition:** Execute only if Phase 0 confirms measurable CPU/GPU overhead from TSR HUD replay in `BENCH-CH06-S01-OTH`.
- **Estimated Complexity:** Medium (~200–350 LOC in `vk_order_tsr.cpp` and `vk_rasterizer.cpp`).
- **Expected Gain (TSR active):** Recovers the DLSS Ultra Performance penalty (~1.5–2.5 ms if confirmed **[H]**).
- **Stop / Gate:** Visual equivalence of HUD, subtitles, letterbox, QTE prompts, and live mode switching (1920/2560/3840) + VVL 0 errors.

---

## Phase 4 — Optional Post-Capture Batched Prep Worker (`FR-CP-007`, Conditional)

**Goal:** Offload pure immutable-snapshot work (T# hashing, vertex input description & range merging) to 1–2 worker threads on 12–16T CPUs in batches of 16–32 draws *after* Stage A captures `flattened_ud_buf`.
- **Trigger condition:** Execute **only** if Phases 1–3 leave Stage A/B still CPU-limited in OTH and profiling shows ≥10% pure extractable work remaining on the critical path.
- **Estimated Complexity:** Medium–High (~600–900 LOC, new batch ring & worker pool).
- **Stop rule:** Reject if net gain on 16T is <3% or if 8T regresses.

---

## Phase 5 — PGO Re-Qualification & Cross-Platform Readiness (`FR-CP-008`, Owner Gate)

- Regenerate PGO profile on non-OTH training gameplay (keeping `BENCH-CH06-S01-OTH` strictly held out), add PGO/LTO/profile hash traceability to `runtime-build.json`, verify Linux build + tests, run 30-minute soak test, and present for owner release decision.
