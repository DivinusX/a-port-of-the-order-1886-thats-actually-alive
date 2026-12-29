# TSR-CP-007: copy B updated with both fixes

2026-12-28. Owner kit B is `v0.2.86-tsr-preview.8`, code `bd8116e5`, runtime `5b2baca9151ebacb` (LTO, PGO with preview.7's profile).
Package SHA-256 `fe316e3bfbd13c288da396076e1bfe1d3aad99510e805f096d4d3ce03d1e69f0`. Local only.

## Causes and fixes

| | Cause | Fix |
| --- | --- | --- |
| Exit 23 at 1920 output | Prepared at its own 1920, the game reopens the display when its output size differs from it; our live resize changes that size | Clear the game's follow-display flag before the resize |
| Graphics driver fault | The process ended while DLSS work was on the GPU | On closing the window, block submissions and wait for the GPU, 2 s at most |

Tests and limits: [TSR-CP-006](TSR_CP006_OWNER_FAULTS_FIXED.md).

## Is the published v0.2.86 affected?

From its source (`4178fc9b`) only; no older build was started.

- **Exit 23: no.** It has no live resize (`ps4_render_size.cpp` does not exist there).
- **Driver fault: probably, with DLSS on.** `gpu/shim/ps4gpu.cpp:252-256` prints, saves and calls `std::_Exit(0)` with no wait for the GPU, the same code that faulted here.
  It runs DLSS as DLAA through the same provider library, and faults were logged in DLSS sessions without super resolution. Not demonstrated on the released package. FSR and no upscaler: no fault in 263 saved sessions, only 24 of them FSR.
- The fix is small and separate from super resolution; it could go into a v0.2.86 correction if the owner wants one.

## Checks on the package

| Check | Result |
| --- | --- |
| Package smoke test | passed |
| Packaged launcher, separate copy, the owner's settings (1920 output, DLSS Ultra Performance) | started, 1280x533 to 1920x800, exit 0, no driver event |
| Same copy, DLSS native at 3840 | started, exit 0, no driver event |
| Installation | 750 files match the package; saves and settings unchanged |

The previous B is in `C:\Projects\order1886-tsr-evidence\kit-B-preview7-UNSAFE-DO-NOT-LAUNCH`: 12,662 files verified, then its three programs renamed to `.unsafe` and a warning file added.
Older backups there (preview.2, 5, 6) close the same way and were not marked.

Not checked: the installed copy itself was not started; Linux, AMD, a long session, F1 by hand.
