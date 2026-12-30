# Known Issues (`v0.2.87` candidate)

## New in this candidate
- **Linux and AMD were tested on one PC only** (RX 9070 XT): [report](verification/2026-12-29-v0.2.87-linux.md).
- **1280 is the smallest scene width:** at 1920x1080 output, Quality, Balanced, Performance and Ultra Performance all render 1280x720 (`gpu/shim/order_tsr_math.h`, `RenderWidth`).
- **FORGE renderer, theoretical stale entry:** a shader without the usual `0xBEEB03FF` prefix, replaced in place by a shorter one with the same first two words, could be taken for the old one. Never seen. Turning the FORGE renderer off removes the path.
- **Host-error stops (exit 21):** objects first used after start-up are still destroyed before the GPU is idle, so such a stop may report a crash instead of code 21. The game has already failed at that point.
- **Shutdown log:** an error while the window is being resized always waits the full 2 s and may report the GPU as busy when it is not.
- **Shader cache, file ignored until the next start (older than this version, same code as `v0.2.86`):** when a cache file is asked for at the moment
  it is being written, `LoadVector` (`gpu/shadps4/video_core/cache_storage.cpp`) can mark it absent just after the writer marked it present. The shader
  may then be built once more. No wrong data is used. This also makes `blob-index-test` fail by chance (13 of 100 runs on the Windows test PC,
  line 192): run the job again. Fix in the next version: do not mark a pending entry absent.

## From `v0.2.85`

## Deferred CLARITY Research
- **Intermittent Atrium geometry artifact (owner-reported, pre-existing):**
  - Reported during pre-`v0.2.85` gameplay checks; **not** introduced by Native Shader Look-Ahead L2.
  - Video evidence preserved by the owner.
  - **Deferred** to future CLARITY research. **No rendering code changes** were made in `v0.2.85` to address it.

## Other Pre-Existing Known Issues
- **Boot crash `632e6b636f6c` (exit code 3):** Pre-existing `v0.2.84` intermittent early startup crash (~1.5 s before menu). Repeating the launch starts normally.
- **Hung shader translator on shutdown:** If a shader translation never terminates, shutdown still waits for the worker thread (same exposure as `v0.2.84`).
