# v0.2.75 Native Linux Final Validation (CachyOS / RX 9070 XT / Mesa RADV)

**Date:** 2026-12-09
**Branch / worktree:** `release/v0.2.75` at `~/Projects/order1886-v75-rc-linux`
(worktree of `~/Projects/order1886-issue105-evidence/.git`)
**Evidence root (outside Git):** `~/Projects/order1886-v75-linux-evidence/`
(`logs/`, `runs/`, `states/`, `upgrade/`, `seeds/`, driver scripts)

Status legend: **PASS** = executed here on this machine against the stated binary; **INHERITED** =
evidence from an earlier run whose relevant source is byte-identical; **PENDING** = not yet run.

## 1. Environment (verified, not assumed)

| Item | Value |
|---|---|
| OS / kernel | CachyOS, Linux `7.3.7-2-cachyos-eac` |
| CPU / RAM | AMD Ryzen 9 9900X (24 threads), ~31 GiB RAM |
| GPU / driver | AMD Radeon RX 9070 XT (RADV GFX1201), Mesa `26.3.1` (`vulkan-radeon 3:26.3.1-5`), Vulkan `1.4.363` |
| Compiler | clang `23.1.5` (clang-libs `23.1.5-4`, upgraded 2026-12-09 09:48 local) |
| Go / Wails | Go `1.27.4`, Wails `v2.17.0`; WebKitGTK `webkit2gtk-4.1 2.54.4` |
| Python (worker/packaging) | CPython `3.13.18` (private copy with its `LICENSE.txt` at the prefix, see §6), PyInstaller `6.20.0`, numpy `2.5.3`, Pillow `12.3.0`, Unicorn `2.1.4`, cryptography `50.0.1` (CI pins) |
| Native deps | `~/Projects/order1886-deps/install` (Zydis/Zycore; `CMAKE_PREFIX_PATH`, `ORDER1886_DEPS_LIB`, `LIBRARY_PATH`, `LD_LIBRARY_PATH`) |
| SPIR-V validator | SPIRV-Tools `v2026.4` |
| Free disk | 234 GB on `/home` |

## 2. Transfer bundle and source identity

- `order1886-v0.2.75-rc-linux.bundle`: **154377 bytes**, SHA-256
  `e7333dee7d9b7f11c53f13d77ed2fb5d269f3caae7ca688b136d38530a5c36e8` — both match the handoff.
- `git bundle verify`: **okay**; prerequisite `cbf8f7ee42ef…` (`origin/release/v0.2.74`) present;
  8 refs: `release/v0.2.75` = `v0.2.75-rc-final` = `1748971`, `v0.2.75-rc-prebuild` = `b20b84b`,
  `v0.2.75-rc-built` = `16a4a3b`, `v0.2.75-rc-recovery-start` = `70361f1`, `pkg1-int-final` =
  `b2afe21`, `pkg1-int-win-final` → `2fe4582`, `pkg1-int-w2-final` → `6432a55`.
- An earlier session today (13:39–14:05 local) had already imported the bundle into this worktree
  and tagged `v0.2.75-linux-validation-start` (annotated, → `1748971`). Its uncommitted packaging
  fix was reviewed and committed as `619cfd2` (§6); its `out/` was moved aside, not reused
  (`evidence/out.prior-session-1748971`).
- **`b20b84b → 1748971` is documentation-only** (HANDOFF, PHASE2_STATUS, three verification docs).
  Git tree hashes of `src`, `gpu`, `build.sh`, `order1886.py`, `launcher`, `launcher-go`,
  `scripts`, `packaging`, `.github` are identical at `b20b84b` and `1748971`; `src`, `gpu`,
  `build.sh`, `order1886.py`, `launcher`, `scripts`, `tools` are identical at `6432a55` and
  `b2afe21` too. The Windows agent's "zero code differences" claim is **confirmed**.
- `launcher-go/order1886-frontend/` and `launcher/` trees are identical to `v0.2.74` (`cbf8f7e`).
- `docs/releases/v0.2.75.platforms` is **absent** → `order1886-release.yml` builds Windows and
  Linux, and `publish` requires the Linux job to succeed.
- Submodules: `fsr-vulkan c64f093`, `imgui f1cc2ae15`, `magic_enum e046b69`, `miniz 2948eeb`,
  `xbyak cd6bad3`, `LibAtrac9 efca2e3` — identical to the Windows report.

### `source_files_sha256` is checkout-dependent, not a cross-platform identity

`scripts/runtime_build_identity.py` hashes **working-tree bytes** of `src`, `gpu`, `build.sh`,
`msys2-env.sh` (tracked plus untracked). Linux (LF checkout) gives
`20aed4116d02b50f8a720f0a05773eab78d83fdbafb3ffeb0c770f6d84b32c24`; recomputing from the committed
blobs gives the same value at `6432a55`, `b20b84b` and `1748971`. The Windows value
`5bb888f2…` comes from that host's checkout (CRLF conversion on non-`eol=lf` files and any
untracked files) and cannot be reproduced from blobs alone. The two digests therefore cannot be
compared across platforms; the Git tree hashes above are the cross-platform identity.

## 3. Native build (Milestone 2)

`ORDER1886_LTO=ON bash build.sh --test` at `619cfd2` (clean tree; LTO on and PGO off are the Linux
defaults, `pgo/` is empty). Log: `evidence/logs/native-build-test.log`.

| Artifact | SHA-256 |
|---|---|
| `out/order1886-runtime` | `aac9f8233514c7830460a27e6296c9865db6246feb364fc99fbd94e7d15647ff` |
| `out/gpu/libps4gpu.so` | `5a9ce6d71ea425e986f733117ab336988dc32b1a5ed446aad9d0cfb18a4377ff` |
| `out/order1886_fsr3.so` | `249271b75cfd93f99d66fc1a9a9ad2a12ea7a3bdd75acd919071b36c6a86d53b` |
| `out/order1886_fsr4.so` | `b7c3a07896c92a5b63f6de8e136b8b520b05ef3c0cdaac7f701fccdf40335819` |

`out/runtime-build.json`: `source_revision 619cfd2f9674…`, `source_dirty: false`,
`source_files_sha256 20aed411…`, clang 23.1.5. The runtime hash is bit-identical to the earlier
session's independent build of `1748971` in the same path (reproducible). It differs from the
`b2afe21` build (`33befe8a…`) although the native sources are identical, because the
`RelWithDebInfo` build embeds the absolute worktree path and clang-libs changed since.

## 4. Automated regression results (Milestone 3)

| Suite | Result |
|---|---|
| Native (`build.sh --test`, Linux list) | **PASS** — all 30 test executions, exit 0, including `draw-pipe-copies`, `vk-device-loss`, `shader-cache-version` (18/50), `spirv-stage-builtins`, `vk-subgroup-size`, `blob-index`, `artifact-capture`, `order-spirv`, `order-shader-math`. (Windows runs a different, longer list: 66.) |
| `spirv-val --target-env vulkan1.3` | **PASS 3/3** (`vertex.spv`, `fragment.spv`, `compute.spv`) |
| Go (`go vet ./...`, `go test ./...`, `go test -tags noui .`) | **PASS** (`launcher-go`, `internal/pkgpath`, `internal/updatehost`, `internal/updates`) |
| Python full suite (`unittest discover -s tests`, Python 3.13) | 756 run, 3 failures, 5 errors, 28 skipped. The 8 IDs are **identical** to the Linux PKG-1 integration run, which matched `v0.2.74` (`cbf8f7e`) exactly. **0 new failures.** (+3 tests vs that run: the new ZIP/receipt tests.) |
| Targeted Python (10 suites in the handoff) | **77/77 OK** (2 Windows-only skips) |
| `test_order1886_shader_cache_abi_pkg1c.py` Linux ABI | **6/6 OK** |
| Trophies / trophy history / game update | **11/11** (1 Windows-only skip) / **5/5** / **5/5** |

Pre-existing Linux baseline failures (all present on `v0.2.74`): `test_order1886_srt_codegen` ×2,
`test_order1886.OrderBackendTests.test_cached_image_reused…`, `test_order1886_uniform_guard`,
`test_order1886_display` (errors); `test_order1886_read_backing`, `test_order1886_image_mode`,
`test_order1886_glyph_mod` (failures).

## 5. Physical RX 9070 XT runtime validation (Milestone 4)

All runs: isolated state directories under `evidence/states/`, saves **copied** in, never a player
`user/order1886`; original `CUSA00785` read-only. Screenshots are `gamescopectl` captures of the
composited game output only (headless gamescope, its own Xwayland), never the desktop. Driver:
`evidence/drive_int.py` (PKG-1 driver, pointed at this worktree) and `evidence/drive_pkg_worker.py`
(packaged frozen worker over its JSON-lines protocol).

> An earlier R1 attempt (15:21) was started without the gamescope wrapper and opened on the KDE
> desktop; it was stopped after ~1 minute, before any key was sent, and is kept as
> `runs/aborted-r1-no-gamescope*` (not counted).

### R1 — v17 → v18 cache migration, Vulkan validation, gameplay (`runs/r1-v17-migrate`) — **PASS**

Runtime `out/order1886-runtime` (`aac9f823…`), headless gamescope 1920×1080, probe, 60 FPS, FSR 1,
`in_game_menu=1`, `ORDER1886_VK_VALIDATION=1` (Khronos VVL), `ORDER1886_WAVE_STATS=1`, seeded with a
copy of the v17 cache `l2-baseline` (manifest `seeds/v17-seed.sha256`, unchanged after the run).

- Warm-up `0 of 347`, **`refusals: binary version 347`** (every v17 entry refused); all **451**
  `.meta` rewritten as **`(11, 18)`**; **0/451** `spirv-val` failures.
- **0 `VUID-StandaloneSpirv-Flat-06202`.** Only the pre-existing `VkRenderingInfo-imageView-09429`
  ×20 and `vkCreateDevice-ppEnabledExtensionNames-01387` ×2 — identical counts to the PKG-1 r1.
- Wave 64 on every stage (Compute, Fragment, Vertex, TessCtrl, TessEval; 256 pipelines).
- `sun sync 1`, `htile expand 1`, `frames queued 1`; 0 `Device lost`, 0 `VK_ERROR`, 0 `Skipping frame`.
- Title, F1 on the title screen (Graphics / Mods / Debugging tabs), cinematic, in-game F1, and a
  "Turning Point" QTE with its prompts rendered. One black frame (`gameplay-2`) is a cinematic cut:
  the PKG-1 r1 shows the same black frame at the same time and the other shots match its mean
  luminance within 0.1.
- Frame times under validation layers (13,598 presents, median 16.72 ms) are not a performance
  measurement; see the performance gate below.

### Performance gate — v0.2.74 vs v0.2.75 (`runs/perf-*`) — **PASS (no regression)**

Same scene script (title → menu → continue → 180 s of the save's scene), headless gamescope
1920×1080, FSR 1, `vsync=0`, `--frame-rate=0`, no validation layers, copied saves. Per version: a
cold warm-up run, then a measured run seeded from that warm-up's own cache. v0.2.74 runtime:
`order1886-release-v0.2.74/out/order1886-runtime` (`563ce8f`, clean). Statistics over non-loading
presents, last two thirds of the run (`evidence/perfstats.py`).

| Run | avg FPS | 1% low FPS | p50 ms | p95 ms | p99 ms | p99.9 ms | >50 ms |
|---|---|---|---|---|---|---|---|
| v0.2.74 warm-up | 119.8 | 96.2 | 8.333 | 8.620 | 8.667 | 8.99 | 1 |
| **v0.2.74 measured** | **119.8** | **98.9** | 8.333 | 8.616 | 8.658 | 8.76 | 1 |
| v0.2.75 warm-up | 119.8 | 97.5 | 8.333 | 8.618 | 8.669 | 8.95 | 1 |
| **v0.2.75 measured** | **119.8** | **98.5** | 8.333 | 8.615 | 8.660 | 8.88 | 1 |

- Both versions run at the runtime's 120 FPS ceiling with identical pacing; this measures pacing
  and stutter at that ceiling, not GPU throughput. No performance change is claimed for v0.2.75.
- Shader cache behaviour is identical: measured runs warm `215 of 347` pipelines in 0.05–0.07 s
  (132 SRT-fallback refusals in both, replay off); 451 entries, 0 failures, 0 device loss.
- Memory during the gameplay window: v0.2.75 VRAM median 4515 MiB (peak 4532), runtime RSS median
  3731 MiB (peak 3771); v0.2.74 VRAM median 4452 MiB (peak 4658), RSS median 3722 MiB (peak 3765).
  The v0.2.74 figures come from an extra seeded run (`perf-v074-memcheck`) whose frame pacing is
  **not** valid: an unrelated CPU-heavy workload from another project started on the host ~3.5 min
  into it (load average 11), and its stutter begins at that point. The measured pair above had
  finished before that workload started.

### R4 — v18 reuse, 60 window resizes, injected present-time device loss (`runs/r4-v18-reuse-resize-fault`) — **PASS**

KDE Wayland window (no keystrokes sent to the desktop; game input through the pad file), seeded
with R1's v18 cache, Vulkan fault layer `VK_LAYER_ORDER1886_fault` (`ORDER1886_FAULT_FUNCS=present`,
built from `tools/vk_fault_layer`), `ORDER1886_GPU_BREADCRUMBS=1`, implicit layers disabled.

- v18 reuse: `warm-up 217 of 365`, refusals SRT-fallback 148 only, **0 binary-version refusals**.
- **60 KWin resizes in 15 s → 60 swapchain recreations, 0 `Skipping frame`** (G6-F02).
- After the trigger: `vkQueuePresentKHR -> VK_ERROR_DEVICE_LOST (injected #1)`, then
  `GPU breadcrumbs: device lost; last started #1934306, last completed #1934306, last recorded
  #1935041`, **exit 23** (G6-F07), no recreation loop.
- An earlier R4 attempt (16:15) is **not counted**: at resize 38 the kernel reset the GPU
  (`ring gfx_0.0.0 timeout`, `Process main pid 128558 thread vkd3d_queue` — an unrelated
  Wine/vkd3d workload on the host, not the runtime, PID 132450), MODE1 reset, VRAM lost; the
  runtime reported `This context is innocent`, breadcrumbs and exit 23. Kept as
  `runs/invalid-gpu-reset-by-other-process-r4-*`. The counted re-run had no GPU reset (kernel log
  clean after 16:17).

### Linux upgrade v0.2.74 → v0.2.75 by tarball, packaged worker (`runs/u0*`, `upgrade.out`, `r2*`, `r3*`) — **PASS**

Isolated install under the evidence root: the published `order1886-linux-x86_64-v0.2.74.tar.gz`
(sha256 checked against its `.sha256`), extracted to `upgrade/inst/The Order 1886`; game folder
beside it as a btrfs **reflink copy** of `CUSA00785` (no extra disk, the original untouched);
`user/order1886` holds only a copy of the savedata and a `runtime.ini` carrying the five
runtime-owned keys (`overlay_scale=150`, `overlay_corner=3`, `overlay_opacity=80`,
`overlay_layout=0`, `vibration=40`) with no `settings.json` (the default-install case). Every
session is driven through the **packaged frozen worker** (`bin/order1886-worker`) over its
JSON-lines protocol, as the Go launcher does, inside headless gamescope.

- **U0, v0.2.74 play** (manifest `7cc2bb3`, `order1886-update-2`): title and F1 verified, clean stop.
  A first attempt with the game folder as a **symlink** was refused by v0.2.74's existing check
  ("Links and reparse points are not supported") — unchanged behaviour, kept as
  `runs/u0-v074-symlink-refused`. v0.2.74 rewrites `runtime.ini` at Play **without** the five
  runtime-owned keys (the G3-F16 bug v0.2.75 fixes); they were re-seeded before the v0.2.75 run so
  that the v0.2.75 preservation path is what is tested.
- **Upgrade**: the local v0.2.75 tarball extracted over the install (the documented Linux path; the
  in-app updater stays disabled on Linux). All 32 `user/` files (gpu cache and launcher logs
  excluded) hash-identical before and after; the gpu cache file list (417) unchanged; the manifest
  moves `7cc2bb3` → `619cfd2` with `update_abi` `order1886-update-2`. The 394 package paths only
  in v0.2.74 are bundled libraries of the v0.2.74 CI build host (Ubuntu sonames this CachyOS
  build does not use) and the `bin/fsr4/` v07 model bundle. The release workflow
  (`order1886-release.yml`, "FSR4_SOURCE") injects that bundle into the published Linux tarball;
  this local package was built without the release step, so it ships FSR 3.1 only and the
  extraction left v0.2.74's `bin/fsr4/` in place. The published asset's `bin/fsr4` count is
  checked after publication (§ publication).
- **Cache layout**: v0.2.74's 150 entries stay `(11, 17)` in their own shader-cache directory;
  v0.2.75 writes `(11, 18)` entries in a separate one. No version mixes inside a directory.
- **R2, v0.2.75 Play #1**: title, F1 open/close, four menu edits (V-Sync off, Upscaling FSR 1 →
  Linear, HDR highlight start 80 → 85 %, FPS counter off), each written to `runtime.ini` on F1
  close with `menu_settings=2`; the five runtime-owned keys preserved. F7 / F8 / F10 each wrote a
  package (`captures/artifact/…-artifact`, `…-clean` 12 frames each, `…-manual` 6 frames). After the
  session, the worker imported the menu's edits into a new `settings.json`
  (`vsync: false`, `presentation_filter: linear`, `hdr_knee: 85`, `show_fps: false`).
- **R3, fresh worker (restart)**: `settings.json` present; the worker launched the runtime with
  `--vsync 0 --presentation-filter linear --hdr-knee 85 --show-fps 0`; the runtime reports
  `VSync off (Mailbox)` and `highlights from 85%`; all five runtime-owned keys still present.
  The v18 cache is reused: `warm-up 98 of 115`, refusals SRT-fallback 17 only, **0 binary-version
  refusals**.

- **Packaged launcher UI** (`runs/launcher-ui/home.png`, headless gamescope 1280×800 — the
  launcher window only, no desktop): the upgraded install's `The Order 1886` (Wails v2.17.0,
  WebKitGTK 4.1) opens the original Home page with "Game files found", `CUSA00785 · V01.02`, and
  the settings summary showing **Upscaling: Linear / No FSR** — the F1 change imported in R2.

**Known, pre-existing — not a regression (minor).** While a session runs, `state.get` is refused
with "The Order is already running or being prepared." once the F1 menu has written `runtime.ini`
after `settings.json`: the import needs the session lock the running game holds. The game is
unaffected and the import happens as soon as the session ends (R2 above). The same path exists in
v0.2.74 whenever `settings.json` exists; v0.2.75's Pkg-1B change (adopt the menu's choices when no
`settings.json` exists yet) extends it to fresh installs. The Go launcher only calls `state.get`
during a session on the Achievements page (every 3 s), where it would show that sentence as a
notice. My first R2 driver read the refusal as "session over" and closed the worker, which stopped
the game (`runs/r2b-v075-driver-misread-refusal`); A/B runs of the unpackaged runtimes with the same
keys showed no early close on either version (`runs/vsync-*`, `vsyncbl-*`, `r2seq-*`: presents
continue for the full 95 s until the scripted quit). Recorded for a follow-up issue; not a release
blocker.

## 6. Fixes made during Linux validation

- `619cfd2` **fix(packaging/linux): bundle libraries by soname when ldd prints a path as the name.**
  CachyOS `ldd` prints `/lib64/ld-linux-x86-64.so.2 => /usr/lib64/ld-linux-x86-64.so.2`; the
  packager used that path as a file name. Basename is now used for matching and copying. Ubuntu's
  `ldd` (the CI runner) prints plain sonames, for which behaviour is unchanged. Linux packaging
  only; no Windows file touched.
- Local environment only, no source change: uv's standalone CPython keeps `LICENSE.txt` under
  `lib/python3.13/`, which `order1886_notices.py` does not search, so the local packager stopped
  with "The build Python installation has no license notice". CI's setup-python is unaffected
  (v0.2.74 CI passed). Worked around with a private copy of the interpreter carrying its own
  license at the prefix root (`evidence/cpython-3.13.18`).
