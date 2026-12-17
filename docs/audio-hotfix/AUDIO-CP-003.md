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
