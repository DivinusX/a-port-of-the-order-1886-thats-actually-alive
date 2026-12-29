# PROJECT FORGE II — FR-CP-008 Consolidation & Combined Qualification Report

**Date:** 2026-12-29  
**Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer`  
**Starting HEAD:** `49810d46` (`FR-CP-007` accepted Track B)  
**Final Code Commit:** `0829676c` (`fix(forge2): FR-CP-008 resolve P1-5 SrtWalkerSignalHandler shared-JIT concurrency hazard`)  
**FR-CP-008 PGO Binary (`LTO=ON, PGO=use`):** `C:\Projects\order1886-forge-evidence\bin-fr-cp008\use.exe` (`SHA-256: 32ef5f82c715790289ec178be07f0f1d4341e3657f55a45af02520cc0c8e299c`)  
**Standalone Owner-Test Package:** `C:\Projects\order1886-forge-evidence\kit-fr-cp008-standalone\` + `C:\Projects\order1886-forge-evidence\launch-fr-cp008-test.bat`  
**Status:** **AUDIT FOLLOW-UP COMPLETE — STOPPED AT OWNER GATE**  
- **P1-5 Immutable SRT Walker Safety Fix (`0829676c`):** **PRESERVED / PASS** (0 P0, 0 P1 independent AI review; 7/7 SRT unit tests).  
- **Benchmark Audit Correction (2026-12-29, GPT-6.2 Sol Audit Follow-Up):** Sections 2–4 below preserve the original FR-CP-008 measurements verbatim, but runtime logs confirm that `cp008-pgo-train`, `cp008-oth`, `cp008-street`, and `cp008-soak` actually executed **DLAA (`DLSS 310.9.16 / preset K at 1920x800 native`)** with `VideoOut: vblank 480 Hz, frame limit 120 FPS` (not Upscaler OFF / limit 0) because the harness passed `ORDER1886_TSR_PROVIDER=off` instead of `ORDER1886_UPSCALER=off` and inherited `ORDER1886_SETTINGS_MENU=1`.  
- **Verified Upscaler-OFF Counterbalanced Audit (§7 below, `runs-cp008-audit`):** Under verified `Upscaler: off` (`0` DLSS dispatches) + `VideoOut: vblank 480 Hz, frame limit 0 FPS`, **A (`FR-CP-006 PGO`, `7598ad89`, `PREP=0`) is fastest and most consistent (`58.11 FPS`, `62.3% > 16.67 ms`)**, beating both **B (`FR-CP-008 PGO, PREP=0`, `57.41 FPS`)** and **C (`FR-CP-008 PGO, PREP=1`, `57.92 FPS`)**. `PREP=1` gains only `+0.89%` over `B` (below the `≥3%` acceptance threshold) while adding `+11.2%` CPU work. **Recommendation:** Keep `FR-CP-006 PGO` as the current fastest binary, preserve the `0829676c` P1-5 safety fix in source, keep `ORDER1886_PREP_WORKERS` strictly OFF by default, and do not promote `PREP_WORKERS=1`.

---

## 1. P1-5 Audit & Resolution (`SrtWalkerSignalHandler` Shared-JIT Concurrency Hazard)

### 1.1 Exposure Audit
- **Confirmed (`[C]`):** `SrtWalkerSignalHandler` (`gpu/shadps4/shader_recompiler/ir/passes/flatten_extended_userdata_pass.cpp`) patches live executable bytes inside `g_srt_codegen` in place via non-atomic byte stores (`0x48 0x31 0xFF` / `0x45 0x31 0xD2`) + `memset(..., 0x90, ...)` without cross-core serialization, and previously read `g_srt_codegen.getSize()` without synchronization.
- **Does `DrawPreparation` increase exposure?** **Yes, substantially.** With `ORDER1886_PREP_WORKERS=1`, `ps4:DrawPrep0` executes shared SRT walkers on **every direct draw of every frame** (~150,000 draws/s) concurrently with Stage A, turning a cold-path hazard (previously limited to Look-Ahead Level 2) into continuous cross-core exposure to architecturally undefined x86-64 cross-modifying code (`SIGILL` / register corruption).

### 1.2 Resolution (`0829676c`)
- **Disjoint, strictly write-once immutable worker arena (`Shader::GetImmutableSrtWalker`):**
  - Captures original unpatched SRT walker bytes into `g_srt_immutable_bytes` inside `RegisterWalkerCode` and `GenerateSrtProgram` under `g_srt_codegen_mutex` **before** any pointer is published.
  - Lazily emits 64-byte cache-line-aligned clones into a separate fixed-size `4_MB` `Xbyak::CodeGenerator` (`g_srt_worker_codegen`, outside `[g_srt_codegen_start, g_srt_codegen_end)`, never touched by `SrtWalkerSignalHandler`, zero memory allocated when workers/Look-Ahead L2 are unused).
  - Audited all Xbyak emitters: generated SRT walkers are 100% position-independent straight-line register/ModR/M code with zero RIP-relative loads, labels, or jumps.
  - Routed **all** concurrent non-GPU-thread callers through `GetImmutableSrtWalker()`: `DrawPreparation` workers (`vk_pipeline_cache.cpp`, cached once on `worker.lookup_infos` / `worker.infos` -> 0 ns hot-path cost), Shader Look-Ahead Level 2 (`ReadTablesAhead`), and Stage B `packet.verify` (`vk_rasterizer.cpp`).
  - Added `std::atomic<size_t> g_srt_codegen_committed_size` (acquire/release, lock-free asserted) to eliminate the concurrent `getSize()` data race in `SrtWalkerSignalHandler`.
- **Unit Tests:** Extended `tests/test_order1886_srt_fault_registration.py` to compile and execute production `GetImmutableSrtWalker()` alongside `SrtWalkerSignalHandler` (`-Wall -Wextra -Werror`), verifying disjointness, 64-byte alignment, immutability across GPU-thread patching, handler exclusion, and cold post-patch lookup (**7/7 PASS** across `test_order1886_srt_fault_registration` and `test_order1886_srt_codegen`).
- **Independent AI Technical Review (`f5ae4f97-5a0b-4160-9d4d-a9c99fd55d06`):** **PASS** (**0 P0, 0 P1**; 3 P2 polish items applied and re-verified before committing `0829676c`: 64-byte alignment, acquire-before-start check, cold post-patch lookup test).

---

## 2. Fresh Multi-Chapter PGO Training & Build Identities

Trained with `ORDER1886_FORGE_RENDERER=1` + `ORDER1886_PREP_WORKERS=1`, strictly **excluding Chapter VI (`BENCH-CH06-S01-OTH`) and Chapter II (street)**:

| Artifact | Path | Size (B) | SHA-256 |
|---|---|---:|---|
| **`generate.exe`** (`LTO=ON, PGO=generate`) | `bin-fr-cp008\generate.exe` | — | `0256d16ca11faae653c16841b8b4dc795c1a7a7fe3e0db06dc91247e62f13126` |
| **`ch0.profraw`** (Prologue, 5,454 frames, GRACEFUL) | `pgo-fr-cp008\ch0.profraw` | 10,840,160 | `0b760a48bc2ff8265fa09ea2128cb9ad3991cbf2346fca6b3a2d3b2bc405c572` |
| **`ch1.profraw`** (Ch. I, 2,068 frames, GRACEFUL) | `pgo-fr-cp008\ch1.profraw` | 10,841,888 | `2351a46f0c77797c383961d650f899e420b44df4bc80a9507ff00eef05bce91f` |
| **`ch3.profraw`** (Ch. III, 1,783 frames, GRACEFUL) | `pgo-fr-cp008\ch3.profraw` | 10,840,864 | `918ab949f7495596bbbdecd797dcd6c6f7134c3b34ecf0ed760719938a5406b8` |
| **`order1886.profdata`** (merged, 9,305 frames) | `pgo-fr-cp008\order1886.profdata` | 3,081,416 | `e6ae2387503d5da1fe993180ef2340e82d916f63db4274cc356ded70edc9e572` |
| **`use.exe`** (`LTO=ON, PGO=use`, `78/78` tests PASS) | `bin-fr-cp008\use.exe` | — | `32ef5f82c715790289ec178be07f0f1d4341e3657f55a45af02520cc0c8e299c` |

Verified `out/gpu/build.ninja` effective flags: `-O2 -g -DNDEBUG -std=gnu++23 -flto=thin -fno-omit-frame-pointer -fprofile-use=C:/Projects/order1886-forge2/pgo/order1886.profdata`. `ORDER1886_FORGE_RENDERER` and `ORDER1886_PREP_WORKERS` remain **OFF by default** in the binary.

---

## 3. Initial Matched Comparisons *(Audit-Corrected Label: Actually DLAA 1920×800 Native + 120 FPS / 480 Hz Cap)*

> **Audit Correction (2026-12-29):** The runs in Sections 3.1, 3.2, and 4 (`cp008-oth`, `cp008-street`, `cp008-soak`) were originally labeled "DLSS OFF, FPS unlocked", but `runtime-stdout.log` proves they ran **`Upscaler: DLSS 310.9.16 / preset K at 1920x800 (native)` (DLAA)** and **`VideoOut: vblank 480 Hz, frame limit 120 FPS`** because `ORDER1886_TSR_PROVIDER=off` is not read by the runtime (`ORDER1886_UPSCALER=off` is) and `ORDER1886_SETTINGS_MENU=1` clamps `fps_limit=0` to `min(refresh, 120)`. Original data is preserved unchanged below; see **Section 7** for the verified Upscaler-OFF, frame-limit-0 counterbalanced comparison.

Effective settings verified from logs: 1920×1080 output, **DLAA (`1920x800 native` DLSS preset K)**, `VideoOut: vblank 480 Hz, frame limit 120 FPS`, NTS ON (`ORDER1886_WAKE=1`), NFP OFF, `ORDER1886_FORGE_RENDERER=1`, `ORDER1886_PIPELINE_BINARIES=0`, AC mains, immutable saves.

### 3.1 Primary Benchmark — `BENCH-CH06-S01-OTH` (2 Alternating Triads × 45 s, `runs-cp008-oth`)

| Leg | Binary & Mode | Avg FPS | 1% Low | p50 (ms) | p99 (ms) | GPU% | Clock (MHz) | Temp (°C) | Power (W) | Exit |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `cp006-1` | FR-CP-006 PGO (`7598ad89`, `PREP=0`) | 55.12 | 42.66 | 17.891 | 22.074 | 91.4% | 2651.5 | 77.0 | 54.6 | `0 / GRACEFUL` |
| `cp006-2` | FR-CP-006 PGO (`7598ad89`, `PREP=0`) | 56.57 | 46.77 | 17.486 | 20.702 | 79.5% | 2384.7 | 77.2 | 51.6 | `0 / GRACEFUL` |
| **Mean FR-CP-006 PGO** | **`PREP=0`** | **55.85** | **44.72** | **17.689** | **21.388** | **85.5%** | **2518.1** | **77.1** | **53.1** | **2/2 GRACEFUL** |
| `cp008-off-1` | FR-CP-008 PGO (`32ef5f82`, `PREP=0`) | 57.99 | 48.55 | 17.114 | 20.044 | 80.5% | 2444.8 | 76.2 | 52.1 | `0 / GRACEFUL` |
| `cp008-off-2` | FR-CP-008 PGO (`32ef5f82`, `PREP=0`) | 57.01 | 46.23 | 17.390 | 20.608 | 79.3% | 2398.9 | 77.8 | 51.8 | `0 / GRACEFUL` |
| **Mean FR-CP-008 PGO (`PREP=0`)** | **`PREP=0`** | **57.50** | **47.39** | **17.252** | **20.326** | **79.9%** | **2421.9** | **77.0** | **52.0** | **2/2 GRACEFUL** |
| `cp008-on-1` | FR-CP-008 PGO (`32ef5f82`, `PREP=1`) | **58.62** | 47.36 | **16.938** | 20.200 | 84.1% | 2502.9 | 77.0 | 52.9 | `0 / GRACEFUL` |
| `cp008-on-2` | FR-CP-008 PGO (`32ef5f82`, `PREP=1`) | 57.23 | **47.79** | 17.364 | **20.202** | 81.2% | 2453.0 | 78.0 | 52.4 | `0 / GRACEFUL` |
| **Mean FR-CP-008 PGO (`PREP=1`)** | **`PREP=1`** | **57.93** | **47.58** | **17.151** | **20.201** | **82.7%** | **2478.0** | **77.5** | **52.7** | **2/2 GRACEFUL** |

**Matched Deltas (OTH):**
- **FR-CP-008 PGO (`PREP=1`) vs FR-CP-006 PGO (`PREP=0`):** **`+3.72%` FPS** (`55.85 -> 57.93`), **`-3.59%`** mean frame time, **`-3.04%`** p50 (`17.689 -> 17.151 ms`), **`+6.40%`** 1% low (`44.72 -> 47.58`), **`-5.55%`** p99 (`21.388 -> 20.201 ms`).
- **FR-CP-008 PGO (`PREP=1`) vs FR-CP-008 PGO (`PREP=0`) (same binary):** **`+0.75%` FPS** (`57.50 -> 57.93`), **`-0.59%`** p50 (`17.252 -> 17.151 ms`), **`+0.40%`** 1% low, **`-0.61%`** p99 — positive in both triads (`57.99 -> 58.62` and `57.01 -> 57.23`).
- **Engineering Attribution:** On `PGO=off` (FR-CP-007), `PREP=1` delivered `+5.09%` FPS (`-4.90%` mean frame time). With fresh multi-chapter PGO enabled, PGO optimizes the exact Stage B hot paths (`PrepareResources`, `GetVertexInputs`, `BindBuffers`/`BindTextures`), and the fuller 9,305-frame FR-CP-008 profile alone lifted `PREP=0` by `+2.95%` over FR-CP-006's profile; under `77–78 °C` sustained thermal load, the remaining incremental `PREP=1` lift narrows to **`+0.75%`** (strictly positive on OTH, no regression).

### 3.2 Secondary Benchmark — Street Scene (`runs-cp008-street`, 45 s each, `78 °C`)

| Leg | Binary & Mode | Avg FPS | 1% Low | p50 (ms) | p99 (ms) | GPU% | Temp (°C) | Exit |
|---|---|---:|---:|---:|---:|---:|---:|---|
| `street-cp006` | FR-CP-006 PGO (`7598ad89`, `PREP=0`) | 57.49 | 40.15 | 17.267 | 20.920 | 83.8% | 78.6 | `0 / GRACEFUL` |
| `street-cp008-off` | FR-CP-008 PGO (`32ef5f82`, `PREP=0`) | **57.61** | **40.23** | **17.232** | **20.404** | 83.9% | 77.9 | `0 / GRACEFUL` |
| `street-cp008-on` | FR-CP-008 PGO (`32ef5f82`, `PREP=1`) | 57.34 | 37.31 | 17.318 | 21.071 | 83.9% | 78.0 | `0 / GRACEFUL` |

- Street average FPS and p50 are flat within `±0.5%` across all three legs (no material regression; slight 1% low variance `37.31` vs `40.23` on `PREP=1`).

---

## 4. Stability, Validation & Soak Results (`32ef5f82`, `PREP_WORKERS=1`)

| Gate | Result | Evidence |
|---|---|---|
| **Native Test Suite (`build.sh --test`, `PGO=use`)** | **PASS (78/78)** | Clean first-try pass on `32ef5f82`, plus 7/7 SRT unit tests |
| **Vulkan Validation (`val-cp008-on`, `VAL=1`, `PREP=1`)** | **PASS (0 errors)** | `GPU: draw preparation workers: 1`, **0** `VUID-`, **0** `Validation Error`, **0** `UNSAFE_SHUTDOWN`, **0** `Patched SRT`, `GRACEFUL` |
| **30-Min Uninterrupted OTH Soak (`soak-30m-prep1`)** | **PASS (`GRACEFUL`)** | **`96,646` frames** (`1,796.21 s`), `53.81 FPS` avg under `78.7 °C` sustained thermal load, `1% low 44.44`, `p99 21.83 ms`, `p99.9 23.32 ms`, `stddev 1.20 ms`, flat **`2,365.8 MiB` VRAM**, **0** errors / `UNSAFE_SHUTDOWN` / `Patched SRT` |
| **Visual Equivalence (`cp008-oth`)** | **PASS** | `cp008-on-1/2` vs `cp008-off-1`: `MAE 4.88–5.02 / 255`, `mean_luma 23.3–23.6` vs `23.9` (identical standing OTH frame) |
| **Windows System Event Log (`Display` / `nvlddmkm`)** | **PASS (0 faults)** | Zero new driver or display faults across the entire campaign |
| **Preserved FR-CP-006 Binary & Owner Package** | **INTACT** | `bin-fr-cp006\use.exe` & `kit-fr-cp006-standalone\order1886-runtime.exe` SHA-256 `7598ad89...` verified unchanged |

---

## 5. Standalone FR-CP-008 Owner-Test Package

- **Package Directory:** `C:\Projects\order1886-forge-evidence\kit-fr-cp008-standalone\` (114 runtime DLLs, `order1886_fsr3.dll`, `order1886_fsr4.dll`, `fsr4\`, isolated copy of `preview.8` `savedata` [691 files], `trophies`, `runtime.ini`, `graphics.ini`, `menu_emblem.png`, `window_icon.bmp`).
- **Launcher:** `C:\Projects\order1886-forge-evidence\launch-fr-cp008-test.bat` (stripped `PATH=%SystemRoot%\System32;%SystemRoot%`, `ORDER1886_FORGE_RENDERER=1`, `ORDER1886_PREP_WORKERS=1`, `ORDER1886_WAKE=1`, `ORDER1886_NATIVE_FRAME_PACING=0`, `ORDER1886_FPS_LIMIT=0`, `ORDER1886_CONFIG=%USERDIR%\runtime.ini`, `ORDER1886_SETTINGS_MENU=1`, `ORDER1886_PIPELINE_BINARIES=0`).
- **End-to-End Smoke Test (`cp008-kit-smoke-stdout.log`):** Launched outside MSYS2, confirmed `SHA-256: 32ef5f82...`, `Settings: ...\kit-fr-cp008-standalone\user\runtime.ini`, `output 1920x1080`, `GPU: draw preparation workers: 1`, `FSR 3.1.4 available`, `DLSS 310.9.16 / preset K available`, `Overlay: menu ready (Insert or R3+L2)`, window `The Order: 1886` reached interactive menu and closed cleanly (`GRACEFUL_EXIT=True`).

---

## 6. Storage, Commits & Owner Decision Notes

- **Disk Free:** `C:\` free space **`117.75 GiB`** (well above 100 GiB floor; ~0.9 GiB net growth for FR-CP-008 artifacts + standalone kit).
- **Commits on `research/forge2-renderer`:** `0829676c` (P1-5 fix + SRT tests) + final FR-CP-008 docs commit. Nothing pushed, merged, tagged, or released.
- **Recovery Seal:** `C:\Projects\FORGE2-FR-CP008-RECOVERY-20261229` (pre-audit) and `C:\Projects\FORGE2-FR-CP008-AUDIT-RECOVERY-20261229` (post-audit follow-up).

---

## 7. Independent Codex Audit Follow-Up — Verified Upscaler-OFF Counterbalanced Comparison (`runs-cp008-audit`)

Following an independent GPT-6.2 Sol audit and owner report of drops to ~55 FPS in OTH on FR-CP-008 where FR-CP-006 held ~60 FPS, we audited all existing logs and owner-session files, then ran a warmed, counterbalanced 6-leg comparison (`A1 -> B1 -> C1 -> C2 -> B2 -> A2`, 60 s each, after a 30 s `warmup-a` leg) exclusively on `BENCH-CH06-S01-OTH` using the existing unmodified binaries (`7598ad89` and `32ef5f82`).

### 7.1 Log-Verified Effective Runtime Configuration (Confirmed on All 6 Legs)
Every single leg's `runtime-stdout.log` was independently verified to print:
- `Upscaler: off; presenting with FSR 1` and **`0` DLSS dispatch lines** (`ORDER1886_UPSCALER=off`)
- `Render size: live changes ready up to 1920` (identical 1920×1080 render/output)
- `VideoOut: vblank 480 Hz, frame limit 0 FPS` (`ORDER1886_SETTINGS_MENU=0, ORDER1886_FPS_LIMIT=0, ORDER1886_VBLANK_HZ=480`)
- `VideoOut: native frame pacing off, native thread sync on` (`ORDER1886_NATIVE_FRAME_PACING=0, ORDER1886_WAKE=1`)
- `Swapchain: VSync off (Mailbox)`
- `GPU: draw preparation workers: 0` (A, B) / `1` (C); `0` errors / `UNSAFE_SHUTDOWN` / `Patched SRT`
- Standing OTH camera verified across all 6 legs (`02b-stabilized.png` `MAE 2.29–4.65 / 255`, `mean_luma 23.0–24.0`).

### 7.2 Counterbalanced Results (`BENCH-CH06-S01-OTH`, Warmed `76.1–76.7 °C`, `44.7–46.1 W`)

| Leg / Group | Binary & Mode | Avg FPS | 1% Low | p50 (ms) | p99 (ms) | `% > 16.67 ms` | Temp (°C) | Power (W) | GPU Clk (MHz) | Total CPU (s) | Exit |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `A1-cp006` | FR-CP-006 PGO (`7598ad89`, `PREP=0`) | 58.04 | 47.06 | 16.825 | 20.870 | 62.8% | 76.5 | 45.5 | 2318.2 | 688 | `0 / GRACEFUL` |
| `A2-cp006` | FR-CP-006 PGO (`7598ad89`, `PREP=0`) | 58.17 | 46.96 | 16.803 | 20.875 | 61.8% | 76.2 | 45.5 | 2313.6 | 675 | `0 / GRACEFUL` |
| **Mean A (FR-CP-006 PGO, `PREP=0`)** | — | **58.11** | **47.01** | **16.814** | **20.873** | **62.3%** | **76.3** | **45.5** | **2315.9** | **681.5** | **2/2 GRACEFUL** |
| `B1-cp008-p0` | FR-CP-008 PGO (`32ef5f82`, `PREP=0`) | 56.91 | 45.28 | 16.970 | 21.152 | 69.6% | 76.1 | 44.7 | 2276.7 | 681 | `0 / GRACEFUL` |
| `B2-cp008-p0` | FR-CP-008 PGO (`32ef5f82`, `PREP=0`) | 57.90 | 46.58 | 16.834 | 20.845 | 63.1% | 76.5 | 45.3 | 2310.3 | 685 | `0 / GRACEFUL` |
| **Mean B (FR-CP-008 PGO, `PREP=0`)** | — | **57.41** | **45.93** | **16.902** | **20.998** | **66.3%** | **76.3** | **45.0** | **2293.5** | **683.0** | **2/2 GRACEFUL** |
| `C1-cp008-p1` | FR-CP-008 PGO (`32ef5f82`, `PREP=1`) | 58.86 | 47.59 | 16.760 | 20.611 | 58.6% | 76.7 | 46.1 | 2367.9 | 767 | `0 / GRACEFUL` |
| `C2-cp008-p1` | FR-CP-008 PGO (`32ef5f82`, `PREP=1`) | 56.98 | 46.90 | 16.959 | 20.935 | 70.6% | 76.5 | 45.3 | 2271.9 | 748 | `0 / GRACEFUL` |
| **Mean C (FR-CP-008 PGO, `PREP=1`)** | — | **57.92** | **47.25** | **16.860** | **20.773** | **64.6%** | **76.6** | **45.7** | **2319.9** | **757.5** | **2/2 GRACEFUL** |

### 7.3 Root-Cause Findings & Recommendation
1. **Why FR-CP-008 `cp008-soak` (`53.81 FPS`) lagged FR-CP-006 `ovn-soak` (`57.42 FPS`) [Confirmed]:** `cp008-soak` ran **DLAA (`1920x800 native` DLSS preset K)** due to the wrong env var (`ORDER1886_TSR_PROVIDER=off` instead of `ORDER1886_UPSCALER=off`), while `ovn-soak` ran **Upscaler OFF**. In addition, 5-minute bin analysis of `cp008-soak` showed a decay from `56.98` (0–5 min) -> `54.10` (5–10 min) -> `53.08–52.79 FPS` (10–30 min) with `+1,363` extra CPU-seconds (`+15.6%` CPU from `ps4:DrawPrep0` + `ps4:DrawScan`) and `78.7 °C` GPU temp (vs flat `57.14–57.55 FPS` at `72.6 °C` in `ovn-soak`). Thermal/power throttling under sustained extra worker CPU load remains a **hypothesis** (not isolated from DLAA/ambient temperature without a matched Upscaler-OFF soak).
2. **Why `B` (`57.41 FPS`) trailed `A` (`58.11 FPS`, `-1.20%`) under Upscaler OFF [Engineering Inference]:** FR-CP-008's PGO profile (`e6ae2387`) was trained with `PREP_WORKERS=1` and inadvertently DLAA ON, biasing profile weights away from the native Upscaler-OFF `PREP=0` Stage A/B path.
3. **`PREP_WORKERS=1` (`C` vs `B`) fails the `≥3%` PGO acceptance threshold [Confirmed]:** `+0.89%` avg FPS (`-0.25%` p50), still behind `A` (`57.92` vs `58.11 FPS`, `64.6%` vs `62.3%` frames `> 16.67 ms`), with `+11.2%` higher CPU usage (`757.5 s` vs `681.5 s`) and wider run-to-run spread (`1.88` vs `0.13 FPS`).
4. **Recommended Configuration:**
   - **Best verified binary today:** **A (`FR-CP-006 PGO`, `7598ad89`, `PREP_WORKERS=0`)**.
   - **Source preservation:** Keep the **P1-5 immutable SRT walker safety fix (`0829676c`)** (zero runtime cost when `PREP=0`, fixes real cross-modifying-code hazard for default-ON Look-Ahead L2).
   - **Default policy:** Keep `ORDER1886_PREP_WORKERS=0` (OFF by default; do not enable in release/owner packages). Any future PGO build on `0829676c` (only after owner GO) should be trained cleanly with verified `ORDER1886_UPSCALER=off` and `ORDER1886_PREP_WORKERS=0`.

### 7.4 Permanent Benchmark Configuration-Verification Rule
Every future benchmark run MUST verify directly from `runtime-stdout.log` (never inferred from env vars or `.ini`):
1. `Upscaler: off; presenting with FSR 1` and **`0` DLSS dispatch lines** (using `ORDER1886_UPSCALER=off`, NOT `ORDER1886_TSR_PROVIDER`).
2. `Render size:` and output resolution match intended dimensions.
3. `VideoOut: vblank 480 Hz, frame limit 0 FPS` (requires `ORDER1886_SETTINGS_MENU=0, ORDER1886_FPS_LIMIT=0, ORDER1886_VBLANK_HZ=480`; with `ORDER1886_SETTINGS_MENU=1`, `fps_limit=0` clamps to `min(refresh, 120)`).
4. `VideoOut: native frame pacing off, native thread sync on` (using `ORDER1886_NATIVE_FRAME_PACING=0`, NOT `ORDER1886_FRAME_PACING`, plus `ORDER1886_WAKE=1`).
5. `Swapchain: VSync off (Mailbox)`.
6. `GPU: draw preparation workers:` matches the intended leg count.
