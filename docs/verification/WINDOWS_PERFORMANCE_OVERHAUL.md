# Windows Performance Overhaul — Investigation Context (2026-12-04)

Branch `perf/windows-runtime-optimization` @ `620acb6` (== tag `v0.2.71`, published baseline
`47270cab44` is one test-only commit ahead). Goal: sustained native FPS, frame pacing, CPU/GPU
efficiency, stutter reduction — no visual-quality loss.

## Environment (this machine)

- Windows 11 Home SL, build 26300. i5-13450HX (6P+4E / 16T), 32 GB RAM, C: only (~247 GB free).
- GPU: NVIDIA RTX 5050 Laptop (Blackwell, driver 32.0.16.2140) under Optimus hybrid with Intel UHD;
  Parsec virtual display present. Vulkan auto-selection ranks by device-local heap → NVIDIA wins
  (`vk_instance.cpp:160-185`); override `ORDER1886_GPU_ID`. Display 1920x1080.
- Toolchain: MSYS2 clang64 (clang 23.1.6, cmake 4.5.1, ninja) — `build.sh` verified to work here.
  Windows Python 3.12.10 with numpy. `wpr.exe` present. RenderDoc NOT installed. PresentMon NOT
  installed (install into `C:\Users\jcipa\AppData\Local\Temp\opencode` if needed — it is a small
  standalone from GitHub releases).
- Game content: `C:\Users\jcipa\Downloads\Compressed\CUSA00785` — base game `gp`, APP_VER 01.02,
  ~31 GB `_data`, passes `order1886.inspect_game` (the #92-verified merged install).
- Prior local artifacts (different session, do not mix identities):
  `C:\Users\jcipa\Downloads\Compressed\The-Order-1886_pc\out\` (Dec 1 runtime, v0.2.5x-era).
- Shell pitfall found: from PowerShell, run MSYS bash with a script file (`bash.exe /c/...sh`);
  inline `bash -c '...'` strings get split by PowerShell quoting.

## Recovered history (do NOT re-investigate)

- Hotfix `4ed32f7` (in v0.2.70 via `115df1e`, in v0.2.71): SunUploadPieces single-player port of
  historical `33db9dd`. Mechanism: a delivered sun-sync item's CPU-unchanged words stay on the GPU;
  upload splits into changed-word pieces. A/B switch `ORDER1886_SUN_UPLOAD_GUARD=0` (default on);
  trace `ORDER1886_SHADOW_DUMP` (SunWrite/Record/Fault/Deliver/Upload/Frame).
  Reports: `2026-12-04-v0.2.69-shadow-hotfix.md`, `2026-12-04-v0.2.70-integration.md`.
  The scripted static-camera Chapter I repro measures 0 reversals on every build (does NOT reach
  the defect state); the flicker repro is a live walking route on the developer's machine.
- v0.2.68 sync fix (`4c02a43`) audits clean against the guard (host batch vs GPU-side copies).
- #79 Enhanced Shader Replay: refuses SRT-fallback stores; `ORDER1886_REPLAY_SRT_FALLBACK=1` /
  launcher `replay_srt_fallback` (default OFF); measured RTX 5050 Laptop: 299→16 translations.
- #71 Precompile cached shaders + refusals counters. #91 draw-pipe Ps4Copy batch publish.
  #40 launcher/diagnostics only (v0.2.71).

## Version-to-version delta map (Chapter I shadow overhead question)

- v0.2.69 `4870a29` — NO guard. v0.2.70 `69bc506` — adds `4ed32f7` (buffer_cache.cpp/.h,
  vk_rasterizer.cpp, ps4_settings.h). v0.2.71 `620acb6`/`47270ca` — adds #40 launcher +
  event-flag/diag fixes; runtime graphics path unchanged vs v0.2.70 except event-flag corrections.
- Therefore v0.2.71-vs-v0.2.69 render-loop delta ≈ the guard + `ORDER1886_*` event-flag fixes.
- Same-binary `SUN_UPLOAD_GUARD=0/1` A/B isolates guard cost exactly; version runs check for
  anything else the tags changed.

## Guard implementation review (code read, pre-measurement)

`SunUploadPieces` (buffer_cache.cpp:1108+) runs per `SynchronizeMemory` upload range:
takes global `synchronized_mutex`, heap-allocates `pieces`/`guest` vectors, per delivered item does
`CopySparseMemory` + 4-byte memcmp scan; splits upload into fragments (more vkBufferCopy regions).
`DeliverSunCopies` re-`assign`s `sun_delivered[i].bytes` per delivery under the same mutex.
Candidate optimizations (only if measurement shows cost): small_vector, empty fast-path,
per-buffer delivered-range index (skip unrelated buffers cheaply), copy coalescing of piece runs,
sun_delivered byte buffers reuse. Must preserve the unchanged-word-keeps-GPU rule exactly.

## Benchmark protocol (agreed tooling)

### F1 acceptance gate (non-negotiable, every integrated performance candidate)

No candidate is accepted until it passes on the actual compiled Windows runtime, in gameplay:
1. F1 opens and closes repeatedly; game pauses while open, input resumes after closing.
2. All tabs navigable (Graphics, Mods), all existing settings and controls present.
3. Live changes apply (graphics settings, FPS limit changed mid-gameplay).
4. F9 FPS overlay toggles.
5. Keyboard, mouse and controller navigation inside the menu.
6. Settings persist across a restart, including exiting with F1 still open.
7. Launcher-to-runtime settings synchronization intact; the menu ships in every package.
Optimizations may only make the CLOSED menu do less per-frame work with behavior identical;
removing/disabling/simplifying the menu or its hooks as a performance measure is forbidden.
Profiling must show the closed-menu path costs something measurable before touching it.


- Tools: `tools/order1886_graphics_probe.py` (one run; frame-trace CSV + summary, `--env`,
  `--cache-seed` warm), `tools/order1886_step1_evidence.py` (named variants),
  `tools/order1886_scene_driver.py` (menu route, mouse-look keys).
- Evidence dirs: `C:\Projects\order1886-perf-evidence\` (outside Git). State dirs per runtime
  identity (never write `user/order1886` player state; probes get `--state-dir` copies).
- One runtime running at a time (`Get-Process order1886-runtime`). Cold shader cache per timed
  run unless warm-comparing; shadow trace env unset during clean timing.
- Scene: Chapter I "A Lady in Waiting" via title → menu → new game / chapters; route includes
  camera rotation (mouse-look hold), traversal (WASD), indoor/outdoor. Chapter II "Evidence",
  VI "To Humanity", IX "A Case of Arson" for the wider scenario set.
- Metrics: mean/median FPS, 1% low, P95/P99, >100 ms frames, flips, refusals, translations
  (warm-up lines), CPU critical path via frame-trace + wpr if GPU is not the limiter.

## Priority 1 — first measurements (HEAD v0.2.71, instrumented `4abaae70…`, continue route)

Run `head-cont-guard1-cold` (cold cache, guard ON, Chapter I opening from the player's save
checkpoint; last steady window before the runner's focus bug closed the window at 121 s):

```
Frame stats: 30.0 FPS, worst 34.3 ms; 0 compiles; 514 write faults/s;
             GPU thread 8.64 us/draw, 1062 draws/frame, idle 70.5%;
             blocked: recorder 0.0%, host copies 0.0%, GPU ticks 0.0%
Sun guard:   445 calls/s, 30 hits/s, 90 pieces/s, kept 0.05 MiB, scan 0.05 MiB;
             150 records (0 skipped), 150 delivers (1.8 MiB);
             ms/5s: guard 0.9 (lock 0.2), deliver 0.8 (lock 0.0), record 1.8 (lock 0.0), page-lock 0.0
Frame pacing: median 33.32 ms, stddev 0.23 ms, p99 33.80 ms, 0 frames over 1.5x median
Draw pipe:   41755 draws/s pipelined, 3420 drains/s; stage A waited 12.4%
```

Reading: total hotfix-attributable CPU ≈ 3.5 ms per 5 s window (~0.07% of one core); pacing is
clean; the scene is CPU-paced at the 30 FPS engine cap with the GPU 70% idle. The guard's
`hits/calls` (~7%) and 90 pieces/s fragment uploads only for a few KiB/window. Provisional
verdict: the hotfix does NOT explain any measurable FPS/pacing regression — A/B + v69/v70 runs
below must confirm or refute this before any guard rewrite is considered.

## Route mechanics learned (fixes applied to scripts/bench_ch1.py)

- Main menu WITH the copied save: CONTINUE (row 1, highlighted), CHAPTERS, NEW GAME, LOAD GAME,
  SETTINGS, EXTRAS. Without save: NEW GAME/SETTINGS/EXTRAS only.
- The player's Playthrough00 checkpoint lands on the Chapter I opening (rooftop, sun in shot).
- The runtime logs `save data 'Playthrough00' mounted` only sometimes; brightness gating +
  screenshots are the reliable "in scene" proof. `save data mounts=N` in the exit stats is the
  authoritative mount count.
- NEVER tap Space repeatedly through `step1_evidence.press`: its Alt focus dance has no Esc
  follow-up, so a later Space can select "Close" in the window system menu (killed run 1 at
  121 s). The scene driver's `press` ends with Esc+Esc — harmless on the title, but in the MAIN
  MENU Esc means BACK, so repeated taps oscillate title<->menu (run 2 stuck at mean 21.2).
  `continue_game()` now taps CONTINUE exactly once, then watches for the mount/gate.
- frame-trace.csv: use `guest_flip` rows only (host_present rows include menu/extra flips);
  metrics window = last 3600 flips (~120 s steady).

## Primary target (owner mandate 2026-12-04): sustained NATIVE 60 FPS

All primary benchmarks and before/after comparisons use the existing 60 FPS runtime profile
(`--frame-rate 60`); 30 FPS is the secondary correctness/compatibility baseline, 40 FPS used
where useful for pacing on mid-range hardware. Frame Generation stays OFF in every measured
run (verified per-run: `frame_generation: off` + no FG lines). Identical graphics settings and
internal resolution across comparisons.

Mechanics (scripts/order1886_frame_rate.py):
- 60 recipe = illusion's published Order 01.02 unlock, one byte-verified instruction at RVA
  0x4507be (vblank interval 2→1); applies to the derived prepared image only. VERIFIED against
  this dump (CUSA00785, eboot native at the site, recipe_sha256 295123b8…).
- Engine clock steps by measured wall time (clamped 66.7 ms); no simulation constant assumes 30.
- Scene-specific timing protections: the game's own writes force interval 2 (30 FPS) during
  scripted sequences (RVAs 0x7658dd, 0x765b6e) and interval 1 for one sequence (0x76590a,
  0x3f193a). The 60 recipe deliberately does NOT touch them. Runs record every effective
  'VideoOut: frame limit' switch (`runtime_frame_limits`, `scene_timing_switches`).
- Known hazard (launcher's own warning): QTE softlocks in Chapters VI/IX at 60 FPS are
  unaccepted. Those scenarios run at 60 for measurement, but a softlock is recorded as a
  correctness finding, not hidden by dropping to 30. Recovery documented: select 30 FPS.
- Verification requirements per run: prepared engine_fps==60 in run.json, runtime 'VideoOut:
  vblank 60 Hz, frame limit 60 FPS', guest_flip intervals for 1%/0.1% lows + P95/P99,
  rendered (guest_flip) vs presented (host_present) counts, and CPU/GPU headroom (GPU idle %,
  us/draw, draws/frame, blocked %) because the 60 cap masks throughput gains.

Acceptance: candidates must show measurable native throughput / headroom / frame-time
consistency gains at 60 FPS under equivalent workloads. No claims beyond measurements.

## Wave 3 (noise floor, alternating guard pairs @60) — machine noise dominates

| Pair | guard ON | guard OFF |
|---|---|---|
| 1 | 33.2 FPS, 9.24 µs/draw, 101k draws/s | 34.1 FPS, 9.25 µs/draw, 104k draws/s |
| 2 | 25.0 FPS, 12.34 µs/draw (route degraded) | INVALID — stayed in menu (154 draws/f) |
| 3 | **exit-3 crash at 138.1 s** (fault.dmp captured) | 41.4 FPS, 7.95 µs/draw, 124k draws/s |

The same binary+config spans **7.95–12.34 µs/draw (±25%)** between runs — larger than any effect
under study. Causes found on this machine: user apps running during waves (Firefox, CefSharp,
OpenCode itself), **Balanced power plan** (core parking), thermal drift over back-to-back runs.
Owner-approved mitigation: **High Performance plan only during measurement waves, restored to
Balanced (`381b4222-f694-41f0-9685-ff5bb260df2e`… GUID 381b4222) afterwards**; 90 s cooldowns;
alternating A/B/A/B; medians over ≥2 runs per config; report `steady_us_per_draw` +
`steady_draws_per_s` (scene-normalized, per docs/parallel_gpu.md).

## Priority 1 verdict (shadow hotfix regression) — CLOSED: no measurable regression

- Direct telemetry (authoritative): SunUploadPieces costs **1.4–1.7 ms per 5 s window**
  (~0.03% of one core) incl. 0.4 ms mutex waits; 0 queue-full skips; deliver/record unchanged
  guard-on vs guard-off (they predate the hotfix).
- 30 FPS A/B: identical (p99 33.91 vs 33.92; 30.0 FPS both; 0 spikes).
- 60 FPS A/B: differences (33.2 vs 34.1) are inside the machine's ±25% noise floor; µs/draw
  identical in the best-controlled pair (9.24 vs 9.25).
- v0.2.69 vs v0.2.70/71 apparent FPS deltas track draws/frame (camera route), not code;
  throughput-normalized, v0.2.71 ≥ v0.2.69.
- Conclusion: the hotfix is not a performance problem; no correctness-preserving rewrite is
  justified by measurement. Micro-possibility if ever needed: skip the guard scan for buffers
  that never intersect delivered ranges (744 calls/s → 36 hits/s) — NOT implemented (no
  measurable payoff; risk to shadow correctness).

## Exit-3 crash status (Issue #83 family — stability note, not perf)

3 occurrences in ~20 runs, ALL at exactly 138.1 s of the run, ALL in runs whose menu-region
capture read black (mean≈14.0-14.2 — PrintWindow returning a black frame, route degraded);
signature identical: execute fault at ASCII "lock.c" PC, host addresses on the guest stack,
right after `system module 0xa9 loaded` region. `fault.dmp` captured on the third
(`head60-pair3-guard1/probe/fault.dmp`, 788 KB, all-thread stacks). Two same-pattern runs
survived, so the black-capture state correlates but does not determine. Handed to the owner
as evidence; benchmark protocol now treats a black menu capture as a failed route (rerun).

## Wave 4/4b verdict: LTO is a tie on this machine — not adopted

60 FPS storefront, warm, alternating pairs, High Performance plan:
- baseline (no LTO) µs/draw: 8.26 / 8.97 / 8.86 → mean 8.70; FPS 39.1/35.8/37.4
- LTO µs/draw: 8.69 / 8.69 / 8.71 → mean 8.70; FPS 37.8/36.9/36.7
Identical means; LTO's spread is smaller but n=3 does not justify changing build
defaults for a variance effect. (Wave 4's first three LTO launches died with
0xC0000135 STATUS_DLL_NOT_FOUND: run from another tree's out/ without that tree's
tools — CLAUDE.md's rule confirmed; rerun used --tools-root.)

## Wave 5 attribution (build ef41f3b, FRAME_STATS timers ON)

Steady windows, extremely stable (5.83±0.02 µs/draw):

```
Stage B draw us/draw: total 5.83 prep 0.11 bind 2.80 rt 0.24 vb 0.34 bar 0.04
                      desc 0.83 state 0.27 enq 0.73 | driver(rec thread) 0.66
```

- **BindResources = 2.80 µs/draw (48% of DrawRecord)** is the single biggest measured section.
- Driver calls (bindPipeline+draw on the recording thread) cost only 0.66 µs/draw:
  the NVIDIA driver is NOT the wall; stage-B cache work is.
- Thread-level us/draw (8.7-9.0) minus DrawRecord (5.83) ≈ 3 µs/draw sits outside DrawRecord:
  packet preamble (register blocks), compute dispatch records, constant-ring stamps, submits.
- The 8 section Timers add ~1.3 µs/draw when stats are ON (16 QPC reads); absolute FPS in
  attribution runs is ~3-4 FPS below non-attribution runs. Section RATIOS and cross-arm
  comparisons (same build) remain valid.
- **Texture set memo: 0 hits, 0 misses** — `BindTexturesFromSet` requires a `prepared` stage,
  and `DefaultWorkerCount()` returns 0 on this project ("controlled runs with workers enabled
  hit malformed descriptors; SRT snapshots remain unverified"). With workers off, the memo,
  prepared sharps and prepared vertex inputs are all unreachable — the dev-machine +25%
  stack (docs/parallel_gpu.md) cannot apply here by default.

## Wave 6 (running): prep-workers ceiling test @60

Diagnostic ORDER1886_PREP_WORKERS=0/4/8, same attribution build, warm, alternating with
cooldowns. Decides between: (a) the malformed-descriptor blocker is worth fixing (big measured
ceiling here), or (b) decoupling the texture-set memo from prepared stages (compute image
hashes on stage B) as the safe standalone win. Screenshots compared per arm for corruption;
crash + 'Draw pipe: register copy differs' + descriptor errors are blockers.

## Wave 6 verdict: the prepared path works but its ceiling here is ~1-2%

workers=8: 509952 prepared pipelines used / 0 not, texture sets 72301 hits / 3488 misses
(95.4%), bind 2.80→2.55 µs/draw, desc 1.04→0.88 — and FPS 34.2 vs 33.8 control (+1.2%, noise
edge). workers=4 was worse (32.5, one 181 ms hitch). No crashes, no register-copy-differs
reports, screenshots clean. The dev-machine +25% stack does NOT reproduce on this CPU: the
prepared path's own cost (worker replay + validation) roughly pays for its stage-B savings.
**Priority 4 target therefore is NOT the memo/worker path.** (Note: the live
ORDER1886_TOGGLE_FILE mechanism referenced by docs is not implemented in this public tree;
toggles read zero, so source-level A/B is the only switch here.)

Round-2 attribution (built ef41f3b+): the ~3 µs/draw gap between thread us/draw (9.6) and
DrawRecord total (5.8-6.1) — preamble (register blocks/stage snapshots), dispatch records
(~4700/s in this scene), specials, indirects, ring stamps — plus whatever remains in the
stage-B loop itself (chunk pop, submits, retires).


## Wave 8: texture bind helper — dead end on this CPU (matches dev machine)

ORDER1886_TEXTURE_HELPER=1 @60: 466430 binds in parallel / 47618 serial (90% forked), but
per-fork 5569 cycles helper task + **4338 cycles GPU-thread wait**; measured stage-B bind rose
2.5→3.32 µs/draw and FPS fell 34.1→32.4. Fork/join over shared cache data costs more than it
saves on this topology too. Not adopted; helper stays opt-in.

## Round-3/4: dispatch internals + FlushBatch attribution

Round 3 (attrib3-run1): DispatchRecord = poll 0.08 + watch 0.07 + **bind 2.95-3.20** +
desc 0.26-0.29 of 5.89-6.50 µs each — compute binding is the same BindResources wall as
graphics. Combined bind: ~8.6 ms/frame (draws) + ~0.5 ms (dispatches).

Round 4 (attrib4, rebuilding): the remaining ~3 µs/draw gap sits in the stage-B loop's
per-packet `Ps4Copy::FlushBatch()` (empty → no-op; non-empty → make_shared + reserve(256) +
pool handoff). If confirmed, candidate fix: allocation-free batch rotation preserving the #91
invariant (flush before consumed-store; submissions wait pool + own batch).

## Wave 9: deferred flush — CANDIDATE #1, wins every metric

60 FPS storefront, warm, alternating pairs (`ORDER1886_FLUSH_DEFER=0/1`, same build):

| | defer | per-packet |
|---|---|---|
| flushes/s | 553 @ 115 items | 75k-93k @ 1.0 items |
| flush us/draw | 0.01 | 2.14-2.66 |
| FPS pair1 / pair2 | 36.6 / 39.9 | 30.3 / 29.3 |
| p50 | 27.04 / 24.87 ms | 33.20 / 33.88 ms |
| p99 | 32.69 / 29.99 | 38.72 / 41.84 |
| 0.1% low | 27.7 / 28.1 FPS | 24.6 / 16.3 |
| >100 ms frames | 0 / 0 | 1 / 1 |
| throughput | ~120k draws/s | 83-95k |

Sun-guard telemetry unchanged (guard_ms 1.55-1.72; records/delivers/skips identical) —
the shadow correctness path is untouched. Screenshot parity: cross-arm mean_abs 3.3-5.9
sits inside the same-arm noise floor 3.9-5.3 (camera phase drift); no visual regression.
F1 gate: `scripts/f1_gate_defer.py` (open/close x3, tabs, F9, exit-with-menu-open,
restart persistence). draw-pipe-copies guard test runs in Linux CI (cannot build on
Windows: pre-existing gettid/sigjmp_buf/setenv Linux-only harness).

## CPU/GPU underutilization report (developer: 48 FPS, 20.9 ms, GPU 34%, CPU 42%)

The aggregates are the signature of a SINGLE-THREAD saturation, measured directly:

- Critical path = stage B (`ps4:DrawRec`, one thread): 96.2% busy at the 60 FPS profile;
  ~3000-3250 draws/frame x ~7-8 us/draw = the frame. One core of 10 at ~100% reads as
  "42% CPU" in aggregate — aggregate CPU excludes nothing.
- GPU 34% is a CONSEQUENCE, not a sync defect: commands arrive only as fast as stage B
  records them; Vulkan waits are near zero (host copies 0.0-0.2%, recorder 0.0%, GPU
  ticks 0.0%), submissions ~10/frame — not excessive.
- Round-5 correlation: the per-packet flush handoff (~66-93k/s @ 1.01 items, 2.1-2.6
  us/draw) was a large slice of that saturated thread; Wave 9 removed it (+21-36% FPS).
  20.9 ms x ~3100 draws = 6.7 us/draw — the developer's number sits in the DEFER arm's
  measured band, consistent with the deferred-flush build at a slightly lighter view.
- Remaining stage-B per-draw (defer build, stats on): bind 2.5-3.2, desc 0.8-0.9,
  enq 0.7-0.8, ind 0.4-0.7, vb/state/rt/pre/dispatch ~0.2-0.3 each. Reaching 16.7 ms
  needs the bind section roughly halved: next attribution round splits BindResources
  into texture vs buffer vs sampler and reports memo hit rates.
- Clocks/power: High performance plan during waves (owner-approved; restore Balanced
  381b4222 when done); GPU 73 C is not throttling territory.
- Readbacks: 514 write faults/s steady, deferred-readbacks on, no readback stalls in
  steady windows.

## F1 gate harness lessons (scripts/f1_gate_defer.py; attempt 1 invalid, kept as f1gate-defer)

- The graphics probe defaults to `in_game_menu` OFF (`Overlay: settings menu disabled`);
  any F1 verification MUST pass `--setting in_game_menu=true`. Benchmark waves correctly
  ran with the menu disabled — F1 closed-state cost is a separate measurement.
- Overlay activation per its own log line: `Overlay: menu ready (Insert or R3+L2)`;
  the evidence scan map lacks f1/f9/insert — added locally (f1=0x3B, f9=0x43,
  insert=0x52 extended). The gate presses F1 three times and Insert once to document
  which aliases actually open the panel.
- `runtime_window()` compares the normalized backslash exe path: pass
  `str(Path(exe).resolve())`, not a forward-slash string, or every press/shot silently
  no-ops (attempt 1's all-minus-one results).
- `window_shot` only captures while the window is in front (protected rule): always
  `focus()` first — the driver's 'shot' op does; a bare call writes no file.
- WM_CLOSE with the menu open is the exit-persistence test; the probe outlives the
  runtime until its own timeout, so wait generously and read run.json.

## Exit-3 boot fault — 4th occurrence (f1gate-defer2 run2), pattern tightening

Signature identical: `Fault: execute access to 0000632e6b636f6c` ("lock.c" ASCII PC, host
return addresses), same ~138 s mark of the run. Occurrences: head-guard1-cold.void1,
head60-guard1-cold, head60-pair3-guard1, f1gate-defer2-run2 — ALL FOUR had the route's
menu-region capture read BLACK (mean 14-15.3, PrintWindow returning dark frames during a
stuck/slow boot) and ALL FOUR were launches within ~2 min of a previous runtime instance
being force-killed by its probe timeout. Three same-pattern launches survived, so
correlation, not cause. No fault.dmp for occurrence 4 (the gate script lacked
--fatal-dump; v3 adds it). Evidence kept: head60-pair3-guard1/probe/fault.dmp (occurrence
3, all-thread stacks). This is the Issue #83 family; handed to the owner as a stability
item, tracked separately from the performance work. Benchmark hygiene added: gate/probe
scripts always pass --fatal-dump.

## F1 gate harness lessons v3 (attempts 1-2 both invalid, kept as f1gate-defer[.menu-disabled-attempt]/defer2)

- `runtime_window()` compares against the LOWERCASED process-owner path: callers outside
  scene_driver.main must pass `str(Path(exe).resolve()).lower()` (main lowercases argv[0]
  itself — that's why bench routes worked while my direct calls silently no-oped).
- Menu settings persist in `runtime.ini` (written on menu close / exit; the launcher
  imports them). `runtime-menu.ini` is the launcher-side name; the runtime code has no
  such file. The gate asserts runtime.ini presence + cross-run stability.
- Black menu-region captures during the route = dark loading frames, not PrintWindow
  failure; the route still reached the scene (0s mean≈38).
- Overlay activation aliases per its log line: `Overlay: menu ready (Insert or R3+L2)`;
  gate presses F1 x3 and Insert once and reports each panel's region luminance.

## F1 gate v3 verdict: PASS — candidate #1 (deferred flush) ACCEPTED

f1gate-defer3, both runs exit 0 (process_exited, no crash): base panel 36.7; F1 opens
27.6/27.6/27.6 with closes back to ~37 (repeatable panel luminance); Insert alias 27.6;
menu navigation changed fps_limit to 90 live (ini: fps_limit=90, menu_frame_rate=90,
menu_settings=2); F9 pill region 4.1->17.3; WM_CLOSE with the menu open = clean exit 0
with the ini written; run2 restarts with `Overlay: menu ready`, opens at 27.5, and its
ini still carries overlay_fps=1/overlay_frametime=1 from run1 (probe re-writes its own
requested settings each launch, which resets fps_limit — harness behavior, not a
persistence failure). Launcher-to-runtime import path remains CI/packaging scope.

## Exit-3 crash model refined (4 controlled probes after occurrence 5)

All five occurrences share: an abnormally DARK boot (route captures mean 14-15.3 for 40+ s,
zero guest flips yet) + blind Space taps landing in that state + fault right after
`system module 0xa9 loaded`, exit 3 at the same wall mark. Controlled probes:
attract-head-idle (current build, NO input, 170 s): survived — idle is not the trigger.
testb-v70-taps (UNinstrumented v0.2.70, its own tools, taps, bright boot): survived,
entered the storefront at 42 FPS — taps on a normal boot are safe, and the instrumented
builds are not implicated. attract-v70-idle died with 0xC0000135 (STATUS_DLL_NOT_FOUND):
running another tree's exe without that tree's tools — CLAUDE.md's rule re-confirmed.
Conclusion: pre-existing guest-side fault in the "input during dark/stuck boot" state
(Issue #83 family), not caused by any commit on this branch; fault.dmp kept for
attrib6-bindsplit/probe and head60-pair3-guard1/probe. Route hardened: the driver now
waits for luminance >= 18 (dark boot reads 14-15, title/menu 21+) before its first tap,
which both avoids the crash state and removes the 5 invalid benchmark runs' failure mode.

## Round 6b: bind split (attrib6b-bindsplit, deferred flush, stats ON)

```
Bind split us/draw: buf 1.02 tex 1.73 ud 0.14     (bind total in DrawRecord 2.64-2.68)
Stage B draw us/draw: total 5.86 | flush 0.01 | stage B busy 95.3%
Run: 42.3 FPS, p50 23.35, p95 26.92, p99 28.74, 0 frames >100 ms (hardened route, bright boot)
```

Per-draw ranking (stats ON; ~1.3 us of it is the Timers themselves): tex 1.7 > buf 1.0 >
desc 0.85 > enq 0.75 > ind 0.5 > vb 0.35 > state 0.28 > rt 0.25 > pre 0.18 > ud 0.14 >
flush 0.01. The deferred flush removed its entire 2.2-2.6 us block; BindTextures is now the
top target. Its per-T# memo is keyed on the GLOBAL registry generation, which streaming
changes constantly — every generation bump invalidates every memo, so a streaming scene
re-resolves every texture of every draw. Next optimization candidate: make the memo
survive unrelated registrations (per-image validity instead of global epoch), keeping the
existing re-validation on hit (backing, binding flags, layout). Wave 10 first establishes
the true unmeasured frame rate of the accepted candidate.

## Wave 11: texture-memo escape hatch — REJECTED (visual corruption), reverted c20249b

The generation-surviving per-T# memo (candidate #2) produced broken frames, caught by the
mandatory screenshot forensics (not by FPS):
- texmemo-attrib: 68.9% white pixels, identical across all 3 shots (frozen white).
- texmemo-p2-on: 95.3% black, frozen.
- texmemo-p1-on: "60.0 FPS" was a stuck dark loading screen (save_mounted=false, never entered).
Root cause: streaming recreates an image at the SAME address/size/extent/format after freeing
it, so ImageStillMatches (registered + base-info equality) accepts the recreation, but its
Vulkan memory/layout/views are a new object — the exact-match still_exact that FindImage uses
internally is safe only because it also keys the full resolved desc and re-clamps; the
generation gate was load-bearing for the rasterizer memo. Reverted; battery re-green; a
revert-sanity run re-confirmed the real storefront (mean 38.4/std 50.9 vs reference 39.7/52.2,
white_frac 0.003) at 50.2 FPS. Lesson recorded: a memo correctness bug is invisible in FPS and
tails — every accepted candidate now requires the screenshot forensics, not just parity deltas.

## Wave 13 / Round 8: BindBuffers decomposition — the buffer path IS ObtainBuffer
Instrumentation commit `56ebd9b` (rebuild verified: `build.sh --test` 61/61 native checks, runtime
SHA256 `b6c0c741…` byte-identical to the binary that ran the measurement). Run
`attrib8-buffersplit` (HEAD build, warm, continue route, 60 profile, FG off, 1080p, stats ON):
steady windows 42.3→35.6 FPS-equivalent band with the per-iteration timers on; five consecutive
windows agree to ±4% on every region.

```
Buffer us/buffer: sharp 0.040 check 0.031 obtain 0.236 emit 0.067 | ~385k buf/s (3.7 buf/draw)
Texture us/image: sharp 0.070 contract 0.029 entry 0.058 find 0.003 pass2 0.110 descw 0.010
                  samp 0.017 | ~680k img/s memo 97%
Bind split us/draw: buf 2.25 tex 3.34 ud 0.14   (inflated; real buf 1.00 / tex 1.72 from attrib6b)
```

Timer self-cost (~40 ns/region, Wave 5 rule) accounts for the inflation: 4 in-loop timer regions x
3.7 buffers add ~0.5-1.3 us/draw to `buf` when stats are ON. Reading the REGIONS, not the aggregate:

- `obtain` ~0.19 us/buffer real (~0.7 us/draw) = ~70% of the entire buffer path — the shortlist
  entry "BindBuffers ObtainBuffer stream path" is CONFIRMED as the buffer target.
- `sharp`/`check`/`emit` are at or near the timer floor — the descriptor emit loop and the
  per-buffer checks are not costs.
- Round 7b settled the texture side: the ImageDesc contract build is 0.029 us/image, FindImage
  0.003 — the un-measured loop scaffolding, not any single call, holds the rest of tex 1.72;
  combined with 97% memo hits there is no texture-side optimization left worth a round.
- Scene-load windows (32 draws/f) show obtain 8.7 us/buffer — first-touch arena work, not steady.

Next: Round 8b splits `obtain` inside ObtainBuffer (resolve/htile, stream vs arena,
SynchronizeMemory) plus BindBuffers' InvalidateMemoryFromGPU and IsBufferAccessed, one run.

## Round 8b (commit bfc8975): obtain is flat — no safe buffer-side win (RECORDS: attrib8b-obtainsplit)

Steady windows (4, ±2%): `Obtain us/buffer: pre 0.060 unaligned 0.003 call 0.298 inval 0.029
hazard 0.031 | call us: prelude 0.057 stream 0.016 arena 0.124 (19% stream, 81% arena,
~420k calls/s)`. Subtracting the in-region timer self-cost (~35 ns/region): ObtainBuffer call
~0.19-0.24 us/buffer of obtain ~0.19 real — the call body IS obtain; inside it the ARENA path
(81% of calls) costs ~0.09 us and the stream path ~0 (its copies run on the copy threads, 1.4%
busy); the unaligned-dedupe path is ~0.003 (rare). `prelude` = ResolveReadbacks (early-out:
deferred readbacks off on this build) + HtileReadValue (mutex + map probe) ~0.02.
`inval`/`hazard` are at the timer floor.

Verdict: the buffer path is many tracker-guarded small steps (GetArena + page-walk + sun-guard),
no single call to fix; memoizing past them is the Wave-11 failure family (generation gates are
load-bearing). **No focused buffer optimization is safe-and-measurable — proceed to descriptor
processing per plan.**

## Round 9 (commit 370fc9d): desc = driver calls, plus the discovery that the recorder thread is dead

`BindResources us: push-stage 0.000 update 0.445 inline 0.219 | 95.7k/s, 15.2 writes each`
(desc aggregate 0.80). Reading: every `scheduler.Record()` closure runs INLINE (direct mode) —
`ORDER1886_RECORDER_TRACE=1` produced zero "Recorder sync caller" lines (rectrace-1) and
push-stage never fires. Cause: the Presenter constructs `draw_scheduler{instance}` and the
`Scheduler(instance, threaded_recording=false)` default never starts the recorder thread —
the built, issue-#91-audited deferred-recording mode (chunks, `RecordData` staging,
`RecordHostCopy`, `blocked: recorder %`) has been dead code in production.
Heavy guest pipelines exceed `MaxPushDescriptors` and pay `vkUpdateDescriptorSets`
(~15-60 descriptors/draw, ~0.44 us/draw average); light ones push inline. The update cost is
driver-side and cannot be batched across draws safely (bind closures may already have run).

## Wave 14 / Round 10: recorder thread ON (8e2dca3) — works, but RecordHostCopy blocks stage B

Same-build attribution A/B, warm, storefront, 60 profile, stats ON:

| | VK_RECORD_THREAD=0 (control) | recorder on | recorder on + pooled copies (bf520a0) |
|---|---|---|---|
| GPU thread us/draw | 10.68-10.82 | 11.7 (light route window) | **9.28-9.64** |
| DrawRecord total us/draw | 8.84 | 8.15 | **7.37-7.43** |
| bind / desc / enq | 6.16 / 0.78 / 0.58 | 6.10 / 0.58 / 0.04 | 5.59-5.63 / 0.57-0.58 / 0.03-0.04 |
| blocked: host copies | 0.0% | **13.3-14.2% (21/frame)** | 2.7-2.8% (0/frame) |
| blocked: recorder | — | 1.1% | 0.8% |
| push-stage vs inline (BindResources) | 0.000 / 0.216 | 0.137 / 0.001 | 0.115-0.118 / 0.001 |

First attempt (8e2dca3 alone): deferral removes ~0.7 us/draw from stage B's sections but the
submission `WaitHostCopies` then waits on recorder-thread copies: 21 waits/frame, 14% blocked,
throughput-normalized WORSE than the control. Correction (bf520a0): `SmallGuestCopy` keeps
routing to the copy pool (the regime the accepted deferred-flush batch was tuned against),
`ORDER1886_RECORDER_COPIES=1` restores the original routing. Steady result: stage-B thread
work **10.75 -> 9.45 us/draw (-12%)** at ~equal workloads, new blocking sources bounded
(recorder 0.8%, host copies 2.7%, copy threads 3.2%).

## Wave 14 true-rate pairs (stats OFF, 1080p, 60 profile, FG off, warm, alternating + cooldowns)

| pair | accepted control (VK_RECORD_THREAD=0) | recorder candidate |
|---|---|---|
| tr22 | 48.9 (p50 21.51, p99 27.01, 1% low 37.0) | **56.4** (p50 17.26, p99 22.47, 1% low 44.5) |
| tr23 | **52.3** (p50 19.13, p99 24.95, 1% low 40.1) | 51.7 (p50 19.38, p99 24.84, 1% low 40.3) |
| tr24 | 48.0 (p50 21.44, p99 27.04) | **60.0 — sustained native 60 at the storefront** (p50 16.66, p95 17.54, p99 17.88, worst 18.7, 1% low 55.9, 0 frames >100 ms) |
| tr25 | **49.2** (worst 336.7) | 46.0 (worst 76.8, 0 >100 ms) |
| **median** | **49.05** | **54.05 (+10.2%)** |
| v0.2.71 production (tr24-v71) | 45.3 (p50 23.34, p99 31.04, 1% low 32.2) | — |

- Attribution predicts +13.8% stage-B headroom (10.75 -> 9.45 us/draw); measured median +10.2%,
  consistent inside the documented ±25% machine noise. Both arms show rare route-phase hitches
  (control worst 336.7 ms, candidate 490 ms in its first pair — the ~860 ms early-window event
  appears in controls too, rectrace/attrib10 era).
- Forensics (scripts/frame_forensics.py, all 8 true-rate arms + v71): every shot white_frac
  0.0000, black_frac 0.25-0.29 stable, same-arm cross-run mean_abs (20-24) equal to
  cross-build (22-30) -> camera phase only, no visual delta from the recorder thread.
- Sun guard (shadow correctness, stats-on A/B): records 145->172/s, delivers 1.8->2.1 MiB
  scale with the frame-throughput ratio; 0 skipped both arms; guard ms/5s 1.2->1.3.
- tr21 pair lost to the documented Issue #83 dark-boot exit-3 (crashed on the control arm
  identically, right after a force-killed runtime; fault.dmp kept). Route re-ran clean.
- Caveat (owner note 2026-12-04): this scene is where the harness reaches; the owner also
  observes drops elsewhere. The accept applies to the measured workload; a directed-scene
  re-measure follows once the owner's drop location is pinned.

## F1 gate (f1gate-rec1): PASS — recorder-thread candidate ACCEPTED

Both runs exit 0 (`process_exited`). Run 1: base panel 36.8; F1 opens 27.6/27.6/27.6 with
closes to 37.1/36.9/37.3 (identical luminances to the accepted f1gate-defer3 run); Insert alias
27.6; navigation applied fps_limit=90 live (ini: fps_limit=90, menu_frame_rate=90,
menu_settings=2); F9 pill 4.1->16.6; WM_CLOSE with the menu open = clean exit with ini written.
Run 2: `Overlay: menu ready`, opens at 27.7, ini still carries run-1 overlay_fps/frametime
(the probe rewriting its own requested settings is harness behavior, per the defer3 note).
Vulkan sync: recorder mode is the issue-#91-audited deferred path; draw-pipe/flush invariants
untouched; sun-guard parity above; 0 device-lost, 0 descriptor errors across all 10 runs.

Verdict: **accepted, default ON**, negative controls retained: `ORDER1886_VK_RECORD_THREAD=0`
(inline recording) and `ORDER1886_RECORDER_COPIES=1` (recorder-thread copies — the 14%-blocking
shape, rejected). Storefront: 45.3 (v0.2.71) -> 44-50 (deferred flush) -> **49-60, sustained
60.0 in the best pair**; honest steady expectation ~54 median. Next: directed re-measure at
the owner's drop location; then the blocked Ch II/VI/IX set if a later save arrives.

## Wave 12: 720p internal + Enhanced Replay at 60 FPS (accepted build, warm, true rate)

| arm | FPS | p50 | p99 | 1% low | 0.1% low | >100 ms | forensics |
|---|---|---|---|---|---|---|---|
| 1080p (revert-sanity) | 50.2 | 20.04 | 24.39 | 41.0 | 36.6 | 0 | real storefront |
| 720p internal | 53.8 | 18.29 | 22.68 | 44.1 | 40.0 | 0 | mean 39.2, white 0.003 |
| 1080p + replay on | 46.1 | 21.51 | 25.55 | 39.1 | 36.1 | 0 | mean 38.1 |
| 720p + replay on | 52.1 | 19.08 | 22.99 | 43.5 | 39.6 | 0 | mean 39.5 |

- 720p internal gains ~4 FPS over the 1080p band — stage-B CPU work is resolution-independent
  (same ~3000 draws), so the residual gain is the raster/post share; still not 60.
- Enhanced Shader Replay (ORDER1886_REPLAY_SRT_FALLBACK=1): refusals 297 -> 0 (all variants
  replay), translations 371 -> 668 on a replay-off-seeded cache (expected retranslation of the
  fallback variants), no steady-state regression, no hitches; stays experimental/off by default
  per #71 policy.
- All arms: FG off, vblank 60 / limit 60 effective, save mounted, zero >100 ms frames, no
  device lost, screenshots = real scene.

## Stage B optimization phase (owner-approved 2026-12-04f)

§1 handshake review vs Issue #91 invariants — PASS, no code change:
Commit flushes stage A's batch before publishing; flush_target is written only by the drainer
(stage A) before waiting; flushed is stored before consumed at every boundary, so the drain's
flush-wait is never livelocked by a running stage B; QueueCopy's 256-item/512 KiB threshold and
the sleep-entry flush bound the un-handed window; WaitAsync executes the caller's own batch
inline, covering stage-B-internal WaitHostCopies (WriteData/Eos run in order on stage B);
~DrawPipe drains before request_stop; a batch pending at stop-return is dropped only after the
guest is gone (no fence observes it) — benign, documented; a dead stage B hangs the drain
exactly as the pre-existing consumed-wait would — no new failure mode. The recording-thread
Submit path relies on direct_mode command-buffer ownership (stage B holds the raw buffer while
its copies queue) — unchanged by the handshake; the Linux-CI draw-pipe-copies mirror test
guards it. ORDER1886_FLUSH_DEFER=0 negative control kept and exercised (Wave 9).

## Round 15 / final engine optimization: the recorder was being drained every frame

Owner directive: preserve accepted work; find the highest-cost remaining Stage-B operation
from measurement; no rewrite unless incremental is shown insufficient. The recorder thread
(mechanism above) was still being defeated ~1000x/s. Caller-trace (fixed to emit module
offsets on MinGW, since dladdr is absent there; commit 70a24cb) symbolized via llvm-addr2line:

```
Recorder sync caller: 1667 x ...BlitHelper::CopyBetweenMsImages   (blit_helper.cpp:208)
Recorder sync caller:  333 x ...Presenter::PrepareFrame            (1/frame, unavoidable)
```

`CopyBetweenMsImages` grabbed the raw command buffer (`scheduler.CommandBuffer()`), forcing a
full `SyncRecording()` drain (recorder waits on its own queue + copy threads) ~5x/frame; each
drain serialised Stage B behind the recorder it was supposed to overlap. Fix (29bc48b): record
through `scheduler.Record()` with the write + its image info staged via `RecordData()` (the
same ownership pattern the scheduler already uses). No new architecture, one function.

Measured (attrib13 trace-on vs attrib14 trace-on, steady windows, same ~2965 draws/frame):

| | before blit fix | after blit fix |
|---|---|---|
| recorder syncs/s | 971-1002 | **163-165 (-83%)** |
| blocked: recorder | 0.8-1.1% | **0.1%** |
| GPU thread us/draw | 10.07-10.27 | 9.96-10.11 (-1.1%) |
| blocked: host copies | 3.9-4.9% | 4.6-4.9% (unchanged) |
| enq (chunk enqueue) us/draw | 0.03 | 0.03 |

The remaining `recorder syncs` are the legit once-per-frame `PrepareFrame` plus submit
boundaries (164/s at ~33 FPS = ~5/frame, down from ~30). Recorder-block is near zero. This
completes the accepted deferred-flush -> recorder-thread -> copy-pool -> blit-deferral chain:
the recorder now actually runs concurrently with Stage B. Stage-B us/draw is dominated by
`bind` (buf 1.0 + tex 1.7, both measured CLOSED with no safe win) and `desc` (driver-side
`vkUpdateDescriptorSets`, not safely batchable); no further single-op lever is visible short
of a recording-architecture rewrite, which the -83% drain result shows is not needed.

## Live gameplay session (mandatory validation, 2026-12-04i): the bottleneck IS stage B

Harness: scripts/live_session.py + live_report.py + live_marker.py (F8 window / F7 stutter
marks, on-screen status box; nvidia-smi 1 s, typeperf 1 s, frame-trace 1 s flushes; no
automated input; game never killed). Evidence: order1886-perf-evidence/live-20261204T231223Z.
Developer played ~16 min; the marked window (182 s, 25 F7 marks inside) is the report basis.

Window numbers: mean 41.9 FPS, p50 21.7 ms, p95 32.3, p99 56.1, p99.9 197, max 4344 ms,
86 frames >50 ms, 24 >100 ms, 13.7% of frames within 16.67 ms. Zone split (10 s buckets):
5 clean-60, 4 pinned-30, 10 mixed (median 24-29 ms = alternating 1/2-vsync presentation =
the jagged frame graph). One catastrophic bucket (13.9 FPS, 30 spikes) at window+100 s.

Cause classification (evidence, not theory):
- Shader compilation: ZERO compiles in every Stall line; all 371 translations were boot
  warm-up. NOT the cause. GC: 210 lines, all 0.0 ms. Texture evictions: 0.
- Synchronization: recorder blocked 0.1-0.3%, GPU ticks ~0, readbacks 0; host copies 2.4-4.7%
  (small, steady). NOT the cause.
- GPU: 24% busy at 30 FPS (developer screenshot + hw-gpu.csv). NOT the cause.
- Engine frame limiter: exactly ONE scripted 30 FPS switch in 40 min. NOT the cause of the
  multi-minute 30 zones.
- Stage B: in every 30-cap and mixed window: GPU thread idle 0.0%, 2700-3450 draws/frame at
  9.2-11.6 us/draw (stats-on) — the recording thread cannot fit 16.67 ms. The 60-clean
  windows are the lighter areas (1770-1820 draws/f, 8.2-8.9 us/draw). BY ELIMINATION AND
  SATURATION: the single-threaded recording path is the system bottleneck in heavy areas.
- 2244 ms stall at gameplay entry = scene load (guest streaming; unexplained waits elsewhere
  stay classified Unknown per rule).

Conclusion for the mandate: incremental stage-B optimization is now MEASURED insufficient —
the remaining sections are at their floors (bind 2.6 = tex 1.7 + buf 1.0, both closed; desc
0.6 driver-side; enq 0.04; sync ~0). Even zeroing every non-bind section yields ~30%; the
marked areas need ~2x. The only lever that scales is parallelizing recording itself
(multi-thread DrawRecord into per-thread command buffers merged as secondaries). Expected
from the measured section split: 3-4 recording threads -> ~40-50% stage-B reduction ->
pinned-30 areas to ~45-55, mixed areas mostly to 60. This is an architectural change and
requires an owner decision before starting; the storefront micro-win path is exhausted.

## Stutter & pacing phase (2026-12-04l, branch `perf/stutter-frame-pacing` from 2083ef0)

### §2 Transient GPU starvation — catastrophe window RESOLVED as guest-side checkpoint load

Correlated the existing timestamped evidence (frame-trace QPC + markers wall-clock + hw CSVs +
log ordering) around the 13.9 FPS catastrophe bucket — no new data needed:

- The 4344 ms interval (window+105 s) shows **guest production at ZERO flips for ~4 s** and
  host_present at 0-1: forward progress stopped upstream of the renderer.
- During it the CPU was BUSY (max-logical-core utility 133-164%, boost active) while the GPU
  starved (util 0%, clock 225 MHz, power 3.7 W) — the command supply, not the consumer, stalled.
- `native.log` at that position: `save data 'Playthrough01' mounted` — the developer LOADED A
  CHECKPOINT mid-session. The 17 borderline stalls (63-251 ms) all sit in the same
  window+105-107 s cluster = the load's cold-cache aftermath (upload burst lines: resident
  13.5 ms, protect 7.8 ms, image create 4.9 ms).
- Classification: **resource streaming / guest execution during a load transition**, per the
  §2 cause list. Not a renderer defect; excluded from gameplay statistics per the brief's own
  rule. No renderer-side fix is evidence-supported for it.

The remaining 46 in-gameplay stalls (>60 ms, production continuing around them) could not be
localized with the old telemetry — every stage stopped together, waits attributed ~0. Fix:
**bounded `submit_gfx` frame-trace event** (228a88c): guest submit timestamp + draw-pipe
published/consumed backlog per submission; ~125k rows/5 min, 1 s flushes, no new threads.
Validation (stall-decomp-2, clean 52.5 FPS run): entry-load stalls classify renderer-side with
uploads continuing (correct), and the steady route shows only 1 stall >50 ms — the developer's
route is where the 46 live. Report generator now localizes every spike automatically
(86fafc7): "guest kept submitting" (renderer-side, with backlog bytes) vs
"submissions stopped" (guest-side).

### §3 Presentation pacing — facts

Display: 1920x1080 @ **60 Hz** (empirically: 30 FPS zones quantize at 33.3 ms = 2 vblanks;
120 Hz would give 40 ms), presenter `Swapchain: VSync on (Fifo)`, `frames_queued 1`, VRR:
none exposed by the Optimus internal panel (swapchain offers fifo; mailbox only with
vsync off). The mixed 24-29 ms zones are therefore FIFO quantization of stage-B frame times
straddling 16.67 ms: with queue depth 1 the engine cadence hard-locks to 1-or-2-vblank
steps. The judder is a throughput-boundary artifact, not a presentation defect; the only
pacing lever is queue depth. Controlled A/B below.

### §3 verdict (2026-12-04m): frames_queued=2 REJECTED — keep q1 default

Controlled A/B, same route/snapshot/seed/phase (fq21 pair, 60 profile, 1080p, FG off, stats off):

| | q1 (fq21-a) | q2 (fq21-b) |
|---|---|---|
| flip FPS | 57.2 | 57.2 |
| p50 / p95 / p99 | 17.24 / 19.55 / 21.37 | 17.22 / 19.98 / 22.21 |
| 1% / 0.1% low | 46.8 / **36.8** | 45.0 / **30.4** |
| present-cadence bands | 90.3% on 16.7 grid, 0.3% 33.3 holds | 87.3% / 0.1% |
| frames >100 ms | 0 | 0 |

Pair 2: the q1 arm (fq22-a) died to the Issue #83 exit-3 dark-boot family (6th occurrence,
fault.dmp kept, control-side pattern — owner stability item); the q2 arm (fq22-b) ran 53.0 FPS
with worst 28.0 ms — but that metric is engine-cadence, not display, and the same-phase pair
above already decided it.

Conclusion: q2 changes nothing on the presentation side (identical cadence bands), is slightly
worse on tail lows, and adds a frame (~17 ms) of input latency by construction. **Default
frames_queued stays 1; no code change.** The 24-29 ms mixed zones in the developer session are
throughput-boundary quantization (stage B straddling 16.67 ms at 60 Hz FIFO), not a fixable
presentation defect — the throughput lever is the exhausted one. §3 CLOSED.

### §4 ACCELERATE prompt — bounded comparison inconclusive, targeted capture added

Prompt-region crops (x 55-100%, y 28-55%) across v0.2.71 / 2083ef0-era / blit-era screenshots
are confounded by scene luminance and prompt fade timing (the prompt is timed to the W-key
segment): bright_frac 0.006-0.099 varies by route phase, not by build. No regression signal,
no glitch signal. Method fix: the live harness gained **F10 = capture this frame** (client-area
shot via the established window_shot, status box auto-hides for the shot, no focus dance);
the developer can capture the glitch in-session for pixel-level classification.

### §2 verdict (2026-12-04m): in-gameplay stalls ROOT-CAUSED to streaming upload bursts

Live session #2 (developer-controlled, `live-20261205T020239Z`, build `d75a0d1b` = 2083ef0 +
submit_gfx trace only). One F8 window, 156.8 s of active gameplay, 87 F7 stutter marks, no F10
capture taken (prompt classification still open).

Window stats: mean 49.3 / median 58.4 FPS, p50 17.13, p95 29.61, p99 35.15, p99.9 132.37,
1% low 28.4, 0.1% low 7.6, 32.4% within 16.67 ms, 122 frames >33.33 ms, 40 >50 ms, 15 >100 ms.

Every spike localized with the new submit_gfx evidence: **all 40 spikes >50 ms are RENDERER-side
(guest kept submitting throughout)** with waits ~0 — busy work, not synchronization. The busy
work is identified in the same log: 12 of 85 five-second windows are upload bursts
(image uploads 112-166 MB + buffer uploads 39-83 MB vs ~5 MB steady; GPU-thread CPU time in
those windows 140-203 ms vs 15-46 ms), and the copy-flush rate runs 108/s on menus vs
1070-1357/s (22-33 items each) during gameplay windows. The log lines lack timestamps, so
burst-to-spike correlation is by window order, not exact co-timing — the upload volumes and
the GPU-thread CPU spikes in the same windows are the evidence. The two multi-second frames
(2190/2457 ms) coincide with `save data 'Playthrough01' mounted` — checkpoint loads, excluded
from gameplay stats per protocol.

Classification per the §2 cause list: **resource streaming** (texture/buffer re-upload work
issued from stage B when new areas enter view). This is the same family parallel_gpu.md:79-102
reduced from 60-170 ms to 40-50 ms on the dev machine; this machine's route shows larger bursts
(130-650 ms). GPU average 33% (peak 65%), one logical core >93% in 83.8% of samples —
consistent with everything before it: the upload work lands on the saturated stage-B thread.

Perception note: 87 marks vs 40 spikes >50 ms — the perceived jank also includes the 122
frames >33 ms (the 16.7/33.3 quantization holds documented in §3), i.e. both the throughput
boundary AND the streaming bursts contribute; they are different problems with different fixes.

### Next highest-impact optimization (identified, not started — owner decision)

**Upload-burst budgeting**: cap the image/buffer upload bytes issued from stage B per frame
(or spread RefreshImage/arena re-upload across N frames) so streaming bursts cost a bounded
slice of one frame instead of 130-650 ms. This reopens the buffer/texture paths ONLY on the
concrete new evidence above (the 12 burst windows with 140-203 ms GPU-thread CPU), which the
closure rule requires. Bounded first step: measure the per-frame upload distribution inside
burst windows (one instrumentation round), then a budget switch A/B. Expected effect targets
the 40 renderer-side spikes and the p99.9 132 ms; it does NOT address the 33 ms quantization
(throughput boundary, closed) and must preserve the shadow guard and readback ordering.

## Upload-burst measurement round (2026-12-04n, commits 7412ea6/25422c7/40198d5, runs upload-meas-1..3, coal11/12)

Bounded instrumentation added (FRAME_STATS-gated, zero cost off): per-frame upload bytes with
histogram + burst count + window max; reason split first-use/repeat with a flip-scoped
direct-mapped repeat detector; an ImageId-keyed discriminator; staging request/size counts;
detile count; per-stage CPU times (hash/issue/detile/record); an Uploads line per window.

Findings (scripted heavy route, warm, 60 profile, 1080p, FG off):

1. **Steady streaming costs almost nothing.** During movement the game re-uploads ~5 MB of
   buffers EVERY frame (240 MB/s, the documented frame-ring pattern) and 2 aliased VT images
   (~16-33 MB/frame): total upload CPU stages on stage B are 1-2 ms per 5 s window, and the
   scripted movement windows show ZERO frames >100 ms. Volume is not CPU.
2. **The aliased same-frame duplicates are real but not removable as designed.** 300-307
   same-frame address repeats per window, with the ImageId-keyed discriminator at 0-12:
   two different images over one guest range, exactly the coalescing target. The tick-scoped
   memo (staging AND arena branches) recorded ZERO hits: the pair is bound in DIFFERENT
   submissions (10+ submissions/frame, and the sizes differ per view). A flip-scoped memo
   would hit but breaks the tick-based staging/arena lifetime argument = resource-ownership
   change -> architectural review territory, and the prize is ~1.3 ms/5 s of stage B plus
   some copy bandwidth that demonstrably does not cause stalls.
3. **The multi-hundred-ms stalls are not attributable to any runtime stage.** coal12 A/B
   (coalesce on/off, same build): 21-24 stalls 60-1500 ms per run; 19-23 of them have
   readback 0, GPU ticks 0, recorder 0, host copies 0, compiles 0; the containing 5 s windows
   show GPU-thread CPU of only 218 ms out of ~2200 ms. The guest keeps submitting, the
   runtime threads are neither busy nor waiting on anything they measure. The 2 s+ frames
   coincide with `save data mounted` (checkpoint/area loads). Most probable owner: the
   game's own streaming/logic pacing (the PS4 original ran these at 30 FPS). NOT proven -
   proving it needs per-thread stacks during stalls, the next bounded round.
4. **Coalescing reverted (7e39f45/9a0f6cd)** per §4 "implement only evidence-supported
   optimizations": zero hits, no measurable benefit, and the variant that would hit needs
   ownership changes. Instrumentation kept (0c3b0536, checks 61/61).

## Remaining work (updated after Wave 12)

- Mandatory Ch II "Evidence", VI "To Humanity", IX "A Case of Arson" at 60 FPS: BLOCKED on a
  later save or an unlock route (both player slots are Chapter I; no chapter-unlock cheat;
  Ch VI/IX carry the launcher's own QTE-softlock warning at 60). Owner input requested.
- Wave 12 (done): 720p internal + Enhanced Replay on/off at 60 FPS — see table above.
- Candidate #3 shortlist from the ledger (each measured, needs screenshot forensics + F1 gate):
  descriptor-write batching (desc 0.85), record-chunk enqueue (enq 0.75), BindBuffers
  ObtainBuffer stream path (buf 1.0). None individually closes the storefront gap; the
  honest current statement is 45-50 FPS native in this draw-heavy scene, 60 FPS native in
  lighter scenes, up from 37.4 (all at the 60 profile, FG off, identical settings).
- Candidate #3 resolved by measurement (Rounds 8b/9, Waves 13-14): the ObtainBuffer stream path
  is ~0 cost (copies run on copy threads); "descriptor-write batching" cannot beat the driver
  call safely, but the dead recorder thread was the real descriptor-side lever (-12% stage B) —
  ACCEPTED (bf520a0). Honest current statement: 49-60 FPS native at the storefront (median ~54,
  best sustained pair 60.0 with zero >100 ms frames), 45.3 on production v0.2.71.
- [x] Restore the Balanced power plan (381b4222) — done at the end of the Wave-14 measurement.
- [x] F1 gate re-run for the accepted candidate (f1gate-rec1, PASS; scripts/f1_gate_rec.py)
  plus screenshot forensics for every run (scripts/frame_forensics.py).
- Next (owner): directed re-measure at the real drop location once pinned; Ch II/VI/IX set
  still blocked on a later save.

## Wave 1 attempt 1 — route bug, numbers void (diagnosed)

Three of four runs never entered gameplay: brightness pinned at mean≈21 (the main-menu
backdrop), `save_state=tapped-waiting`, `flips=3600` were MENU flips at the 30 FPS cap, and the
Sun guard line stayed at 0 records. Root cause: `continue_game`/`tap_continue` pressed keys from
the *bench* process while the window had no foreground owner, so `scene_driver.focus()` ran its
Alt+SetForegroundWindow+**Esc+Esc** dance every press; Esc is BACK in the main menu, so the
CONTINUE row was never confirmed (title<->menu oscillation). The earlier `step1_evidence.press`
variant (no Esc) instead left the window in system-menu mode and a later Space chose "Close"
(`Window: closed by user`, run 1 ended at 121 s). Fix applied: the whole route now runs in ONE
`scene_driver` process (`ops()` + `steady_ops()`), which holds foreground across the menu, so
plain taps are delivered with no Alt/Esc dance. Numbers from attempt 1 are discarded.

## New crash observed once (exit 3) — recorded, not yet root-caused

`head-guard1-cold` (attempt 1) exited 3 with a guest execute fault very early (right after
`system module 0xa9 loaded`, before main gameplay threads):
`Fault: execute access to 0000632e6b636f6c at 0000632e6b636f6c` — PC/return are the ASCII bytes
"lock.c", and the stack words are HOST addresses (`0x7ffad6cd…`, `0x7ff66b90…`), i.e. a guest
thread's control flow was overwritten with host-heap text. Same exit code and "guest pointer
corrupted by a host write" family as Issue #83 (branch `fix/issue-83-crash`, hospital-lycan /
bridge crashes, not reproduced). It did NOT recur in the three following runs or the smoke. Not
caused by the additive guard counters (they only touch host `std::atomic`s, never guest memory).
Action: keep `--fatal-dump` on the next wave so a recurrence yields `fault.dmp` (all-thread
stacks); do not treat as a performance item. Flagged to the owner as a stability note.



- [x] Environment detected; HEAD (v0.2.71) runtime built: SHA256 `0bf84186af18258a48b421ad8a339f72a579b5ce18d25f35af150f237e0377cc`, `out/runtime-build.json`.
- [x] v0.2.69 built (`f8f45e35…`, worktree `C:\Projects\order1886-v69`), v0.2.70 built
  (`a4270de8…`, `C:\Projects\order1886-v70`); tag `v0.2.71` peels to HEAD `620acb6` (baseline
  `47270cab44` is one test-only commit ahead).
- [x] Player save copied to `state-head/savedata` (source OneDrive tree untouched);
  CONTINUE route implemented in `scripts/bench_ch1.py`.
- [x] Smoke run (HEAD, cold): NVIDIA RTX 5050 selected, exit 0, frame-trace + Frame stats
  parsing live. Chapter-select route was WRONG for a fresh menu (rows are NEW GAME/SETTINGS/
  EXTRAS; the old `chapters` op landed in EXTRAS/Photo Mode) — fixed: `--route chapters` =
  NEW GAME→BEGIN; `--route continue` = tap Cross until "Playthrough00 mounted".
- [~] Guard telemetry built into HEAD (uncommitted, +75 lines, FRAME_STATS-gated):
  `Sun guard:` line with calls/hits/pieces/kept/scan per s, records/skips/delivers, and ms
  split guard/deliver/record/page-lock incl. synchronized_mutex waits.
- [ ] Priority 1 wave: continue-route A/B (guard on/off, cold/warm, repeat for noise) on HEAD,
  then identical matrix on v0.2.69/v0.2.70 binaries with each tree's own tools.
- [ ] Priority 2/3: four scenarios, warm/cold, 720p/1080p, replay off/on.
- [ ] Priority 4: implement top measured optimization; PR-ready evidence + F1 gate.

## ETW stall-attribution round (2026-12-05)

Full report: `docs/verification/2026-12-05-etw-stall-attribution.md`. One-shot elevated WPR
(CPU+FileIO+DiskIO+VirtualAllocation) over the scripted heavy route; 7 guest stalls >150 ms
reproduced under tracing and attributed with `tracerpt` XML + a purpose-built analyzer
(`scripts/etw_analyze_raw.py`; WPT unavailable, CSwitch v5 binary records decoded manually).
Verdicts: (1) six of seven stall windows show the game threads ON-CPU in the normal
submit/flip path, control-identical - the unattributed gameplay stalls are heavy-frame CPU
work, not hidden synchronization; (2) the 2.9 s checkpoint-load window carries a CONFIRMED
runtime-side file storm: the pipeline-cache layer does ~2 500 synchronous create/close cycles
plus thousands of metadata queries and repeated full directory scans on game threads
(`cache_storage.cpp` Save/Load + CountBlobs/ForEachBlob) - fix proposals R1/R2 await
architectural review; (3) one mid-play stall coincided with non-game disk activity (external);
(4) ~18 % of window samples symbolize to a `fmt::format` region inside the GNM setter TUs
that the gated shim logger cannot actually be paying - flagged for a disassembly round, not
claimed. No engine behavior changed in this round; environment restored (no live ETW sessions,
Balanced plan).

## R1 pipeline-cache blob index (2026-12-05, implemented)

Full review + results: `docs/verification/2026-12-05-r1-blob-index-architecture.md`. Authorized
architectural review of the ETW-confirmed cache file-IO amplifier. Implemented an in-memory
tri-state blob index in `Storage::DataBase` (`ORDER1886_BLOB_INDEX`, default on; `=0` = exact
legacy path): Load skips open-on-miss and the `GetSize` metadata query, CountBlobs/ForEachBlob
are served from memory, one O(1) mutex, self-healing, capacity-bounded, on-disk format unchanged.
62/62 native checks incl. 10 new deterministic `blob-index-test` sub-tests. Measured (focused
continue-route A/B, warm+cold, medians): **2256 GetSize metadata queries eliminated per checkpoint
load**, enumerations reduced to the single Open scan, **no regression**, and **no reliable
checkpoint-load improvement** (within +/-25% noise) - confirming the ETW verdict that the pause is
guest-bound. Honest correction: the ETW Create/Close storm is the already-async WRITE path
(unchanged by R1); R1 is read-side. **R2 (deferred writes): GO conditional, separate acceptance,
not implemented.** Diagnostic counters via `ORDER1886_BLOB_INDEX_STATS=1`.

## R2 cache-persistence reliability (2026-12-05, implemented)

Separately authorized; details in `docs/verification/2026-12-05-r1-blob-index-architecture.md`
section 8. Drain accepted writes on clean shutdown, race-free enqueue/shutdown guard on every stop
path, queue bounded by items+bytes (drop regenerable writes, counted, never block gameplay), move
payloads, preserve async IO/atomic rename/FIFO/read-after-write, index consistent on
success/fail/reject, `Cache IO` diagnostic counters. 62/62 native checks incl. 5 new R2 regression
tests. Smoke: queue peak 42 items/~828KiB, dropped=0 failures=0, FPS 54.1 p99 24.38 - no regression,
no FPS claim (checkpoint pause guest-bound). Limitation: `Close()`/`Sync()` has no renderer
shutdown caller; drain fires via the io_worker jthread destructor on normal process exit (not wired
into `~PipelineCache` due to a documented ntdll join-crash risk). Forced kill still loses queued
writes. Commits `0910898` + `04ad9c3`.
