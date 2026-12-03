# Issue #91: stutter and frame drops (shader-cache replay of SRT-fallback variants)

## Production integration: policy A, released v0.2.68

This section supersedes the historical release-choice discussion below. The owner selected
policy A: ship the host-copy correction with SRT-fallback replay still opt-in. Stable/Latest
[v0.2.68](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.68)
was published on 3 December 2026 from `4ed5fadf880d5ac919fd88f2ccb1143be790213f` after the official
two-platform packaging, native updater and uploaded-draft integrity gates passed. No PR, preview
or candidate was opened. Issue #91 remains open. Exact publication evidence and reporter follow-up
are in the [release verification record](2026-12-03-v0.2.68-release.md).

### Baseline and recovery

Git identifiers in the handoff were verified. Before this integration, the latest published stable
checked via GitHub was v0.2.67, tag `0324783`, with release bookkeeping at `1c553d3` on
`origin/release/v0.2.67`. Production source is isolated on `release/v0.2.68`, based on
`1c553d3`, not on the repository's divergent main-page/documentation branch.

The original histories remain: `fix/issue-91-rendering-performance` (policy B), including
`4c11086`, `afe3ef0`, `3e0a99f`, and `fix/issue-91-host-copy-only` at `a8dd88e` (preceded by
`a22ebd2`, `90111ad`). Production integration `4c02a43` includes both publication directions
and the committed breadcrumbs diagnostic, but not the default-on replay commit `a051fad`.
`dc07172` prepares productVersion 0.2.68; `2f4b9d7` records packaging gates and hardware procedure.
Issue #77's separate-update-folder commits are not in the published baseline and were not merged.
Experimental multiplayer, player installations, saves, and other development worktrees are untouched.

### Mirror-case resolution

The old diagnostic's lack of overlap was not a source guarantee. With pipelined dispatch off,
`DispatchDirect` drains B, binds on A, and `SmallGuestCopy` can queue an A-local batch when
recording directly. A later `Commit` formerly handed ownership to B without publishing it.
B can submit inside a packet through `Scheduler::Wait` (unsubmitted tick) or cache `Finish`.
Its `WaitHostCopies` cannot run A's local batch.

The saved diagnostic under this configuration observed 406,226 handoffs with unpublished A
copies (qteMdA); that particular run had no B submission. Default runs observed B submissions
but no unpublished A copies. The overlap is a reachable ownership path, not an observed second
GPU timeout. `DrawPipe::Commit` now calls `FlushBatch` before the release of `published`.
Together with the existing `Run` publication before the release of `consumed`, this makes
earlier copies visible to either thread's existing pool wait before submission. It adds only
publication, no wait or lock spanning threads, so it cannot create an A-drains/B-waits-for-A cycle.
Stage A must drain before taking cache ownership back; later A copies are not dependencies of a
packet already running on B. Reentrant submissions use the same existing host-copy wait.
An independent source review found no patch-introduced defect in this chain.

Development commits: `2e2af5a` (correction/test), `539650c` (source review). Neither rewrites or
removes policy B or its measured performance evidence.

Regression: original B-to-A negative control remains 50/50 FAIL before the original fix and
200/200 PASS after it. The new test also queues known stale staging on A, commits a real pipe
packet whose B handler performs `Ps4Copy::WaitAsync` and snapshots simulated GPU consumption,
then drains without first running A's wait. The pre-mirror-fix header fails 50/50; the
bidirectional implementation passes both cases 200/200. The actual policy-A build also passes.
No sleeps or timing assumptions. Vulkan's entry point itself remains source-reviewed rather
than executed by this unit test. Inputs/results: `regression-test/mirror-*` in the evidence dir.

### Exact policy-A binary and environment

Built from clean `dc071722ee99313c70c495194ae01c9a13b8417c`, staged immutably in
`order1886-issue91-production/out/policy-a`. Subsequent commits are documentation only.

| Item | Identity |
|---|---|
| Runtime SHA256 | `66928af6ba735eef72c973bbc00009fd272f64c4ae15019ff7f6ae50120f030e` |
| libps4gpu SHA256 | `88f605d2f49a33f10cec2c3adb4d64ecab3a076dd042b20b12daeca84b9f8bca` |
| Source-files SHA256 | `c8f0f69d72bfa82784976d9b3a13d53a7f98e0bb1d6398665616527b3ab24aa0` |
| Configuration | Linux, GCC 16.2.1, RelWithDebInfo, LTO on, PGO off |
| Local toolchain flags | `-Wno-changes-meaning` and local dependency library search, as in the prior verified build; no source workaround |
| GPU / driver | RX 9070 XT, RADV Mesa 26.3.1-arch3.5 |
| Runtime environment | kernel 7.3.7-2-cachyos-eac, headless gamescope 3.17.0, 1920x1080, 60 FPS |
| Replay policy | unset or `=0`: off; `=1`: on, confirmed in each run's refusal log |
| Diagnostics | breadcrumbs and ad-hoc traces off; normal asynchronous submissions |

Full provenance: `policy-a/binary-identity.txt`, `runtime-build.json`, per-run `run.json`.
The runtime loads the staged library through `$ORIGIN/gpu`. This is a local native build, not a
portable release package or Windows measurement.

### Policy-A runtime measurements

Predetermined Prologue "Desperate Measures" repetitions, warm qteA seed, 40 s after selection:
10 default-off (qtePA1-10), 5 explicit `=1` (qtePAR1-5), 2 explicit `=0` (qtePA0x1-2).
All 17 reached the final shot and exited 0, with no device loss or runtime error.
No reliability claim beyond this bounded sample. The default and `=0` logs refuse 132
SRT-fallback pipelines; `=1` logs no refusals.

Chapter II "Evidence": two fresh-process runs per policy, copied evA seed, host-present
intervals outside loading, fixed 0-190 s after chapter-select confirmation. Counts are strict,
not the historical `over_33_3` metric with a 10% margin.

| Run | Replay | Translations | Pipelines replayed | p50 ms | p95 ms | p99 ms | Maximum ms | >33.33 ms | >100 ms |
|---|---|---|---|---|---|---|---|---|---|
| evPAoff1 | default/off | 338 | 325/631 | 16.66 | 16.76 | 16.96 | 426.5 | 14 | 5 |
| evPAoff2 | default/off | 338 | 325/631 | 16.67 | 16.74 | 16.88 | 425.8 | 11 | 5 |
| evPAon1 | `=1` | 0 | 631/631 | 16.67 | 16.74 | 16.95 | 32.3 | 0 | 0 |
| evPAon2 | `=1` | 0 | 631/631 | 16.67 | 16.74 | 16.94 | 34.3 | 1 | 0 |

All four exited 0 with no GPU hang or runtime error. The earlier policy-B measurements
(36.2-39.2 ms maxima versus 442-456 ms, 0 versus 5 frames >100 ms) remain below unchanged;
they have not been relabelled as policy-A results or as RX 6600/Windows/NVIDIA results.

### Policy-A gameplay and F1 smoke

Arson gameplay ran for about 90 s after selection with FSR 4 disabled and enabled (arsPAoff,
arsPAon), both exit 0, no device loss or runtime error. The logs confirm FSR 1 presentation
without the resolve replacement in the first, and actual FSR 4 v07 INT8/DOT4 reconstruction in
the second. Sampled geometry, shading and Directive panel showed no new corruption. Prologue
shots show the Turning Point panel, in-world reticle and subtitles. These are focused samples,
not a claim to have reproduced or fixed the reporter's persistent Triangle.

The policy-A F1 session (f1PA) used the production backend, a copied save and its own state.
XTest sent real keys to headless gamescope's private Xwayland; `gamescopectl screenshot`
captured the actual composited UI:

- F1 opens in the title and gameplay; Graphics options and Mods tab are present.
- F1 and Escape close it. The FPS counter option and F9 hide/show the performance card.
- Pad Options while the menu is open does not reach the game; after closing, Options opens the
  guest pause menu and Circle resumes. Gameplay input is restored.
- The FPS counter was changed from On to Off while the menu remained open, then the runtime was
  terminated through its normal signal handler without closing F1. It exited 0 and serialized
  `show_fps=0`. The independent launcher-worker import test, with the normal pre-existing
  settings.json precondition, adopted that actual runtime file, persisted False and generated
  `show_fps=0` for the next launch. The launcher GUI itself was not exercised.
- A direct restart (f1PADirectRestart) reused the actual saved runtime.ini without the probe
  overwriting it. The title had no FPS card, and reopening F1 showed FPS counter Off; exit 0.
  Earlier probe-based restart attempts failed before the runtime launched; their artifacts are
  retained as f1PARestart and are not counted as gameplay passes.

All 23 predetermined scene runs, the F1 session and the direct persistence restart used the
same policy-A binary and completed without a GPU hang. A sample of 25 clean sessions is not an
absolute reliability guarantee. Screenshots, configs, raw logs and metadata:
`policy-a/`, `runs/f1PA*`, `runs/arsPA*`, `runs/qtePA*`; driver scripts include
`f1-policy-a.sh` and `restart_policy_a.py` in the existing evidence directory.

### Integration tests and release gates

The original local production checks passed ten relevant native targets, including both
copy-regression directions and replay policy; 73 relevant Python tests; four receipt/Linux-package
tests; and 12 focused Go updater tests. The Windows updater test binary only cross-compiled at
that stage. Official v0.2.68 CI subsequently executed the shipped v0.2.67 helper and 14 native
Windows updater contracts (60 tests/subtests), without skips, against the actual candidate that
became the published legacy archive. Candidate bytes, player-state preservation and rollback passed.

The known GCC 16 `selective-readbacks-test` error persists. The 55-test scoped Python comparison
reproduces the same seven failures on this production code and the unmodified public baseline;
the baseline has one additional build-artifact-dependent error. No new failure in these scopes.
The earlier full-suite evidence is retained below; no unrelated header/test was changed.
Logs: `policy-a/` in `~/Projects/order1886-issue91-evidence/`.

Official workflow [47196594935](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/47196594935)
built matching clean Windows/Linux packages, ran their portable smoke checks and native Windows
old-helper gate, and generated the genuine two-platform `release-verification.json`. All seven
uploaded assets were checked in a draft before stable publication, then independently downloaded
and verified publicly. The unchanged v0.2.67 updater source discovered and downloaded the real
stable release after publication on Linux. This is not a complete Windows GUI update cycle.
The published Linux runtime/GPU/provider hashes match the CI-preflight binaries that passed
actual F1 and direct-restart checks; the final downloaded package also passed F1/Prologue and
portable smoke, exit 0. Official binaries are not claimed identical to the earlier GCC build.
Native Windows/Adrenalin, RDNA 2 and NVIDIA gameplay remain untested. See the
[publication record](2026-12-03-v0.2.68-release.md),
[target-hardware procedure](ISSUE91_TARGET_HARDWARE.md) and [release notes](../releases/v0.2.68.md).

The persistent centre-screen Triangle, reporter-specific exit 3, RX 6600/Adrenalin performance,
NVIDIA replay compatibility, and campaign-wide stutter remain open. Exit 3 is not exit 23.
The reporter diagnostic request and raw historical measurements are preserved in the evidence dir.

## Historical policy-B investigation and verification

The remainder records the original replay-default-on development branch. Its default policy,
source revisions and earlier release-choice discussion are historical, not policy A's defaults.

Issue: DivinusX/a-port-of-the-order-1886-thats-actually-alive#91 (Akoss0001; RX 6600 8 GB,
1920 wide "Original", FSR 4, 60 FPS, Windows). Base: tag `v0.2.67` (`0324783`). Branch:
`fix/issue-91-rendering-performance`.

**Status: not released.** Replay on by default removes the repeated scene-start hitches. The GPU
hang it exposed at one Prologue scene load (10 of 77 replay-on runs) is root-caused (stale
staging data from an unpublished host-copy batch) and fixed; the exact final binary had 0 hangs
in 40 replay-on and 10 replay-off runs of that scene (see "GPU hangs at a scene load"). Windows,
RDNA 2 and NVIDIA are not tested; see "Production choices".

## What the reporter's media show

13 phone clips and 2 photos of the screen with the AMD Adrenalin overlay (per-clip notes kept
outside the repo with the run data). Two different things:

- **Spikes with the GPU idle.** The worst drops (8 FPS with the GPU at 13%, 11 FPS / 91 ms with
  the GPU at 8%, 31-32 FPS with the GPU at 40-45%) happen at camera cuts, chapter starts and
  ambush starts. The GPU waits on the CPU there: shader translation and pipeline builds, not
  rendering load. VRAM never went above 4.5 of 7 GB.
- **Sustained 42-54 FPS at 87-100% GPU** in some heavy scenes (Westminster barricades, brick
  warehouse fight): the RX 6600 is GPU-bound at these settings. Not addressed by this change.
- The "error popup" (photo 2) is the launcher's "Session failed (exit 3)" line, the #83-class
  guest fault; no log was attached.
- The Triangle prompt fixed at the screen centre (clips v01/v02, Chapter IX "An Uneasy Alliance",
  "The Scourge" / "A Case of Arson") was not reproduced; see below.

## Root cause of the spikes that repeat in every session

Since v0.2.26 `LoadShaderMeta` refuses every stage whose extended-userdata (SRT) flattening fell
back to the page table (`srt_offset_fallback`). Issue #79 measured the effect (45-65% of a store
refused) and added `ORDER1886_REPLAY_SRT_FALLBACK=1` as an opt-in. Refused stages are translated
and their pipelines built again on the draw that needs them, in every session, however often the
scene was played: the scene-start hitches the reporter sees on each visit.

## Correctness of replaying SRT-fallback variants (driver-independent)

A run that started from a cold run's store with the refusal on (default v0.2.67) retranslated
379 stored stages, 269 of them SRT-fallback, in a new process. Compared with what the store held:

- SPIR-V: all 379 modules byte-identical (5 differ only in the permutation number, which follows
  discovery order).
- Meta (deserialized with the runtime's own `LoadShaderMeta`; tool outside the repo): 374
  semantically identical in every field the renderer binds from (resource lists, user-data mask,
  flags, SRT walker code, flattened size; sampler immediates where used); the other 5 differ only
  in `spec.start`, the same 5 renumberings. Raw meta bytes differ only because unused
  `static_vector` capacity and padding are serialized.

So a replayed SRT-fallback stage is the stage a fresh translation produces.

## Change

`ORDER1886_REPLAY_SRT_FALLBACK` now defaults to on: SRT-fallback variants replay from the store.
`ORDER1886_REPLAY_SRT_FALLBACK=0` restores the v0.2.26-v0.2.67 refusal (the launcher still passes
it through, `DIAGNOSTIC_ENVIRONMENT`). Motion-vector vertex shaders are still never replayed. No
cache ABI change (`ShaderMetaVersion` / `ShaderBinaryVersion` unchanged): existing stores replay
more on their first start with this build.

- `vk_pipeline_serialization.cpp`: flag default `true`; comment with the evidence above.
- `vk_replay_policy.h`, `shader_recompiler/info.h`, `flatten_extended_userdata_pass.cpp`,
  `order1886.py`, `tests/test_replay_policy.cpp`: comments that said "never replayed" / "opt-in".
- `vk_draw_pipe.h` (`DrawPipe::Run`): the scene-load GPU hang fix (see "GPU hangs at a scene
  load"). `tests/test_draw_pipe_copies.cpp`: its regression test.
- `vk_breadcrumbs.{h,cpp}` and hooks in the scheduler, presenter, semaphore, sparse binds and the
  draw/dispatch recording: the `ORDER1886_GPU_BREADCRUMBS` diagnostic (off by default; then no
  extension is enabled and nothing is recorded).

## Setup

AMD Radeon RX 9070 XT (RDNA 4), Mesa RADV 26.3.1, Ryzen 9 9900X, CachyOS (kernel 7.3.7), GCC 16
build. Headless gamescope 3.17 (`--backend headless`, 1920x1080 @ 60 Hz, nothing on the desktop),
`tools/order1886_graphics_probe.py` with scripted pad input, an isolated state directory with a
copy of the savedata, one runtime at a time. Settings: 1920 wide (Original), 60 FPS, vsync,
windowed. Frame times are host-present intervals outside loading frames (`frame-trace.csv`),
counted from the chapter-select confirmation for 190 s (Evidence) or 75 s (Scourge); the closing
frame dump is outside the window. Two thresholds near two refresh intervals: ">33.33 ms" counts
every frame longer than 33.33 ms; ">36.7 ms" (two intervals + 10%, the evidence script's
`over_33_3`) leaves out frames that only just miss a second refresh. Earlier revisions of this
report labelled the second column ">33 ms"; the numbers are the same raw data, recomputed.

Executables: baseline = v0.2.67, patched = this branch. Runtime executable identical
(SHA256 `83fc81f8…`); they differ in `libps4gpu.so` (baseline `9328fbcd…`, patched `34e47513…`).
P = patched default, Q = patched with `ORDER1886_REPLAY_SRT_FALLBACK=0`.

**Upscaler:** every run below asked for FSR 4 (`presentation_filter=fsr4`), but FSR 4 did not
start (no model bundle beside the development runtime; `native.log`: "Upscaler: fsr4 cannot
start"), so they used the game's temporal resolve with FSR 1 presentation. FSR 4 runs its own
pipelines, not guest shaders, so it does not change what the store replays; the runs with FSR 4
running are listed separately.

## Results: Chapter II "Evidence" (Council cutscene), 60 FPS

All warm runs start from a copy of cold run evA's store.

| run | build | SRT-fallback replay | translations | refused | frames >33.33 ms | >36.7 ms | >50 ms | >100 ms | max (ms) | 1% low (FPS) |
|---|---|---|---|---|---|---|---|---|---|---|
| evA | baseline | off (cold) | 632 | - | 15 | 14 | 10 | 5 | 481.5 | 29.2 |
| evB1 | baseline | off | 338 | 306 | 15 | 13 | 9 | 6 | 505.9 | 31.1 |
| evB2 | baseline | off | 338 | 306 | 12 | 12 | 8 | 5 | 461.0 | 31.6 |
| evB3 | baseline | off | 338 | 306 | 15 | 13 | 8 | 5 | 508.4 | 30.1 |
| evC1 | baseline | on (`=1`) | 0 | 0 | 30 | 15 | 2 | 0 | 86.0 | 31.8 |
| evC2 | baseline | on (`=1`) | 0 | 0 | 1 | 1 | 0 | 0 | 46.9 | 47.9 |
| evC3 | baseline | on (`=1`) | 0 | 0 | 0 | 0 | 0 | 0 | 30.8 | 48.4 |
| evP1 | patched | on (default) | 0 | 0 | 1 | 0 | 0 | 0 | 35.9 | 44.4 |
| evP2 | patched | on (default) | 0 | 0 | 0 | 0 | 0 | 0 | 32.2 | 46.7 |
| evP3 | patched | on (default) | 0 | 0 | 0 | 0 | 0 | 0 | 31.3 | 47.7 |
| evP4 | patched | on (default) | 0 | 0 | 0 | 0 | 0 | 0 | 32.5 | 50.0 |
| evQ1 | patched | off (`=0`) | 338 | 306 | 17 | 14 | 10 | 5 | 636.6 | 27.1 |
| evQ2 | patched | off (`=0`) | 338 | 306 | 10 | 7 | 7 | 4 | 442.7 | 34.6 |

- The patched default reproduces the `=1` result and `=0` reproduces v0.2.67: the switch is the
  only difference, and the scene-start hitch (442-637 ms) and every frame over 100 ms are gone.
- evC1's 15 frames over 36.7 ms all fall in 178-180 s, with no compile, GC, readback or GPU wait
  in the runtime's stall breakdown (`ORDER1886_FRAME_STATS=1`); not seen in the 6 other replay runs.

30 FPS (`evP30` / `evQ30`, same store): translations 0 / 338, frames >50 ms 1 / 8, >100 ms 0 / 4,
max 66.4 / 433.1 ms, 1% low 29.1 / 20.8 FPS.

## Results: Chapter IX "The Scourge" (gameplay: idle, walk down the rails, idle), 60 FPS

scgA is a cold run on the patched build; the others start from a copy of its store.

| run | SRT-fallback replay | translations | refused | frames >33.33 ms | >36.7 ms | >50 ms | >100 ms | max (ms) | 1% low (FPS) |
|---|---|---|---|---|---|---|---|---|---|
| scgA (cold) | on | 447 | - | 4 | 2 | 1 | 1 | 850.8 | 20.1 |
| scgP1 | on (default) | 11 | 0 | 3 | 2 | 1 | 0 | 93.8 | 30.9 |
| scgP2 | on (default) | 11 | 0 | 6 | 2 | 1 | 0 | 71.7 | 31.3 |
| scgQ1 | off (`=0`) | 218 | 148 | 3 | 1 | 1 | 1 | 766.1 | 21.1 |

The remaining >50 ms frame in P is at the scene start, where 11 shaders the cold run never stored
are translated.

## With FSR 4 running (the reporter's upscaler)

Chapter II "Evidence" from evA's store, 60 FPS, with the FSR 4 model bundle supplied
(`ORDER1886_FSR4_ASSETS`; `native.log`: "AMD FSR 4 v07 INT8/DOT4 (source) replaces The Order's
temporal resolve at 1920x800 (native)").

| run | SRT-fallback replay | translations | refused | frames >33.33 ms | >36.7 ms | >50 ms | >100 ms | max (ms) | 1% low (FPS) |
|---|---|---|---|---|---|---|---|---|---|
| evPF1 | on (default) | 0 | 0 | 0 | 0 | 0 | 0 | 30.6 | 48.6 |
| evPF2 | on (default) | 0 | 0 | 0 | 0 | 0 | 0 | 32.5 | 50.0 |
| evQF1 | off (`=0`) | 338 | 306 | 9 | 8 | 6 | 5 | 411.5 | 34.9 |

GPU cost of FSR 4 (`ORDER1886_GPU_PROFILE=1`, timestamp queries, median of 42 five-second
windows, **RX 9070 XT / RDNA 4 only**): GPU busy time per frame 7.01 ms with FSR 4 (evF4b)
against 6.00 ms with the game's temporal resolve and FSR 1 (evF1), so FSR 4 adds about 1.0 ms
per frame at 1920x800 here. The profiler files that work under the dispatch recorded just before
it (`cs 92311aca`: 1.17 ms against 0.09 ms). The RX 6600 has a fraction of this GPU's INT8
throughput, so FSR 4 costs it several times more; that cost is not measured here and is part of
the GPU-bound 42-54 FPS in the reporter's heavy scenes [inference, not measured on RDNA 2].

## Prompts and HUD with replay on (before the hang fix)

Cold run vs replay run of the same executable, shots at equal times after scene selection
(the cutscenes drift by a few seconds between runs, so the crops pair the same prompt):

- Chapter IX "A Case of Arson": arsA (cold, 673 translations) vs arsP (arsA's store, 0
  translations, nothing refused). The weapon pickup prompt (Triangle) and the lycan Cross prompt
  render the same. With no translation in arsP, every pipeline it drew, the prompts' included,
  came from the store.

  ![Arson prompts, cold (A) vs replay (P)](../images/issue91/arson-prompts-cold-vs-replay.jpg)

  Left to right: pickup prompt arsA t65, arsP t55; Cross prompt arsA t60, arsP t60.

- Prologue "Desperate Measures" (the QTE loop): qteA (cold, 421 translations) vs qteP3 (qteA's
  store, 0 translations): the "Turning Point" panel with its R-stick and Square glyphs and the
  in-world QTE reticle are the same.

  ![Turning Point panel, cold (left) vs replay (right)](../images/issue91/qte-panel-cold-vs-replay.jpg)

- Evidence: the closing shot 200 s after selection shows the same Council frame and shading in
  evA (cold), evP1 (replay) and evQ1 (refusal). The 23 + 2 Prologue and 13 + 13 Arson shots were
  checked by eye for missing or broken HUD elements: none found. Audio was not captured.

## Prompts, HUD and the F1 menu on the final binary

Same scenes with the exact final binary (`out/final`, 4c11086), replay on (default), from the
same stores, FSR 4 not running (bundle absent, the runtime falls back) and running
(`ORDER1886_FSR4_ASSETS`):

- Chapter IX "A Case of Arson" (arsFd / arsF4d, a shot every 2 s from 40 to 90 s; arsFv /
  arsF4v, every 5 s from 30 to 90 s): the weapon pickup prompt (rifle icon and Triangle) is
  drawn on the rifle lying on the floor, in the shots where it is in view (arsFd t54-t56; arsF4d
  t54 and again t62), and absent from the shots between; the lycan Cross prompts and
  the Directive panel render as before. That is the game's normal, world-anchored pickup prompt,
  not the reporter's Triangle fixed at the screen centre that stays, which was not seen in any
  run. Each run translated at most 1 shader (one the cold run never stored).

  ![Arson pickup prompt: arsA cold, arsP replay before the fix, final binary FSR 4 off, FSR 4 running (twice)](../images/issue91/arson-triangle-cold-prefix-final.jpg)

- Prologue "Desperate Measures" (qteFv / qteF4v, every 5 s from 10 to 60 s): the Turning Point
  panel with its R-stick and Square glyphs and the in-world reticle match the cold run and the
  pre-fix replay run; subtitles render.

  ![Turning Point panel: qteA cold, qteP3 replay before the fix, final FSR 4 off, final FSR 4 running](../images/issue91/qte-panel-cold-prefix-final.jpg)

- A subtitle caught with its last glyph cut ("He has a gun´") is a frame inside the subtitle's
  transition, not a regression: in the t10 shot of every Prologue run it shows in 1 of 15 runs
  before the fix (P6), 3 of 40 with `out/fix` and 4 of 40 with the final binary.

**F1 menu** (session f1B, final binary, `--setting in_game_menu=1` as the launcher sets it; the
probe leaves the menu off by default). Keys were sent with XTest to gamescope's own Xwayland,
screenshots taken with `gamescopectl screenshot` (the composited output, overlay included);
nothing reached the desktop.

- F1 opens the full menu on the title screen and in gameplay; Graphics rows (frame rate, window
  mode, V-Sync, output and render resolution, upscaling, sharpening, cinematic fill, HDR, overlay)
  and the Mods tab (E / Q switch tabs) are all there; F1 closes it.
- Performance overlay: turning "FPS counter" on in the menu shows the card after closing; F9
  hides and shows it.
- Input: after closing the menu on the title screen, the pad drove the chapter select into the
  Prologue scene. In gameplay, Options pressed while the menu was open did not reach the game;
  after closing it, Options opened the game's pause menu and Circle resumed.
- Persistence and launcher sync: closing the menu wrote `show_fps=1` to the session's
  `runtime.ini` (the probe had started it with 0). The launcher worker (`order1886_worker.Worker`)
  given that file adopted it (`show_fps` True), persisted it to `settings.json`, and the next
  launch's `runtime.ini` written from those settings has `show_fps=1`. Python tests for the menu,
  its settings import and RecompLauncher: `test_order1886_in_game_menu`,
  `test_order1886_menu_settings`, `test_order1886_recomplauncher`, `test_order1886_button_prompts`,
  `test_order1886_prompts`: OK.

  ![F1 on the final binary: menu, Mods tab, FPS card after closing, pause menu after closing](../images/issue91/f1-menu-final.jpg)

## Texture-cache memory

The v0.2.63 GC cadence fix is intact (`RunGarbageCollector` runs once per GPU frame; the live
budget is read once per GC step). No "Texture cache: memory pressure" line in any run after the
restart, including evG with `ORDER1886_GC_BUDGET_MB=6144` (a 6 GB budget, close to the
reporter's 7 GB "available" figure): 0 frames over 50 ms, max 32.7 ms, same as evP. One earlier
baseline run (evB2) logged 32 pressure lines with a pressure threshold of 290 MiB, meaning the
driver reported a live budget of about 353 MiB for the whole run. Why is not known (no VRAM log
was kept for that run; other use of the GPU at the time is the likely reason). Its frame times
match evB1/evB3.

## GPU hangs at a scene load: root cause and fix

**Root cause (established).** With the two-stage draw pipeline, buffer uploads made while the
draw recording thread binds a dispatch can queue their guest-to-staging copy in that thread's
`thread_local` `Ps4Copy` batch (`SmallGuestCopy` -> `Ps4Copy::QueueCopy`, taken whenever the
scheduler is in direct recording mode). Before every submission `Scheduler::WaitHostCopies()`
calls `Ps4Copy::WaitAsync()` on the *submitting* thread, which runs only that thread's batch and
waits for the copy pool. The recording thread's batch is in neither, so the submission copies
whatever the staging bytes held before into the buffer, and the guest's data arrives in staging
afterwards. At this scene load the victim is the count buffer of an allocator's second page pool
(compute `47ecaafb`): stale staging bytes (old matrices) became page counts of about 1e9, its
first loop ran for seconds on one wave and the kernel reset the ring (exit 23). The evidence:

1. GPU breadcrumbs (below): every hang is the second `47ecaafb` 1x1x1 dispatch, started and
   never completed.
2. Buffer capture of that dispatch: binding 1 holds float data on the GPU while guest memory
   holds zeros (the game's initialised counts).
3. Address trace of that buffer (`0x10609d3b08`, the same in every run): its only upload is
   recorded at tick N; in the hang (qteBc60) and in one lucky run (qteBc55, stale staging happened
   to be zero) the recording thread copied the guest bytes into staging only after tick N had
   been submitted (`RunGuestCopy ... (stageB)` after bindings at tick N+1). In runs where it ran
   before the submission (qteBc58) the counts were right.
4. Every control arm that removed the hang moves dispatch binding off the recording thread
   (`ORDER1886_DRAW_PIPE=0`, `PipelinedDispatch` off): 0 hangs in 20 runs each.

Replay is not the cause. It makes the scene's first frames flow without shader-compile pauses,
which (inference) otherwise give the recording thread's batch time to drain. The v0.2.67 hang
with replay off (hang-walk1, cold, Chapter IX) came at the same scene-start moment and is
probably the same race; it was not instrumented.

**Fix.** After every packet, `DrawPipe::Run` (stage B) hands the recording thread's pending
copies to the pool (`Ps4Copy::FlushBatch()`) before `consumed` advances, i.e. before the packet
counts as run. Every submission from the GPU command thread drains the draw pipeline first, so
`WaitHostCopies()` now waits for those copies too. No serialisation, waits or sleeps are added.
(First committed as a `SCOPE_EXIT` in `Rasterizer::RunDrawPacket`, the pipe's only handler, in
6aba1a7; moved into `DrawPipe::Run` in 4c11086, same order, so the regression test runs the
production code.)

### Synchronization invariant (source review)

*All host copies that commands recorded before a submission read are published and complete
before that submission's `vkQueueSubmit`.* Checked against the source at 4c11086:

- **Packet completion order.** Stage B: handler, then `FlushBatch()` (moves the batch into one
  pool task; `Pool::Async` increments `pending` and queues it under the pool mutex), then
  `consumed.store(release)`. Stage A, `Scheduler::SubmitExecution`: `DrainDrawPipe()` spins until
  `consumed == head` (acquire), so the pool task is queued before stage A goes on; then
  `submit_mutex`, `EndRendering`, `SyncRecording`, `WaitHostCopies()`, `vkQueueSubmit`.
- **Early returns, empty packets.** The publication follows the handler's return, so every
  return path of `RunDrawPacket` (task packets, skipped draws) is covered. An empty batch returns
  at once (no task, no wakeup); ring wrap markers run no handler and queue nothing.
- **Compute dispatches.** Pipelined dispatches (`DispatchDirect`, `DispatchIndirect` ->
  `PostDraw`) are draw-pipe packets run on stage B (same path). With their toggles off they are
  recorded on stage A, whose batch stage A's own `WaitAsync()` runs before its submission.
- **Completion and visibility.** `WaitAsync()` runs the caller's batch, then `Pool::WaitAll()`
  returns only when, under the pool mutex, no task is pending (all threads' tasks, so it can only
  over-wait). A task is retired (`Complete`, under the same mutex) after its copies ran, so the
  copied bytes happen-before `WaitAll()` returns.
- **Non-coherent staging.** `BufferCache::RunGuestCopy` calls `Buffer::Flush` on the copied range
  inside the task (VMA flush, `vkFlushMappedMemoryRanges` on non-coherent memory), so the flush
  is also done before `vkQueueSubmit`, which makes host writes available to the device.
- **Deferred recording.** With threaded recording, `SmallGuestCopy` hands copies to the recorder
  (`RecordHostCopy`), counted by `host_copies_issued/done`; `WaitHostCopies()` waits for that
  count before the pool. Unchanged.
- **Single-threaded paths.** Without a draw pipe (`ORDER1886_DRAW_PIPE=0`, or fewer than 8
  hardware threads) all copies queue on the submitting thread. With no copy threads, or the
  `ParallelCopies` toggle off, `QueueCopy` copies inline and there is no batch.
- **Other submitting threads.** Guest-thread readbacks and CPU flips reach the draw scheduler
  through `Liverpool::SendCommand` (GPU command thread); the present thread submits on its own
  `present_scheduler`. Stage B submits only from inside a packet (e.g. a cache running out of
  memory); its `WaitHostCopies()` then runs its own batch.
- **Shutdown.** `~DrawPipe` drains (every packet run and published) before stopping stage B.
  The copy pool's destructor does not run queued tasks, but no submission follows it. The pipe
  has no packet cancellation.

**Mirror case resolved during production integration.** There is no structural prohibition.
`DispatchDirect` with `PipelinedDispatch` disabled drains stage B, then binds on stage A.
`SmallGuestCopy` queues a local batch when recording directly. Later `PostDraw` commits a
packet without previously publishing that batch. Stage B can submit from inside a handler:
`Scheduler::Wait` flushes an unsubmitted tick (stream/staging pressure), and cache readback
paths call `Finish`. Its `WaitHostCopies` runs only stage B's batch and the pool, not stage A's.
The diagnostic with pipelined dispatch disabled (qteMdA) observed 406,226 handoffs with pending
stage-A copies, but no stage-B submission in that run; default runs observed stage-B submissions
but no pending stage-A batch. Those observations are not a guarantee.

`DrawPipe::Commit` now publishes stage A's batch before releasing the packet to stage B.
Combined with publication before `consumed` advances, both directions are covered. Publication
only queues work; neither thread waits for the other at this new point, so nested submissions
do not introduce a circular wait. Stage A must drain before taking cache/command-buffer
ownership back; its later copies cannot be dependencies of a packet already running on B.
Existing `WaitHostCopies` still provides completion (including non-coherent flushes) at submit.

The added regression queues known stale staging on stage A, commits a packet whose handler
runs the real `Ps4Copy::WaitAsync` and snapshots simulated GPU consumption, then drains without
first running stage A's wait. The 4c11086 header fails this mirror case 50/50; the bidirectional
fix passes both cases 200/200. Evidence: `regression-test/mirror-negative.txt`.

### Regression test

`tests/test_draw_pipe_copies.cpp` (`draw-pipe-copies-test`, run by `bash build.sh --test` on
Linux) drives the real `DrawPipe` and `Ps4Copy`: a packet handler on stage B queues an 8 KiB
guest-to-staging copy with `Ps4Copy::QueueCopy`, as `SmallGuestCopy` does, over staging filled
with a stale value; stage A then does `SubmitExecution`'s two steps, `Drain()` and
`Ps4Copy::WaitAsync()`, and the staging must equal guest memory. No sleeps: without the
publication the copy is never started, so the failure is deterministic.

| build | runs | result |
|---|---|---|
| pre-fix headers (785af31, isolated worktree, same test source and `libps4gpu.so`) | 50 | 50 FAIL (8160 of 8192 staging bytes stale) |
| 4c11086 | 200 | 200 PASS |

Not covered by the test: the Vulkan scheduler entry point itself (its drain-before-wait
ordering is source-reviewed above). Both thread-local batch directions are now tested.
The earlier generic `ps4-copy-test` (763f9ad) is replaced.

### Validation of the fix

Prologue "Desperate Measures" scene load (qteA's store, 60 FPS, the scenario that hung), normal
asynchronous submissions. Counts were fixed before the runs; every run counts, a hang would not
have stopped an arm.

**Exact final binary** (`out/final`, built by `bash build.sh` from the clean tree at 4c11086:
`runtime-build.json` `source_revision` 4c11086, `source_dirty` false; RelWithDebInfo, LTO on, no
PGO, GCC 16.2.1). SHA256: `order1886-runtime` `83fc81f8…`, `gpu/libps4gpu.so` `345ccb97…` (the
runtime's RUNPATH loads it first). No ad-hoc tracing in it; the committed breadcrumbs diagnostic
is compiled in and was off (`ORDER1886_GPU_BREADCRUMBS` not set). RADV Mesa 26.3.1, kernel
7.3.7-cachyos, gamescope 3.17.0. Every run's `run.json` names that runtime and revision, and its
log says "Pipeline warm-up refusals: none (SRT fallback replay on)" (FN) or "SRT fallback 306
(SRT fallback replay off)" (FNQ). Full record: `final-binary.txt` with the run data.

| arm | binary | setting | runs | device lost |
|---|---|---|---|---|
| before the fix: P runs + breadcrumb hunts (qteBc22 left out: a SIGBUS, no GPU hang) | patched / crumbs | replay on | 77 | 10 |
| **FN** | **final** | **replay on (default), breadcrumbs off** | **40** | **0** |
| FNQ | final | replay off (`=0`) | 10 | 0 |
| FP | `out/fix` (6aba1a7 + breadcrumbs on + since-removed tracing, off) | replay on | 40 | 0 |
| FQ | `out/fix` | replay off | 10 | 0 |
| FC | `out/fix` | replay on, cold cache (421 translations a run) | 10 | 0 |
| F30 | `out/fix` | replay on, 30 FPS | 10 | 0 |
| FF4 | `out/fix` | replay on, FSR 4 v07 bundle supplied (running) | 10 | 0 |

No run of FN or FNQ logged a lost device, a Vulkan error or a crash, and every one reached its
last scripted shot. At the baseline rate (10 in 77, 13% per run) 40 clean runs in a row has a
probability of about 0.004, and 80 (FN + FP) about 0.00001. That is strong evidence the fix
removes this hang on this machine; it does not show the hang can never happen, and says nothing
about other GPUs and drivers.

Frame times over the scene's first 35 s (host presents 3-38 s after selection; medians of the
per-run values, counts summed over the arm):

| arm | runs | FPS | p50 (ms) | p95 (ms) | p99 (ms) | 1% low (FPS) | frames >33.33 ms | >100 ms | worst frame (ms) |
|---|---|---|---|---|---|---|---|---|---|
| P (replay on, before the fix, runs that did not hang) | 15 | 60.0 | 16.67 | 16.94 | 16.98 | 58.8 | 0 | 0 | 22.6 |
| FP (`out/fix`, replay on) | 40 | 60.0 | 16.67 | 16.94 | 16.98 | 58.7 | 0 | 0 | 23.0 |
| **FN (final, replay on)** | 40 | 60.0 | 16.66 | 16.73 | 16.83 | 59.1 | 0 | 0 | 23.7 |
| Q (replay off, before the fix) | 17 | 59.3 | 16.67 | 16.72 | 16.92 | 24.5 | 49 | 49 | 226.9 |
| FNQ (final, replay off) | 10 | 59.3 | 16.66 | 16.72 | 16.87 | 24.9 | 29 | 29 | 203.5 |

Chapter II "Evidence" with the final binary (evA's store, 0-190 s after selection, the same
window and data as the tables above; "replayed" is the runtime's "Pipeline warm-up: N of M
pipelines" line):

| run | replay | translations | pipelines replayed | p50 (ms) | p95 (ms) | p99 (ms) | max (ms) | >33.33 ms | >36.7 ms | >50 ms | >100 ms | 1% low (FPS) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| evFnP1 | on (default) | 0 | 631 of 631 | 16.67 | 16.76 | 16.97 | 39.2 | 1 | 1 | 0 | 0 | 49.1 |
| evFnP2 | on (default) | 0 | 631 of 631 | 16.66 | 16.76 | 16.95 | 36.8 | 1 | 1 | 0 | 0 | 49.6 |
| evFnP3 | on (default) | 0 | 631 of 631 | 16.67 | 16.76 | 16.96 | 36.2 | 1 | 0 | 0 | 0 | 49.6 |
| evFnQ1 | off (`=0`) | 338 | 325 of 631 | 16.67 | 16.73 | 16.93 | 442.2 | 10 | 8 | 7 | 5 | 34.2 |
| evFnQ2 | off (`=0`) | 338 | 325 of 631 | 16.67 | 16.72 | 16.86 | 455.5 | 9 | 8 | 7 | 5 | 33.9 |
| evFxP1 (`out/fix`) | on | 0 | 631 of 631 | 16.67 | 16.95 | 17.01 | 35.2 | 1 | 0 | 0 | 0 | 49.6 |
| evFxP2 (`out/fix`) | on | 0 | 631 of 631 | 16.67 | 16.95 | 17.02 | 34.1 | 1 | 0 | 0 | 0 | 49.4 |
| evFxQ1 (`out/fix`) | off | 338 | 325 of 631 | 16.67 | 16.75 | 16.95 | 444.8 | 9 | 8 | 6 | 5 | 34.4 |

- No GPU hang or runtime error in any of these runs.
- The replay gain is kept: replay off still has the 442-455 ms scene-start hitch and 5 frames
  over 100 ms per run; replay on has none over 50 ms.
- **The ">33 ms = 0 with a 34-35 ms maximum" in the previous revision** came from the column
  being `over_33_3`, which counts frames over 36.7 ms. Over 33.33 ms, every replay run with the
  fix has exactly one frame, and it is always the first frame after the scene loads (0.1-0.2 s
  after selection). Before the fix the worst frame of evP1-4 was 31-36 ms (35.9 / 32.2 / 31.3 /
  32.5 ms, at 3.8 / 0.7 / 0.7 / 0.1 s); with the final binary it is 36.2-39.2 ms. Three or four
  runs per build cannot separate a few milliseconds on one frame from run-to-run noise; if real,
  it is the cost of publishing the scene load's copies packet by packet [inference, not measured].

### Investigation record

Kept in the order it was found. Statements below that the cause was unknown (and the
inferences made then) are superseded by the root cause above.

Three runs with replay on lost the device in the Prologue scene ("Desperate Measures", qteA's
store): amdgpu "ring gfx_0.0.0 timeout", thread `shadPS4:GpuCommandProcessor`, RADV "context is
lost", `Device lost during submit`, exit 23. The ring reset succeeded each time; no VM fault was
logged.

| scene, store | SRT-fallback replay | runs | device lost |
|---|---|---|---|
| Prologue, qteA's store | on (patched default) | 18 | 3 (qteP, qteP2, qteP14) |
| Prologue, qteA's store | off (`=0`) | 17 | 0 |
| Scourge, cold, baseline v0.2.67 | off (default) | 1 of about 25 earlier runs | 1 (hang-walk1) |

- Every hang came at the same moment: the last frame was presented 2.6-2.9 s after the
  chapter-select confirmation and the process stopped about 3 s later (the timeout). In the
  replay-off runs that is where the scene's translations start, beginning with SRT-fallback
  fragment shaders (b9bb634d, 58fb1853, 61391978, f9afe1b0, 21610e2e); with replay on, those are
  bound from the store and drawn at once. The baseline hang (cold, replay off) came right after
  translating another SRT-fallback shader (cbbfbc2d) in Chapter IX.
- So the hang is not created by replay: v0.2.67 has it with freshly translated SRT-fallback
  shaders. Replay may make it more frequent at this point: 3 in 18 against 0 in 17 is suggestive
  but not conclusive (one-sided Fisher p = 0.12).
- The hanging draw is not identified. Ten more replay-on runs with `RADV_DEBUG=hang` (RADV waits
  for the GPU after every submission and dumps the bound shaders on a hang) ran clean (qteH1-10):
  no hang, so no report. Serialising submissions hiding it points to a race (data the draw reads
  not yet written or synchronised) rather than a shader that loops on fixed input [inference].
  SRT-fallback shaders read guest memory through the BDA page table (`get_bda_pointer`); an
  entry that is zero records a fault and returns a null pointer. The amdgpu devcoredump needs
  root and was not read.
- Vulkan validation on the same scene load (Khronos layer 1.4.363, core + synchronization, no
  message limit; qteVP2 replay on, qteVQ1 replay off): the same hazards in both, none specific
  to replay. All but 4-6 of about 43,100 are one pattern: a layout transition of the 960x400 or
  1920x800 D32 depth target recorded with `srcAccessMask = SHADER_READ`, `srcStage =
  ALL_COMMANDS` after the render pass's depth store (`LATE_FRAGMENT_TESTS`,
  `DEPTH_STENCIL_ATTACHMENT_WRITE`), so the depth writes are not made available before the
  transition. A real defect in v0.2.67 too, present in every frame; whether it can hang the GPU
  is not shown. Synchronization validation cannot see the shaders' reads through buffer device
  addresses.
- GPU-assisted validation (out-of-bounds buffer-device-address and descriptor accesses,
  qteGP1, replay on): no error through the scene load and 90 s of the scene.
- Diagnostic controls, replay on, same scene and store, normal submissions (20 runs planned per
  arm; an arm that hangs has its answer and was stopped):

  | arm | switch | runs | device lost |
  |---|---|---|---|
  | none (P) | - | 18 | 3 |
  | F | `ORDER1886_FULL_BARRIERS=1` (full memory barrier around every pass and dispatch) | 9 | 1 (qteF8) |
  | D | `ORDER1886_DRAW_PIPE=0` (no two-stage draw pipeline, hence no constant ring) | 20 | 0 |
  | R | constant ring off, pipeline on (`ORDER1886_TOGGLE_FILE` bit 1<<36) | 8 | 1 (qteR8) |
  | G1 | pipeline on, its PipelinedTasks, PipelinedDispatch, PipelinedMemoryWrites and PipelinedIndirectDraws off (bits 38, 40, 42, 46) | 20 | 0 |
  | M | PipelinedMemoryWrites off only (bit 42) | 15 | 1 (qteMx15) |
  | G1r | PipelinedTasks, PipelinedDispatch, PipelinedIndirectDraws off (bits 38, 40, 46) | 20 | 0 |
  | Dp | PipelinedDispatch off only (bit 40) | 20 | 0 |
  | Id | PipelinedIndirectDraws off only (bit 46) | 2 | 1 (qteId2) |

  Missing GPU barriers, the constant ring, the pipelined memory writes and the pipelined
  indirect draws are not needed for the hang. Four arms ran 20 clean runs each (p about 0.025
  each at the baseline rate), and each of them takes away the same thing: compute dispatches
  handed to the draw recording thread (`PipelinedDispatch`; with it off, the GPU command thread
  waits for the recording thread to run dry before it selects a compute pipeline and records
  the dispatch itself). The PipelinedTasks-only arm was not run to the end (1 clean run).
  Frame times of the clean arms in this scene are the same as with everything on (60.0 FPS,
  p99 16.98 ms, 1% low 58.6-58.8 FPS on the 9900X).
- `ORDER1886_PIPE_VERIFY=1` (every packet: the recording thread walks the stages' resource tables
  again and compares them and the register file with what the GPU command thread read): no
  difference reported in a replay-on (qteVfP1) or replay-off (qteVfQ1) run of the scene load.
  Stale resource tables or a diverged register copy are not what the recording thread binds.
- What the scene's light-loop fragment shaders (b9bb634d family) bind on their first draws
  (a bounded trace build, not kept; patch with the run data): the loop count comes from a
  120x50 `R8G8B8A8Uint` light-grid image already written by the GPU, the same image and state
  with replay on (first draw at submission 1612) and off (2470). The count is at most 255, so
  that loop cannot run away on a stale grid; nothing in the bound images differed.
- **The hanging operation** (new diagnostic `ORDER1886_GPU_BREADCRUMBS=1`: every game draw and
  dispatch writes its sequence number with `VK_AMD_buffer_marker` when the command processor
  reaches it and when it completes; on a lost device the last ones are printed). Two hangs
  caught (qteBc12, qteBc21), identical:

  ```
  completed dispatch 873b1ade 1024x1x1
  completed dispatch 873b1ade  200x1x1
  completed dispatch 47ecaafb    1x1x1
  STARTED   dispatch 47ecaafb    1x1x1   <- never completes
  pending   dispatch-indirect 3c2622c0, dispatch b3d87c7f 16x1x1, ...
  ```

  `47ecaafb` is a 32-thread compute program (not an SRT-fallback variant) that keeps a page
  allocator: binding 1 holds a count per entry, the first loop runs `((count - 1) >> 5) + 1`
  times, the second pops and pushes pages through two GDS counters. A count that is not a page
  count (up to 2^32) makes the first loop run up to 2^27 times: seconds on one wave, past the
  ring timeout. Its previous dispatch, right before, completed.

## Tests (final tree, 4c11086)

- Native, Linux (`out/gpu`), built and run one by one: `draw-pipe-copies-test` (new, the
  regression test above), `replay-policy-test`, `order-shader-math`, `order-spirv`,
  `pipeline-binary-cache`, `amd-paths`, `mouse-look`, `htile-metadata`, `texture-cache-budget`,
  `image-rejection`: passed. The remaining steps of `bash build.sh --test` (pad, runtime,
  file-mods, memory read-backing / ownership / output-publication, sema, content, cutscene, mp3,
  videodec, services, trophies, isa-emulate, isa-stub), run from the script's own lines after the
  step that stops it: passed.

**Failures that are not from this branch** (each reproduced on an unmodified v0.2.67 worktree,
`0324783`, same machine; logs with the run data under `tests-final/`):

- `selective-readbacks-test` does not compile with GCC 16.2.1: `gpu/shim/core/emulator_settings.h:34`,
  "enumerated and non-enumerated type in conditional expression" (`-Werror=extra`). The header
  and the test are unchanged since v0.2.67; the v0.2.67 header gives the same error with the same
  command. Because `build.sh --test` builds all test targets in one command, it stops there.
- Python, `python -m unittest discover -s tests` (674 tests): 2 failures and 5 errors —
  `test_order1886` `test_cached_image_reused_only_while_source_and_output_match` (prepared
  `boot.bin` missing), `test_order1886_display` `test_original_profile_never_touches_missing_derived_image`,
  `test_order1886_srt_codegen` (2), `test_order1886_uniform_guard` (1),
  `test_order1886_glyph_mod` `test_keyboard_labels_follow_bindings`,
  `test_order1886_image_mode` `test_inactive_mode_requires_exact_contract_bounds_and_coherent_read`.
  All 7 also fail on v0.2.67, which has 2 more errors there (`test_order1886_srt_codegen`,
  `test_order1886_srt_fault_registration` setUpClass) because that worktree has no build output.

## Still open in issue #91

The hang fix and the replay change do not show that every symptom in the report is fixed:

- **Triangle prompt fixed at the screen centre (Chapter IX).** Not reproduced. The pickup prompt
  seen here is the normal one (above). No guest HUD patch or prompt hiding was made.
- **"Session failed (exit 3)".** A crash inside the game, no log attached. It is not the GPU
  timeout fixed here (that one ends the session with exit 23 after "Device lost").
- **RX 6600 and Windows (AMD Adrenalin).** Not run. The race and the fix are in code shared by all
  platforms; the draw pipeline (and with it the race) is on whenever the machine has 8 or more
  hardware threads. Whether replayed SRT-fallback pipelines behave the same on Adrenalin and on
  RDNA 2 is not shown, and the replay gain there is not measured.
- **NVIDIA.** Not run.
- **Stutter outside the measured scenes.** Three scenes were measured (Prologue scene load,
  Chapter II "Evidence", Chapter IX "The Scourge"); first visits still translate shaders, and the
  GPU-bound 42-54 FPS in heavy scenes on the RX 6600 is not addressed.

A diagnostic request for the reporter is drafted with the run data (`reply-draft.md`): the
exit-3 launcher log and the newest runtime log, when the Triangle stays (after moving away, a
cutscene, a checkpoint reload), controller or keyboard, FSR 4 off and 30 FPS, a screenshot and a
save, the Adrenalin and Windows versions.

## Production choices

Nothing is published. In A, `ORDER1886_REPLAY_SRT_FALLBACK=1` stays the opt-in; in B, `=0` is
the off switch.

- **A. Ship the host-copy fix, keep SRT-fallback replay opt-in (v0.2.67 default).** Local branch
  `fix/issue-91-host-copy-only`: v0.2.67 plus the fix and its test, cherry-picked (a22ebd2,
  90111ad, a8dd88e; `vk_draw_pipe.h` and the test identical to this branch, replay flag default
  false). The regression test passes against its headers; that branch was not built as a full
  runtime or played. It removes the race without changing which shaders replay; the race can also
  hang without replay [inference: v0.2.67 hung once at the same scene-start moment with replay
  off, not instrumented]. The scene-start hitches stay.
- **B. Ship the fix with replay on by default** (this branch). Removes the repeated scene-start
  hitches measured here, on the owner's explicit acceptance that Windows / Adrenalin, RDNA 2 and
  NVIDIA have not been run.

Recommendation: A for the next release; B once a replay-on build has been run through the scenes
above on at least one Windows AMD machine (ideally RDNA 2) and one NVIDIA machine. B differs from
A by the replay commit (a051fad) and the off-by-default breadcrumbs diagnostic (b1b5276).
