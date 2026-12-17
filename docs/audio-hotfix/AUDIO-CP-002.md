# AUDIO-CP-002 — Speaker configuration (launcher + F1)

Date: 2026-12-17. Branch `hotfix/voice-regression-v0278`, from `ea7541b`. **STOP GATE.**
Nothing pushed, merged, tagged or published. No gameplay was launched by the agent.

Status of the cause (unchanged from CP-001a): the centre-channel explanation is **strongly supported,
not proven**. T1′ has not been run. The owner now reports normal dialogue on both Sunshine and the
local speakers, so this is **not** recorded as a confirmed v0.2.78 code regression. This feature
gives players an explicit control. It does not claim to fix the historical problem until a
controlled audible test confirms it.

## What was implemented

| Surface | Change |
|---|---|
| Runtime override (existing) | `src/runtime_audio.c` `speakers_for()` honours `ORDER1886_AUDIO_SPEAKERS` = `2`, `6` or `8`, and ignores anything else. Verified in source (L121–125) and by `audio-downmix-test`. **Unchanged.** |
| Persistent value | `settings.json` key `speaker_layout` = `auto` (default) \| `stereo` \| `5.1` \| `7.1`. Owned by the launcher, edited in place by F1. No new file. |
| Launcher | Game page, new **Audio** section, field **Speakers**: Auto (default) / Stereo (2.0) / Surround (5.1) / Surround (7.1). The same data-driven horizontal layout. `launcher/order1886_options.py`, `order1886_common.py` (default, normalisation, `--speaker-layout`), and catalogue keys in `order1886_lang_ui.py`. |
| Backend (`order1886.py`) | `SPEAKER_LAYOUTS`, `speaker_layout()` (anything unknown means `auto`), `--speaker-layout`. `runtime_environment` exports `ORDER1886_AUDIO_SPEAKERS` **only for explicit layouts**. Filtering of inherited `ORDER1886_*` is unchanged (the variable is not on the diagnostic allow-list). `ensure_speaker_layout_setting()` adds a missing or invalid key to an **existing** `settings.json` at launch, under the session lock. It never creates the file, and a write failure doesn't block Play. `last-run.json` records the layout. |
| F1 (`gpu/shim/ps4_overlay.cpp`) | First tab, new **Audio** heading, row **Speakers**, placed between Overlay and Quality. It is a generic Choice row, so keyboard, mouse and controller navigation are the existing ones. Apply writes `settings.json` (`StoreLauncherString`, the Cinematic framing mechanism). There is no live audio change and no restart. A **Restart** badge appears when the request differs from this session. The help text uses the suggested wording. |
| Requested vs effective | `Ps4Settings::launcher_speakers` = the request from `settings.json` (−1 when there is no key: the row is shown unavailable and points to the launcher). `startup_speakers` = this session's layout, from `ORDER1886_AUDIO_SPEAKERS`. `audio_game_speakers` / `audio_device_channels` come from the new runtime report `ps4gpu_audio_speakers()`, called once when the **main** port opens. It is a report only: mixing and downmix are untouched. Example note: "This session: Auto (default) — the game mixes for 8 speakers (output device: 8 channels). If dialogue sounds distant or echoey, select Stereo." A pending change adds "Quit and start the game again from the launcher to use Stereo (2.0)." |
| Shared infra fix | `StoreLauncherString` now refuses a key whose value is not a JSON string. Before, `"k": 6, "x": "y"` was written into the next key's value and corrupted the file. This also protects the framing row. |

### Shared persistence design

```
launcher UI ──settings.set──▶ worker ──▶ settings.json  "speaker_layout"  ◀── F1 StoreLauncherString (in place)
                                              │                       ▲
                        Play: backend reads it│                       │ LoadQuality() at game start
                                              ▼                       │
                 ORDER1886_AUDIO_SPEAKERS (explicit only) ──▶ runtime speakers_for() ──▶ game told N
                                                                      └─▶ ps4gpu_audio_speakers ─▶ F1 "effective"
```

- **F1 → launcher:** F1 rewrites `settings.json`, and the launcher re-reads it on its next refresh
  (`state.get` → `settings()`).
- **Launcher → F1:** the launcher cannot save while a session holds the lock. A change between
  sessions is what F1 reads at the next start.
- **No interaction with `menu_settings_import`.** The key is not a `runtime.ini` key, so a
  `runtime.ini` import cannot revert it (tested). Closing F1 always writes `runtime.ini` after any
  row change (`dirty` → `Save()`), so `runtime.ini` stays newer than the `settings.json` written by
  the speaker row, and other F1 changes are still imported.

## Tests

| Check | Result |
|---|---|
| `tests/test_order1886_speaker_layout.py` (16 tests: values vs runtime source, fallback, env mapping, filtering, launcher field/defaults/command/parser, persistence add/repair/untouched/never-create, F1-edit survives launcher reload+save, runtime.ini import isolation, worker set/refuse/reset) | **OK** |
| `tests/test_order1886_speaker_settings.cpp` (choice mapping, env parsing, settings.json parsing incl. key-position and non-string values, restart pending, status note, runtime report, Load/LoadQuality, in-place store keeps neighbours, refuses non-string/missing key/missing file) | **OK** (g++ 16, `-Werror`) |
| `tests/test_audio_downmix.c` (+ main port reports what the game was told; bgm does not) | **OK** |
| `bash build.sh --test` (Linux, clang, deps from `~/Projects/order1886-deps/install`) | **exit 0**, including speaker-settings and audio-downmix |
| Existing aspect / mouse settings tests | OK |
| Python full suite vs baseline (`ea7541b` + new test file), with `LD_LIBRARY_PATH` set to the local deps | 792 run: **no new failure IDs**. The baseline's environment failures remain (4 F, 3 E). 36 runtime-binary tests (probe/runtime/sema) that the baseline skipped now run and pass. Two SRT errors disappeared once `out/` held build outputs. Without `LD_LIBRARY_PATH` those binaries exit 127 (`libZydis.so.4.1`), which is the environment, not this change. |
| Launcher catalogue / field coverage / layout / env contract / localisation | OK |

Not run: Windows build, frontend `npm test` (no TypeScript changed), and any game launch.

## Independent review (fresh agent, read-only, diff `ea7541b..cc322c6`)

The review found no blockers. Each finding and what was done:

| # | Finding | Disposition |
|---|---|---|
| 1 | Important: the UI text stated the centre-channel cause as fact | **Fixed** (`8ac54e0`): launcher description, F1 help and status note no longer claim it. A test asserts the claim is absent. |
| 2 | Important: uncommitted docs at the stop gate | **Fixed**: docs committed. |
| 3 | Minor: a non-string `speaker_layout` offered an F1 choice that could not be stored | **Fixed**: the row is now unavailable (−1). The next launch repairs the value. |
| 4 | Minor: F1's env parser was stricter than `speakers_for()` (atoi) | **Fixed**: it mirrors atoi + {2,6,8}. Tested with `02`, `8x`, `" 6"`. |
| 5 | Minor: a speaker change bumped settings.json's mtime, so a crash before F1 closes could hide an earlier F1 runtime.ini change from `menu_settings_import` | **Fixed**: `StoreLauncherString` keeps the file's mtime (the string keys are never imported, so nothing is lost). Tested. This also covers the framing row. |
| 6 | Minor: "Restart the game" could be read as the in-runtime restart, which inherits this launch's environment | **Fixed**: the text now says to quit and start again from the launcher (`src/probe.c` runtime_restart checked). |
| 7 | Minor: F1 row and navigation are untested (no ImGui harness); the F1→launcher test simulates the C++ write in Python | **Open.** The C++ test checks the writer's exact output text and the Python test the launcher reload. The row itself needs the physical checks below. |
| 8 | Nit: the two report loads could be read torn | **Fixed**: speakers are loaded with acquire, then channels. |
| 9 | Nit: new strings are untranslated | **Accepted** (English fallback is existing policy; the catalogue test passes). |
| 10 | Nit: Windows remove+rename is not atomic | **Accepted**: existing pattern shared with EditLauncherNumbers; not changed here. |
| 11 | Nit: `FindKeyAt` could match an array element named `speaker_layout` | **Accepted**: existing parser; only if a mod folder were literally named that. |

## Build identity (local, not a release)

Clean rebuild at `a95afb4` (`bash build.sh --test` exit 0; Linux, clang, deps from
`~/Projects/order1886-deps/install`): `out/runtime-build.json` source_revision `a95afb4d16b9`,
**source_dirty false**. `out/order1886-runtime` sha256
`738b7f871a3286ff21f1d13bb29d3241b10f0f5824e40fff02dbf8cfad547989` (unchanged by this feature:
`src/runtime_audio.c` only adds the report call, and the executable's hash matches the earlier
build of the same sources). `out/gpu/libps4gpu.so` sha256
`2119e08bad414fdd291e4c64936506bf7079fa910344d72b681899ed48dc63a3`; it exports
`ps4gpu_audio_speakers`. The later commit only adds this paragraph to the docs.

## Visual preview

Launcher: `docs/audio-hotfix/evidence/launcher-game-audio.png` (local only: the repo ignores `*.png`). This is the shipping
`order1886-frontend` page rendered by headless Chromium with a stubbed bridge returning the real
worker snapshot (scratch state with `speaker_layout: stereo`). It contains no desktop and no owner
data. F1: **no screenshot.** Rendering the overlay needs a running game, which was not authorised.
Its look is the existing Choice row with an "AUDIO" heading.

## Physical validation plan (owner-authorised sessions only)

Use a fresh build from a clean HEAD, an isolated state dir with a copied save (never
`user/order1886` itself), and Chapter Select. Every run records the boot log line
`audio port 0 opened … game told N speakers` and the F1 Speakers note.

| # | Host output | Setting | Expect (audible, owner) | Scenes |
|---|---|---|---|---|
| P1 | USB codec HiFi 2.0 (stereo) | Auto | told 2; clear dialogue | Evidence Council, "Siempre vigilante" (English name TBC), A Great Mind |
| P2 | USB codec HiFi 7+1 | Auto | told 8; reproduces distant dialogue **if** the centre isn't connected (this is T1′, proving the cause) | Evidence Council |
| P3 | USB codec HiFi 7+1 | **Stereo** | told 2; game output only FL/FR; clear dialogue (the fix path) | same three |
| P4 | USB codec 5+1 | Stereo, then 5.1 | told 2 / 6 | Evidence |
| P5 | Sunshine/Moonlight (stereo sink) | Auto | told 2; clear (positive control) | Evidence |
| P6 | Real 5.1/7.1 speakers, if available | Auto / 5.1 / 7.1 | voices from the centre; surround ambience | Prologue, The Atrium |
| P7 | Windows (after Linux) | Auto / Stereo | same as P1/P3 | Evidence |

For each scene, check dialogue clarity, volume, position, echo and lip-sync, plus music, combat
SFX and ambience. Also check gameplay and cinematic dialogue, chapter transitions, checkpoint
reload and Continue. F1 checks: change Speakers and see the Restart badge with no audio change;
close F1, restart through the launcher, and the new layout is in effect and shown by the launcher;
then change it in the launcher and F1 shows it at the next start. Re-run the protected F1 checks
(open/close repeatedly, other live settings, persistence across restart including closing with F1
open, gameplay input resumes).

## Remaining limitations

- The cause is still unproven (P2/P3 decide it). The owner currently hears normal dialogue, so the
  original condition may not be reproducible on demand.
- F1 cannot store the setting when `settings.json` lacks the key **and** the game was started
  without the launcher (a direct runtime run). The row says so and points to the launcher.
- A launcher change is picked up by F1 at the next game start, not live.
- There is no F1 screenshot and no Windows build or run yet.
- Catalogue strings fall back to English in other languages (the existing policy for untranslated keys).
