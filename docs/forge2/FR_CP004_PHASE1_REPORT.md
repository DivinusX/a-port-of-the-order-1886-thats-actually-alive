# FR-CP-004 — Phase 1 Stage A/B Modernization Report

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Checkpoint:** FR-CP-004 (Complete, Independently AI-Reviewed, Sealed — STOP AT OWNER GATE)  
**Date:** 2026-12-28  
**Branch:** `research/forge2-renderer`  
**Feature Switch:** `ORDER1886_FORGE_RENDERER=1` (**OFF by default**; sub-switches `ORDER1886_FORGE_BINARY_CACHE`, `ORDER1886_FORGE_REGDIRTY`, `ORDER1886_FORGE_TEXSET`)

---

## 1. Implemented Components (3 Separate Commits + Targeted Unit Tests)

| Component | Commit | Files | Unit Test |
|---|---|---|---|
| **FR-CP-004A: `ShaderBinaryCache`** | `feb2223c` (+ P1 review fix) | `shader_binary_cache.h`, `regs_shader.h`, `vk_rasterizer.cpp` | `tests/test_shader_binary_cache.cpp` (`shader-binary-cache-test: OK`) — validates hit/miss, address reuse, in-place first/last-word mutation, header corruption, `token_mov_vcchi` shorter-shader overwrite, `InvalidateAll()`, and bounds (`< 0x4000`). |
| **FR-CP-004B: `RegDirty` word-bitmask & conditional hashing** | `c88f83df` (+ P1 review fix) | `regs.h`, `liverpool.h`, `liverpool.cpp`, `vk_rasterizer.cpp` | `tests/test_reg_dirty.cpp` (`reg-dirty-test: OK`) — verifies exact equivalence of `u64[26]` + `std::countr_zero` scan vs naive bit scan across word boundaries and clamping; skips `HashRegisterPacket` when `DrawPreparation` is disabled (fixed nested IB check in review). |
| **FR-CP-004C: Safe `TextureSetMemo` revival** | `b8dfeda4` | `vk_rasterizer.h`, `vk_rasterizer.cpp` | `tests/test_texture_set_memo_key.cpp` (`texture-set-memo-key-test: OK`) — revives `BindTexturesFromSet()` using Stage A's immutable `DrawPipe` `ud_snapshots` (zero speculative SRT reads), passing stack-local `local_sharps`/`local_hashes` out on miss (zero double-fetch). |

---

## 2. Matched Feature-OFF vs Feature-ON Performance (`BENCH-CH06-S01-OTH`) [M]

**Exact same binary:** `out/order1886-runtime.exe` SHA-256 `92af649d07e33c1f842e359862edddf12f902114814dde34ab0effbcc5fb9359` (**LTO ON, PGO off** — non-PGO release-style build chosen per §5 to avoid comparing against an incompatible PGO profile).  
**Conditions:** i5-13450HX (16T), RTX 5050 Laptop GPU, Windows 11, **AC mains power (`PowerOnline: True`)**, 1920×1080, DLSS OFF, Native Thread Sync ON, Native Frame Pacing OFF, uncapped, immutable save `oth-save-master`, 10 s stabilization + 60 s stationary measurement.

| Leg | `ORDER1886_FORGE_RENDERER` | FPS Avg | 1% Low | p50 (ms) | p99 (ms) | GPU Util | GPU Clock | GPU Power | Exit |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `off1` | 0 (OFF) | 45.07 | 36.84 | 22.02 | 25.94 | 61.6% | 1931 MHz | 42.0 W | 0 (GRACEFUL) |
| `off2` | 0 (OFF) | 44.85 | 37.46 | 22.18 | 25.66 | 62.2% | 1935 MHz | 42.0 W | 0 (GRACEFUL) |
| **Mean OFF** | **0** | **44.96** | **37.15** | **22.10** | **25.80** | **61.9%** | **1933 MHz** | **42.0 W** | — |
| `on1` | 1 (ON) | **54.22** | **44.48** | **18.32** | **21.46** | 74.8% | 2294 MHz | 49.5 W | 0 (GRACEFUL) |
| `on2` | 1 (ON) | **54.23** | **44.71** | **18.34** | **21.40** | 75.1% | 2280 MHz | 49.9 W | 0 (GRACEFUL) |
| **Mean ON** | **1** | **54.23** | **44.60** | **18.33** | **21.43** | **75.0%** | **2287 MHz** | **49.7 W** | — |
| **Delta (ON vs OFF)** | — | **+20.6%** | **+20.1%** | **-17.1% (-3.77 ms)** | **-16.9%** | **+13.1 pp** | +354 MHz | +7.7 W | — |

- **Result:** Clears the **3% frame-time reduction bar by 5.7×** (`-17.1%` p50 frame time / `+9.27 FPS`, before PGO). Both pairs are tightly reproducible (`45.07 / 44.85` vs `54.22 / 54.23`).
- **`diag-on` (`ORDER1886_FRAME_STATS=1`):**
  - `TextureSetMemo` hit rate jumped from **`0 hits / 0 misses`** (`0%`) to **`108,927 hits / 5,273 misses` (`95.4%`)**.
  - Stage A waiting rose from `34.2%` to **`47.4%`** while Stage B stayed `95.5%` busy — proving Stage A is now well ahead of Stage B and **Stage B is the clear #1 bottleneck for FR-CP-005**.

---

## 3. Correctness Verification & Independent AI Code Review

- **Native tests:** `78/78` PASS + all 3 new unit tests PASS (`shader-binary-cache-test`, `reg-dirty-test`, `texture-set-memo-key-test`).
- **Python tests:** `835` run, **0 new failures** (exact 4 pre-existing failures documented in `AGY_MASTER_HANDOFF.md`).
- **Vulkan Validation Layers (`vvl-on`, `ORDER1886_FORGE_RENDERER=1`):** **0 VUID / validation errors**, `exit=0 close=GRACEFUL`.
- **Visual equivalence:** `off1/02-standing.png` vs `on1/02-standing.png` visually identical (burning wreckage, smoke, lighting, Galahad geometry, HUD overlay).
- **Independent AI code review (`83119972`) caught 1 P0 and 2 P1 issues — all fixed and re-tested:**
  1. **[P0 fixed]** `Presenter::FinishForExit()` now releases `submit_mutex` on scope exit (`Scheduler::shutting_down` permanently blocks new submissions/presents) and `Presenter::~Presenter()` returns early when `shutting_down` is set — preventing a deadlock/UB on `atexit(ps4gpu_shutdown)` during guest `exit()`/`exit(23)`. Also guarded `PresentLoadingFrame()` with `SubmitLockGuard` + `shutting_down`.
  2. **[P1 fixed]** `Liverpool::ProcessGraphics` now checks `rasterizer && rasterizer->GetDrawPreparation().Enabled()` instead of `draw_prep && draw_prep->Enabled()`, so nested `IndirectBuffer`s still update `gfx_reg_checksum` if `ORDER1886_PREP_WORKERS > 0`.
  3. **[P1 fixed]** `ShaderBinaryCache::Lookup` bypasses caching when `code[0] == 0xBEEB03FF` (`token_mov_vcchi`, already O(1)) and also validates `code[1]`, preventing stale hits on shorter in-place shader overwrites; test case added to `tests/test_shader_binary_cache.cpp`.

---

## 4. Remaining Uncertainty & Recommended Next Checkpoint

- **Not yet tested on FR-CP-004:** Secondary Chapter I/II street regression scene, 8-thread affinity scaling, 30-minute stability soak, Linux/AMD build & run, and PGO retraining (intentionally deferred until Phase 2 consolidates).
- **Recommended next checkpoint (awaiting owner GO): `FR-CP-005` (Stage B Focus):**
  - Because Stage A now waits **47.4%** for Stage B in OTH, prioritize **Stage B** first: Vulkan 1.1 `VkDescriptorUpdateTemplate` (`vkUpdateDescriptorSetWithTemplate` / `vkCmdPushDescriptorSetWithTemplateKHR`) + Stage B buffer/barrier hot-path reduction, plus street & 8-thread regression checks.
