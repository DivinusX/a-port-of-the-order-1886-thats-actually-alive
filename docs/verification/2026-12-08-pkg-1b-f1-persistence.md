# Pkg-1B: F1 settings persistence (G3-F16)

Status: COMPLETE on Linux (tag `pkg-1b-final`); Windows not run; not released.

| | |
|---|---|
| Baseline | v0.2.74, `cbf8f7e` (tag `pkg-1b-start`) |
| Branch / worktree | `fix/pkg-1b-f1-persistence`, `~/Projects/order1886-pkg1b` |
| Audit source | `research/gpu-audit-g8-final` (`8f860ae`), G3-F16, gate GV10 |
| Evidence (outside Git) | `~/Projects/order1886-pkg1b-evidence/` |

Scope: the launcher half of G3-F16 (settings persistence). The `gpu/VENDOR.txt` half is out of scope.
No runtime C++, renderer, Vulkan, shader, performance or multiplayer change.

## Round trip (source, v0.2.74)

1. **Runtime start.** `Ps4Settings::Load` (`gpu/shim/ps4_settings.cpp:170`) reads `runtime.ini`.
   Each key is parsed by `Set` (`:28`); absent keys keep the defaults in `ps4_settings.h`.
   `ORDER1886_*` variables override afterwards, but the launcher strips inherited ones.
2. **F1.** A widget change marks the menu dirty. Closing F1 (`ps4_overlay.cpp:118`), the exit path
   (`SaveChangedSettings`, `:2436`) and restart confirmation (`:2431`) call `Ps4Settings::Save`
   (`ps4_settings.cpp:306`). Save rewrites `runtime.ini` with every key it knows (list below).
   Some F1 rows write elsewhere: `graphics.ini` (`SaveQuality`) and the launcher's
   `settings.json` (`StoreForNextLaunch` / `StoreLauncherNumber`, which edit numbers in place).
3. **Launcher read.** `Worker.settings` (`launcher/order1886_worker.py:113`) merges the defaults
   (`order1886_common.load_launch_settings`) with `settings.json`. It then calls
   `order1886.menu_settings_import` (`order1886.py:643`). That function adopts the keys in
   `MENU_SETTING_MAP`, plus `output_res` and `menu_frame_rate`, but only when `runtime.ini` is
   newer than `settings.json`. If anything is adopted, it saves `settings.json`. The Go launcher
   triggers this read after each game exit (`launcher-go/main.go:401`).
4. **Play.** `order1886.py:1199` calls `write_runtime_config`, which **regenerates `runtime.ini`
   from the launcher settings alone**. The graphics probe uses the same function.

## Ownership of every F1 setting

| F1 row / key | Stored in | Owner | Survives Play (v0.2.74) |
|---|---|---|---|
| Game frame rate (`menu_frame_rate`) | runtime.ini → imported as `frame_rate`/`fps_cap` | launcher | yes* |
| Window mode, V-Sync, FPS counter, Upscaling (`display_mode`, `vsync`, `show_fps`, `presentation_filter`/`upscaler`) | runtime.ini → `MENU_SETTING_MAP` | launcher | yes* |
| Output resolution (`output_res`) | runtime.ini → imported | launcher | yes* |
| HDR10, paper white, peak, highlight start (`hdr*`) | runtime.ini → `MENU_SETTING_MAP` | launcher | yes* |
| Render resolution, Sharpening | settings.json, edited by the runtime | launcher | yes |
| Quality preset, Temporal AA, Shadows, Anisotropic filtering, Cinematic fill, Cheats | graphics.ini (also settings.json for preset width/rate/anisotropy) | runtime | yes (the launcher never writes graphics.ini) |
| F7/F8/F10, Debugging tab | actions, no setting | none | n/a |
| F9 (show/hide counter) | memory only; not marked dirty | session | intentionally session-only (`docs/order1886-launcher-recovery.md`, Performance overlay) |
| Last tab (`menu_tab`) | memory; Save does not write it | session | session-only by design (parsed if present, never written) |
| `overlay_scale`, `overlay_corner`, `overlay_opacity`, `overlay_layout`, `vibration` | runtime.ini (written by Save, read by Load) | **runtime** | **no: reset to the runtime defaults** |

`*` Only when `settings.json` exists (finding B below).

## Findings

**A. G3-F16, confirmed, with a correction to the audit's description.** The five keys are
read and re-saved by the runtime, have no launcher setting, and are dropped by
`write_runtime_config`. Every Play therefore resets them to `overlay_scale=100`, `overlay_corner=1`,
`overlay_opacity=50`, `overlay_layout=1` and `vibration=100`. **However, no F1 control changes them
in v0.2.74, and none ever has.** `git log -G` on `ps4_overlay.cpp` finds no assignment; the overlay
only reads them (`ps4_overlay.cpp:596–616`; `runtime_pad.c:509` for vibration). The launcher's own
"Controller vibration" field is unavailable (`order1886_options.py:221`, reason `RENDERER`).
A non-default value can only come from editing `runtime.ini` by hand, or from
`ORDER1886_VIBRATION`, which the runtime then saves into the file. So the loss is real but
reachable only by those routes, not by any F1 change. The audit's phrase "saved by F1" means that
Save writes them, not that F1 can change them. Classification: latent persistence defect, Low.

**B. Directly related, found in this package: F1 changes are lost when `settings.json` does not
exist.** `menu_settings_import` compares `runtime.ini` against `settings.json`'s mtime. A missing
`settings.json` raises `OSError` and the import returns `{}`. The next Play then regenerates
`runtime.ini` from the launcher defaults, discarding the menu's changes. The case is reachable: a
player who keeps the default game folder and never changes a launcher setting has no
`settings.json`. The Go launcher only creates it on a settings change or a direct-play folder
switch (`main.go:433`, `frontend/src/main.ts:264`). Affected: every `MENU_SETTING_MAP` key,
`output_res` and `menu_frame_rate`. Reproduced in `tests/test_order1886_f1_persistence.py`
(Pkg-1B correction tests). Severity: Medium (silent loss of F1 choices for a default install).

**Not defects:** F9 and `menu_tab` (session-only by design); the runtime's echo of launcher-owned
keys (`anisotropy`, `frames_queued`, `fps_limit`, `sun_sync`, `htile_expand`, `rcas`), which the
launcher keeps owning; and graphics.ini rows, which the launcher never touches.

## Planned correction (Python only)

1. `write_runtime_config` carries the five runtime-owned keys forward from the existing
   `runtime.ini`. It keeps a stored value only when it is a whole number, normalised exactly as
   `Ps4Settings::Set` does. Absent or malformed values are left out, so the runtime defaults
   apply. Launcher keys and their order are unchanged, and nothing is added to `settings.json`.
   This keeps `runtime.ini` as the owner, which is smaller than G8's suggestion of adding the keys
   to `MENU_SETTING_MAP` (that would give `settings.json` five keys with no launcher meaning).
2. `menu_settings_import` treats a missing `settings.json` as never saved, so a newer
   `runtime.ini` is imported once. The import then creates `settings.json`, and the existing
   newest-file-wins precedence applies from then on.

## Baseline tests (commit 1)

`tests/test_order1886_f1_persistence.py`, `LauncherRoundTripBaselineTests`: mapped menu settings
across three consecutive restarts; launcher-owned keys not replaced by the runtime's echo; a legacy
`runtime.ini` without `menu_settings`; malformed menu values ignored; fresh-state defaults. All
pass on v0.2.74.

## Correction (commit `d1be661`, `order1886.py` only)

- `RUNTIME_OWNED_SETTINGS` and `runtime_owned_settings(user)` read the five keys from the existing
  `runtime.ini`. A key is kept only when its value is a whole number, normalised as in
  `Ps4Settings::Set`:
  - `overlay_scale`: clamped to 50–300;
  - `overlay_corner`: 0–3, otherwise left out;
  - `overlay_opacity`: clamped to 0–100;
  - `overlay_layout`: 1 stays 1, anything else becomes 0;
  - `vibration`: clamped to 0–100.

  The last line wins, as in the runtime's Load. Malformed, absent or unreadable values are left
  out, so the runtime default applies. `write_runtime_config` appends the kept keys after the
  unchanged launcher keys.
- `menu_settings_import` treats a missing `settings.json` as never saved.

Not changed:
- `MENU_SETTING_MAP` and `settings.json`'s schema;
- defaults when nothing is stored;
- the newest-file-wins precedence (a launcher change made after the session still wins);
- the legacy `fps_limit` path;
- runtime C++ (`git diff cbf8f7e -- gpu src` is empty).

## Automated results

| Check | Baseline `cbf8f7e` | Candidate `d1be661` |
|---|---|---|
| `build.sh --test` (Linux) | exit 0, `draw pipe copies: ok` | exit 0, `draw pipe copies: ok`, same checks |
| Python suite (same machine, environment and built `out/`) | 728 run, 3 F, 5 E, 28 skipped | 743 run (+15 new), 3 F, 5 E, 28 skipped |
| Failure identities | 8 IDs | the same 8 IDs (`python-*.ids`) |
| Failure signatures (first exception line, random `/tmp` names normalised) | — | identical to baseline and to the Pkg-1A-V1 record (`python-*.norm`) |
| `tests/test_order1886_f1_persistence.py` | baseline class 5/5 pass; correction tests fail (3 F) or error (18, no helper) | 15/15 pass |
| `tests/test_order1886_menu_settings.py` (existing) | pass | pass, unchanged |

The binaries differ from the baseline tree's only through embedded absolute source paths (the
worktree path lengths differ); the source is identical.

## Runtime validation (Linux, RX 9070 XT / RADV; 2 of 2 launches)

Setup:
- **Launcher:** the real launcher backend, `launcher.order1886_worker` (the one the Go launcher
  runs). `tools/pkg1b_validation/drive_pkg1b.py` drives it inside gamescope headless
  1920×1080: XTest keys, and `gamescopectl` game-only screenshots.
- **State:** isolated `~/Projects/order1886-pkg1b-evidence/states/b1`, with savedata copied in
  and no `settings.json`, as for a default install.
- **Seeded keys:** `runtime.ini` was seeded by hand with `overlay_scale=150`,
  `overlay_corner=3`, `overlay_opacity=80`, `overlay_layout=0` and `vibration=40`. Editing the
  file is the only route that sets them.
- **Game folder:** the default game folder had to resolve without `settings.json`, so the game
  folder was reflink-copied (btrfs, no extra space, independent files) into the worktree as
  `pkg1b-test-game`. It was never committed and was deleted afterwards. The owner's
  `~/Documents/PS4` copy and `user/order1886` were not touched.
- **Runtime:** `out/order1886-runtime`, SHA-256 `635e703f…` (built from `d1be661`).

| # | What | Result |
|---|---|---|
| — | rejected invocation | A symlinked game folder was refused by the backend's link check (`Links and reparse points are not supported`), exit 2 before any game process. Not a launch. |
| 1 | Play (no `settings.json`) | **Partially valid.** The runtime started (PID 359786), but my driver received its operations as one zsh word and sent no input; the game ran about 120 s at the title and ended with the driver. It still shows that Play in a state without `settings.json` wrote all five keys into `runtime.ini` (`runs/b1-launch1/runtime.ini.after`). No F1 evidence. |
| 2 | Play again (same state, still no `settings.json`) | **Pass.** Title: the FPS card sits bottom-right, single row, larger, against the default top-right multi-line card, so the runtime loaded the carried keys live. F1 opens, closes and reopens. In F1, V-Sync On→Off, Upscaling FSR 1→Linear (live), Highlight start 80→85 % and FPS counter On→Off (the card disappears live). The launcher's stop (SIGTERM, menu open): `Settings: menu changes saved on exit`, `Shutdown: graceful`, runtime exit 130 (its close-request code; C++ unchanged). `runtime.ini` after exit: `vsync=0`, `presentation_filter=linear`, `hdr_knee=85`, `show_fps=0`, and the five keys unchanged. Sheet: `runs/b1-launch2-sheet.png`. |

**Restart without a third launch** (`runs/restart-without-game.log`). After launch 2, the launcher's
own next-Play steps ran three times: `state.get` (what the Go launcher does after the game exits),
`settings()`, the exact Play argument vector from `backend_command`, and `write_runtime_config`.
Cycle 1 created `settings.json` from the menu import (finding B fixed). Every cycle's `runtime.ini`
kept `vsync=0`, `linear`, `hdr_knee=85`, `show_fps=0` and all five runtime-owned keys.
`settings.json` holds none of the runtime-owned keys.

**The same steps with v0.2.74's launcher code** on a copy of the same post-session state
(`runs/restart-without-game-baseline-code.log`) create no `settings.json`. They write `vsync=1`,
`fsr1`, `hdr_knee=80`, `show_fps=1` and none of the five keys: every F1 change and every
runtime-owned value is lost.

**Restore** (`runs/restore-settings.log`): the launcher API (`settings.set`) set V-Sync On, FSR 1,
85→80 % and the FPS counter On; the Play writer then produced `runtime.ini` with those values.

Not verified in game: the second in-game restart and F1 after it. The launch for it was spent by
the driver error in launch 1. F1 open/close was verified in launch 2, the runtime's reading of the
carried keys was verified live, and the launcher side of the restart was verified without the
game. Vibration strength needs a controller with motors and was checked only as persistence.

## Protected mechanisms

Only `order1886.py` changed in product code. `gpu/`, `src/`, `launcher/`, `launcher-go/`, the probe and
`docs/PHASE2_STATUS.md` are unchanged since `pkg-1b-start`, so the following are untouched:
- F1 tabs, controls and shortcuts; F7/F8/F10;
- #91, #27, SunUploadPieces and solar snapshot;
- HTILE, ClampIndexedIndirect and shadows;
- shader caches, HDR/SDR, cinematics, QTEs and saves;
- the updater and RecompLauncher;
- Enhanced Replay (still default-off), the pipeline cache and multiplayer.

Launch 2's log shows `sun sync 1, htile expand 1, frames queued 1`. The launcher's `runtime.ini`
lines and their order are unchanged (a test pins this); the carried keys are only appended.

## Remaining limitations

- Launch 1 sent no input because of the driver error, so the second in-game restart (F1 after
  restart, settings visible after restart) was verified on the launcher side without the game, not
  in game.
- Vibration strength persists, but its effect needs a controller with motors; it was not felt.
- The five keys still have no F1 or launcher control: this package keeps them; it adds no menu
  feature.
- Not fixed, by design or out of scope: F9 and `menu_tab` are session-only. While F1 is dirty, an F9
  toggle made in the same session is saved with the other changes, because Save writes the current
  `show_fps`; that is runtime behaviour and unchanged. The `gpu/VENDOR.txt` half of G3-F16 is left
  out, as instructed.
- Linux only. The change is plain Python path and file handling with no platform branch, but a
  Windows run has not been made.

## Recommendation

**GO as a Linux development candidate** for both corrections (A: runtime-owned keys; B: the import
without `settings.json`). Before any release: a Windows launcher round trip (F1 change → exit → Play
→ setting kept) and the owner's decision.

## Commands and rollback

- Build and tests: `bash build.sh --test` (with the deps environment); `python3 -m unittest discover -s tests`.
- Launches: `gamescope --backend headless -W 1920 -H 1080 -w 1920 -h 1080 -r 60 -- env -u WAYLAND_DISPLAY
  SDL_VIDEO_DRIVER=x11 python3 tools/pkg1b_validation/drive_pkg1b.py STATE WORK OPS...` (OPS as words).
- Rollback: `git revert d1be661` restores v0.2.74 behaviour; no file format or default changed, and a
  `runtime.ini` that carries the five keys stays valid for the old launcher (it drops them again).
  Tags: `pkg-1b-start` (= `cbf8f7e`), `pkg-1b-pre-runtime` (`35242dc`), `pkg-1b-final`.

## Pkg-1A-V1 bookkeeping (section 8)

The V1-1 and V1-2 frame traces came from independent runs. Evidence:
- different files (SHA-256 `5a0d0175…` vs `325a4087…`) and row counts (75,187 vs 75,178);
- different runtime PIDs (346452 vs 348022);
- different staged GPU libraries (`out/baseline-cbf8f7e/` vs `out/candidate-6e92ed6/`, both
  logged);
- monotonic first timestamps about 122 s apart, matching the sequential launch times.

At full precision the guest-flip pacing differs: mean 16.7106 vs 16.7122 ms, p99 17.958 vs
17.962 ms, worst 155.75 vs 164.97 ms. Both runs are 60 Hz V-Sync-locked, so they agree to two
decimals. No limitation remains; the existing tags are unchanged.
