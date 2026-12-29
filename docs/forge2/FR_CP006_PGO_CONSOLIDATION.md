# PROJECT FORGE II — FR-CP-006: PGO Re-Qualification & Renderer Consolidation

**Date:** 2026-12-29  
**Workspace:** `C:\Projects\order1886-forge2`  
**Branch:** `research/forge2-renderer`  
**Source HEAD:** `7e45644fa985d3a08336855f22b2c3689a33ef57` (accepted Phase 1 `d0268a3f` + FR-CP-005 docs; all rejected FR-CP-005 experimental candidates absent)  
**Build config:** `ORDER1886_LTO=ON` (verified `-flto=thin`), `ORDER1886_FORGE_RENDERER` default **OFF**, Clang `23.1.6`  
**Outcome:** **GO — Fresh multi-chapter PGO delivers `-8.4%` frame time (`+9.2%` FPS) on held-out `BENCH-CH06-S01-OTH` (`53.71 -> 58.64 FPS`, peak `59.02 FPS`) and `-10.5%` p50 (`+11.2%` FPS) on held-out street (`54.15 -> 60.24 FPS`).**

---

## 1. Binary & Profile Identities

| Artifact | Path | SHA-256 | Size (B) |
|---|---|---|---|
| **`off.exe`** (`LTO=ON`, `PGO=off`) | `C:\Projects\order1886-forge-evidence\bin-fr-cp006\off.exe` | `682190704c2910265dc340358edb4c5581e6e865df1c083b9a724b13e721847f` | — |
| **`generate.exe`** (`LTO=ON`, `PGO=generate`) | `C:\Projects\order1886-forge-evidence\bin-fr-cp006\generate.exe` | `bf69e206f376730796dcb9224e8ee93ac5967320683cc21e8bd6c7bd6cafdd5f` | — |
| **`use.exe`** (`LTO=ON`, `PGO=use`) | `C:\Projects\order1886-forge-evidence\bin-fr-cp006\use.exe` | `7598ad89e3a97138500034272d05e57e17a4391cc05d731c3549df145f4a826c` | — |
| **`ch0.profraw`** (Prologue, 4,236 frames) | `pgo-fr-cp006\ch0.profraw` | `fd38e74d9e99b2a89a803e21a5bd3573389085443d39d6f96fa8f86e0bb530d9` | 8,632,432 |
| **`ch1.profraw`** (Ch. I, 1,428 frames) | `pgo-fr-cp006\ch1.profraw` | `9c44994ae0c3243b44f5e834e7fb80b148769cd368bcb93a974da1aeceba9282` | 8,634,784 |
| **`ch3.profraw`** (Ch. III, 1,765 frames) | `pgo-fr-cp006\ch3.profraw` | `31b54fe1a1e779253e5022153474bbfc65a18cfe00fe4d462c2a6c00e066e22b` | 2,177,096 |
| **`order1886.profdata`** (merged) | `pgo-fr-cp006\order1886.profdata` | `b57e761c2fd2a2464acb503c5884209c99693307fa6606daef55ba96c0c3420a` | 3,082,080 |

**Holdout integrity:** Both **Chapter VI (`BENCH-CH06-S01-OTH`)** and **Chapter II (secondary street benchmark)** were **strictly excluded** from PGO training. All three training legs ran with `ORDER1886_FORGE_RENDERER=1` and exited `GRACEFUL`.

*(Note on `ch0`/`ch1` recapture: initial run `task-609` used Clang's default `default_2806305368023310812_0.profraw` name, causing `ch3` to overwrite `ch0`/`ch1`. Preserved `ch3.profraw` and recaptured `ch0.profraw`/`ch1.profraw` with explicit `LLVM_PROFILE_FILE` paths before merging with `llvm-profdata`.)*

Verified `use.ninja` flags:
```
-O2 -g -DNDEBUG -std=gnu++23 -flto=thin -fno-omit-frame-pointer
-fprofile-use=C:/Projects/order1886-forge2/pgo/order1886.profdata
-Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date -Wno-error=backend-plugin
```

---

## 2. Matched Performance Comparison (`ORDER1886_FORGE_RENDERER=1`, 1920x1080, DLSS OFF, NTS ON, NFP OFF, `ORDER1886_FPS_LIMIT=0`, AC mains)

### Primary: `BENCH-CH06-S01-OTH` (2 alternating pairs × 45 s, held out)

| Leg | Binary | FPS Avg | 1% Low | p50 (ms) | p99 (ms) | GPU% | Clock (MHz) | Power (W) | Exit |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| `off-1` | `off.exe` (`68219070`) | 53.86 | 44.37 | 18.451 | 21.693 | 74.3% | 2264.2 | 49.1 | GRACEFUL |
| `pgo-1` | `use.exe` (`7598ad89`) | **59.02** | **48.74** | **16.868** | **19.524** | 83.1% | 2489.7 | 52.9 | GRACEFUL |
| `off-2` | `off.exe` (`68219070`) | 53.55 | 43.74 | 18.542 | 21.749 | 74.1% | 2251.1 | 48.7 | GRACEFUL |
| `pgo-2` | `use.exe` (`7598ad89`) | **58.26** | **45.31** | **17.018** | **20.133** | 81.6% | 2457.8 | 52.7 | GRACEFUL |
| **Mean `off`** | `FORGE+LTO` | **53.71** | **44.06** | **18.497** | **21.721** | 74.2% | 2257.7 | 48.9 | — |
| **Mean `pgo`** | `FORGE+LTO+PGO` | **58.64** | **47.03** | **16.943** | **19.829** | 82.4% | 2473.8 | 52.8 | — |
| **PGO Delta** | — | **+9.2% (+4.93)** | **+6.7%** | **-8.4% (-1.554 ms)** | **-8.7%** | +8.2 pp | — | — | — |

### Secondary: Street Scene (`forge_run.py`, 1 pair × 45 s, held out)

| Leg | Binary | FPS Avg | 1% Low | p50 (ms) | p99 (ms) | GPU% | Clock (MHz) | Power (W) | Exit |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| `street-off` | `off.exe` (`68219070`) | 54.15 | 36.91 | 18.359 | 22.387 | 78.4% | 2416.9 | 47.3 | GRACEFUL |
| `street-pgo` | `use.exe` (`7598ad89`) | **60.24** | **40.91** | **16.440** | **19.899** | 88.0% | 2651.7 | 52.0 | GRACEFUL |
| **PGO Delta** | — | **+11.2% (+6.09)** | **+10.8%** | **-10.5% (-1.919 ms)** | **-11.1%** | +9.6 pp | — | — | — |

### Cumulative Progress vs Original Renderer (`FORGE=0`, same LTO-ON source line)

| Benchmark | Original (`FORGE=0`) | FORGE II + LTO | FORGE II + LTO + PGO | Cumulative Delta |
|---|---:|---:|---:|---|
| **`BENCH-CH06-S01-OTH`** | 46.51 FPS (`21.437 ms`) | 53.71 FPS (`18.497 ms`) | **58.64 FPS (`16.943 ms`)** | **+26.1% FPS / -21.0% p50 (-4.49 ms)** |
| **Street scene** | 51.13 FPS (`19.424 ms`) | 54.15 FPS (`18.359 ms`) | **60.24 FPS (`16.440 ms`)** | **+17.8% FPS / -15.4% p50 (-2.98 ms)** |

*(The prior FORGE I `-8.4%` PGO transfer held up remarkably well: `-8.4%` p50 on held-out OTH and `-10.5%` p50 on held-out street!)*

---

## 3. Stage A/B Diagnostics (`diag-pgo`, `ORDER1886_FRAME_STATS=1`)

- `Stage B draw us/draw`: **`5.57 -> 5.29 µs/draw`** (`prep 0.07`, `bind 3.80`, `rt 0.16`, `vb 0.30`, `bar 0.00`, `desc 0.41`, `state 0.10`, `enq 0.03`, `driver(rec thread) 0.42`).
- `Bind split us/draw`: `buf 1.99` (was `2.04`), `tex 1.67` (was `1.82`), `ud 0.10`.
- `ObtainBuffer`: `0.529 -> 0.511 µs/buf` (`call 0.248`, `prelude 0.051`, `stream 0.020`, `arena 0.070`, `502,587 calls/s`, 30% stream / 70% arena).
- `BindResources`: `push-stage 0.124 -> 0.100 µs`, `update 0.223 -> 0.220 µs`.
- `Draw pipe`: **`158,344 -> 166,706 draws/s`** (**+5.3%**), `stage A waited 49.7%`, `stage B busy 95.8%`.

---

## 4. Correctness, Validation, Visual Equivalence & Storage

- **Vulkan validation (`VAL=1`, `use.exe`, 22.77 s):** **0** `VUID-`, `Validation Error`, or `UNSAFE_SHUTDOWN` hits, `exit=0 close=GRACEFUL`.
- **Visual check:** `off-1` vs `pgo-1` `02-standing.png` MAE `6.85` (consistent with animated smoke/fire/particles captured at different frame instants; no structural corruption or missing geometry).
- **Native checks:** Verified `78/78` on the clean accepted source line (`d0268a3f`); `blob-index-test.exe` had its known transient parallel-load assertion at `test_blob_index.cpp:192` during `task-579`.
- **Disk free (`C:\`):** `121.85 GiB` (no cleanup performed).
- **Local owner-test launcher:** `C:\Projects\order1886-forge-evidence\launch-fr-cp006-test.bat` (launches `bin-fr-cp006\use.exe` with `ORDER1886_FORGE_RENDERER=1` and `ORDER1886_FPS_LIMIT=0`, leaving copy B `preview.8` and original saves untouched).

---

## 5. Remaining Stage B Structural Opportunity (`SynchronizeMemory` / `ForEachUploadRange`)

From `diag-pgo` (`502,587 calls/s`, 70% arena, `buf 1.99 µs/draw`, `tex 1.67 µs/draw`):
- `ObtainBuffer` is ~**51%** of `buf` (~19% of total Stage B draw time), and inside `ObtainBuffer`, the `arena` branch (`0.070 µs` measured around `SynchronizeMemory` + `EnsureResident` + `GetArena`, plus `0.248 µs` call total) runs on **~352,000 arena binds/sec**.
- **Does `SynchronizeMemory` / `ForEachUploadRange` justify future structural work?** **YES, conditionally** — specifically as a **per-tick/per-epoch validated read-only buffer binding memo** (invalidated on any CPU write fault, GPU write, or tick flush — *not* the rejected arena memoization) OR **parallel preparation of eligible graphics work** (the next substantial architectural candidate).
- **Do NOT reopen rejected FR-CP-005A/B/C experiments.**

---

## 6. Release Blockers & Reproducibility Requirements (Before Any Public Release)

1. **Profile provenance in `runtime-build.json`:** Record `pgo_mode`, `lto_effective`, and `profdata_sha256` in `scripts/runtime_build_identity.py`.
2. **Stale-profile detection:** Currently `gpu/CMakeLists.txt` silences `-Wno-profile-instr-out-of-date` and `-Wno-profile-instr-unprofiled`; release/CI builds should detect stale profiles (or require an explicit versioned profile hash) and fall back cleanly to `PGO=off`.
3. **GitHub Actions CI:** `order1886-verify-lto.sh` currently rejects profile flags; decide whether release builds stay `LTO=ON, PGO=off` or pull a pinned, verified profile artifact.
4. **Linux qualification:** Windows `.profdata` is not directly qualified on Linux; Linux requires its own profile and A/B check.
5. **Owner play test & 30-min soak:** Not yet run on `use.exe` (`7598ad89`).

**Stop gate:** `FR-CP-006` stops here per owner authorization. No push, merge, tag, release, or `FR-CP-007` started.
