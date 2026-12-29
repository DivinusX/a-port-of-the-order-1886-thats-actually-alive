# TSR-CP-006: the two faults from the owner's play test

2026-12-28, RTX 5050 Laptop GPU, i5-13450HX, Windows 11. Branch `research/tsr-cp006-owner-faults`, code `bd8116e5`, runtime `5b2baca9151ebacb` (LTO, PGO with copy B's profile). Local only; copy B is unchanged.
It replaces the assumptions in [the first diagnosis](TSR_OWNER_TEST_FAULTS.md).

## 1. Exit 23 at 1920 output: fixed

- Reproduced 2 of 2. Prepared at its own 1920, the game compares the display's size with its output size every frame (guest code 0x89f430) and opens the display again when they differ. Our live resize changes the output size. The second open fails.
- Fix: clear that game flag (device + 0x13664) before a live resize, as images prepared at other widths already have it.
- After: DLSS and FSR starts at 1920, and live changes in a game prepared at 1920, all exit 0. With Vulkan validation: 11 resizes, 0 VUID errors.

## 2. Graphics driver fault: fixed for closing the window

- Cause: the game's process ended while DLSS work was on the GPU. It is **not** caused by changing modes.
- The owner's session: start plus its own length gives 21:54:09.97, to the second; the fault is at 21:54:09.64. The earlier "4 s before the close" used the launcher's log time, which is later.
- Saved logs: 22 of 217 closed sessions with DLSS loaded have a driver fault at the close, 0 of 259 without. Of 27 groups of driver faults since December 26, 22 match a close; the owner's is one of the other 5, for the reason above. The remaining 4 were not explained.
- The earlier note "no other nvlddmkm event in 14 days" was wrong: there were many, mostly from these test runs.
- It also happened with DLSS at native resolution, without super resolution, so the published v0.2.86 is probably affected when DLSS is on. Not tested on the released package.
- Fix: on closing the window, block new submissions and wait for the GPU, 2 s at most.

| Title screen, DLSS native 3840, GPU at 99%, window closed | Driver fault |
| --- | --- |
| Old build (copy B's program) | 4 of 4 |
| Fixed build `f6cd8be2829ce860` | 0 of 6 |
| Final build `5b2baca9151ebacb` | 0 of 3 |

- Copy B's program survived 65 live changes in two sessions, 49 and 16; the only driver fault was at the close of one. The final build: 20 changes while moving, no fault.
- **Blue screen**: at about 22:43 Windows crashed (0x119, video scheduler) while the old build ran in an alternating test that faulted the driver on purpose. Probably a result of those faults; the dump was not analysed. The alternating runs after 22:39:33 are not counted: Windows logged no driver events for them. The old build was not run again.

## Checks

- Native tests: 78 of 78. Python: 835 run, the same 4 known failures.
- Independent AI review: approve with notes. Taken: the flag is cleared before the resize; the wait was removed from `runtime_restart`, which nothing calls. These two edits were tested, not reviewed again.
- Review notes left open: a game function (0x8a9c20) can set the flag again, no caller found; FSR 4's slot recovery waits on the queue without the submit lock (older, rare); a session killed by a timeout skips the wait.

## Not checked

Linux, AMD, the packaged launcher with this build, a long session, F1 used by hand, ending the game any other way than closing its window.

Evidence: `C:\Projects\order1886-tsr-evidence\runs-{x24,y1,y2,y3,z1,z3,z4}`, scripts in `C:\Projects\order1886-forge-evidence`.
