# FR-CP-003 — Shutdown Safety Hardening & `BENCH-CH06-S01-OTH` Baseline

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Checkpoint:** FR-CP-003 (Complete & Sealed)  
**Date:** 2026-12-28  
**Branch / Commit:** `research/forge2-renderer` @ `9e5fd2d3`  
**Build:** LTO requested ON / effective ON, PGO off (`out/order1886-runtime.exe` SHA-256 `d528c12dd29f2b602336283acdd04a604e400ade096ffd529c3a42cd9ff40a30`)  
**Storage:** `C:\` free space ~121.8 GiB after local submodule init + `out/` build (1.60 GiB).

---

## 1. Shutdown Safety & FSR 4 Pacing Fix (`9e5fd2d3`)

Kept completely independent of `ORDER1886_FORGE_RENDERER` so it can be evaluated for a stable release on its own:

1. **Re-entrancy-safe, self-deadlock-safe `FinishGpu()` (`gpu/shim/ps4gpu.cpp`, `gpu/ps4gpu.h`):**
   - Exposes `ps4gpu_shutdown()` (5 s default, override via `ORDER1886_SHUTDOWN_TIMEOUT_MS`) and `ps4gpu_shutdown_fast()` (2 s for fatal GPU asserts).
   - `std::atexit(ps4gpu_shutdown)` registered in `ps4gpu_init()` covers guest `exit()`, `raise_exception` (`exit(23)`), and `unwind_resume` (`exit(23)`); `Ps4AssertRecover::on_fatal_exit = ps4gpu_shutdown_fast` covers `gpu/shim/common/assert.cpp` (`std::_Exit(23)`).
   - Atomic `started.exchange(true)` prevents duplicate shutdown threads; `Scheduler::CurrentThreadHoldsSubmitLock()` prevents self-deadlock if a fatal assert fires inside `SubmitExecution()`.
   - `Scheduler::shutting_down` atomic gate blocks any new `vkQueueSubmit()` (`vk_scheduler.cpp`) and `vkQueuePresentKHR()` (`vk_presenter.cpp`) once shutdown begins.
   - Tracks explicit stages (`1=submit_mutex`, `2=vkDeviceWaitIdle`, `3=idle confirmed`, `4=device wait error`). If the bounded timeout expires, logs `GPU: UNSAFE_SHUTDOWN_GPU_ACTIVE after %d ms (stage=%u, timeout is NOT proof of GPU completion); closing anyway`.
2. **FSR 4 slot pacing (`vk_order_resolve.cpp`):**
   - `Resolve::BeginDispatch()` paces FSR 4 on the timeline semaphore (`scheduler.Wait(wait_tick)`) on Stage B when `id - dispatches_completed > 2`, preventing `order1886_fsr4.cpp:398` from falling back to unsynchronized `vkQueueWaitIdle` on `ps4:VkRecorder` (which cannot acquire `submit_mutex` without deadlocking `SyncRecording()`).
3. **Verification:**
   - `bash build.sh --test`: **78/78 native checks PASS**.
   - 9/9 live `BENCH-CH06-S01-OTH` legs (DLSS OFF, DLSS Native AA, DLSS TSR `1280 -> 1920`, Frame Stats) exited cleanly with `exit=0 close=GRACEFUL` and zero `UNSAFE_SHUTDOWN_GPU_ACTIVE` warnings.

---

## 2. `BENCH-CH06-S01-OTH` Baseline Measurements [M]

Hardware: i5-13450HX (16T), RTX 5050 Laptop GPU, Windows 11, **AC mains power (`PowerOnline: True`)**, 1920×1080 output, Native Thread Sync ON, Native Frame Pacing OFF, uncapped (`ORDER1886_FPS_LIMIT=0`), immutable save copy `C:\Projects\order1886-forge-evidence\oth-save-master` (copy B untouched), Triangle get-up completed, default stationary camera verified (`02-standing.png`), 10 s stabilization + 60 s measurement.

| Leg | Mode | Render -> Output | FPS Avg | 1% Low | p50 (ms) | p99 (ms) | GPU Util | GPU Clock | GPU Power | Exit |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| `off1` | DLSS OFF | 1920×800 | 45.99 | 38.21 | 21.60 | 25.30 | 63.4% | 1980 MHz | 42.5 W | 0 (GRACEFUL) |
| `off2` | DLSS OFF | 1920×800 | 45.48 | 38.00 | 21.85 | 25.36 | 62.1% | 1953 MHz | 42.1 W | 0 (GRACEFUL) |
| **Mean (DLSS OFF)** | — | — | **45.74** | **38.11** | **21.73** | **25.33** | **62.8%** | **1966 MHz** | **42.3 W** | — |
| `dlss1` | DLSS Native AA | 1920×800 | 45.97 | 38.27 | 21.63 | 24.98 | 62.4% | 1970 MHz | 42.4 W | 0 (GRACEFUL) |
| `dlss2` | DLSS Native AA | 1920×800 | 45.49 | 37.94 | 21.83 | 25.47 | 63.4% | 1962 MHz | 42.2 W | 0 (GRACEFUL) |
| `dlss-up1` | DLSS TSR | 1280×533 -> 1920×800 | 47.52 | 38.92 | 20.86 | 24.69 | 54.1% | 1753 MHz | 34.5 W | 0 (GRACEFUL) |
| `dlss-up2` | DLSS TSR | 1280×533 -> 1920×800 | 45.30 | 37.68 | 21.95 | 25.40 | 50.8% | 1688 MHz | 32.8 W | 0 (GRACEFUL) |
| **Mean (DLSS TSR)** | — | — | **46.41** | **38.30** | **21.40** | **25.05** | **52.5%** | **1720 MHz** | **33.7 W** | — |

### Diagnostic Findings (`diag-off` with `ORDER1886_FRAME_STATS=1`)
- **Draws/frame:** **4,381–4,397 draws/frame** (1.67× the Chapter I/II street benchmark's 2,616 draws/frame).
- **100% CPU-bound confirmed:** `GPU thread idle: 0.0%`, `blocked: GPU ticks 0.0%`, `recorder 0.1%`, `host copies 0.3–0.4%`, `copy threads 0.8%`. Dropping render size from 1920×800 to 1280×533 cuts GPU utilization from 62.8% to 52.5% and GPU power from 42.3 W to 33.7 W while FPS stays flat (~45.7 vs 46.4 FPS).
- **Dead `TextureSetMemo` confirmed live:** `Render state memo: 244,266 hits, 17,877 misses (93.2% hit); texture sets: 0 hits, 0 misses`.
- **TSR HUD replay hypothesis resolved:** Under controlled stationary conditions, DLSS TSR (`1280 -> 1920`) shows **no** CPU regression vs DLSS OFF (`46.41` vs `45.74` FPS, +1.5% within run-to-run noise). Phase 3 TSR HUD replay batching is therefore **not** an urgent bottleneck for `BENCH-CH06-S01-OTH`.
- **Pipeline breakdown (`diag-off`):** `Draw pipe: ~148,500 draws/s pipelined, ~2,030 drains/s, stage A waited 34.2% (WaitRegMem 26.8%, ProcessCommands 4.1%, ProcessCompute 3.4%), stage B busy 95.9%`.

---

## 3. Recovery Seal
- **Seal path:** `C:\Projects\FORGE2-FR-CP003-RECOVERY-20261229` (verified git bundle + report + SHA256SUMS).
- **Raw run logs & screenshots:** `C:\Projects\order1886-tsr-evidence\runs-fr-cp003-oth\` and `runs-fr-cp003-oth-up\`.
