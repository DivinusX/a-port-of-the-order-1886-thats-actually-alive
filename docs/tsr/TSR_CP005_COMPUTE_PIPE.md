# TSR-CP-005: memory walk counted, compute pipe tried

2026-12-28. Branch `research/tsr-cp005-compute-pipe`, on the sealed CP-004. Local only: nothing pushed, merged, tagged or released.
One Windows laptop (RTX 5050 Laptop, i5-13450HX), Native Thread Synchronization on in every measurement.

## Verdict

| Idea | Result | Decision |
|---|---|---|
| Skip the repeated memory walk (TOport `7aad56ef`) | It never ran in the measured street: 0 walks per second in all 38 readings | Not ported |
| Compute pipe (TOport) | Frame time about 3% lower, just under the agreed 3% bar | Kept as an experimental switch, **off by default, not recommended for release** |

## Compute pipe: what it does

The GPU command thread (A) waited for the draw recording thread (B) before each compute packet and guest readback.
With `ORDER1886_COMPUTE_PIPE=1` that work is handed to B in order instead. Launcher: System > Advanced > Compute pipe (experimental).
Next launch only. Parts `a` to `g` are described in `liverpool.cpp`; `a` is needed by the others.

Adapted from IgorAugustoHH/The-Order-1886-PC-Port (GPL-2.0), commits `ed9f27d5`, `5351b7b5`, `8a6309c9`, `7400e788`,
`323724f3`, `0c5bc7c3`; credited in `notices/ATTRIBUTION.txt`. Differences from it:

- Labels and small writes are handed over before the wait that made handing them over pointless.
- Compute DMA is handed over too: it was all of the remaining compute waits.
- Only readback commands are handed over; any other command still waits.
- A queued WriteData is copied whole. The version ported lost its last dword, so a label could get stale ring bytes.
- A queued write decides a wait, not older memory; commands a queued write will patch are read after that write.

## Measurements

Street scene, DLSS Ultra Performance, 3840 output, standing still. The switch flips every 2 s inside one 62 s run (ABBA, 15 pairs a run,
first 0.5 s after a flip dropped). Rule fixed before the last runs: median of all pairs of six runs, nothing removed.

| Build | Runs | Median frame time | Mean |
|---|---|---|---|
| First version (had the ordering bugs) | 6 (90 pairs) | -2.63% | -2.38% ± 0.95 |
| Ordering fixed | 6 (90 pairs) | **-2.97%** | -3.25% ± 0.62 |
| Final build | 2 (30 pairs) | not pooled | -2.62%, -3.11% |

- One of the six fixed runs (-6.8%) ran on a slowed PC and flatters the result; the other five average -2.5%.
- Control with the pipe never on: +0.36% ± 1.18.
- About 1 to 1.5 FPS at 52 FPS. The 99th percentile frame time does not change measurably.
- Waits per second fell from about 2,500-2,800 to about 155, yet A still waits about 50% of the time: B is 95-98% busy with either setting.
  The limit is B's own work per draw, not the hand-over.
- While moving, the test could not measure a difference (+9.6% ± 11.9).

## Checks

| Check | Build | Result |
|---|---|---|
| Native tests, new `compute-pipe-test` included | final | pass |
| Python, 835 tests | final | the same 4 known failures as v0.2.86 |
| Vulkan validation, pipe on, street | final | 0 errors |
| Chapter II load and cutscene | final (pipe on); earlier fixed build (on and off) | loads; pictures match |
| 12 minutes moving, pipe and thread sync on | fixed build, before the last three order checks | no freeze, longest frame 37 ms, normal exit |
| F1, F7, F8, F9, F10 | final | work |
| Owner kit through its own launcher, switch off and on | final | starts, renders, closes; saves unchanged |
| Independent AI review | first and fixed version | blocked, then approved with notes; its last fixes were not reviewed again |

Open: compute resource tables are still read on A while a write to them may be queued. A sampled check (`ORDER1886_PIPE_VERIFY=50`, 15 s)
reported nothing. The order rules themselves have no unit test. Linux and AMD were not built or run. No session over 12 minutes.

## Next

- Thread sync on is the setting to use; the compute pipe adds little on top.
- What remains is B's cost per draw. That is **PROJECT FORGE**, the broader CPU rendering backend modernization: a separate future
  initiative, not started and not part of TSR.

Evidence: `C:\Projects\order1886-tsr-evidence\cp005`, `runs-c1..c3`, `runs-ab1..ab8`, `runs-q1..q4`.
