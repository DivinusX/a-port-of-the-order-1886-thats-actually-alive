# Linux and AMD qualification: v0.2.87 handoff

For the agent (Antigravity) working on the owner's native Linux PC with the AMD RX 9070 XT. The Windows side is in
[forge2/V0287_RELEASE_QUALIFICATION.md](forge2/V0287_RELEASE_QUALIFICATION.md).

**Nothing in this release has been built or run on Linux or on AMD hardware.** What is said about them below comes from
reading the code.

## Owner requirements (2026-12-29, mandatory for the release)

1. Every accepted FORGE optimization is **on by default on Windows and Linux**. A rollback switch stays.
2. Each platform gets its own **LTO + PGO** build, qualified on that platform. AMD compatibility is checked on real hardware.
3. Rejected and experimental work stays off by default: preparation workers, compute pipe, Native Frame Pacing, Native Thread Sync.
4. The only performance benchmark is **BENCH-CH06-S01-OTH** (*Oh, The Humanity!*), on both platforms.
5. A meaningful regression on Linux is investigated and fixed before the release is called ready.
6. Never claim equal FPS on different hardware.
7. No push, merge, tag or publication without the owner's approval for that action. No WSL.

| Optimization | Default | Rollback |
|---|---|---|
| FORGE renderer: shader info cache, register scan, texture sets | on, from the launcher (`forge_renderer`) | launcher *System > Advanced*, or `--forge-renderer 0` |
| Constant copies without locks | on, in the runtime | bit 60 in `ORDER1886_TOGGLE_FILE` (1152921504606846976), read while the game runs |
| LTO + PGO | Windows: on. **Linux: LTO only until you train a profile** | `ORDER1886_PGO=off` |

The runtime started by hand has FORGE **off** unless `ORDER1886_FORGE_RENDERER=1`: the launcher passes the default.

## 1. Get the source and the test data

The branch is not on GitHub. Copy the folder `C:\Projects\order1886-forge-evidence\release-v0287\linux-handoff` to the Linux PC:

| File | What it is |
|---|---|
| `forge2.bundle` | the branch `research/forge2-renderer`, complete history |
| `oth-save-master.tar.gz` | the fixed OTH save. Private: never commit it. Never use it in place, copy it |
| `oth_linux.py` | the benchmark without the Windows harness. Its start, pad and measuring parts were tried on Windows; its AMD sensors were not |
| `SHA256SUMS.txt` | check first: `sha256sum -c SHA256SUMS.txt` |

```bash
git clone -b research/forge2-renderer forge2.bundle order1886 && cd order1886
git remote set-url origin https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive.git
git remote set-url --push origin DISABLED
git submodule update --init --recursive
```

You also need the owner's extracted game folder (CUSA00785, with update 1.02).

## 2. Build

Build in an **Ubuntu 24.04** container, such as distrobox or podman, with the packages of
`.github/workflows/order1886-go-linux-package.yml`: that is what the release runner uses, and a PGO profile fits one
clang version only. Follow that workflow's steps in order: dependencies, clang, Vulkan headers 1.4.357, SDL3. Add
`libclang-rt-18-dev`: the training build needs it. Run the game on the host, not in the container.

```bash
export CC=clang CXX=clang++ VULKAN_SDK=/usr/local PKG_CONFIG_PATH=/usr/local/lib/pkgconfig LD_LIBRARY_PATH=/usr/local/lib
mkdir -p out
ORDER1886_LTO=ON ORDER1886_PGO=off bash build.sh --test 2>&1 | tee out/linux.log
ORDER1886_PGO=off bash packaging/linux/order1886-verify-lto.sh out/gpu out/linux.log
```

Read these first if something fails:

| Place | Why |
|---|---|
| `gpu/shim/ps4_render_size.cpp:174` | naked function with inline assembly in a shared library, never compiled as one |
| `src/runtime_thread.c`, `STACK_MARGIN` | 512 KiB on Linux: per-thread caches come out of guest stacks there. A crash in a guest thread at start points here |
| `gpu/shadps4/video_core/amdgpu/shader_binary_cache.h` | `<cstddef>` was added for libstdc++ |
| `src/runtime.c`, `runtime_exit` | new exit path: ends without destructors once the GPU is idle |
| `src/runtime_memory.c`, `runtime_memory_read_backing` | the lock-free copy; its race test must pass |

## 3. Train the Linux profile

Only after the plain build plays correctly. Train on the final source, **never on OTH or the street scene**.

```bash
ORDER1886_LTO=ON ORDER1886_PGO=generate bash build.sh
export LLVM_PROFILE_FILE=$PWD/pgo/ch0-%m.profraw     # one name per session: ch0, ch1, ch3
```

Play about 4 minutes in each of chapters 0, 1 and 3, upscaler off, FORGE on, preparation workers 0, walking and turning.
Close the window normally. The Windows profile used 13,150 frames. Then:

```bash
d=gpu/profiles/linux; mkdir -p $d; f=order1886-clang-$(clang -dumpversion).proftext
llvm-profdata merge --text pgo/*.profraw | sed "s#$PWD/#@ORDER1886_ROOT@/#g" > $d/$f
(cd $d && sha256sum $f > $f.sha256)
cp -r out out-lto && rm -rf out/gpu                  # keep the LTO-only build for the comparison
ORDER1886_LTO=ON ORDER1886_PGO=use bash build.sh --test 2>&1 | tee out/linux.log
ORDER1886_PGO=use bash packaging/linux/order1886-verify-lto.sh out/gpu out/linux.log
```

`out/runtime-build.json` must say `"pgo": "use"`, `"source_dirty": false` and a small `pgo_discarded_percent`. Commit
the two profile files and rebuild from a clean tree for that. With them in git, the Linux workflow builds with PGO by
itself; without them, **a release tag fails on purpose**.

## 4. Correctness on the RX 9070 XT

Use a separate state folder and a copied save. Never touch a player's `user/order1886`.

1. Start through the launcher of the built package (`packaging/linux/order1886-go-package.py`, arguments in the workflow). The log must
   show FORGE as on: `ORDER1886_FORGE_RENDERER=1` in the runtime's `/proc/<pid>/environ`.
2. Compare the picture with FORGE on and off in the same place: no missing or black geometry, no flicker, stable shadows.
3. Provider list in the log: FSR 3.1 available, FSR 4 available when selected at start, DLSS missing and skipped without an error.
4. FSR 3.1 and FSR 4 at 1920x1080 and 3840x2160 output, live switching in F1, then close the window while the GPU is busy.
   Check `dmesg` for amdgpu resets.
5. F1 (five tabs, changes saved), F7 to F10, controller (Windows had none connected: this is the first real one),
   keyboard and mouse, Native Mouse, mods, audio, 16:9 and original framing.
6. Vulkan validation: `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation ORDER1886_VK_VALIDATION=1`, at least one minute in OTH with
   FORGE on, plus one live FSR switch. Expect no `VUID-`.
7. 8 threads: `taskset -c 0-7`. Expect a normal picture and thread sync reported as off.
8. One uninterrupted 30-minute OTH session. No growth in memory, normal exit.

Known difference: on the **Windows** AMD driver the game runs without MSAA and FSR cannot replace the game's own
anti-aliasing; the launcher refuses super resolution there. Mesa RADV keeps MSAA, so it should work on Linux. Check it.

## 5. Performance: Oh, The Humanity! only

1920x1080, upscaler off, V-Sync off, `FPS_LIMIT=240` (never reached; `0` shows frames only on 480 Hz ticks and
distorts frame times), thread sync on, frame pacing off, preparation workers 0. One Triangle press, no movement.

```bash
python3 order1886.py --game-dir <game> --runtime out/order1886-runtime --state-dir ~/oth-state --prepare-only
touch ~/oth-state/OTH-TEST-STATE
python3 oth_linux.py P1 60 --exe out/order1886-runtime --state ~/oth-state --save oth-save-master
```

Three runs of 60 s per arm after one warm-up, in mixed order (A B B A A B):

| Comparison | Arms | Windows result, for direction only |
|---|---|---|
| PGO | `out-lto` against `out` | −8.0% frame time |
| FORGE renderer | `ORDER1886_FORGE_RENDERER=1` against `0` | −7.7% ± 3.4 |
| Lock-free copies | one long run, bit 60 alternating every 5 s, blocks on-off-off-on | −3.2% ± 0.4 |
| **Regression check** | v0.2.86 Linux package against this build | not measured on Windows |

- The RX 9070 XT is far faster than the Windows test GPU, so the CPU should be the limit. If GPU use is near 100%, say so.
- **Regression:** a frame time or a p99 more than 3% worse than v0.2.86, with the interval clear of 0. Use the switches above to find the
  part, fix it, and repeat only what the fix touches.
- Replay (`replay_srt_fallback`) is off by default on Linux and on by default on Windows. That older difference is documented in
  `order1886.py`; report it, do not change it here.

## 6. When you are done

- Record revision, clang, Mesa and kernel versions, runtime and profile SHA-256, all runs and the exact failures in
  `docs/verification/<date>-v0.2.87-linux.md`, and update `docs/releases/v0.2.87.md` and `HANDOFF.md`.
- If you change code under `src/` or `gpu/`, the Windows build must be made and qualified again: say it plainly.
- Commit locally, make a bundle back (`git bundle create`), and stop at the owner gate.
