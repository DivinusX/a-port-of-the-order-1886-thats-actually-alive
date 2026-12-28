# TSR-CP-003: changing the upscaler, mode and render size while playing

2026-12-28. Branch `research/tsr-live-switching`, on top of the sealed TSR-CP-002. Local only.
In CP-002 every one of these needed a relaunch. Tests: [verification](../verification/2026-12-28-tsr-live-switching.md).

## What changes live (F1 > Graphics > Screen)

| Setting | Live | Needs a restart |
| --- | --- | --- |
| Upscaling | Linear, FSR 1, FSR 3.1, DLSS | FSR 4 |
| Super resolution | every mode up to the prepared width | a mode that renders wider than that |
| Render resolution, Output resolution | up to the prepared width; any output | a wider render size |
| Sharpening | always | - |

The launcher prepares the game for the largest of: the player's render width, the running mode, and Quality at the
chosen output. Render width 3840 therefore makes native 4K available live. Preparing 4K costs about 95 MiB more
video memory than preparing 1920 (measured, same scene).

## How a change is made (`gpu/shim/ps4_render_size.cpp`)

1. The menu stores the choice and bumps a counter. The game's begin-frame method compares it once per frame: this is all the
   work done when nothing changes. It waits until the choice has been still for 0.4 s.
2. It waits until the GPU is idle (0.5 s at most, five tries, then the change is dropped with a log line).
3. `OrderTsr::Switch`, on the command thread: recorder drained, scheduler finished, provider and its images destroyed,
   history and jitter state cleared.
4. The engine's own release and resize functions run at the new size. Its complete resize is never called: it opens the display
   again and fails. Target memory comes from a stack that never frees, so every target gets its first block back.
5. Targets whose description did not change (shadow maps, exposure) keep their contents. Copies of the changed descriptions
   in the post-processing tables are replaced.
6. Three flips are not shown: the last frame of the old size, and the first of the new one, whose exposure flashes.

A provider that cannot start returns the scene to the player's own width, without super resolution.

## Decisions to know about

- **FSR 3.1 and DLSS are now loaded, and their Vulkan extensions enabled, even with the upscaler off.** Otherwise the first
  switch would need a new device. Super resolution itself stays off by default. This is the one change a player who never
  uses the feature still gets.
- `StoreLauncherNumber` adds a missing `sharpness` key; before, the choice was lost at restart without a message.
- `ORDER1886_TSR` no longer overrides the launcher's preset. Use `ORDER1886_SR_MODE`, `_SR_OUTPUT`, `_SR_NATIVE_WIDTH`.
  `ORDER1886_UPSCALING_CYCLE=<seconds>:<upscaler>+<mode>/...` switches by itself, for tests.

## Limits

- DLSS stops the picture for 2.2 to 2.5 s when it starts or changes mode. The time is spent after the switch itself; that it is
  NVIDIA's own start-up is likely, not proven. FSR and off take 0.2 to 0.5 s.
- The result code of the engine's resize is logged but not acted on. It was 0 in every run.
- The function addresses are for CUSA00785 01.02. Another build is detected and keeps restart-only switching.
- Not run on Linux or AMD, on an HDR display, in 16:9 framing, or in an ultrawide window.
- All limits of CP-002 remain, including placeholder camera near, far and field of view for FSR.
