# Issue #85: optional RecompLauncher support (2 December 2026)

Branch `feat/issue-85-recomplauncher`, from `release/v0.2.65` (`97a6654`). Public release scope;
no co-op code or flag is involved.

## What RecompLauncher needs, and what the port already had

RecompLauncher reads `recomplauncher.json` from the top of the release package it installs
(SDK: https://recomplauncher.com/sdk, `elripalda/RecompLauncher` `docs/DEVELOPERS.md`; behaviour
below checked in its source at `32a7364`, `src-tauri/src/profile.rs`, `inputs.rs`, `assets.rs`).

| Need | Existing port mechanism reused |
| --- | --- |
| Start with the player's copy | `Play The Order 1886[.exe] --game-dir <folder>` (direct play, `launcher-go/main.go` `playDirect`) |
| Copy check | extracted folder with `eboot.bin`; title IDs from `scripts/order1886_editions.py` |
| Setup step | none needed: `prepare_game` runs inside every Play and is idempotent (`prepared.json` fingerprint) |
| Settings | `{install}/user/order1886/settings.json`, the launcher's own file and validation |
| Saves / logs | `user/order1886/savedata`, `user/order1886/logs` |
| No self-update | the Go launcher's updater (Windows only) |

## Findings

1. **F1 changes could be lost under RecompLauncher.** The runtime saves F1 changes into
   `runtime.ini`; the worker adopts them into `settings.json` only when settings are next read,
   and only if `runtime.ini` is newer (`order1886.menu_settings_import`). Direct play never read
   them after the game ended, so any `settings.json` edit between sessions (RecompLauncher saving
   a setting) made the F1 change look older, and it was dropped at the next Play. Fixed:
   `playDirect` reads the state once after the session (`66086c1`).
2. **The updater archive must not carry the profile.** Every released in-app updater refuses a
   top-level file it does not own (`internal/updates/archive.go` `packagePath` allowlist). The
   profile goes only into the versioned Windows zip, which RecompLauncher prefers
   (`assets.rs` `score`: `win`+`x86_64`+zip = 1082 over `windows`+zip = 1062), and the Linux tarball.
3. **RecompLauncher's JSON settings edit** parses each value as JSON (`profile.rs` `File::set`) and
   saves only when it set something. The profile has no `always`/`ensure`/`new`/`game_path`, so
   `settings.json` changes only when the player changes a setting there.
4. **DLAA is not offered in the profile**: choices cannot be per-OS, and `dlss` is refused on Linux
   by `validate_patch`, which would stop Play. A `dlss` value set elsewhere shows as-is.

## Changes

| Commit | Files | Change |
| --- | --- | --- |
| `66086c1` | `launcher-go/main.go` | `playDirect`: `state.get` after the session, before closing the worker |
| `15675be` | `launcher-go/update.go`, `update_test.go` | `updaterEnabled()`: platform gate and `RECOMPLAUNCHER != 1`; check, startup check, download and install refuse; panel hidden. Recovery keeps the platform gate |
| `f5e398c` | `recomplauncher.json`, `tests/test_order1886_recomplauncher.py` | the profile: Easy Setup input + start, `system`, saves, logs, `settings.json`, 19 settings; contract tests |
| `2b79bf5` | `packaging/linux/order1886-go-package.py`, `order1886-go-smoke.py`, `.github/workflows/order1886-release.yml` | ship it in the Linux package (smoke requires it) and the versioned Windows zip only |

## Verification

| Check | Result | Class |
| --- | --- | --- |
| Profile against the official schema (`jsonschema` Draft 7, schema identical at recomplauncher.com and in the repo) | 0 errors; a broken copy gives 1 | STATIC-VERIFIED |
| `python -m unittest tests.test_order1886_recomplauncher tests.test_order1886_linux_package` | 7 tests OK | BUILD-VERIFIED |
| `go vet -tags noui ./...`, `go test -tags noui ./...` (Linux, Go 1.27.4) | all packages ok; `TestRecompLauncherTurnsUpdaterOff` passes | BUILD-VERIFIED |
| `GOOS=windows` test binary of the launcher package under Wine (updater platform gate on, as on Windows) | `TestDownloadRefusedWhileBusyOrRunning`, `TestUpdaterPlatformGuard`, `TestRecompLauncherTurnsUpdaterOff` pass | BUILD-VERIFIED (Windows code path under Wine, not Windows) |
| Release step "Windows assets" run from the workflow file on the real v0.2.65 zip | versioned zip: 705 entries, one top folder, profile readable; updater zip byte-identical to the input | PACKAGE-VERIFIED (simulated tag run) |
| Linux smoke on the v0.2.65 tarball with this branch's entry and the profile | passed | PACKAGE-VERIFIED |
| A/B on this machine (CachyOS, RX 9070 XT, RADV), CUSA00785 dump, isolated install, RecompLauncher environment and `--game-dir=` | see below | RUNTIME-VERIFIED (Linux) |

A/B (`out/rl-test/run_ab.py`, not committed): the profile's settings written RecompLauncher-style
reached the runtime (`display_mode=windowed`, `output_res=1280x720`); an F1-style change written
into `runtime.ini` during the session (`show_fps=0`, as `Ps4Settings::Save` writes it), runtime
closed through its quit path (exit 0, "Window: closed by user"), then a RecompLauncher edit of
another key (`sharpness`) and a second Play:

| Entry | `settings.json` right after exit | runtime.ini at next Play | F1 change |
| --- | --- | --- | --- |
| v0.2.65 `Play The Order 1886` | `show_fps: true` | `show_fps=1`, `rcas_strength=25` | lost |
| this branch | `show_fps: false` | `show_fps=0`, `rcas_strength=25` | kept |

All four sessions ran with `ORDER1886_SETTINGS_MENU=1` (F1 enabled by default).

## Not verified

- RecompLauncher itself was not run: no install through it, no Easy Setup screen, no developer-tab
  check. PENDING VALIDATION.
- The F1 change in the A/B was written into `runtime.ini` by the script, not made in the menu. The
  menu itself (open/close, live apply, input resuming, closing with it open) was not exercised; this
  branch does not change the runtime or the overlay. PENDING developer check in a real session.
- Windows: nothing was run on Windows itself. The updater tests ran as a Windows binary under
  Wine only. Windows runtime, direct play and RecompLauncher on Windows: PENDING.
- `game.dumps`: none added; no verified sizes/CRC32s for PS4 folders exist.
- The workflow change runs only on a tag push; it was exercised by running its script locally.

## Remaining limits

- A Windows player who extracts the versioned zip and later updates in-app keeps the profile from
  that zip (the updater does not own it). Once every installed updater accepts the file, it can move
  into the updater archive (add it to `packagePath` first).
- DLC (`--dlc-dir`) and mods are not exposed through RecompLauncher; direct play takes the saved
  values.
- PKG files are not accepted (the port takes an extracted folder; RecompLauncher's Recomp Standards
  list fake-signed PKG for PS4).

## Release

Published 2 December 2026 as the pre-release `v0.2.66-go-preview.1` (`release/v0.2.66`, tag on
`fcf014d`). Checks on the published assets: `2026-12-02-v0.2.66-go-preview.1-release.md`.
