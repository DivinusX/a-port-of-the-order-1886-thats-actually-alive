# Third-Party Notices & Licensing Audit (`v0.2.85`)

> **PUBLIC RELEASE GATE:** The Windows build links against MSYS2 CLANG64 FFmpeg libraries (`libavcodec`, `libavutil`, `libswscale`, `libavformat`, `libswresample`) and their transitive codec DLLs. **`mingw-w64-clang-x86_64-ffmpeg 9.1-1` is licensed under `GPL-3.0-or-later`.** Before publicly distributing binary packages, include the full **GNU GPL v3** license text and a Corresponding Source offer / matching archive URL for every GPL-covered DLL distributed in `bin/`.

## Distributed Media & Codec Binaries Audited (`bin/*.dll`)

Verified via `pacman -Qo` on the Windows build host (`C:\msys64\clang64\bin\`):

| Binary | Size (bytes) | Exact MSYS2 Package / Provenance | License | Upstream Source |
|---|---:|---|---|---|
| `avcodec-63.dll` | 19,461,120 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ |
| `avformat-63.dll` | 2,920,960 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ |
| `avutil-61.dll` | 1,182,720 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ |
| `swscale-10.dll` | 1,952,768 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ |
| `swresample-7.dll` | 167,424 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ |
| `libx264-165.dll` | 2,205,696 | `mingw-w64-clang-x86_64-libx264 0.165.r3222.b35605a-3` | **`GPL-2.0-or-later`** | https://www.videolan.org/developers/x264.html |
| `libx265-224.dll` | 21,486,592 | `x265 4.4` (`X265_BUILD=224`, inherited from `v0.2.84` CI-built Windows package; PE `LegalCopyright: Multicoreware: GPLv2 or commercial`; SHA-256 `a417c878fce77588f9a5cc23bdf338a48edeee0d59b7ad56d76ad0e4476765bf`). Local MSYS2 host has `mingw-w64-clang-x86_64-x265 4.3-1` (`libx265-217.dll`). | **`GPL-2.0-or-later`** | https://www.videolan.org/developers/x265.html |
| `libdav1d-7.dll` | 2,128,384 | `mingw-w64-clang-x86_64-dav1d 1.5.5-1` | `BSD-2-Clause` | https://code.videolan.org/videolan/dav1d (`LICENSES/dav1d/`) |
| `librav1e.dll` | 3,266,048 | `mingw-w64-clang-x86_64-rav1e 0.8.1-1` | `BSD-2-Clause` | https://github.com/xiph/rav1e (`LICENSES/rav1e/`) |
| `libSvtAv1Enc-4.dll` | 8,340,992 | `mingw-w64-clang-x86_64-svt-av1 4.3.0-1` | `BSD-3-Clause-Clear` | https://gitlab.com/AOMediaCodec/SVT-AV1 (`LICENSES/svt-av1/`) |

## Bundled Notices in `LICENSES/`
- **`LICENSES/GPL-3.0.txt`** — official GNU General Public License Version 3 (`COPYING.GPLv3`, byte-identical across MSYS2 CLANG64 and Git for Windows).
- `LICENSES/dav1d/` (`COPYING`, `PATENTS`) — copied from MSYS2 `dav1d 1.5.5-1`.
- `LICENSES/rav1e/` (`LICENSE`, `PATENTS`) — copied from MSYS2 `rav1e 0.8.1-1`.
- `LICENSES/svt-av1/` (`LICENSE`, `PATENTS.md`) — copied from MSYS2 `svt-av1 4.3.0-1`.
- Existing project `LICENSE` (`GPL-2.0-or-later`) and `packaging/windows/ATTRIBUTION-Order1886.txt` remain intact.

## Compatibility & GPL-3.0 §6 Corresponding Source Offer
- This repository's `LICENSE` is **`GPL-2.0-or-later`**, compatible with **`GPL-3.0-or-later`** (`ffmpeg 9.1-1`); the combined binary distribution is governed by **`GPL-3.0-or-later`**.
- **Written offer (GPL-3.0 §6(b)):** The Corresponding Source for all GPL-covered components distributed in `bin/` (including `order1886-runtime.exe`, `ffmpeg 9.1-1`, `libx264 0.165.r3222.b35605a-3`, and `x265`) is available from the project maintainers upon request for at least three years from distribution, and from the respective upstream archives (`https://packages.msys2.org/`, `https://ffmpeg.org/`, `https://www.videolan.org/developers/x264.html`, `https://www.videolan.org/developers/x265.html`).
- **One packaging check remaining before public upload:** match the inherited `libx265-224.dll` (from `v0.2.84`'s `package-manifest.json`) to its exact CI MSYS2 package version (or rebuild against local `mingw-w64-clang-x86_64-x265 4.3-1` → `libx265-217.dll`) when publishing the final release zip.
