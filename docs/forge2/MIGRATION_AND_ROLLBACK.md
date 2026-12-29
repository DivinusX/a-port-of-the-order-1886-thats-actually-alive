# FR-CP-002 — Backward-Compatible Migration & Rollback Plan

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Date:** 2026-12-28  
**Base:** `research/forge2-renderer`

---

## 1. Experimental Feature Switch & Naming Consistency

- **Primary internal switch:** `ORDER1886_FORGE_RENDERER=1` (**OFF by default**).
  - Verified consistent with existing `ORDER1886_*` runtime environment variables (`ORDER1886_DRAW_PIPE`, `ORDER1886_COMPUTE_PIPE`, `ORDER1886_WAKE`, `ORDER1886_PREP_WORKERS`, `ORDER1886_PGO`).
  - Verified unused in the repository at `ab9443d9`.
- **Fine-grained per-phase sub-switches (diagnostic / bisect / live A/B):**
  - `ORDER1886_FORGE_BINARY_CACHE=0/1` (default follows `ORDER1886_FORGE_RENDERER`)
  - `ORDER1886_FORGE_TEXSET=0/1` (revived `TextureSetMemo` from validated `FlatBuf`)
  - `ORDER1886_FORGE_RING_FAST=0/1` (constant-ring dedup & atomic `RegionBits`)
  - `ORDER1886_FORGE_TSR_BATCH=0/1` (batched TSR HUD replay)
  - `ORDER1886_FORGE_BATCH_PREP=0/1` (optional post-capture batch worker on ≥12 threads)
- **No public launcher toggle** during research phases (per brief §8).
- **Safe shutdown fix (`FinishGpu` state machine + `gpu/upscalers/fsr4/order1886_fsr4.cpp:398` lock):** Shipped as a standalone safety improvement independent of `ORDER1886_FORGE_RENDERER`, with its own verification gate.

---

## 2. Integration Boundaries (Zero Duplication of Core Caches)

To avoid maintaining two divergent renderers permanently:
- **Shared unchanged core:** `BufferCache` arenas/page-tracking/sun-sync, `TextureCache` storage/aliasing/HTILE/GC, `Runtime::BarrierTracker`, `Scheduler` recorder/submitter, `PipelineCache` SPIR-V/VkPipeline compilation, `OrderResolve` provider ABI.
- **Cleanly swappable front-end hooks:**
  - `BinaryInfo` lookup: thin wrapper in `AmdGpu::GetParams` (`regs_shader.h`) dispatching to `ShaderBinaryCache` when enabled, else original `SearchBinaryInfo`.
  - `RegDirty`: drop-in representation upgrade (`u64[]` word bitmask with identical `Mark`/`Clear` API).
  - `BindTexturesFromSet`: accepts a lightweight `StageTextureHashes` span (computed from `FlatUserData()` when `ORDER1886_FORGE_TEXSET=1`) instead of requiring `PreparedStage*` from speculative workers.
  - `OrderTsr::AfterDraw`: state-machine batching flag inside `vk_order_tsr.cpp`.

---

## 3. Rollback & Recovery Procedures

1. **Instant runtime rollback (zero rebuild):** Unset `ORDER1886_FORGE_RENDERER` (or set `=0`). The runtime executes the exact `v0.2.86-tsr-preview.8` (`bd8116e5`) renderer path.
2. **Per-component bisect rollback:** Disable any single sub-switch (e.g., `ORDER1886_FORGE_TEXSET=0`) to isolate a visual or performance regression without reverting other phases.
3. **Git rollback:** Every implementation phase lives on `research/forge2-renderer` as small, bisectable local commits with a recovery seal every milestone. `main`, release branches, and `C:\Projects\order1886-tsr-owner-test` (copy B `preview.8`) are never touched.
4. **Shader cache isolation:** If any future phase changes `Shader::Info` or pipeline key serialization, bump the cache namespace version so existing `preview.8` / `v0.2.86` shader caches are never corrupted. (Phases 1–3 require **zero** shader cache format changes.)

---

## 4. Staged Validation Matrix (Avoiding Redundant Multi-Hour Campaigns)

Per brief §11, every implementation phase runs **focused, fast gates** in order (stop immediately on failure):
1. **Unit & Equivalence Tests (offline, <1 min):**
   - `build.sh --test` (all native tests + new unit tests for `ShaderBinaryCache` invalidation, `RegDirty` word-mask equivalence, `TextureSetMemo` hash equivalence, `gpu_modified_pages` bitmap equivalence).
   - Python suite (`python -m unittest discover -s tests`, zero new failures beyond the 4 documented).
2. **Vulkan Validation & Sync Validation (20 s street + OTH):**
   - `VAL=1` (`VK_LAYER_KHRONOS_validation` + synchronization validation): **0 VUID / sync errors**.
3. **Pixel Equivalence & Visual Check:**
   - Matched screenshots (`ORDER1886_FORGE_RENDERER=0` vs `=1`) on street and `BENCH-CH06-S01-OTH` (DLSS OFF and DLSS Ultra Performance).
4. **Short Controlled A/B Performance Check:**
   - 4 alternating pairs × 60 s on `BENCH-CH06-S01-OTH` (mains power, NTS on, discard cold-start run) + 2 pairs on street regression scene.
   - **Accept bar:** ≥3% lower frame time, 95% CI clear of 0, identical images.
5. **Qualification Gate (only after a phase passes step 4):**
   - 8-thread affinity check (Steam Deck / 4c8t class), live resolution/upscaler switching (1920/2560/3840), F1 menu & F6–F10 hotkeys, safe shutdown check (`exit 0`, zero `nvlddmkm` events), and independent AI code review.
   - 30-minute stability soak **only** for a release-bound integrated candidate.
