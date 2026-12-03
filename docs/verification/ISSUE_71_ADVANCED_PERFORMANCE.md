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
