# FORGE-CP-001 and CP-002: function profile and profile-guided build

2026-12-28. Code: branch `research/forge-cp002-pgo` (`12fdbdff`, `8f32b950`, `20096835`) from tag `v0.2.86`. Local only: nothing pushed,
merged, tagged or released. One laptop (RTX 5050 Laptop, i5-13450HX), Native Thread Sync on, 1920 render width.

## Verdict

**The profile-guided build (PGO) passes the 3% rule: frame time -8.4% in the benchmark street.** It stays **off by default**. It is not ready for a
release: see "Before a release". It was built and measured on v0.2.86, not on the TSR candidate.

## Stage 2: speed

8 alternating pairs of 45 s, same source, LTO on in both; the build commands differ only in the profile.

| Scene | Plain | PGO | Frame time, mean [95%] | 1% low |
|---|---|---|---|---|
| Street, standing (the test) | 51.85 FPS | 56.59 FPS | **-8.36% [-9.46, -7.25]** | +8.8% |
| Council hall (also a training scene: supporting only) | 71.63 FPS | 76.84 FPS | -6.78% [-7.50, -6.06] | +8.9% |

- All 8 street pairs favour PGO (-6.0% to -10.5%). All 16 end pictures show the street.
- The GPU clock was 5.8% higher with PGO. Unlikely to be the cause: plain runs at about 2,310 and 2,530 MHz had the same FPS.
- Training: about 10 minutes of automated play in the prologue, Chapter I and Chapter II. Not the street.
- A first comparison ran in the Council hall by mistake: training had moved the test copy's save. Each leg now starts from the street save.
- Not measured: Linux, AMD, Thread Sync off, a second scene that was not in the training.

## Stage 2: checks

| Check | Result |
|---|---|
| Native, `build.sh --test` with the profile | 77 of 77 |
| Python | 826 run, the same 4 known failures |
| Vulkan validation, street, 20 s | layer on, 0 errors |
| Pictures, plain and PGO | no visible difference in two scenes (by eye: the characters move) |
| F1, F7 to F10; F1 setting kept over a restart | work |
| 8 hardware threads | runs, normal exit; Thread Sync turns itself off as designed |
| 30 minutes moving | no freeze, normal exit, longest frame 46 ms |
| Independent AI review | approved with notes, before the last build fix and this report |

The tests ran on a rebuild whose code is identical to the measured program (4 timestamp bytes differ).

**Black pictures, explained.** 2 of 28 pictures of the 30-minute session were black. It is the game's death screen: unlimited health was off for
the first 190 s. Plain build with it off: black for 6 to 8 s after each death (31 of 102 pictures). With it on: plain 0 of 335, PGO 0 of 338.

## Stage 1: where the time goes (plain build, LTO on, street, one 60 s sample)

| Thread | Waiting | ms of frame per ms added | Work to remove for 3% |
|---|---|---|---|
| A, decodes GPU commands | 13% | 0.32 +- 0.06 | about 1.8 ms |
| B, prepares draws | 18% | 0.37 +- 0.06 | about 1.6 ms |

The shares come from delays injected into the CP-022 program (two runs each), so savings may not mirror them. B is not 95-98% busy as
CP-005 said: that count includes polling.

| Cost (share of its thread, with callees) | Share |
|---|---|
| B: texture binding | 34.7% |
| B: buffer binding | 15.5% |
| B: image barriers | 10.5% |
| B: descriptor binding, of which set allocation 4.6 | 10.1% |
| A: PostDraw, packing each draw for B, of which constant copies 21.7 | 36.3% |
| A: shader variant keys (StageSpecialization) | 13.3% |
| A: **SearchBinaryInfo**, scans shader code for its marker on every lookup | 11.4% |
| A: PostDraw's own code, mostly a bit scan that libc++ does one bit at a time | 5.7% |

- Stage 3 candidate: a cache for SearchBinaryInfo. Ceiling 11.4% x 0.32 = about 3.6% of the frame, before the cost of the cache and its validity
  check. **PGO may already have taken part of it: profile the PGO build first.** The bit scan is worth at most about 1.4%.
- Sampler: 69.5 / 30.5 on a known 70 / 30 program. Earlier three-run check: two waiting-like entries differed by more than the planned 2 points
  (4.2 and 2.7). The last sampled run was 8% slower than the plain mean, over the planned 5%; three earlier ones showed no cost.

## Defects found

- **`build.sh` reported LTO as on when it was off** (one test program always has `-flto`). Fixed in `8f32b950`, FORGE branch only.
- **Owner kit B (`v0.2.86-tsr-preview.6`) was built without LTO** because of it. Kit A and preview.5 are not affected as far as their builds
  show. In one run each at the Council hall the no-LTO program was not measurably slower (70.9 against 71.3 FPS).

## Before a release

1. Put PGO, LTO and the profile's hash in `runtime-build.json`; keep a versioned profile. `pgo/` is git-ignored, so the build cannot be repeated from
   the revision alone.
2. Detect a stale profile: the out-of-date warnings are silenced, and a new profile does not trigger a rebuild (use a clean `out/gpu`).
3. Decide on CI: `order1886-verify-lto.sh` rejects any profile flag, and the Windows workflow does not check for one.
4. Linux needs its own profile and qualification. A Linux Clang `use` build now needs `order1886.profdata`; GCC is unchanged.

## Use

`ORDER1886_PGO=generate|use|off` with `build.sh` on Windows. Play the `generate` build, then
`llvm-profdata merge -o pgo/order1886.profdata pgo/*.profraw`, delete `out/gpu`, build with `use`.

Evidence: `C:\Projects\order1886-forge-evidence`. Profile SHA-256 `7ed9a8449cc5794622e53fd36cb3b71eff2079290d55d1a7b13b67a88689d22b`.
Programs: plain `6c1eb4f7ae05355e`, PGO `d07f9e048bcca408`.
