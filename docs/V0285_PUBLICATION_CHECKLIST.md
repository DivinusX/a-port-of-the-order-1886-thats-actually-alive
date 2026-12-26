# `v0.2.85` Final Publication Checklist

**Status:** All autonomous Windows release gates complete (`SMOOTH-CP-035`). **No push, tag, deployment, or publication performed.**

## Autonomous Gates Completed
- [x] Clean `release/v0.2.85` branch & worktree from `v0.2.84` (`C:\Projects\order1886-v0285`).
- [x] Production diff audited (27 files, zero `ps4_sdm*`, `SMOOTH-05B`, `SMOOTH-05D`, Native Cache Scheduling, Native Frame Pacing, or speculative pipeline preparation).
- [x] Default Level 2 ON (`4` workers, `512/512/64 MiB`, `saved / 4` compensation) and rollback override `ORDER1886_SHADER_LOOKAHEAD=0`.
- [x] Explicit `#include <string_view>` added to `vk_pipeline_cache.cpp`.
- [x] Windows native suite: **`75/75` PASS** (`v0285/verification/native-3.log`).
- [x] Windows Python suite: **`820` tests, exact same `4` known failures** (`v0285/verification/python-suite-final.log`).
- [x] Static Linux portability audit: PASS (`thread.{h,cpp}`, `ps4_assert_recover.h`, `ps4_shader_scan.h`, `vk_pipeline_cache.cpp`, `order1886-go-linux-package.yml` ready).
- [x] Codec binary provenance resolved:
  - `ffmpeg 9.1-1` (`GPL-3.0-or-later`), `libx264 0.165.r3222.b35605a-3` (`GPL-2.0-or-later`), `dav1d 1.5.5-1`, `rav1e 0.8.1-1`, `svt-av1 4.3.0-1`.
  - `libx265-224.dll`: PE `ProductVersion 4.4`, `X265_BUILD=224`, `LegalCopyright: Multicoreware: GPLv2 or commercial`, `SHA-256: a417c878fce77588f9a5cc23bdf338a48edeee0d59b7ad56d76ad0e4476765bf`.
- [x] Official `LICENSES/GPL-3.0.txt` (`3972dc97...`), BSD/AV1 licenses, and GPL-3.0 §6(b) written offer bundled in `order1886-win-x86_64-v0.2.85-rc2.zip`.
- [x] Internal zip audit: `678` entries, `0` forbidden/stray files, in-zip runtime `3d607f55...` and `GPL-3.0.txt` SHA-256 verified.
- [x] Deferred intermittent Atrium geometry artifact documented in `docs/KNOWN_ISSUES.md` (zero rendering code edits).
- [x] Automated Windows RC2 startup/rollback smoke test: see `v0285/auto-smoke/summary.json`.

## Owner Gates Remaining Before Public Release
1. **Authorize remote push to trigger Linux CI build** (no local WSL distro or Docker available on this Windows host):
   ```powershell
   git -C C:\Projects\order1886-v0285 push -u origin release/v0.2.85
   ```
   Then monitor `.github/workflows/order1886-go-linux-package.yml` for Linux compilation, native tests, and tarball packaging.
2. **Physical gameplay validation (explicitly PENDING until performed):**
   - Windows owner visual/audio/input check (`v0285/smoke/1-v0285-default-L2.cmd`, `2-v0285-rollback-0.cmd`) — automated smoke test does **not** certify visual/audio/input quality.
   - Linux `RX 9070 XT` physical gameplay validation (`docs/LINUX_RX9070XT_VALIDATION.md`) when hardware is available (or explicitly document as pending in public release notes).
3. **Final tag & GitHub release upload** (upload **`order1886-win-x86_64-v0.2.85-rc2.zip`** + `.sha256`, plus CI Linux tarball + `.sha256`, and final `RELEASE_NOTES_v0.2.85.md`). Do **not** upload earlier `rc.zip`.
