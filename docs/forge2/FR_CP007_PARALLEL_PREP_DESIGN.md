# PROJECT FORGE II — FR-CP-007 Design: Stage B Unblocking & Parallel Graphics Preparation

**Status:** **DESIGN ONLY — awaits explicit owner authorization.** No implementation started.  
**Base checkpoint:** `FR-CP-006` (`use.exe` `7598ad89`, `LTO=ON`, fresh multi-chapter PGO `b57e761c`, accepted Phase 1 `d0268a3f`).  
**Closed/rejected:** `FR-CP-005A` (`VkDescriptorUpdateTemplate` crash in `nvoglv64.dll`), `FR-CP-005B` (HTILE seqlock <3%), `FR-CP-005C` (inline `Runtime::Transit` <3%). Do **not** reopen.

---

## 1. Current Verified Bottleneck (after FR-CP-006 LTO+PGO)

From `diag-pgo` (`runs-fr-cp006-chk/diag-pgo/runtime-stdout.log`, `BENCH-CH06-S01-OTH`):
- `Draw pipe`: **`166,706 draws/s` pipelined**, **`stage A waited 49.7%`**, **`stage B busy 95.8%`** (genuinely useful CPU execution, verified from `DrawPipe::busy_cycles` in `vk_draw_pipe.h:243-271`).
- `Stage B draw us/draw`: **`5.29 µs/draw`**:
  - **`bind`: `3.80 µs/draw` (71.8%)** — `buf 1.99 µs`, `tex 1.67 µs`, `ud 0.10 µs`.
  - **`desc`: `0.41 µs/draw` (7.8%)** — `push-stage 0.100 µs`, `update 0.220 µs` (`164,628 calls/s`, 13.9 writes/call).
  - `vb`: `0.30 µs`, `rt`: `0.16 µs`, `state`: `0.10 µs`, `prep`: `0.07 µs`, `enq`: `0.03 µs`, `bar`: `0.00 µs`.
  - `driver (rec thread)`: `0.42 µs/draw`.
- `ObtainBuffer`: **`0.511 µs/buf`** (`502,587 calls/s`: **30% stream, 70% arena**; `call 0.248 µs`, `prelude 0.051 µs`, `stream 0.020 µs`, `arena 0.070 µs`).
- `Texture`: **`559,521 img/s`**, `memo 95.4%` hits.

**Key insight:** Stage A already has ~50% spare headroom while Stage B is pinned at ~96%. **Shaving microseconds inside `SurfaceMetadata` or `Transit` does not move the needle.** To push stationary OTH meaningfully past `60.0 FPS` (`16.49 ms`) and lift DLSS/FSR3 above `57 FPS` (`17.5 ms`), we must cut **per-draw Stage B `bind` work (`3.80 µs/draw`)** structurally or shift eligible work off Stage B's single thread.

---

## 2. Candidate Architecture (Two Complementary Tracks)

### Track A — Per-Epoch Validated Read-Only Buffer Binding Memo (Lowest Risk, Highest ROI)
Distinct from the previously rejected arena memoization (which lacked strict CPU/GPU write-generation invalidation).

- **Problem:** `BufferCache::ObtainBuffer` runs `~352,000 arena binds/s` (`~70%` of `502k/s`), each repeating `GetArena` → `EnsureResident` → `SynchronizeMemory` → `memory_tracker->ForEachUploadRange` (`memory_tracker.h:108-138`) → `ResolveReadbacks` → `HtileReadValue` even when the exact `(device_addr, size)` read-only buffer was already bound and validated in the same `scheduler.CurrentTick()` with zero intervening CPU write faults or GPU writes.
- **Ownership & Invalidation Contract:**
  - Single-owner on **Stage B** (no mutex on hit path).
  - Direct-mapped 2048-entry table keyed by `(device_addr, size)`.
  - Entry stores `{device_addr, size, arena_ptr, offset, tick, cpu_write_epoch, gpu_write_epoch, readback_epoch}`.
  - **Monotonic atomic epochs** (incremented on every event, never reset):
    - `cpu_write_epoch`: incremented in `MemoryTracker::MarkRegionAsCpuModified` and `ExtendWriteFault`.
    - `gpu_write_epoch`: incremented on any `is_written == true` `ObtainBuffer`, `Clear`, `FillBuffer`, `CopyBuffer`, or `UploadImage`.
    - `readback_epoch`: incremented when `pending_readbacks` changes (`RetireReadbacks` / `DeferReadback`).
  - **Hit condition:** `!is_written && !is_texel_buffer && e.device_addr == device_addr && e.size == size && e.tick == scheduler.CurrentTick() && e.cpu_write_epoch == cur_cpu && e.gpu_write_epoch == cur_gpu && e.readback_epoch == cur_rb && !has_pending_readbacks.load(acquire)`.
  - **On miss:** execute the exact existing `ObtainBuffer` path and store the entry only if epochs did not change during the call.
  - **Hazard handling:** Never memoize written buffers, texel buffers, unaligned stream-copy buffers, or anything while `has_pending_readbacks` is true.
  - **Rollback switch:** `ORDER1886_FORGE_RO_BUF_MEMO=0|1` (default **OFF**).

### Track B — Eligible Parallel Graphics Preparation (Reusing `DrawPreparation`)
- **Existing foundation:** `DrawPreparation` (`vk_draw_prep.h:90-160`) already exists and is disabled by default (`ORDER1886_PREP_WORKERS=0` in `order1886.py:582`). It spawns `SCHED_IDLE` scanner + worker threads that replay `ApplyGraphicsRegisterPacket` ahead of Stage A, build `GraphicsPipelineKey`, flatten user data, and **pre-extract `image_sharps`, `image_hashes`, `sampler_sharps`, `buffer_sharps`, and `PreparedVertexInputs`**.
- **Why this matters for Stage B (not just Stage A):**
  - When `FindPreparedStage(*stage)` returns non-null, `BindTexturesFromSet` (`vk_rasterizer.cpp:3330`) **skips** `stage.images[i].GetSharp(stage)` and `ImageDescHash(...)` for every image in every draw (`559,521 img/s`!).
  - `BindBuffers` skips `GetSharp` for every buffer.
  - `ResolveVertexBuffers` skips `GetVertexInputs` and range merging/sorting (`vb 0.30 µs/draw`).
- **Required Safety & Correctness Hardening before enabling `ORDER1886_PREP_WORKERS`:**
  1. **Immutable submission ownership:** Verify `KeepCurrent()` keeps `Submission` and `flat_chunks` alive until Stage B finishes `RunDrawPacket` (already wired via `DrawPipe`; add stress test for queue wrap/drain).
  2. **Deterministic ordering:** Workers only publish `PreparedDraw::Ready` via `release` store; Stage A reads with `acquire` and falls back silently to the live path whenever `state != Ready` or `reg_checksum` / `flat` mismatches.
  3. **Zero GPU/cache mutations on workers:** Workers never create pipelines, touch `TextureCache`/`BufferCache`, or call Vulkan.
  4. **6-core / 8-thread gating:** Keep `ORDER1886_PREP_WORKERS=0` on `<12` hardware threads to preserve commit `730899a2` low-core protection.
  5. **SRT race check:** Workers read flattened user data exclusively from the copied submission + guest memory snapshots verified by `flat` equality on Stage A; `BindTexturesFromSet` checks `prepared->image_hashes` only after `flat` matches.
  6. **Rollback switch:** Existing `ORDER1886_PREP_WORKERS=0` (default **OFF**).

### Track C — `Pipeline::BindResources` Recording Overhead (`desc 0.41 µs/draw`)
- Do **not** retry `VkDescriptorUpdateTemplate` (crashed `nvoglv64.dll+0xeda73b` in FR-CP-005A).
- Defer descriptor-set pooling tweaks until Tracks A and B are measured, because `desc` is only `7.8%` of Stage B (`0.41 µs/draw`) vs `bind`'s `71.8%` (`3.80 µs/draw`).

---

## 3. Correctness Tests & Acceptance Criteria for FR-CP-007

- **Unit tests:**
  1. `test_ro_buf_memo.cpp`: hit/miss/eviction, invalidation on `cpu_write_epoch`, `gpu_write_epoch`, `readback_epoch`, tick change, `is_written=true` bypass, `is_texel_buffer=true` bypass.
  2. `test_draw_prep_lifetime.cpp`: concurrent submission publish/drain/rebase ensuring zero use-after-free of `flat_chunks` or `image_sharps`.
- **Runtime qualification:**
  - `BENCH-CH06-S01-OTH` (DLSS OFF, `dlss-q`, `fsr3-q`) + secondary street scene, matched OFF vs ON from the same LTO-ON binary.
  - Acceptance bar: **≥3% lower p50 frame time** with identical rendering and **0 VVL errors**.
  - 8-thread affinity check (`AFFINITY=0xFF`) confirming graceful fallback / no regression.
  - Graceful shutdown and 30-min soak if accepted.

---

## 4. Recommended Implementation Sequence

1. **FR-CP-007A:** Implement Track A (`ORDER1886_FORGE_RO_BUF_MEMO=0|1`, default OFF) + `test_ro_buf_memo.cpp`, benchmark matched OFF vs ON on OTH.
2. **FR-CP-007B:** Audit & enable Track B (`ORDER1886_PREP_WORKERS=1..2`, gated to `>=12` threads) on top of FR-CP-007A, measure `FindPreparedStage` hit rate and Stage B `bind`/`vb` reduction.
3. **Only after A+B:** Re-check whether `PGO` re-training adds further headroom.
