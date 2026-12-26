# Third-Party Notices & Licensing Audit (`v0.2.85`)

> **PUBLIC RELEASE GATE:** The Windows build links against MSYS2 CLANG64 FFmpeg libraries (`libavcodec`, `libavutil`, `libswscale`, `libavformat`, `libswresample`) and their transitive codec DLLs. **`mingw-w64-clang-x86_64-ffmpeg 9.1-1` is licensed under `GPL-3.0-or-later`.** Before publicly distributing binary packages, include the full GPL-3.0 license text and a written offer / matching archive URL for Corresponding Source of every GPL-covered DLL distributed in `bin/`.

## Distributed Media & Codec Binaries Audited (`bin/*.dll`)

| Binary | Size (bytes) | MSYS2 Package / Version (observed on build host) | License | Source / Notes |
|---|---:|---|---|---|
| `avcodec-63.dll` | 19,461,120 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ (linked via `pkg-config --libs libavcodec`) |
| `avformat-63.dll` | 2,920,960 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ |
| `avutil-61.dll` | 1,182,720 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ (linked via `pkg-config --libs libavutil`) |
| `swscale-10.dll` | 1,952,768 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ (linked via `pkg-config --libs libswscale`) |
| `swresample-7.dll` | 167,424 | `mingw-w64-clang-x86_64-ffmpeg 9.1-1` | **`GPL-3.0-or-later`** | https://ffmpeg.org/ |
| `libx264-165.dll` | 2,205,696 | transitive dependency *(package name not installed individually in query; verify exact MSYS2 package/version at packaging time)* | **`GPL-2.0-or-later`** | https://www.videolan.org/developers/x264.html |
| `libx265-224.dll` | 21,486,592 | `mingw-w64-clang-x86_64-x265 4.3-1` | **`GPL-2.0-or-later`** | https://www.videolan.org/developers/x265.html |
| `libdav1d-7.dll` | 2,128,384 | `mingw-w64-clang-x86_64-dav1d 1.5.5-1` | `BSD-2-Clause` | https://code.videolan.org/videolan/dav1d |
| `librav1e.dll` | 3,266,048 | `mingw-w64-clang-x86_64-rav1e 0.8.1-1` | `BSD-2-Clause` | https://github.com/xiph/rav1e |
| `libSvtAv1Enc-4.dll` | 8,340,992 | `mingw-w64-clang-x86_64-svt-av1 4.3.0-1` | `BSD-3-Clause-Clear` | https://gitlab.com/AOMediaCodec/SVT-AV1 |

## Compatibility Assessment
- This repository's `LICENSE` is **`GPL-2.0-or-later`**, which explicitly allows combining with **`GPL-3.0-or-later`** components (including FFmpeg 9.1-1), with the **combined binary distribution governed by GPL-3.0-or-later**.
- `x264` and `x265` (`GPL-2.0-or-later`) are compatible under GPL-3.0-or-later.
- `dav1d`, `rav1e`, and `SVT-AV1` are permissive BSD licenses compatible with GPL-3.0-or-later.

## Required Actions Before Public Binary Distribution
1. Bundle the full **GNU GPL v3** text alongside existing `LICENSE` (GPL v2) in the release archive.
2. Record the exact MSYS2 package version and build flags (`--enable-gpl`, `--enable-version3`, etc.) of `ffmpeg`, `x264`, and `x265` bundled in the actual release zip (note: `libx264-165.dll` was present in `bin/` without a standalone `mingw-w64-clang-x86_64-x264` entry on the current host; verify its exact package origin before shipping).
3. Include a Corresponding Source URL or matching source archive/written offer for all GPL binaries shipped in the release package (per GPL-3.0 §6).
4. Include copyright/license texts for `dav1d`, `rav1e`, and `SVT-AV1` (and other bundled third-party libraries).
