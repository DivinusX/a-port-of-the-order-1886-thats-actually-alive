# BENCH-CH06-S01-OTH — Primary Stationary Benchmark Specification

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Benchmark ID:** `BENCH-CH06-S01-OTH`  
**Scene:** Chapter VI (*In the Darkest Hour*) — Scene 01 (*Oh, The Humanity...*)  
**Status:** DESIGN ONLY — **NOT EXECUTED** (launches forbidden during FR-CP-001 / FR-CP-002)  
**Date:** 2026-12-28

---

## 1. Purpose & Relation to Existing Benchmarks

- **Primary FORGE II benchmark:** `BENCH-CH06-S01-OTH` replaces the earlier Chapter I/II street spot as the primary stationary performance benchmark for renderer modernization.
- **Secondary regression reference:** The existing street benchmark (`forge_run.py` / `tsr_run.py` street save) is **retained** as a secondary cross-scene regression check.
- **PGO generalization holdout rule (mandatory):** `BENCH-CH06-S01-OTH` **must never be included in PGO training datasets** when evaluating PGO or renderer generalization.

---

## 2. Owner Observations vs. Missing Evidence

### Recorded Owner Observations [O] (NOT Controlled Averages)
Hardware: Intel Core i5-13450HX (16 logical threads), NVIDIA RTX 5050 Laptop GPU, Windows 11, 1920×1080 output, Native Thread Sync ON, `v0.2.86-tsr-preview.8`.

| Mode | Observed FPS | Observed Frame Time | GPU Util | CPU Util | Notes |
|---|---:|---:|---:|---:|---|
| **DLSS OFF** | 49 FPS | 20.5 ms | 43% | 42% | Single screenshot |
| **DLSS Ultra Performance** | 44 FPS (≈46 sustained) | 22.9 ms | 32% | 36% | Single screenshot + owner visual ceiling |

### Verification of the 700 s `preview.8` Boot Log (`20261229T041754.649285Z-boot.log`) [M]
- **Confirmed in log:** 700 s session, 1920×1080 output, Native Thread Sync ON, Native Frame Pacing OFF, 60 FPS cap, live switch from DLSS native (`1920x800`, 16,200 frames) to DLSS super resolution (`1280x533 -> 1920x800`, 12,600 frames), clean user window close (`exit 0`, zero `still busy after 2 s` warning).
- **Thread CPU totals (whole session):** Stage A `81.3%`, Stage B `80.9%`, `ps4:VkRecorder` `67.3%`, `main` `31.8%`, 4× `Task Kernel` `30.4–31.5%`.
- **Missing evidence [U]:** The boot log does **not** log chapter/scene names or per-second frame times. Therefore, `BENCH-CH06-S01-OTH` **cannot** yet be classified as strictly CPU-bound, GPU-bound, or TSR-replay-bound until the first controlled timeline run is authorized.

---

## 3. Scene Entry & Stationary Setup Protocol

At checkpoint load of Chapter VI, Scene 01 (*Oh, The Humanity...*):
1. Galahad starts on the ground with an interactive **Triangle** recovery prompt.
2. Once the recovery sequence completes and Galahad stands up, the **default camera** already faces the demanding burning wreckage, geometry, smoke, fire, and particle environment.
3. **No character movement**, **no camera movement**, and **no `unlimited-health` cheat** are required after standing.

---

## 4. Automated Harness Contract (For Future Authorized Runs)

### 4.1 Immutable State & Isolation
- Maintain a **read-only master save snapshot** of the exact Chapter VI Scene 01 start checkpoint (outside Git, e.g., `C:\Projects\order1886-forge-evidence\saves\ch06-s01-oth-master\`, SHA-256 verified before every run). Never touch the owner's `savedata` or installed copy B.
- Each run leg copies the master save into a fresh per-leg temporary user directory, with isolated shader/pipeline caches (or explicitly pre-warmed read-only seed cache copied per leg, documented in the run manifest).

### 4.2 Deterministic Sequence & Prompt Verification
1. **Pre-flight checks (abort if failed):**
   - Verify **mains power** (AC online; reject battery runs).
   - Verify runtime binary SHA-256 and `runtime-build.json` (LTO/PGO/commit).
   - Verify effective `runtime.ini` / `graphics.ini` settings: output `1920x1080`, `native_thread_sync=1`, `native_frame_pacing=0`, `frame_limit=0` (uncapped for CPU ceiling measurement, or explicitly logged if testing 60 FPS cap), `async_shaders=1`, `vsync=off`.
   - Confirm window handle `HWND != 0` and `Responding == True`.
2. **Interaction prompt detection & recovery:**
   - Do **not** blindly sleep and mash Triangle. Poll frame/log/pixel-region evidence (or verified prompt glyph/ROI detector on the Triangle prompt region) to confirm the recovery prompt is active before sending the Triangle input.
   - Verify recovery completion: confirm the prompt clears and the post-standing stationary scene is reached (verified by frame capture + steady draw-count/pass signature).
   - **Zero synthetic movement/camera inputs** after Galahad stands up.
3. **Measurement window:**
   - **Discard first run after system rest** (thermal/boost cold-start bias established in `AGY_MASTER_HANDOFF.md §12`).
   - **Stabilization window:** `10 seconds` stationary after standing (allows shader warmup, particle steady-state, and boost clocks to settle).
   - **Measurement window:** `60 seconds` stationary (`BENCH-CH06-S01-OTH`), recording per-frame times (mean, median, p95, p99, 1% low), Stage A/B/Recorder stats (`ORDER1886_FRAME_STATS` in diagnostic leg only; keep production timing legs clean of stats overhead), and GPU/CPU clocks & power state.
4. **Safe shutdown:**
   - Close via normal window close (`WM_CLOSE`) so `FinishGpu()` executes cleanly. Verify exit code `0`, zero `still busy after 2 s`, and zero `nvlddmkm` events in Windows Event Log. Never use `TerminateProcess` unless hung >30 s (and mark run invalid).

### 4.3 Invalid-Run Rejection Criteria
Automatically reject and flag a leg as **INVALID** if any of the following occur:
- Battery power detected or thermal throttling / power-plan drift.
- Startup crash (known ~1-in-13 pre-existing issue — log and retry).
- Triangle recovery prompt not detected or Galahad did not reach standing view (verified via start/end reference frames).
- Unintended shader compilation stutter during the 60 s measurement window (`>0` new pipelines compiled during measurement).
- Death screen / black frame / unintended checkpoint advance.
- Non-zero exit code, `FinishGpu` 2 s timeout, or `nvlddmkm` driver warning/error.
- Effective settings mismatch in boot log.

---

## 5. Minimal First Diagnostic Experiment (When Authorized)

Before writing any FORGE II renderer code, run **one** focused diagnostic pair on `BENCH-CH06-S01-OTH` (4 alternating legs × 60 s: `DLSS OFF` vs `DLSS Ultra Performance`, mains power, NTS on, `preview.8` binary):
1. **Confirms** whether the 49 vs 44–46 FPS delta is reproducible under identical camera/checkpoint conditions.
2. **Quantifies** Stage A vs Stage B vs Recorder vs GPU busy time in OTH (resolving whether OTH is Stage A/B CPU-bound and whether `OrderTsr::AfterDraw` HUD replay accounts for the DLSS UP penalty).
3. **Establishes** the verified `BENCH-CH06-S01-OTH` baseline for all future FORGE II prototypes (acceptance bar: **≥3% lower frame time**, 95% CI clear of 0, pixel-identical output).
