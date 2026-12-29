# FORGE-CP-003: owner test copy, TSR with LTO and PGO

2026-12-28. Branch `research/forge-cp003-tsr-pgo`, source `503d9f08`: a clean merge of the TSR candidate and `research/forge-cp002-pgo`. No new source
code. Local only: nothing pushed, merged into a release line, tagged or released.

## Result

Owner kit B is now `v0.2.86-tsr-preview.7` (runtime `4e0ccf3ef146c15b`). Street, standing, DLSS Ultra Performance to 3840, Native Thread Sync on,
6 alternating pairs of 45 s:

| | preview.6 (no LTO, no PGO) | preview.7 (LTO and PGO) | Change, mean [95%] |
|---|---|---|---|
| Average FPS | 51.4 | 57.8 | |
| Mean frame time | 19.4 ms | 17.3 ms | **-10.9% [-13.0, -8.9]** |
| 1% low | 40.7 FPS | 45.8 FPS | +12.6% [+7.3, +18.0] |

- LTO and PGO were not measured apart here. On v0.2.86, PGO alone gave -8.4%.
- **After a rest the old build is as fast for a short time.** First run of a series: 57.1 and, repeated after 200 s of rest, 56.0 FPS; the next run gave
  52.3. The new build then gave 57.5. Not measured: the new build as first run after a rest. The gain above is for sustained play.
- The GPU clock was 9.8% higher with the new build. Cause or effect was not separated.
- The runner is not limited to 60 FPS. The kit is set to 60 FPS, so gains above 60 do not show there.

## Training

Three 200 s automated runs, super resolution on: prologue (DLSS Performance), Chapter I (FSR 3.1 Balanced), Chapter II (DLSS Ultra Performance).
The benchmark street was not used. Profile SHA-256 `87f1016f397486ffe42118444977d7fc4aaf1d119af4bb831b5fe3cf702e695b`.

## Checks on the shipped program

| Check | Result |
|---|---|
| Native | 78 of 78; the test build produced the same program byte for byte |
| Python, Windows Python | 835 run, the same 4 known failures as TSR-CP-005 |
| Vulkan validation, 20 s, DLSS | 0 errors |
| F1, F7 to F10 | work |
| FSR 3.1 Quality; Chapter II with DLSS | run, pictures look right |
| 10 minutes moving | normal exit, no freeze, none of 9 pictures black |
| Package | its smoke test passed; 750 installed files match the archive |
| Start through the packaged launcher (separate copy) | DLSS 1280x533 to 3840x1599, normal exit |

Not done: an independent review of the merge, a 30-minute session with this program, F1 persistence over a restart, live mode switching, 8 threads, Linux, AMD.
The 30 minutes, the restart and the 8 threads passed on the v0.2.86 PGO build in CP-002.

Previous B: `C:\Projects\order1886-tsr-evidence\kit-B-preview6`, verified. Saves and settings of kit B were unchanged by the installation.
Evidence: `C:\Projects\order1886-forge-evidence` and `order1886-tsr-evidence\runs-k3`, `runs-k4`, `runs-q7`, `runs-t3`.
