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
