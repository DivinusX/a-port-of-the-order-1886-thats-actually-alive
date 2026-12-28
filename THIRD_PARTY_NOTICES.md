# Third-Party Notices

## Bundled native libraries

`notices/LIBRARIES.md` in each package lists every bundled FFmpeg, codec and support library with its package, version, project, and its license or license text.
The package build generates it from the package database of the machine that builds the release (`packaging/order1886_library_notices.py`), so it
describes the files in that package. The Windows build stops when a library cannot be traced to an installed MSYS2 package.

- `notices/libraries/` holds the license files those packages carry.
- `notices/LICENSES/` holds the common texts (GPL 2.0 and 3.0, LGPL 2.1 and 3.0, Apache 2.0) and the texts of `dav1d`, `rav1e`,
  `svt-av1`, `libtheora`, `libvorbis`, `libvpx`, `SDL3` and `p11-kit`.
- Where a distribution's package carries no license file, the list says so and names the license and the project's own site.

The Windows libraries come from MSYS2 CLANG64, the Linux ones from Ubuntu 24.04; SDL3 is built from its published source on Linux.
FFmpeg is **GPL-3.0-or-later** in the MSYS2 build; x264 and x265 are **GPL-2.0-or-later**.

## Other components

- **FSR providers** (`order1886_fsr3`, `order1886_fsr4`): MIT, built from `gpu/third_party/fsr-vulkan`, which includes AMD FidelityFX SDK sources (MIT).
  The FSR 4 v07 model files carry their own notice, `bin/fsr4/LICENSE-FSR4-v07.txt`.
- **DLSS** (Windows): the bridge is MIT (`gpu/dlss_bridge/LICENSE.txt`); NVIDIA's `nvngx_dlss.dll` is under `notices/NVIDIA-DLSS-LICENSE.txt`.
- **Launcher and worker:** `notices/go/` and `notices/python/`.
- **Project credits, fonts and artwork:** `notices/ATTRIBUTION.txt`.

## Compatibility and source offer (GPL-3.0 section 6)

This repository's `LICENSE` is **GPL-2.0-or-later**, which is compatible with GPL-3.0-or-later; the combined binary distribution is governed by
**GPL-3.0-or-later**.

**Written offer (GPL-3.0 section 6(b)):** the Corresponding Source for all GPL-covered components distributed in the packages, including the game
runtime and every GPL or LGPL library named in `notices/LIBRARIES.md`, is available from the project maintainers on request for at least three years
from distribution. It is also available from this repository at the release tag, from the MSYS2 (`https://packages.msys2.org/`) and Ubuntu
(`https://packages.ubuntu.com/`) source archives, and from the projects linked in that list.
