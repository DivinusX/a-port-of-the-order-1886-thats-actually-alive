# Issue #71 — Target-Hardware Validation Procedure (community)

The Chapter VI measurements behind `ISSUE_71_ADVANCED_PERFORMANCE.md` were taken on
Linux / AMD RX 9070 XT / Mesa RADV 26.3.1. They are **not** evidence for the RX 6600 +
Windows Adrenalin reporter or the RTX 4080 SUPER + Windows reporter. If you have one of
those machines, this procedure closes the gap. Everything here is read-only for your
game files; the shader cache is regenerable and safe to clear.

## What we need to know

1. Does the launcher's new **Precompile cached shaders** action (System page) reduce the
   Chapter VI drops for you?
2. Does **Enhanced replay (experimental)** (System → Advanced) help or hurt on your
   driver — visually (button prompts, tutorial glyphs) and in frame time?
3. Do the black dots on character faces (issue #71, NVIDIA report) change at all with
   replay on? (They are tracked separately; this is just a correlation check.)

## Procedure (Windows, ~45 minutes)

1. Update to the launcher build that carries this feature (v0.2.69 preview channel or
   newer). Start the game normally once and play until you have unlocked Chapter VI —
   this records the pipeline cache. Note the FPS drops (10–28 FPS) in
   Chapter VI Part 1 — To Humanity.
2. Close the game. Open the launcher → **System** page → note **Cached pipelines** and
   **Last warm-up** (should say *No warm-up session yet.*). Click
   **Precompile cached shaders**. Watch Session output: real `N/M pipelines` numbers
   should advance, and the session closes by itself. Report the recorded
   `done/total`, refusals and exit code shown under **Last warm-up**.
3. Play Chapter VI Part 1 again (same checkpoint). Report whether the drops changed.
4. Turn **Enhanced replay (experimental)** on (System → Advanced), precompile again, and
   play the same scene. Report: frame-time changes, and carefully: do the button prompts,
   the Prologue QTE glyphs and the Turning Point tutorial panel draw correctly? Any wrong
   or missing glyph is important — screenshot it.
5. Collect `Open player data → logs` — the newest `*-boot.log` and any
   `*-precompile.log`, plus `logs/shader-warmup.json` — and attach them to issue #71.

## What each hardware class proves

| Machine | Question answered |
|---|---|
| RX 6600 / Ryzen 7 5700G / Windows (Akoss0001) | Whether the drops are the refused-variant retranslation storm on RDNA2/Adrenalin, and whether precompile + enhanced replay fix the reported scene |
| RTX 4080 SUPER / 5800X3D / Windows 11 (maou42) | Whether launcher precompilation removes shader-compile stutter at 4K DLAA, and whether replayed variants affect the face dots |
| 4 GB GPUs (any vendor) | Whether the v0.2.63 memory-budget safeguards still hold with replay on (no texture thrash) |
| NVIDIA Linux / AMD Linux | Driver-family coverage beyond the single RX 9070 XT measurement |

## Rules

- Do not delete shader caches by hand; use **Clear shader cache** in the launcher.
- Enhanced replay stays off by default; do not leave it on if you saw any visual glyph
  problem — turn it off and report the screenshot.
- A `Session failed (exit 3)` or device-lost exit during these steps is new information;
  report it with the logs, not as a follow-up to the FPS thread.
