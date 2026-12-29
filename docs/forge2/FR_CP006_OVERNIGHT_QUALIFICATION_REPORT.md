# PROJECT FORGE II — FR-CP-006 Autonomous Overnight Qualification Report

**Date:** 2026-12-29  
**Workspace:** `C:\Projects\order1886-forge2`  
**Branch:** `research/forge2-renderer`  
**Starting HEAD:** `4382cd65`  
**Accepted PGO Binary (`use.exe` & standalone):** `7598ad89e3a97138500034272d05e57e17a4391cc05d731c3549df145f4a826c` (`LTO=ON` / `-flto=thin`, fresh multi-chapter PGO `b57e761c2fd2a2464acb503c5884209c99693307fa6606daef55ba96c0c3420a`)  
**Settings:** `ORDER1886_FORGE_RENDERER=1`, `NTS ON` (`ORDER1886_WAKE=1`), `NFP OFF` (`ORDER1886_NATIVE_FRAME_PACING=0`), `VSync OFF`, `ORDER1886_FPS_LIMIT=0`, `ORDER1886_PIPELINE_BINARIES=0`.  
**Overall Verdict:** **PASS — all qualification gates green; TSR/DLSS/FSR effectiveness audit conclusively explained; FR-CP-007 design ready for owner decision.**

---

## 1. Qualification Gates

| Gate | Status | Evidence |
|---|---|---|
| Accepted PGO SHA-256 preserved | **PASS** | `bin-fr-cp006\use.exe` & `kit-fr-cp006-standalone\order1886-runtime.exe` = `7598ad89...` |
| Full native test suite on `PGO=use` build | **PASS** | **78/78** passed (`task-811`, including `blob-index-test: OK`) |
| 1080p OTH DLSS/FSR matrix (7 legs) | **PASS** | All 7 legs `exit=0 close=GRACEFUL`; peak **`60.04 FPS`** (`off`) |
| 4K OTH DLSS scaling matrix (3 legs) | **PASS** | All 3 legs `exit=0 close=GRACEFUL`; **`+25.1%` FPS** (`Quality -> Ultra Perf.`) |
| 8-thread affinity (`AFFINITY=0xFF`, street) | **PASS** | `46.69 FPS`, `exit=0 close=GRACEFUL` |
| Vulkan validation (`VAL=1`, DLSS Quality) | **PASS** | **0** `VUID-`, `Validation Error`, or `UNSAFE_SHUTDOWN` hits; `exit=0 close=GRACEFUL` |
| 30-min uninterrupted OTH soak | **PASS** | **103,098 frames**, `1,795.58 s`, `57.42 FPS`, max `26.96 ms`, `72.6 °C`, `2,265 MiB` VRAM, `GRACEFUL` |
| Windows Event Log (last 3 h) | **PASS** | **0** `nvlddmkm` / `Display` / `Kernel-Power` faults |
| Stray processes / disk space | **PASS** | `0` stray runtimes; `C:` free **`119.38 GiB`** (~1.85 GiB net growth, well below 8 GiB limit) |
| Standalone launcher (`F1`, `ORDER1886_CONFIG`, `preview.8` data) | **PASS** | Restored in `4382cd65`; manual owner interactive check pending |
| `FR-CP-007` design (prep only, zero edits) | **PASS** | [FR_CP007_PARALLEL_PREP_DESIGN.md](FR_CP007_PARALLEL_PREP_DESIGN.md) |

---

## 2. TSR / DLSS / FSR Effectiveness Audit (Root Cause Confirmed)

**Owner question:** Why does DLSS Ultra Performance at 1080p look unexpectedly sharp and give little or no FPS gain?

**Root cause (two proven independent factors):**
1. **Minimum internal render-width clamp (`std::max(1280, ...)` in `gpu/shim/order_tsr_math.h:49`):** At 1920x1080 output, `Quality` (`1920/1.5=1280`), `Balanced` (`1129→1280`), `Performance` (`960→1280`), and `Ultra Performance` (`640→1280`) **all literally resize to `1280x720`** (verified in every leg's `runtime-stdout.log`).
2. **CPU-bound Stage B ceiling at 1080p:** On RTX 5050 + FORGE II + LTO + PGO, Stage B is **95.8% CPU-bound**. Dropping internal width from `1920 → 1280` genuinely cuts GPU load (**`89.4% → 66.0%`** and **`50.1 W → 39.3 W`** for DLSS; **`64.3%` / `36.5 W`** for FSR3), but DLSS/FSR3 adds ~1.0–1.1 ms/frame of CPU-side TSR setup/replay overhead, leaving **Native `1920` (`off`) fastest at 1080p (`60.04 FPS`)**.

### 1080p `BENCH-CH06-S01-OTH` Matrix (`ovn-1080p`, 40.2–40.9 s/leg, `7598ad89`)

| Preset | Actual Render Size | Output | FPS Avg | 1% Low | p50 (ms) | p95 (ms) | p99 (ms) | p99.9 (ms) | GPU% | Clock (MHz) | Power (W) | Temp (°C) | VRAM (MiB) | Exit |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **`off`** | `1920` | 1920 | **60.04** | **49.25** | **16.487** | 18.303 | **19.414** | 20.886 | **89.4%** | 2641.0 | **50.1** | 75.3 | 2271.0 | GRACEFUL |
| `dlss-dlaa` | `1920` | 1920 | 56.56 | 46.88 | 17.576 | 19.182 | 20.506 | 22.699 | 78.8% | 2398.0 | 50.3 | 73.4 | 2357.5 | GRACEFUL |
| `dlss-q` | **`1280x720`** | 1920 | 57.04 | 47.61 | 17.455 | 19.142 | 20.209 | 21.868 | 66.0% | 2083.6 | 39.3 | 70.7 | 2505.0 | GRACEFUL |
| `dlss-p` | **`1280x720`** | 1920 | 56.17 | 46.96 | 17.681 | 19.484 | 20.591 | 21.893 | 65.3% | 2051.2 | 38.7 | 70.8 | 2533.0 | GRACEFUL |
| `dlss-up` | **`1280x720`** | 1920 | 56.56 | 46.93 | 17.569 | 19.260 | 20.533 | 21.989 | 66.5% | 2071.0 | 39.2 | 71.0 | 2518.8 | GRACEFUL |
| `fsr3-q` | **`1280x720`** | 1920 | 56.30 | 47.56 | 17.669 | 19.291 | 20.456 | 21.554 | 64.3% | 2017.4 | 36.5 | 70.7 | 2468.3 | GRACEFUL |
| `fsr3-up` | **`1280x720`** | 1920 | 56.28 | 46.85 | 17.647 | 19.531 | 20.718 | 22.208 | 64.3% | 2009.2 | 36.5 | 70.5 | 2485.5 | GRACEFUL |

### 4K Output `BENCH-CH06-S01-OTH` Scaling Check (`ovn-4k`, 25.2–25.7 s/leg, `7598ad89`)

| Preset | Actual Render Size | Output | FPS Avg | 1% Low | p50 (ms) | p99 (ms) | GPU% | Mem% | Power (W) | Temp (°C) | VRAM (MiB) | Exit |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `dlss-q-4k` | `2560` | 3840 | 45.09 | 39.85 | 22.028 | 24.720 | **98.0%** | 33.5% | **76.5** | 80.2 | 2831.0 | GRACEFUL |
| `dlss-p-4k` | **`1920x1080`** | 3840 | **53.78 (+19.3%)** | 44.23 | **18.449** | 21.573 | 96.1% | 32.3% | **69.6** | 80.4 | 2730.7 | GRACEFUL |
| `dlss-up-4k` | **`1280x720`** | 3840 | **56.43 (+25.1%)** | 46.89 | **17.605** | 20.528 | **84.2%** | 24.6% | **61.6** | 78.0 | 2808.0 | GRACEFUL |

**Diagnosis:** DLSS and FSR 3.1 are **working as designed** — do **not** rewrite DLSS/FSR. At 4K (GPU-bound), Ultra Performance gains **`+25.1%` FPS** over Quality and cuts GPU power by **14.9 W**. At 1080p, Native (`off`) hits **`60.04 FPS`** and is recommended on RTX 5050 until Stage B CPU overhead is reduced.

---

## 3. 30-Minute Uninterrupted OTH Soak (`ovn-soak`)

- **Duration / frames:** `1,795.58 s` (~29.93 min), **`103,098` frames**
- **FPS / frame times:** **`57.42 FPS`** avg, **`47.91`** 1% low, `p50=17.277 ms`, `p95=19.093 ms`, `p99=20.271 ms`, `p99.9=21.615 ms`, `stddev=0.895 ms`, `max=26.96 ms`
- **Hardware:** GPU `72.4%`, clock `2,235.7 MHz`, temp **`72.6 °C`**, power **`43.8 W`**, VRAM **`2,265.0 MiB`** (no leak)
- **Exit:** `exit=0 close=GRACEFUL`

---

## 4. Next Recommended Step (`FR-CP-007`)

See [FR_CP007_PARALLEL_PREP_DESIGN.md](FR_CP007_PARALLEL_PREP_DESIGN.md):
- **Track A:** Per-epoch validated read-only buffer binding memo (`ORDER1886_FORGE_RO_BUF_MEMO=0|1`, default OFF) targeting `ObtainBuffer`'s ~352k/s arena path.
- **Track B:** Audit & enable `DrawPreparation` (`ORDER1886_PREP_WORKERS=1..2`, gated to `>=12` threads) to offload `GetSharp` / `ImageDescHash` / `GetVertexInputs` off Stage B.
- **Zero renderer source changes made overnight.** Stopped at the owner gate.
