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

PENDING — filled in as runs complete.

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
