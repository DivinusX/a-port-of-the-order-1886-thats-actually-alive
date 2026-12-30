# Windows source build

Install MSYS2 in C:\msys64 (or set MSYS2_ROOT). In the CLANG64 shell:

```bash
pacman -S --needed git patch \
  mingw-w64-clang-x86_64-{toolchain,cmake,ninja,pkgconf,python} \
  mingw-w64-clang-x86_64-{vulkan-headers,vulkan-loader,vulkan-memory-allocator,glslang} \
  mingw-w64-clang-x86_64-{sdl3,fmt,boost,robin-map,xxhash,ffmpeg,zydis} \
  mingw-w64-clang-x86_64-{spirv-tools,spirv-headers,spirv-cross}
git submodule update --init --recursive
```

From the repository in PowerShell:

```powershell
& C:\msys64\usr\bin\bash.exe build.sh --test
```

The script initializes MSYS2 paths, handles Windows checkout line endings, configures CMake with CLANG64, and builds the dedicated order1886-runtime target. Outputs: out/order1886-runtime.exe, out/ps4-gpu-capabilities.exe, out/runtime-build.json, and the upscaler providers out/order1886_fsr3.dll and out/order1886_fsr4.dll (the FSR 4 provider needs the v07 asset bundle staged into the package's `bin/fsr4/`; without it the runtime falls back to FSR 3.1 and says why in the log). The receipt binds source revision, dirty state, compiler and target, effective LTO and PGO, source-file digest and submodule revisions to the executable SHA256.

Windows releases use link-time optimization and a recorded profile (PGO):

```bash
ORDER1886_LTO=ON ORDER1886_PGO=use bash build.sh --test
```

- The profile is `gpu/profiles/windows/order1886-clang-<version>.proftext`, with its `.sha256`. Clang 23.1.6 is
  required: another version does not find the file, because the C++ library puts its version in function names.
- Boost 1.92.0 is required too: its containers are inlined into the hottest functions, and 1.93.0 makes 3.8% of the profile stale. CI pins both.
  To move to another version of either, change the pin and train again.
- It is stored as text with the checkout path replaced, so it works in any folder. A new profile rebuilds everything.
- A full build counts what changed functions discard of the profile. The receipt records it, and over 2% stops the
  build: train a new profile. Renamed functions and changed signatures are not counted: after such changes in hot
  code, train again whatever the number says. The packager refuses an incremental build, which counts nothing.

To train one, build with `ORDER1886_PGO=generate`, play several chapters with that program (set
`LLVM_PROFILE_FILE=<repo>/pgo/<name>.profraw` for each session and close the game normally), then from the
repository in the CLANG64 shell:

```bash
d=gpu/profiles/windows; f=order1886-clang-$(clang -dumpversion).proftext
llvm-profdata merge --text pgo/*.profraw | sed "s/\r$//; s#$(cygpath -m "$PWD")/#@ORDER1886_ROOT@/#g" > $d/$f
(cd $d && sha256sum $f | sed 's/ \*/  /' > $f.sha256)
```

Train on the final source, in the folder the instrumented program was built in, and never on the scene used as benchmark.

Install Windows Python 3.11+ with Tk, Pillow and iced-x86 for source-launcher/image preparation. The package builder creates its private Python environment. Packaged users do not require Python or MSYS2.

The reference source supplied at D:\Emulator\PS4\shadPS4 was inspected at revision 5aa7ffa3f4f21bba827d7865ed8f69f98f993542 (0.20.1 WIP). It contained no Windows executable in the audited inventory. The reference directory is read-only implementation evidence and is not a runtime fallback.

The package builder creates `out/order1886-pyenv`. Once it exists, its installed
dependencies can run the complete Windows Python regression suite:

```powershell
& out/order1886-pyenv/Scripts/python.exe -m unittest discover -s tests
```

`build.sh --test` builds the runtime and semaphore fixtures in `out/gpu` on
Windows. The Python tests select those `.exe` files and provide their CLANG64
DLL path. A source Python without `iced-x86`, or absent native test binaries,
still reports the corresponding skips; those skips are not passing checks.

See docs/order1886-runtime-status.md for current real-game results. Source compilation and launcher tests do not establish rendering or gameplay.

## Linux source build and package

The same `build.sh` builds the runtime on Linux; it takes the compiler from `CC` and the
Vulkan/SDL3/FFmpeg packages from `pkg-config`. Two requirements are easy to miss:

- **Use clang, not GCC 13.** The shader compiler uses C++23 explicit object parameters, which GCC 13
  does not implement. `CC=clang CXX=clang++ ./build.sh --test`.
- **Vulkan headers must be 1.4.x.** Distribution packages on Ubuntu 24.04 ship 1.3.275, which lacks
  `VK_KHR_compute_shader_derivatives`, `VK_KHR_pipeline_binary` and the newer driver ids. Build
  `KhronosGroup/Vulkan-Headers` at `vulkan-sdk-1.4.357.0` into `/usr/local` and set
  `VULKAN_SDK=/usr/local`.

SDL3 is not packaged on 24.04 either; build it from source (tag `release-3.2.30`) with the ALSA,
PulseAudio and udev headers present, because the runtime's audio and pad backends need them.

To produce the portable package:

```bash
go install github.com/wailsapp/wails/v2/cmd/wails@v2.17.0
(cd launcher-go && "$(go env GOPATH)/bin/wails" build -clean -skipbindings \
    -platform linux/amd64 -tags webkit2_41)
python -m PyInstaller --noconfirm --clean --console --onedir --name order1886-worker \
    --paths "$PWD" --add-data "$PWD/scripts:scripts" --distpath out/worker-dist \
    --workpath out/worker-build --specpath out launcher/order1886_worker.py
python packaging/linux/order1886-go-package.py \
    --runtime out/order1886-runtime --gpu out/gpu/libps4gpu.so \
    --launcher "launcher-go/build/bin/The Order 1886" \
    --worker out/worker-dist/order1886-worker
```

The workflow `.github/workflows/order1886-go-linux-package.yml` runs exactly that and then the
package smoke, which checks the manifest hashes, both entry points, the update helper, the worker
protocol, update preflight and the patch catalogue in a relocated directory.

**None of this establishes gameplay on Linux.** The Linux package has never run The Order: 1886; the
smoke covers the package, and the runtime checks cover the CPU paths.