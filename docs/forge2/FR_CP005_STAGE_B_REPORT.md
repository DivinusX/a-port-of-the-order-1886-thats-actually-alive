# PROJECT FORGE II — FR-CP-005: Stage B Modernization Report

**Date:** 2026-12-29  
**Workspace:** `C:\Projects\order1886-forge2`  
**Branch:** `research/forge2-renderer`  
**Base HEAD:** `d0268a3f` (reviewed Phase 1, review fixes `43226e72`)  
**Benchmark:** `BENCH-CH06-S01-OTH` (Chapter VI — *In the Darkest Hour*, Scene 01 — *Oh, The Humanity...*), 1920x1080, DLSS OFF, NTS ON, NFP OFF, AC mains, immutable save `oth-save-master`, 10 s stabilization + stationary capture.  
**Build config:** `ORDER1886_LTO=ON`, `ORDER1886_PGO=off` (verified `LTO requested ON, effective ON; PGO off`).  
**Outcome:** **Phase 1 baseline confirmed and hardened; all three FR-CP-005 Stage B candidates REJECTED and reverted cleanly back to `d0268a3f`.**

---

## 1. Phase 1 Final Reviewed Baseline (`d0268a3f` / `667b4c95ea62b521`)

All 78 native checks passed (`build.sh --test`). Matched same-binary confirmation on `BENCH-CH06-S01-OTH`:

| Run | FPS Avg | 1% Low | p50 (ms) | p99 (ms) | GPU% | Clock (MHz) | Power (W) | Exit |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| **OTH `FORGE=0`** (58.25 s) | 46.51 | 36.76 | 21.437 | 25.906 | 63.9% | 1998.2 | 43.0 | GRACEFUL |
| **OTH `FORGE=1`** (58.40 s) | **54.21** | **44.82** | **18.327** | **21.516** | 75.1% | 2282.4 | 48.7 | GRACEFUL |
| **Delta** | **+16.6%** | **+21.9%** | **-14.5% (-3.11 ms)** | **-17.0%** | +11.2 pp | — | — | — |

Focused verification checks on the same binary (`667b4c95ea62b521`):

| Check | FPS Avg | 1% Low | p50 (ms) | p99 (ms) | Exit |
|---|---:|---:|---:|---:|---|
| **Street `FORGE=0`** (`forge_run.py`, 43.42 s) | 51.13 | 35.95 | 19.424 | 23.612 | GRACEFUL |
| **Street `FORGE=1`** (`forge_run.py`, 43.29 s) | **54.40** | **37.87** | **18.287** | **21.830** | GRACEFUL (**+6.4% FPS / -5.9% p50**) |
| **8-thread affinity (`AFFINITY=0xFF`, `FORGE=1`)** (43.28 s) | 53.40 | 44.41 | 18.622 | 21.496 | GRACEFUL |
| **Vulkan Validation (`VAL=1`, `FORGE=1`)** (27.79 s) | 7.88 | 7.35 | 126.754 | 134.105 | GRACEFUL (**0 `VUID-` / `Validation Error` / `UNSAFE_SHUTDOWN`**) |

*(Note: `FORGE=1` on OTH matched the earlier pre-review measurement `54.23 FPS / 18.33 ms` almost identically.)*

---

## 2. Actual Stage B Bottleneck Attribution

Verified directly from `DrawPipe::busy_cycles` (`vk_draw_pipe.h:243-271`) and FR-CP-004 `diag-on` (`runs-fr-cp004-ab/diag-on/runtime-stdout.log:2149-2170`, 4,381 draws/frame, `ORDER1886_FORGE_RENDERER=1`):

- `busy_cycles` measures strictly the time inside `handler()` (`RunDrawPacket` + optional deferred `FlushBatch`), **not** queue spin/wait time.
- With waits at `blocked: recorder 0.1%, host copies 0.4%, copy threads 0.8%, GPU ticks 0.0%` and `DMA walk: 0/s`, **Stage B's 95.5% busy is genuinely ~94% useful CPU execution**.
- Exact Stage B time breakdown (`total 5.57 µs/draw`):
  - **`bind`: `3.99 µs/draw` (71.6%)** — `buf 2.04 µs` (36.6%), `tex 1.82 µs` (32.7%), `ud 0.10 µs`.
  - **`desc`: `0.44 µs/draw` (7.9%)** — `BindResources` `push-stage 0.124 µs`, `update 0.223 µs` (156,502 calls/s, 13.9 writes/call).
  - `vb`: `0.31 µs`, `rt`: `0.16 µs`, `state`: `0.13 µs`, `prep`: `0.08 µs`, `enq`: `0.04 µs`, `bar`: `0.00 µs`.
  - `driver (rec thread)`: `0.42 µs/draw`.
  - `ObtainBuffer`: `476,410 calls/s`, `0.529 µs/buf` (30% stream, 70% arena; `pre 0.047 µs`, `call 0.264 µs`, `inval 0.028 µs`, `hazard 0.029 µs`).
  - `Texture`: `528,537 img/s`, `memo 95.4%`.

---

## 3. Candidates Evaluated & Verdicts

All three candidates were implemented behind independent sub-switches (`ORDER1886_FORGE_DESC_TEMPLATE`, `ORDER1886_FORGE_BUF_FAST`, `ORDER1886_FORGE_BARRIER_FAST`), inheriting `ORDER1886_FORGE_RENDERER=1` (default OFF), reviewed by an independent AI code reviewer (`2583214b-34b4-41d4-9f9d-012560214224`), and benchmarked on `BENCH-CH06-S01-OTH`:

| Candidate | Implementation | AI Review Findings | Measured Result | Verdict |
|---|---|---|---|---|
| **FR-CP-005A** (`DESC_TEMPLATE`) | `VkDescriptorUpdateTemplate` on `Pipeline` (`pushDescriptorSetWithTemplateKHR` + `updateDescriptorSetWithTemplate`), packed 24-byte `DescriptorUpdateEntry` | P2: verify per-slot `(binding, type, count)`; P2: guard null pointers in `PackTemplateEntries`; P2: drop redundant `ReserveRecordData` | **CRASH** in `nvoglv64.dll+0xeda73b` (`rcx=0`, read `0xffffffffffffffff`) before producing a window (pre-review `014b1b72`) | **REJECTED** (reverted) |
| **FR-CP-005B** (`BUF_FAST`) | Lock-free seqlock HTILE envelope `SurfaceMetadata::DefinitelyNoHtile` + `EmulatorSettings.HtileEnabled()` guard in `BufferCache::ObtainBuffer` | **P1:** missing `release` fence after odd seqlock store in `RefreshHtileEnvelopeLocked` (fixed); P2: refresh envelope on `Touch(slice>=32)` (fixed) | `52.92 FPS` (`p50=18.757 ms`) vs `p1` `55.14 FPS` (`p50=18.139 ms`) on reviewed binary `b91b4567fd8d85f8` | **REJECTED** (<3% bar, reverted) |
| **FR-CP-005C** (`BARRIER_FAST`) | Inline read-only no-op fast path in `Runtime::Transit` matching `Image::GetBarriers:388` | **P1:** skipped `BeforeImageAccess()` (potential `BindHelper` race, fixed); P2: baseline-only `NativeAccess` assumption | `53.44 FPS` (`p50=18.575 ms`) vs `p1` `55.14 FPS` (`p50=18.139 ms`) on reviewed binary `b91b4567fd8d85f8` | **REJECTED** (<3% bar, reverted) |
| **FR-CP-005B+C** (`BUF_FAST` + `BARRIER_FAST`) | Combined reviewed B+C (`DESC_TEMPLATE=0`) | All P1/P2 fixed; `VAL=1` **0 VUID errors** | `53.15 FPS` (`p50=18.646 ms`) vs `p1` `55.14 FPS` (`p50=18.139 ms`) | **REJECTED** (<3% bar, reverted) |

*(Note: `p1` ran first in `fr-cp005-rev` with slightly higher GPU boost `2330.9 MHz` / `51.2 W` vs `2242–2262 MHz` / `47.3–47.6 W` on later legs; even comparing against the cooler `p1` leg in `fr-cp005-ab` at `54.27 FPS / 18.422 ms / 2300.3 MHz`, neither B nor C showed any measurable win.)*

---

## 4. Cumulative Results vs Original Renderer (`BENCH-CH06-S01-OTH`)

Keeping the clean, accepted Phase 1 renderer (`d0268a3f`):

| State | FPS Avg | 1% Low | p50 (ms) | Delta vs OFF |
|---|---:|---:|---:|---|
| **Original (`FORGE=0`, `667b4c95`)** | 46.51 | 36.76 | 21.437 | baseline |
| **Accepted Phase 1 (`FORGE=1`, `667b4c95`)** | **54.21** | **44.82** | **18.327** | **+16.6% FPS / -14.5% p50 (-3.11 ms)** |
| **Secondary Street (`FORGE=0` -> `1`)** | 51.13 -> **54.40** | 35.95 -> **37.87** | 19.424 -> **18.287** | **+6.4% FPS / -5.9% p50** |

---

## 5. Correctness, Validation & Disk

- **Native tests:** `78/78` passed on `667b4c95`; during `014b1b72` build, `blob-index-test.exe` flaked once under parallel load at `test_blob_index.cpp:192` and passed standalone (exit 0).
- **Vulkan validation (`VAL=1`):** **0** `VUID-`, `Validation Error`, or `UNSAFE_SHUTDOWN` hits on both `667b4c95` (Phase 1) and `b91b4567` (reviewed Phase 1 + B+C).
- **Shutdown:** Every non-`p2a` leg exited cleanly with `exit=0 close=GRACEFUL`.
- **Disk space:** `121.75 GiB` free on `C:\` (no cleanup performed).
- **Protected items:** Copy B (`preview.8`), original saves, and prior seals untouched.

---

## 6. Remaining Performance Opportunities & Recommended Next Checkpoint

To recover the remaining ~1.66 ms/frame from ~54.2 FPS (`18.33 ms`) toward 60 FPS (`16.67 ms`), micro-optimizing `SurfaceMetadata` or `Runtime::Transit` is clearly exhausted. The real remaining costs are **structural inside Stage B `bind` (`3.99 µs/draw`, 71.6%)**:

1. **`BufferCache::ObtainBuffer` arena path (`70%` of `476k calls/s`, `buf 2.04 µs/draw`):** `GetArena` / `EnsureResident` / `SynchronizeMemory` / `memory_tracker->ForEachUploadRange` run on every draw even when the same guest buffer/range was already synchronized in the same tick/epoch. A safe per-tick/per-epoch validated **read-only buffer binding memo** (distinct from rejected arena memoization: invalidated on any CPU write fault, GPU write, or tick flush) is the single largest remaining Stage B target.
2. **`BindTexturesFromSet` per-image validation loop (`tex 1.82 µs/draw`):** Even on a 95.4% hit rate, it still calls `GetSharp` + `ImageDescHash` + `XXH3` + `IsUpToDate` + `MarkFound` per image per draw. Caching `(stage, ud_hash)` before reading sharps or coalescing the hit-check loop is the second largest target.
3. **PGO re-training (deferred per owner rules):** In FORGE I, PGO alone delivered **-8.4% frame time** in the street. Combining Phase 1 (`-14.5%` p50) with fresh PGO (keeping `BENCH-CH06-S01-OTH` strictly out of the training dataset) is mathematically sufficient to cross **60 FPS** in stationary OTH without risky driver-level template changes.

**Recommended next checkpoint:** `FR-CP-006` — evaluate (a) a fresh PGO profile **excluding** `BENCH-CH06-S01-OTH` on top of accepted Phase 1, and/or (b) targeted `SynchronizeMemory` / `ForEachUploadRange` profiling inside Stage B `buf` (`2.04 µs/draw`).

**Note:** `FR-CP-005` stops here per owner authorization. No push, merge, tag, release, or PGO retraining was performed.
