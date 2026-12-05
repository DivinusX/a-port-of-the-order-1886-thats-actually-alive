# Consolidated candidate — Windows validation summary (2026-12-05)

Branch `perf/stutter-frame-pacing`. Final verified code checkpoint `43f21a2` (candidate
runtime built at revision `3950284`). Previous optimization baseline `2083ef0`; published
production `v0.2.71` (`620acb6`).

## Candidate build identity
- Runtime `out/order1886-runtime.exe` SHA256 `cfc94ffa…` (138,381,312 bytes), built by
  `build.sh --test` from revision `3950284`. Compiler clang 23.1.6 (MSYS2 clang64), LTO off.
- `source_dirty: true` in the manifest is the documented CRLF/autocrlf artifact of this dev
  worktree (CLAUDE.md), not a source change; the packaged release must be built from an LF
  checkout. Exe bytes verified stable across the final swaps (`restored: CFC94FFA…`).
- **62/62 native checks pass** (61 baseline + the new `blob-index-test`, 15 R1+R2 sub-tests).

## Accepted optimizations in this candidate (all preserved)
Deferred copy-batch flush, recorder thread (with small copies on copy threads), blit
deferral, `frames_queued=1`; plus **R1 in-memory blob index** (`ORDER1886_BLOB_INDEX`,
default on) and **R2 cache-persistence reliability** (drain-on-shutdown, bounded queue, race
guard, move payloads). R1/R2 details:
`docs/verification/2026-12-05-r1-blob-index-architecture.md`.

## Controlled benchmark (A/B/C) — warm seed, same save snapshot, continue route,
native 60 FPS target, 1080p internal, FG off, instrumentation off, round-robin, medians.

| variant | n | FPS | p50 | p95 | p99 | 1% low | 0.1% low | >100 ms | worst (checkpoint) |
|---|---|---|---|---|---|---|---|---|---|
| A v0.2.71 | 1 | 45.9 | 21.45 | 27.61 | 30.77 | 32.5 | 12.1 | 6 | 2190 |
| B 2083ef0 | 2 | 53.05 | 17.81 | 21.99 | 27.2 | 37.1 | 10.7 | 8.0 | 2297 |
| C candidate | 2 | 53.05 | 17.63 | 22.08 | **24.97** | **40.05** | 10.9 | **5.5** | 2380 |

- **A → C (production vs candidate):** +15.6 % median FPS (45.9→53.05), p50 −18 %
  (21.45→17.63), p99 −19 % (30.77→24.97), 1 % low +23 % (32.5→40.05).
- **B → C (accepted baseline vs candidate):** identical median FPS (53.05), better p99
  (27.2→24.97), better 1 % low (37.1→40.05), fewer >100 ms frames (8→5.5) → **no regression;
  R1/R2 are neutral-to-slightly-positive.**
- **Checkpoint pause** (worst / 0.1 % low) is ~2.2–2.4 s across all three → **guest-bound**,
  unchanged by any of the optimizations (consistent with the ETW attribution and the R1 A/B).

Caveats (honest):
- A is a single successful sample (two round-robin v71 runs hit the exit-3 dark-boot family;
  only the long-cooldown retry entered the game). The +15.6 % is directionally strong but n=1.
- The scripted route's view-rotation mouse moves only take effect with the cursor grabbed
  (F6); not pressed in the automated route, so the steady segment under-exercises mouse-look
  rendering — uniformly across A/B/C, so the comparison is valid, absolute values mildly
  optimistic. The developer session must press **F6** to exercise it.
- Warm cache seed + identical save snapshot for all three; cold behavior measured separately
  (R1 round). GPU util / CPU critical-path from the Frame Stats telemetry are available under
  `ORDER1886_FRAME_STATS=1` (disabled for these clean runs).

## R1/R2 measured effects (from the focused rounds, same route)
- **R1**: 2256 `GetSize()` metadata queries eliminated per checkpoint load; directory scans
  reduced to the single Open build; `absent-skips` available for cold/partial caches. No FPS
  change (guest-bound pause). `ORDER1886_BLOB_INDEX=0` reproduces the legacy path exactly.
- **R2**: normal-exit queue peak 42 items / ~828 KiB, `dropped=0 failures=0`; graceful exit
  in ~2 s (f1 gate), no crash/hang.

## Correctness / regression gates (Windows runtime, actual runs — not just source/tests)
- **F1 menu**: opens/closes ×3 (panel region 37→27→37), **Insert alias** opens it, navigation
  + a settings toggle apply, **F9 pill** toggles (4→17), **exit with the menu open** persists
  settings to `runtime.ini` (`fps_limit`, `menu_settings`, `frames_queued=1` present). Restart
  reopens the menu and **reuses the cache (warm-up 371/668)**. `Overlay: menu ready (Insert or
  R3+L2)`. → `docs/…/f1gate-candidate/` screenshots + `f1gate-candidate-results.json`.
- **Graceful shutdown**: exit code 0 (not killed) via WM_CLOSE, no `Device lost`/`ring gfx
  timeout`/fault, close-to-exit 2.2 s / 1.9 s → no hang.
- **Visual frame-sequence**: candidate vs baseline steady frames white_frac **0.0000**, black
  ~0.33, mean ~37-39 — **identical luminance profile** (no corrupt/white/black anomaly); the
  candidate renders the same scene as the accepted baseline.
- Cache persistence verified on normal exit; existing shader caches + Shader Precompilation
  compatible; Enhanced Replay default-off; multiplayer isolation untouched (per-run state).

## fmt::format flag — CLOSED
Disassembly shows the flagged `fmt::format` sits behind `ShouldLog` (default threshold `warn`),
so `LOG_TRACE` formatting is skipped at runtime; the ETW samples were -O2 line/skid attribution,
not genuine overhead. No change. (`docs/…/2026-12-05-etw-stall-attribution.md` §"fmt flag".)

## Remaining limitations
- Fresh A/B/C **v0.2.71** is n=1 here (exit-3 boot family blocked two runs) — a repeated
  v71 baseline is advisable; v71 also runs only staged **in-tree** (the probe adds the clang64
  DLL path only for `out/` runtimes).
- The **developer gameplay session (#3)** is prepared but not yet run (awaits the developer:
  launch `scripts/live_session.py --runtime out/order1886-runtime.exe --session <id>`, then
  **F6** to grab the mouse, play ~5 min at the problematic locations; `--stop` ends it; no
  auto-terminate). ACCELERATE prompt observation is separate and not yet reproduced.
- **Linux/AMD is unverified** — see `2026-12-05-linux-amd-validation-checklist.md`. No native
  Linux runtime was built or run here.
- No FPS claim from R1/R2 themselves (guest-bound pause); their value is reliability + syscall
  reduction with zero regression.

Nothing pushed/merged/tagged; v0.2.72 not published. Raw evidence under
`C:\Projects\order1886-perf-evidence\{r1-blob-index,final-abc,f1gate-candidate}`.

## Developer gameplay session #3 (2026-12-05, live-20261205T172345Z, candidate `3950284`)

Developer-controlled, harness injected **no input**, game **not** auto-terminated (still up after
`--stop`). Native 60 / 1080p internal / FG off / `in_game_menu=true`. Lightweight telemetry only
(FRAME_STATS + frame-trace + nvidia-smi + typeperf + F7/F8 marker hook).

Measurement window (one F8 pair, 284.8 s of the developer's chosen route, **excluding** title/idle
menu — checkpoint loads still counted as stalls but attributed):
median **58.0 FPS**, avg **51.6**, p50 17.25 ms, p95 27.85, **p99 33.73 ms, p99.9 144.1 ms**, max
1941 ms, 1% low 29.6 / 0.1% low 6.9, 30.8% within 16.67 ms; 27 frames >100 ms, 60 >50 ms.
**70 F7 stutter marks** pressed by the developer; **2 F10 captures** (mean 17 / 24, white_frac 0.0000
— valid frames, preserved; pending the developer's confirmation of whether one is the ACCELERATE
prompt for the separate visual baseline).

Steady engine windows (79): 51.6 FPS, **1144 draws/frame, 15.8 µs/draw, GPU idle 14.8%**, recorder
blocked 0.19%, host copies 4.44%, copy threads 2.8% — **Stage-B saturation in heavy scenes** (the
standing finding). Hardware: GPU avg util 45.1% / peak 83%, no thermal/power throttle
(perf_limit_reasons empty). Spike localization: the >50 ms spikes are almost all **"busy work,
no wait attribution"** (heavy-frame CPU, consistent with the ETW conclusion); a few **GPU-tick
saturation** (~122 ms); and **one 1941 ms shader-translation/pipeline-creation stall** (a cold
compile the developer triggered — known Issue #71/#79 territory, not a new defect).

Comparison vs prior sessions (**routes differ — not a controlled perf claim**):
- #1 (build pre-blit): 182 s, mean 41.9, 13.7% within budget.
- #2 (blit-deferral build): 156.8 s, mean 49.3 / median 58.4, 32.4% within budget, 87 marks.
- #3 (candidate): 284.8 s, median 58.0 / mean 51.6, 30.8% within budget, 70 marks, p99 33.7.
Median/within-budget match #2 within the different-route/longer-window variance; no new stall
class surfaced beyond the known Stage-B saturation + one cold-compile stall. Full telemetry:
`live-20261205T172345Z/{report.html,summary.md,analysis.json,hw-gpu.csv,hw-cpu.csv,markers.txt,captures/}`.

## Benchmark-vs-gameplay reconciliation (developer-exact session live-exact-20261205T173900Z)

The developer requested the discrepancy be settled. Same exe (`cfc94ffa`, rev `3950284`), same
`state-head` copy (byte-identical `runtime.ini`: native 60 / 1080p internal / fsr1 / anisotropy 0 /
frames_queued=1), same Balanced plan, same probe flags — the ONLY delta is manual control (no scripted
driver). Developer's own 196.4 s window: **avg 47.3 FPS, median 58.4, p50 17.12, p95 30.77, p99 39.04,
p99.9 196, max 3496 ms, 1%/0.1% low 25.6/5.1, only 31.9% within 16.67 ms, 73 F7 stutter marks.**
Engine steady: 1092 draws/frame, 14.1 µs/draw, **GPU idle 30.3%**.

The controlled "53.05" is therefore NOT representative of this kind of play, and the reasons are
evidenced, not speculative:
1. **Metric definition.** 53.05 is a per-run **rendered guest-flip median** on a fixed route. The
   developer's **average** (47.3) is far below their **median** (58.4) — a heavy right tail
   (p99.9 196 ms, a 3496 ms stall). Within-budget is only ~32%, so most frames land on the 33 ms
   (2-vblank) cadence → **judder** that feels worse than any median implies.
2. **Workload.** The scripted route barely moved the camera (view pixel-diff ~18; its mouse moves
   don't rotate without F6) → fewer dynamic draws and it **reused cached shaders** (the smoke run's
   fixed path). The developer explored → **more dynamic scene + new shader variants compiled**
   (multiple "Shader translation / pipeline creation" spikes at ~66 ms) → cold-compile stalls the
   benchmark never triggered.
3. **Severe stalls from real traversal**: the 3496 ms + 627 ms + many 100–280 ms events are
   checkpoint loads / area transitions the scripted route avoided. 73 F7 marks in 196 s = a felt
   hitch roughly every 2.7 s.
4. GPU is NOT the limiter on the varied route (idle 30.3%); the average is dragged by **CPU stage-B
   work + streaming + compiles + presentation-cadence quantization**, the standing finding.

Conclusion: no build/config/power discrepancy — same binary, settings and plan. The 53.05 figure
describes a light, cached, median-based scripted sample; ~47 average / ~32% within budget is the
honest gameplay range for active play, and pacing (33 ms cadence) dominates perceived smoothness.
Future automated comparisons should report average + within-budget + stall histogram, not just a
rendered-flip median. No new optimization begun. Game left running for the developer; `sha256_stop`
re-verified unchanged.

## Final performance regression isolation — four-way manual comparison (2026-12-05)

The developer requested a controlled four-way test at the **same demanding spot in "A Lady in
Waiting"** (the area showing the **ACCELERATE** prompt) to determine whether any accepted
optimization regressed it. Tooling: `scripts/build4.py` (`4025dfd`) stages each build **in-tree**
(the probe only supplies the clang64 DLL path for `out/` runtimes), uses a **fresh isolated state
per build** (copy of the reference; the reference and the Issue #27 reproduction are never written
in place) and the **same warm shader-cache seed**, with identical clean flags: native 1080p internal
(`render_width 1920`, `resolution_profile.render_width: 1920`), 60 FPS, VSync FIFO, `presentation_filter=fsr1`,
`frames_queued=1`, `show_fps=1`, **FRAME_STATS off, frame-trace off, Vulkan validation off, no ETW,
no scripted input, no collectors**. Before each test the **running-process SHA + sidecar revision +
effective config** were verified.

| build | revision | adds | developer FPS | frametime | GPU / CPU util |
|---|---|---|---|---|---|
| A v0.2.71 | `620acb6` (`40ffb1d3`) | production | **29** | — | — |
| B e211ee0 | `e211ee0` (`3acbd243`) | deferred flush + recorder thread + small copies | **42** | — | — |
| C 2083ef0 | `2083ef0` (`c210a169`) | + blit deferral | **43** | 23.2 ms | GPU 31% / CPU 49% |
| D candidate | `3950284` (`cfc94ffa`) | + R1 blob index + R2 persistence | **49** | 20.5 ms | GPU 39% / CPU 49% |

**Conclusion: no regression — a monotonic +69% improvement (29 → 49).** The decisive step is
**A→B (+13 FPS)** from the recorder-thread + deferred-flush + small-copies set; **B→C (+1)** shows
blit deferral is neutral in this scene (it targeted recorder sync drains, not this path); **C→D
(+6)** is within single-reading manual variance — **R1/R2 do not touch the render path**, so D is
best-characterized as **equivalent to C (≈43–49)** rather than a further 6 FPS gain. The developer's
earlier "~55 FPS" recollection was a lighter moment/route, not this demanding spot.

**Bottleneck classification (this scene):** at 43–49 FPS, **GPU util 31–39% and CPU 49% are both
under-utilized**, the frametime trace is **flat** (not spiky), GPU is **not** thermal-throttling
(72–73 °C) and there is **no power-limit reason**. So the scene is **neither GPU-bound nor aggregate
CPU-bound** — it is limited by the **single-threaded stage-B submit/recording critical path +
presentation cadence** (the standing "stage-B saturation" finding; aggregate CPU 49% ≈ 1–2 of 16
cores busy). Per-window classification from the earlier `live-exact` telemetry agrees: heavy windows
are **CPU/stage-B-bound** (submit 26–28 ms > 16.67 ms budget, submit thread 0% idle, GPU starved),
light windows are **VSync-capped at 60** (both sides with headroom), and **GPU-bound intervals are
essentially absent** (dGPU idle most samples, boosts to 1815 MHz when used).

**Remaining realistic optimization potential:** the gap from ~49 to 60 in this demanding spot is the
**stage-B serial submit path**, which prior rounds established cannot be meaningfully improved
without parallel draw recording — an owner-decision item explicitly CLOSED earlier
(`perf/parallel-draw-recording`, f348fa2). No further single-op lever is supported by the data.

**ACCELERATE prompt:** visible at this spot in build D; preserved for the separate Issue #27 visual
baseline comparison, not mixed into these performance numbers.

Caveats: single developer-reported readings per build (not medians); first-visit cold shader compiles
possible; the C→D delta is within manual-measurement variance and is **not** attributed to R1/R2.
Candidate restored as the standing in-tree build (`cfc94ffa`); no engine code changed; nothing pushed.
Evidence: `C:\Projects\order1886-perf-evidence\build4\{A,B,C,D}-result.txt`, `verify-*.json`, isolated
`{A,B,C,D}/state|probe`; Issue #27 reproduction (`live-exact-20261205T173900Z`) untouched.
