# AUDIO-CP-003 — Linux physical qualification (in progress)

Candidate: branch `hotfix/voice-regression-v0278` @ `24bcafb` (clean build at `a95afb4`; the later
commit is docs-only). No rebuild for this gate.

## Test kit (prepared 2026-12-17, agent; no game launched)

`~/Games/order1886-audio-cp003`, a reflink copy of the owner's authenticated v0.2.78 install
(`source_revision 8ced7cf`), excluding `user/`. Changes:

| Path | Content | sha256 |
|---|---|---|
| `bin/order1886-runtime.bin` | candidate runtime (`out/order1886-runtime`) | `738b7f87…547989` |
| `bin/gpu/libps4gpu.so` | candidate GPU library + F1 | `2119e08b…dc63a3` |
| `bin/order1886-runtime` + `bin/runtime-build.json` | release wrapper and identity, unchanged (`7d368b75…`; the launcher's verification passes, as in the #104 test build) | |
| `bin/gpu/libZydis.so.4.1`, `libZycore.so.1.5` | from `~/Projects/order1886-deps/install` (the local build links them dynamically) | |
| `order1886.py`, `run.py`, `launcher/`, `scripts/`, `patches/` | `git archive 24bcafb` | |
| `bin/order1886-worker/` | **moved to `_aside/`**, so the release Go launcher uses its source fallback (`main.go connect()`: `python launcher/order1886_worker.py`) | |

The originals are kept in `_aside/`. The full manifest is in `_aside/KIT-MANIFEST.sha256`.

State `user/order1886/`: copies of the owner's `settings.json`, `savedata/` and `trophies/`, plus
a reflink of `gpu/` (shader cache). The 10 files of savedata and settings are authenticated
(`_aside/owner-source.sha256` = `_aside/kit-copy.sha256`). The owner's `user/order1886` is only read.
The owner's settings have no `speaker_layout` key, so the kit exercises the launch-time key add.
Their other settings are held constant for A/B/C: 90 FPS, 16:9 framing, borderless, FSR 1, F1 on.

Preflight (headless, no window, no game): the worker snapshot verifies the runtime
(`bin/order1886-runtime`), the game folder is ready (CUSA00785), and `speaker_layout` = auto. With
`bin/gpu` on the path, `ldd -r` has no unresolved project symbols, and `--runtime-info` answers.

### Deviations from a release package (recorded, accepted for this gate)
1. The worker runs from Python source (system Python 3.14 with numpy, Pillow and cryptography).
   `unicorn`, which the frozen worker bundles, is only used by UI extraction, not by Play.
2. The candidate links the **system FFmpeg 8** (`libav*.so.6x`), while the release bundles FFmpeg 6
   (`.so.60`). Video/MP3 decode tests pass. A/B/C all use the same candidate binaries, so the
   comparison is internally consistent. A Windows/CI package removes both deviations.

## Session log

### Condition A: HiFi 2.0, Speakers Auto (2026-12-17, 03:23 to 03:40, owner present)
- Automated: the launch added `"speaker_layout": "auto"` to the kit's settings.json; a diff shows no other key changed. Boot log: `audio backend pulseaudio`; `port 0 opened (type 0, 8 ch, ... downmixed to stereo; device 2 ch, game told 2 speakers)`. The first runtime (PID 45865) exited and the owner started a second (PID 46388, 03:24:57) with the same result. `/proc/46388/maps` shows the candidate `libps4gpu.so` (`2119e08b…`).
- Owner: launched by clicking Play (no auto-start). In Evidence, dialogue was **clear and normal**, and music, effects and sync were normal.
- F1: the owner first reported "F1 has no Audio settings". The row was inside Graphics, under an AUDIO heading between Overlay and Quality, and was found after scrolling. Screenshot (game window only, 2560×1440): `~/Games/order1886-audio-cp003/_evidence/f1-A-graphics-speakers-auto.png`. It shows Auto (default), no Restart badge, no clipping. The first capture attempt grabbed the terminal and was deleted unkept.
- Defect noted (pre-existing behaviour, not changed): the description card follows the keyboard/controller focus (Game frame rate), not the mouse-hovered row.

### Owner request: a dedicated Audio tab
The owner asked for "a new tab for audio". Implemented in `2a764cd` (supersedes D-placement in CP-002):
F1 tabs are now Graphics / Mods / Debugging / Controls / **Audio**. Audio is appended as tab 4, so a
saved `menu_tab` keeps its meaning, and `Ps4Settings::MenuTabCount = 5` is shared with the runtime.ini
parser (red→green: `perf-overlay-test` asserts `menu_tab=4` loads and `5` falls back to 0). The tab
has a banner ("Applies at the next start…") and its own footer. The pills shrink only when five no longer
fit (4:3). `bash build.sh --test` exit 0, `perf-overlay-test` exit 0, Python speaker tests 16 OK.
New `libps4gpu.so` sha256 `1354cf04730714d983b9df5144f7f1f9dcfddd09d307c67b9fdc88e17d96ae3c`;
runtime unchanged (`738b7f87…`). The kit still holds the old library until the owner quits the game.

### Condition B: HiFi 7+1, Speakers Auto (03:31:34, runtime PID 49307)
- Automated: the default sink was `alsa_output.usb-Generic_USB_Audio-00.HiFi_7_1__Speaker__sink`, s32le 8ch (FL FR FC LFE RL RR SL SR). Boot log `20261217T083134…`: `port 0 opened (… device 8 ch, game told 8 speakers)`. The runtime had no `ORDER1886_AUDIO_*` variable, and its maps show the library `1354cf04…`.
- F1 screenshot (guarded capture; active window = runtime PID before and after; 2560×1440): `_evidence/f1-B-audio-tab-auto-8ch.png`. It shows the Audio tab (five tabs, Q/E caps, no clipping), the banner, Speakers = Auto (default) with no badge, the note "the game mixes for 8 speakers (output device: 8 channels)", and the tab footer.
- Owner: **voices distant** in Evidence. **The reported symptom reproduced under control.**
- The owner then selected Stereo (2.0) in F1. settings.json → `"speaker_layout": "stereo"`; diff against the initial file shows only that key. mtime kept at 03:23:43 as designed. The owner closed the window (launcher log: "closed by user", backend exit 0) and pressed Play again in the still-open launcher. F1 has no in-game restart (`runtime_restart` is declared in the overlay, never called).

### Condition C: HiFi 7+1, Speakers Stereo (03:33:55, runtime PID 50385)
- Automated: backend command `--speaker-layout stereo`; the runtime environment has `ORDER1886_AUDIO_SPEAKERS=2`. Boot log `20261217T083355…`: `port 0 opened (… device 8 ch, game told 2 speakers)`. Same device, build, save and settings as B. runtime.ini content is unchanged apart from ordering and the launcher's one-time `menu_settings` marker (pre-existing behaviour, line 906).
- Owner: **Evidence worked fine** (dialogue normal).

### What A/B/C establish
On the owner's stereo speaker pair, switching only what the game is told (8 → 2 speakers, same 8-channel output) turns
distant dialogue into normal dialogue, and the 2-channel profile (A) is also normal. This is the controlled
T1′ result: **the cause is the speaker layout reported to the game** (the game mixes for 7.1 and the channels beyond
front L/R do not reach a stereo pair). It is not a v0.2.78 code regression. What these runs do **not** show:
which exact channel carries the direct voice (no channel capture was taken), and behaviour on genuine surround speakers.

### Return to Auto and persistence (03:36 to 03:38)
- Owner, in one F1 session: FPS counter **On** (Graphics) and Speakers back to **Auto**. Both persisted. At the next launch the launcher imported `show_fps` from runtime.ini (settings.json `show_fps: true`, written 03:36:34), and `speaker_layout` was `auto`. No other key changed (diff against `settings.02`).
- Launches 03:36:15 and 03:36:42: backend `--speaker-layout auto`, **no** `ORDER1886_AUDIO_SPEAKERS` in the runtime environment, `device 8 ch, game told 8 speakers`. **Returning to Auto removes the override.**
- F1 screenshot of that session (guarded): `_evidence/f1-D-audio-tab-auto-after-return.png` (Auto, 8/8, no badge).
- Owner then set Stereo in F1 again and quit. settings.json → `stereo`, mtime kept (03:36:34); runtime.ini written 03:37:41 (`show_fps=1` kept).
- **F1 → launcher without a restart of the launcher:** the open launcher (PID 45752, started 03:23) shows Game → Audio → Speakers = **Stereo (2.0)**. Guarded capture of the launcher window only: `_evidence/launcher-game-audio-after-F1.png` (1410×978). The existing horizontal launcher layout is unchanged: the Audio section sits between Language and Frame rate.
- Game language (text and voices) for every run: **Español (Latinoamérica)**.
- Not captured: an F1 shot with the **Restart** badge visible (the game was already closed).

### Screenshot safety
Two unguarded captures (`spectacle -a`) caught the active non-game window (the terminal, then a private
third-party application). Both were deleted at once, unkept and unused. Since then every capture waits until
KWin reports the target process's window as active, re-checks after capturing, and otherwise deletes the image unseen.
