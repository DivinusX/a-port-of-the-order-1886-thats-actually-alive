# Issue #71 — Advanced Performance: Chapter VI Baseline and Diagnosis

Branch `fix/issue-71-advanced-performance`, based on the published stable v0.2.68 source
(`4ed5fad` tag; branch tip at creation `0548ebd`). Provisional next stable: v0.2.69 (not
published). Runtime built from this worktree: `out/order1886-runtime`, SHA256
`afb63966c80d1ade2e1ba81c2a5718efbf6ff3324979cad16a4c3b5777e4ec2d` (GCC, LTO on, PGO off).

Machine: AMD Ryzen 9 9900X, AMD Radeon RX 9070 XT, Mesa 26.3.1 (RADV), CachyOS Linux.
This is not RX 6600 / Windows Adrenalin / NVIDIA hardware; see the community validation
section for target hardware.

## Scenario

Chapter VI — At the Worst Moment, Part 1 — To Humanity (the reporter's priority scene,
issue comment 7237691609). Scripted headless run (gamescope 1920x1080@60, private Xwayland):
chapter select → 50 s scene entry → 30 s forward traversal → 8 s camera turn → 30 s diagonal
traversal. Frame rate 60 (the reporter's setting), FSR 1 presentation, default settings
otherwise, isolated state dirs, copied saves, per-run isolated GPU cache. Harness:
`~/Projects/order1886-issue71-evidence/` (`series-ch6.sh`, `drive_ch6.py`, `stats.py`),
same toolchain as the issue #91 policy-A series.

## Baseline matrix (host_present intervals, loading frames excluded)

| run | condition | avg FPS | 1% low | p95 ms | p99 ms | >33.3 ms | >100 ms | max ms | translations | warm-up replayed |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ch6A1 | cold cache, first visit | 57.2 | 14.8 | 22.3 | 30.8 | 28 | 11 | 1451.5 | 569 | — (empty store) |
| ch6B1r | warm cache, replay default | 58.5 | 16.9 | 17.7 | 30.6 | 40 | 5 | 1231.4 | 260 | 369/581 |
| ch6B2 | warm cache, repeat | 58.7 | 20.4 | 18.9 | 27.4 | 16 | 5 | 1052.3 | 260 | 369/581 |
| ch6C1 | warm cache, `ORDER1886_REPLAY_SRT_FALLBACK=1` | 59.3 | 28.7 | 17.7 | 26.0 | 11 | 3 | 209.8 | 6 | 581/581 |
| ch6D1 | warm, repeated traversal cycles (same process) | 55.9 | 16.8 | 26.5 | 35.6 | 114 | 8 | 1242.1 | 260 | 369/581 |
| ch6E1 | warm, 8 GB-class budget (`ORDER1886_GC_BUDGET_MB=7168`) | 57.6 | 16.6 | 22.4 | 31.5 | 46 | 4 | 1290.3 | 260 | 369/581 |
| ch6F1 | warm, render width 1280 | 57.7 | 14.7 | 21.0 | 31.5 | 28 | 6 | 2266.8 | 262 | 369/581 |

Reporter OSD (RX 6600 / Ryzen 7 5700G, 1080p max settings, comment 7237691609 photos):
21 FPS with GPU 65 %, CPU 24 %, VRAM 2.2/7 GB — neither device saturated.

## Confirmed diagnosis

1. **Per-session retranslation of refused SRT-fallback variants is the dominant spike
   source.** The warm store holds 581 pipelines; the conservative policy (issue #79)
   refuses 212 stages (`Pipeline warm-up refusals: SRT fallback 212`), so every session
   re-translates ~260 shaders and rebuilds those pipelines during play. The multi-second
   hitches (1.0–1.45 s, 10–15 FPS instantaneous) land exactly on first encounters with
   those variants during traversal and combat — the reporter's "sudden drops to 10–28 FPS".
2. **Enhanced replay removes them.** Same cache, same scene, `ORDER1886_REPLAY_SRT_FALLBACK=1`:
   581/581 pipelines replayed in 0.81 s, translations 260 → 6, max frame 1231 → 210 ms,
   1% low 16.9 → 28.7 FPS, frames >100 ms 5 → 3. This is the measured effect of the
   existing opt-in switch on Chapter VI specifically, on RDNA4/RADV (the #79 measurement
   was NVIDIA/Prologue).
3. **Not memory pressure**: the 8 GB-class budget run (E1) is indistinguishable from the
   warm baseline; the reporter's VRAM sat at 2.2/7 GB.
4. **Not GPU-bound rendering**: halving the render width (F1) did not reduce the spikes
   (max 2266 ms, 1% low unchanged) — compile stalls are resolution-independent.
5. **Residual, not closed here**: 6 translations and 3 frames >100 ms remain with replay
   on (first-use variants and scene streaming); the repeated-traversal run (D1) shows the
   refused-variant cost compounds across a longer session (114 frames >33.3 ms).
6. The cold-cache first visit (A1: 569 translations) is the honest lower bound: undiscovered
   shaders still compile during play. Precompilation replays what a previous session
   recorded; it cannot promise the whole campaign.

## Decision

No further renderer optimization is supported by these measurements (per 4.4: do not invent
one). The shipped work is the user-facing fix: launcher **Precompile cached shaders** using
the existing warm-up, and the persisted **Enhanced replay (experimental)** setting that
propagates the existing `ORDER1886_REPLAY_SRT_FALLBACK` policy, both built on v0.2.68 code.

## Implemented (v0.2.69 candidates, branch `fix/issue-71-advanced-performance`)

Commits: baseline+diagnosis `38a9c75`, backend/worker `b0ba3a6`, launcher UI `0b51d2d`.

1. **Precompile cached shaders** (`RUNTIME-VERIFIED`): a `precompile` session mode on the
   existing plumbing. `order1886.py --precompile` boots the game with background warm-up
   forced on, a watchdog follows the runtime's real `Warm-up progress` /
   `Pipeline warm-up: X of Y pipelines in Z s` stdout lines, forwards honest
   `Shader warm-up: N/M pipelines built` events to the launcher, touches the stop file on
   the summary line, and the runtime closes through its normal window-close path (graceful,
   cache saved). The result is recorded to `logs/shader-warmup.json` and shown in the
   launcher. No second cache architecture, no driver-specific pipeline binaries, no
   fabricated progress: the numbers are the engine's own.
   - Empty cache: refuses honestly ("play first"), exits 0 without booting a session.
   - Cancellation: `session.stop` touches the same stop file → graceful close.
   - Verified on this machine: default policy 367/581 in 0.58 s (refusals `SRT fallback
     175`), enhanced replay 579/581 (refusals none; the 2 unreplayed are motion-vertex
     pipelines by policy), exit 0, snapshot reports 581 pipelines / 627 stages / 627
     binaries from the real store.
2. **Enhanced replay (experimental)** (`RUNTIME-VERIFIED`): persisted setting
   `replay_srt_fallback` → `ORDER1886_REPLAY_SRT_FALLBACK` through the real Go→worker→
   backend environment. Default off (Policy A unchanged). An explicit
   `ORDER1886_REPLAY_SRT_FALLBACK` in the launcher's environment wins over the persisted
   setting (diagnostic override precedence, tested). Motion-vertex refusal and all cache
   compatibility checks are untouched; Policy B stays on `fix/issue-91-rendering-performance`.
3. **Launcher UI** (`STATIC-VERIFIED` + worker-level runtime checks): compact Shader cache
   section on the System page — cached pipeline count, last warm-up result, the precompile
   action, live progress in Session output, honest empty-cache note, archive-mode note.
   EN catalogued for all locales; ES/12-locale translated subset extended for the two
   policy-eligible short labels (`Cached pipelines`, `Enhanced replay (experimental)`);
   technical strings stay English per `docs/order1886-localization-policy.md`. tsc clean,
   frontend 39/39.

## Tests

`tests/test_order1886_precompile.py` (16): replay env default/setting/override precedence,
`--precompile` flag plumbing and mutual exclusion, watchdog completion/blocking-summary/
negative-control/rebuild paths, worker mode validation, cache-state blob counting with
negative controls. Full Python suite: 690 tests, the seven documented pre-existing
baseline failures only (unchanged names, none in touched modules). Frontend: 39/39,
`tsc --noEmit` clean.

## Secondary symptoms (kept separate, not investigated here)

- Black dots on character faces (NVIDIA report, maou42): tracked separately; the
  target-hardware procedure asks only whether replay changes correlate.
- Repeated-update problem and showing game version in the update UI: older reports,
  unrelated to these measurements.
- Incomplete Spanish localization: governed by the localization policy doc and its
  untranslated ledger; this change follows it.
- Persistent Triangle prompt and reporter-specific exit 3: still open, not addressed here.

## Classification and readiness

- PROPOSED → IMPLEMENTED → STATIC-VERIFIED → BUILD-VERIFIED → RUNTIME-VERIFIED:
  precompile session, replay propagation, cache snapshot (this machine, Linux/RADV/RDNA4).
- PENDING TARGET-HARDWARE VALIDATION: RX 6600/Adrenalin, RTX 4080 SUPER, 4 GB cards,
  campaign-wide coverage; Windows packaging of the new launcher strings.
- Not claimed: all campaign shaders compiled before play; RX 6600 verification; visual
  parity of replayed glyphs on every GPU.
- Readiness for v0.2.69 integration: code complete on this branch; merge owner decision
  after target-hardware reports. No release, tag, preview or PR created.

## F1 regression (protected feature gate) — RUNTIME-VERIFIED

Full scripted menu session on this branch's runtime (`runs/f71A`, headless gamescope,
composited screenshots): F1 opens the complete Graphics tab (render resolution, upscaling,
sharpening, cinematic framing, HDR block, overlay toggles) and the Mods tab with cheats;
FPS counter toggles live from the menu and with F9 (overlay visibly appears/disappears);
Options pauses the game while F1 is open, Escape restores input capture and gameplay
resumes; exiting with the menu open saved `show_fps=0` to `runtime.ini`; session exit 0,
no device loss. Screenshots: `~/Projects/order1886-issue71-evidence/runs/f71A-work/`.

# v0.2.69 production integration record (`release/v0.2.69`)

Integrations: #71 `a880c67`, #92 `901e959`, release preparation `f2ed450`, on the published
v0.2.68 source (`4ed5fad`). Integrated runtime SHA256 `4678fb17ce5cd251429296cd520141333719db674bbc49b1e66536a7aeaaeb39`.
Both development branches preserved unchanged. No conflicts: #71 touched the launcher/env
layers, #92 the content-validation layer.

## Production-workflow attribution (real worker sessions, Chapter VI Part 1, 145 s window)

Same seeded store (581 pipelines), same runtime, same settings; the only difference is the
precompile session and the replay policy. Harness:
`~/Projects/order1886-issue71-evidence/v69_attribution.py` (+ `v69-attribution.json`).

| scenario | precompile result | play warm-up | fps | p50 | p99 | worst | >33.3 ms |
|---|---|---|---:|---:|---:|---:|---:|
| A pre-off → play | complete 367/581 (refusals SRT 212) | 369/581, refusals SRT 212 | 59.4 | 16.67 | 17.06 | 788.7 ms | 8 |
| B play-only (control) | — | 369/581, refusals SRT 212 | 59.2 | 16.67 | 24.57 | 741.6 ms | 16 |
| C pre-on → play | complete 579/581 (refusals none) | 581/581, refusals none | 53.6 | 16.80 | 40.10 | 195.0 ms | 212 |
| D play-only (control) | — | 581/581, refusals none | 56.9 | 16.67 | 37.10 | 229.8 ms | 140 |

Honest attribution:
- **Cache reuse between precompile and gameplay is real**: identical runtime, identical ABI
  directory (`native-ps4-v1-f1d337b2…`), the play session replays from the store the
  precompile session validated (A: 367→369; C: 579→581 — the +2 are the session's own new
  variants).
- **The precompile button itself is frame-time neutral** (A ≈ B, C ≈ D within run variance).
  Its value is operational: cache validation, refusal reporting and driver/pipeline warm-up
  outside play, not a gameplay speedup.
- **The measured improvement belongs to Enhanced replay**: multi-second hitches
  (741–789 ms worst) are capped at 195–230 ms, and refusals go 212 → none. The cost is
  honest too: with replay on, the scene draws the previously refused variants at full
  fidelity — moderate frame drops (>33.3 ms) become more frequent (8–16 → 140–212) and the
  window average fps moves 59.2–59.4 → 53.6–56.9. This is a fidelity/pacing trade on the
  60 FPS experimental path, not a universal win; the default stays off.

## Safety checks (`v69_safety_checks.py`, real worker) — PASS

- Cancel 2 s in (before warm-up can finish): recorded `partial/0`, never `complete`; no
  orphan runtime process.
- Full precompile: `complete 367/581`, exit 0, **save progression byte-identical** across
  the session.
- Empty cache: honest refusal message, exit 0, no result file fabricated.
- Poisoned cache profile: recorded `rebuilding` (never `complete`), runtime rebuilds the
  store, session closes gracefully.

## Combined regression on the integrated branch

- Native (Linux `--test` set): 9/9 pass including `draw-pipe-copies` (the v0.2.68
  bidirectional synchronization regression). `selective-readbacks` remains the documented
  GCC 16 compile baseline limitation, unchanged.
- Python: full discover = the seven documented baseline failures only; #92 validation tests
  OK (1 environment skip); precompile tests 16/16; updater + release-receipt contracts pass.
- Frontend: `tsc --noEmit` clean, 39/39 tests; production `dist/` built.
- ES/EN: real worker `state.get` serves the Spanish catalog (`Pipelines en caché`,
  `Replay mejorado (experimental)`, `Última precarga`…); policy-excluded technical strings
  stay English by design.

## Packaging status

- Inputs verified on the branch: `productVersion` 0.2.69, frontend production `dist/`
  built, `recomplauncher.json` present, receipt/updater contract tests pass,
  `packaging/linux|windows` scripts and smoke tests unchanged and present.
- The Windows zip and Linux tarball build on the established CI workflows
  (`order1886-go-package.yml`, `order1886-go-linux-package.yml`); this machine has no Go
  toolchain or PyInstaller, so no package was assembled locally and none was faked. The
  receipt (`packaging/order1886_release_receipt.py`) needs the CI workflow run id.
- Packaged-launcher functional proof (Precompile button in the shipped UI, not the dev
  frontend) is scheduled as a publish-gate step: install the CI package and run the same
  worker-level checks recorded above. NOT DONE, NOT CLAIMED until then.
- Nothing published: no tag, release, preview, PR or push.

## F1 gate on the integrated runtime — RUNTIME-VERIFIED

Full scripted sequence on `4678fb17…` (`runs/f69A`, screenshots in
`~/Projects/order1886-issue71-evidence/runs/f69A-work/`): F1 opens the complete Graphics
tab (render resolution, Upscaling, Sharpening, cinematic bars, HDR block, overlay toggles,
Mods tab, Choose/Change/Close F1-Esc hints) over live Chapter VI gameplay; FPS counter
toggled from the menu and with F9 (overlay visibly appears/disappears); Options pauses
while the menu is open and Escape restores input and gameplay; exiting with the menu open
persisted `show_fps=0` to `runtime.ini`; session exit 0, no device loss. No F1 regression.
