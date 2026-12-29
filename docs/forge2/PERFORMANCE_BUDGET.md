# FR-CP-002 — Performance Budget & Critical-Path Model

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Date:** 2026-12-28  
**Base:** `research/forge2-renderer` (post-FR-CP-001)

---

## 1. Anchor Baselines & Evidence Boundaries

> **Important methodological note:** The full-frame timeline (CP-021) predates Native Thread Sync, PGO, and TSR. The function profiles (FORGE-CP-001 and Stage 3 gate) were measured on the **street scene**, not on `BENCH-CH06-S01-OTH`. No controlled timeline exists yet for `BENCH-CH06-S01-OTH`. All OTH numbers below are explicitly separated into **[M] measured (street)**, **[O] owner observation (OTH)**, and **[H] modeled estimate**.

### Reference Targets
- **44 FPS** = `22.73 ms/frame` (owner OTH DLSS Ultra Performance screenshot **[O]**)
- **49 FPS** = `20.41 ms/frame` (owner OTH DLSS OFF screenshot **[O]**)
- **56.6 FPS** = `17.67 ms/frame` (street PGO + NTS baseline, FORGE-CP-002 **[M]**)
- **60 FPS** = `16.67 ms/frame` (**requires recovering `6.06 ms` from 44 FPS, or `3.74 ms` from 49 FPS**)

### Measured Thread Sensitivity (Street, NTS ON, FORGE-CP-001 [M])
- **Stage A sensitivity ($s_A$):** `0.32 ± 0.06` ms of frame time per ms of Stage A work.
- **Stage B sensitivity ($s_B$):** `0.37 ± 0.06` ms of frame time per ms of Stage B work.
- **Why $s_A + s_B \approx 0.69 < 1.0$:** Stage A and Stage B overlap ~80% of the frame, plus non-A/B critical-path components (submission/host-copy sync, GPU tail or guest pacing, `DrainDrawPipe` serialization). **Never add raw Stage A + Stage B savings directly as frame-time savings.**
- **Coupled Amdahl effect:** When *both* Stage A and Stage B are reduced by fractions $r_A$ and $r_B$ simultaneously, the coupled critical path shrinks roughly as $\min(r_A, r_B) \cdot T_{\text{overlap}}$ rather than being capped by the slower stage alone — meaning **symmetric reductions on both A and B recover ~1.5–1.8× more frame time than optimizing either stage in isolation**.

---

## 2. Component-by-Component Savings Model (Street & OTH)

Using the PGO build function profile (FORGE Stage 3 gate **[M]**, `preview.7` street, NTS ON):
- **Stage A useful work** ≈ 88% of ~14.5 ms ≈ `12.8 ms/frame` (on a ~17.7 ms street frame; scales proportionally to ~15–16 ms on a ~20.5–22.7 ms OTH frame **[H]**).
- **Stage B useful work** ≈ 78% of ~14.5 ms ≈ `11.3 ms/frame` (street; ~13–15 ms on OTH **[H]**).

| Optimization Component | Target Thread | Targeted Share of Thread [M] | Estimated Thread Reduction [H] | Expected Overhead / Risk |
|---|---|---:|---:|---|
| **1. `SearchBinaryInfo` Stage-A offset cache (O(1) header check)** | Stage A | 14.2% | **-11% to -13% of A** | ~1% hash + O(1) header validation (zero stale risk) |
| **2. Word-bitmask `RegDirty` (Windows/libc++) + skip `HashRegisterPacket`** | Stage A | 5.7% + ~2–3% | **-5% to -7% of A** (Windows); **-2% to -3%** (Linux) | Zero overhead |
| **3. `CollectRingBindings` constant dedup & `ClampRangeSize`/ring stream** | Stage A | 21.1% (`CollectRingBindings`) | **-2% to -5% of A** | Note: `IsRegionGpuModified` is already unlocked; real savings depend on constant reuse rate (measure in Phase 2) |
| **4. Dirty-group incremental `GraphicsPipelineKey`** | Stage A | 10.7% (`StageSpecialization`) | **-4% to -6% of A** | Dirty-group mask maintenance |
| **Total Stage A Useful Work Reduction** | **Stage A** | **~54% touched** | **-22% to -31% of A** | — |
| **5. Revive `TextureSetMemo` (`BindTexturesFromSet`, inline on Stage B)** | Stage B | 31.0% (texture binding) | **-7% to -12% of B** (net after inline sharp-fetch + hashing ~7%, reusing sharps on miss) | Prior +5.6% FPS had workers offloading sharp fetch; inline pays that cost on B |
| **6. Vulkan 1.1 `VkDescriptorUpdateTemplate`** | Stage B | 10.0% (descriptor binding) | **-2% to -4% of B** | Eliminates `WriteDescriptorSet` marshaling & `RecordData` pointer patching |
| **7. TSR HUD replay optimization (TSR active only)** | Stage B + GPU | Unknown [U] (suspected ~1.5–2.5 ms in OTH [H]) | **-5% to -10% of B (TSR ON)** | Zero impact when TSR OFF; requires Phase 0 confirmation |
| **8. Optional post-capture batch prep (12–16T only)** | Stage A -> B | Vertex input + T# hashing (~7% of B) | **-3% to -6% of B** (net after batch handoff) | Sync/cache cost; gate on ≥3% A/B |
| **Total Stage B Useful Work Reduction** | **Stage B** | **~41%+ touched** | **-12% to -22% of B** (non-TSR) / **-17% to -30%** (TSR) | — |

---

## 3. Scenario Projections (No 60 FPS Promise — Recalibrated After Independent AI Review)

Applying conservative coupled-pipeline scaling (accounting for ~20–25% non-reducible frame overhead from guest CPU, `vkQueueSubmit`, `WaitHostCopies`, and GPU tail):

| Scenario | Stage A Cut | Stage B Cut | Projected Frame-Time Reduction | From 20.5 ms (49 FPS, OTH DLSS OFF [O]) | From 22.7 ms (44 FPS, OTH DLSS UP [O]) | From 17.7 ms (56.6 FPS, Street PGO [M]) |
|---|---:|---:|---:|---|---|---|
| **Conservative** | -18% | -10% | **-7% to -10%** | 18.5–19.1 ms (~52–54 FPS) | 20.4–21.1 ms (~47–49 FPS) | 15.9–16.5 ms (~61–63 FPS) |
| **Expected** | -25% | -16% | **-10% to -15%** | 17.4–18.5 ms (~54–57 FPS) | 19.3–20.4 ms (~49–52 FPS) | 15.0–15.9 ms (~63–67 FPS) |
| **Optimistic** *(only if OTH DLSS UP penalty is TSR HUD replay + Phase 4 clears bar)* | -31% | -26% (+TSR fix) | **-17% to -22%** | 16.0–17.0 ms (~59–63 FPS) | 17.7–18.8 ms (~53–56 FPS) | 13.8–14.7 ms (~68–72 FPS) |

### Honest Assessment of the 60 FPS (6.06 ms) Target
- **Can we guarantee 60 FPS from 44 FPS in "Oh, The Humanity!"?** **No.** Recovering 6.06 ms (-26.7%) exceeds even the recalibrated **optimistic** scenario (-17% to -22% -> ~53–56 FPS from 44 FPS, or ~59–63 FPS from 49 FPS) unless Phase 0 reveals a larger TSR replay or drain stall specific to OTH.
- **Is the architecture clearly worth building?** **Yes — CONDITIONAL GO.** Even the **conservative** scenario (-7% to -10%) clears the owner's 3% acceptance bar by **2.3× to 3.3×**, and Phase 1 alone (Stage-A `BinaryInfo` offset cache + word-mask `RegDirty` + revived `TextureSetMemo`) is small, low-risk, and expected to clear 3% on its own.
- **Required gate before Phase 1 code:** Run the single 4-leg `BENCH-CH06-S01-OTH` diagnostic pair (`BENCHMARK_OH_THE_HUMANITY.md §5`) to measure actual Stage A / Stage B / GPU / TSR times in OTH.
