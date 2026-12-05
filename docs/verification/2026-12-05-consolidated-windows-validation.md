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
