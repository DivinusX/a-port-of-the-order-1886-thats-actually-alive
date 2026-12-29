# FORGE-CP-004: stage 3, faster shader marker search

2026-12-28. Branch `research/forge-cp004-marker-search`. Local only. One laptop, one scene.

## Verdict: under the 3% rule, dropped. Stage 3 is closed.

The change (`b0a9fda2`) is reverted on this branch and stays in its history. Owner kit B never contained it.

| Street, against owner kit B (`4e0ccf3ef146c15b`) | Frame time, mean [95%] | FPS |
|---|---|---|
| 7 valid pairs | **-1.89% [-4.15, +0.36]** | 57.9 to 59.0 |
| All 8 pairs | -2.88% [-5.88, +0.12] | 57.8 to 59.5 |

- **Pair 5 is not valid.** The laptop was on battery from 21:22:45 to 21:24:02, nearly all of run 10, and the camera pointed at the ground at its end. It was
  the largest gain (-9.8%). It was removed after seeing the results; the verdict is the same with it.
- Both intervals include 0, so a gain is not proven either. A real gain of 1 to 2% is possible. No more pairs were run: neither figure reaches 3%.
- The gate estimated 3.3% (2.5 to 4.2%). Why it fell short was not measured. The profile-built loop in the game may be faster than the one in the test, or
  less of thread A's time may reach the frame than the older delay shares said.
- Speed drifted during the series: the old program ran at 54 to 58 FPS in the first half and about 60 in the last four runs.

## What was built

`SearchBinaryInfo` compared four words at a time (SSE2) instead of one. Same recipe as kit B: fresh training in the same three chapters, LTO and PGO on.
A new test passed on the old and the new loop and caught 6 of 6 deliberately broken versions. It was run by hand: `build.sh` has separate
test lists, and the test was added only to the Linux one. The Windows suite passed 78 of 78 without it. No independent review, gameplay checks or
long session, since the change is dropped.

## What is left of FORGE

- PGO with LTO stays the one accepted result (CP-002, CP-003).
- No other single cost is both large and cheap to remove. Stage 4, splitting draw preparation over two threads, is large and risky and not started.
- **`compute-pipe-test` (TSR-CP-005) has the same gap: `build.sh` does not run it on Windows.** Not changed here.

Evidence: `C:\Projects\order1886-forge-evidence` (`marker-pairs.log`, `marker16.png`, `bin4`, `pgo-cp004`), runs in `order1886-tsr-evidence\runs-k5`.
