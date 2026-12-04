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

## Wave plan

- Wave 1 (running): HEAD continue-route A/B — guard1/0 × cold/warm (warm seeded from
  `head-guard1-cold/probe/gpu`), `ORDER1886_FRAME_STATS=1`, shadow tracing unset.
- Wave 2: same matrix on v0.2.69 (`--tools-root C:\Projects\order1886-v69`, own state dir +
  savedata copy) and v0.2.70 — tag-level cross-check of the guard delta.
- Wave 3: unlocked-rate stress (frame-rate 0 / fps_cap high) + vsync 0 to expose CPU headroom
  and 1% lows; camera-rotation and traversal variants; 720p/1080p internal; replay off/on.
- F1 gate (mandatory before accepting any candidate): scripted open/close ×N in gameplay, tabs,
  live FPS change, F9, exit-with-menu-open persistence, restart check — on the final candidate.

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
