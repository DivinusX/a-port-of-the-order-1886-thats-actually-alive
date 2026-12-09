# v0.2.75 Release Integrity & Cross-Platform Candidate Report

**Date:** 2026-12-09
**Target Release:** `v0.2.75` (Mandatory Cross-Platform: **Windows + Linux**)
**Previous Published Stable Release:** `v0.2.74` (tag `ba61e289f1`, `origin/release/v0.2.74` `cbf8f7ee42ef81c860625050fb4dfe2801be7575`)
**Release Candidate Branch / Worktree:** `release/v0.2.75` at `C:\Projects\order1886-v75-rc`
**Built Candidate Commit (Binaries & Package `20261209T175942Z`):** `b20b84b2e7899779504f79b86f5a42de65f950d0` (tag `v0.2.75-rc-prebuild`)
**Milestone 5 Commit:** `504ee40` (Milestone 6 final commit follows immediately; zero code/packaging changes after `b20b84b`)
**External Evidence Root:** `C:\Projects\order1886-perf-evidence\v0.2.75-rc\`

---

## 1. Recovery Summary & Owner Decisions Enforced

1. **Interrupted Session State:** Recovered after prior Claude session stopped at `feat/royal-archives-launcher` (`ac48d36`, `20261209T171842Z`) due to usage limits. Zero active build processes were running (`preview_server.py` PID 34540 only).
2. **Original Launcher Restored / Royal Archives Rejected:** `release/v0.2.75` was branched from `6432a55` (`pkg1-int-w2-final`), retaining the exact original `v0.2.74` Go/Wails launcher interface (`0` diff on `launcher-go/order1886-frontend/` and `launcher/` vs `cbf8f7e`). `C:\Projects\order1886-royal-archives` (`feat/royal-archives-launcher` `ac48d36`) is preserved untouched separately.
3. **Non-UI Packaging Fixes Preserved:** Cherry-picked `36f6a46` (`order1886_zip.py` POSIX ZIP member paths on Windows PS 5.1) and `703209b` (optional `--windows-only` workflow/receipt support).
4. **Mandatory Cross-Platform Enforcement:** `docs/releases/v0.2.75.platforms` does **not** exist, ensuring `.github/workflows/order1886-release.yml` builds and publishes **both** Windows and Linux packages from the same tagged commit.
5. **Experimental Isolation:** P3-E (`validation/p3e-v2-windows` `61a61bd`), Issue #27 Atrium depth (`c98dd6b`), `fix/runtime-boot-fault` (`a978be7`), `perf/parallel-draw-recording` (`f348fa2`), and experimental local split-screen multiplayer / Universal Playable Companion are verified absent from `release/v0.2.75` and preserved untouched.

---

## 2. Implementation Inventory Summary

Full per-item matrix: [`docs/verification/RELEASE_IMPLEMENTATION_MATRIX.md`](RELEASE_IMPLEMENTATION_MATRIX.md) (25 items audited).

- **Verified & Included (`19` items):**
  - **PKG-1A (`f569253`):** G6-F01 `Semaphore::Wait` device-loss termination, G6-F07 swapchain breadcrumbs, G6-F02 `submit_mutex` swapchain recreation (subsumes D1 `6ce47cb`).
  - **PKG-1B (`c8d6626`):** G3-F16 fresh-install F1 persistence & 5 runtime-owned keys preserved across Play.
  - **PKG-1C & PKG-1C-V1 (`8bd60af`):** G3-F01 vertex-stage subgroup built-ins `Flat` fix, G3-F02 stage-gated `subgroupSize=64`, `ShaderBinaryVersion` 18 / 50 & short-meta guard.
  - **Inherited Baselines (`v0.2.68`–`v0.2.74`):** Issue #104 cheat `-1` pointer guard, Issue #27 frozen B5 15 `kFaceRedraws` (`_WIN32`) + F7/F8/F10 Debugging tab, `v0.2.72` perf overhaul + R1/R2 pipeline cache, Issue #91 Stage A/B host-copy guard, `v0.2.71` `TH_PRIO`/diagnostics, `v0.2.70` `SunUploadPieces`, Issue #71 precompile/Enhanced Replay (OFF) & Issue #92 content validation, original Go/Wails launcher + updater + `RecompLauncher`.
  - **Release Candidate Additions:** `36f6a46` POSIX ZIP packaging (`order1886_zip.py`), `703209b` optional `--windows-only` support (inactive for `v0.2.75`), `launcher-go/wails.json` `productVersion: "0.2.75"`, updated `v0.2.75.md` / `CHANGES.md` / `README.md`.
- **Missing / Regressed:** `0` items.
- **Intentionally Excluded (`6` items):** Royal Archives UI redesign (`ac48d36`), P3-E classic `VkPipelineCache` (`61a61bd`), Issue #27 Atrium depth research (`c98dd6b`), `fix/runtime-boot-fault` watchpoint branch (`a978be7`), `perf/parallel-draw-recording` (`f348fa2`), experimental multiplayer.

---

## 3. Source-to-Binary & Original Launcher Verification (Windows)

- **Native Compiler / Submodules:** MSYS2 CLANG64 `clang 23.1.6`; all `6` submodules (`fsr-vulkan` `c64f093`, `imgui` `f1cc2ae15`, `magic_enum` `e046b69`, `miniz` `2948eeb`, `xbyak` `cd6bad3`, `LibAtrac9` `efca2e3`) initialized cleanly, `source_dirty: false`.
- **Source Files Digest (`source_files_sha256`):** `5bb888f20a68148e5600220d780df58a188ada0dc156ce40f8fb9e116cda3123` (identical to W1/W2 `f3f3922`).
- **Windows Native & Packaging Artifacts (`20261209T175942Z`, commit `b20b84b`):**
  - `out/order1886-runtime.exe` == `The Order 1886/bin/order1886-runtime.exe` == ZIP member: SHA-256 `db835ea0a4d0d722b8f8c30dd8df2b533d936920c3f07670cd9692ad1b9985ca`.
  - `The Order 1886.exe` & `Play The Order 1886.exe`: SHA-256 `2e387270d9689941ba8e583a245f0c9d863ef0a6be4a9a26810ad1395d3da020` (`13,471,744` bytes; Go `1.25.14`, Wails `v2.17.0`; PE `ProductVersion: 0.2.75`).
  - `bin/order1886-worker.exe`: SHA-256 `c4ecf2911e484ca27481f8c3119cfd9c6aa991e7c1e159212babc779ca99fba3` (CFG cleared).
  - `bin/order1886_fsr3.dll`: SHA-256 `c505358ecad15a26e43120b524c071b4c5e219a269349912633cd81387af2dc7`.
  - `bin/order1886_fsr4.dll`: SHA-256 `88afead96fcc6b2fa709798a42a2beb1085e61842cef15a6a08dffa304bcc2bd` (ships without `-Fsr4Assets` bundle locally; CI `order1886-release.yml` bundles FSR4 v07).
  - `order1886-win-x86_64.zip`: SHA-256 `68ad82b35509316e33885af5700be1ddfe2e74cf102b0c8ba73ffc54fbb45ea1` (`149,061,191` bytes, `339` members, `0` backslash paths, `recomplauncher.json` absent in updater ZIP, `update_abi: "order1886-update-2"`, `source_dirty: false`).
- **Original Frontend Verification:** All `10` files of `launcher-go/order1886-frontend/` (`index.html`, `launcher.js`, `launcher.css`, `index-NM6hMv8S.css`, `music.js`, `home-art.jpg`, `launcher-art.jpg`, `logo-brand.png`, `logo-horizontal.png`, `logo-stacked.png`) verified byte-for-byte in `launcher-go/frontend/dist` and embedded verbatim in `The Order 1886.exe`; zero `royal/` assets present.

---

## 4. Automated Test, UI, Runtime & Updater Results

- **Windows Native Suite (`bash build.sh --test`):** **`66 / 66` PASS** (`native-build-test.log`), including `vk-device-loss`, `spirv-stage-builtins`, `vk-subgroup-size`, `shader-cache-version` (`18/50`), `blob-index`, `async-pipeline-cache`, `frame-capture`, `order-spirv`, `order-shader-math`.
- **SPIR-V Validator (`spirv-val.exe --target-env vulkan1.3`):** **`3 / 3` PASS** (`vertex.spv`, `fragment.spv`, `compute.spv`).
- **Go Unit Suites:** `go vet ./...`, `go test ./...` (`launcher-go`, `internal/pkgpath`, `internal/updatehost`, `internal/updates`), and `go test -tags noui .` all **PASS**.
- **Python Suite (`python -m unittest discover -s tests`):** **`756` run** (`2` fail, `3` error, `15` skipped) — exact match to the `5` pre-existing W1 baseline identities (`0` new failures/errors). Targeted suites: `71 / 71` PASS (`test_order1886_f1_persistence`, `subgroup_stage_policy`, `recomplauncher`, `menu_settings`, `launcher_layout`, `cache`, `package_zip`, `release_receipt`, `packaging_coverage`), `test_game_update.py` `5 / 5` PASS, `test_order1886_trophies.py` `11 / 11` PASS, and `test_order1886_trophy_history.py` `5 / 5` PASS under `out/order1886-pyenv`.
- **Frontend `tsc`/Node tests:** `node_modules` not installed in the fresh worktree (`order1886-frontend` is static ES modules unchanged since `cbf8f7e`, where W2 verified `tsc` + `39/39` PASS).
- **Packaged Original UI Check:** `baseline-wails-home.png` visually confirms the restored original launcher UI; cold startup `656.23 ms`, warm startup `435.48 ms`, idle CPU `0.578%` of 1 core, `WM_CLOSE` `exit 0`.
- **Windows Updater Gate (`validate_windows_update.py`):** **`PASS`** (`v0.2.74` `20261209T143042Z` -> `v0.2.75` `68ad82b3...` at `b20b84b`): `TestPackagedHelperBinaryApplies` (`12.37s`) + `14 / 14` contract tests (`7.17s`, `0` skips) passed; staging matched ZIP hashes and rollback restored `v0.2.74` + player saves/mods/settings byte-for-byte.
- **Windows Runtime Verification & Honest Limitations:**
  - Post-rebuild live smoke (`db835ea0...` + `c4ecf291...`, isolated state `live-smoke/state`) prepared `CUSA00785`, preserved all 5 runtime-owned keys, imported `v18` cache seed, initialized Vulkan (`RTX 5050`), FSR3, F1 overlay, and modules 0/1, then stopped at guest memory allocation (`error 1455` `ERROR_COMMITMENT_LIMIT`) due to host virtual commit headroom (`7.78 GB` free across active desktop apps).
  - Because `source_files_sha256` (`5bb888f2...`) and `src/`/`gpu/`/`order1886.py` have **zero byte differences** from `6432a55` (`pkg1-int-w2-final`), W1 (`4/4` launches: `Flat-06202` `20 -> 0`, `0/853` `spirv-val` failures, 20 resizes, F1/F7/F8/F10) and W2 (`2/2` packaged `order1886-worker.exe` restarts + `v18` reuse) RTX 5050 (`621.47`) evidence applies directly to this codebase. Live Windows physical GPU device-loss fault injection remains unexecuted (unit-tested in `vk-device-loss-test`).
- **Linux Validation Status & Transfer Bundle:**
  - Prior Linux/RADV validation passed on `integration/v0.2.75-pkg1` (`b2afe21`, RX 9070 XT, 4/4 launches).
  - Native CachyOS (Ryzen 9 9900X / RX 9070 XT / Mesa RADV) build, Go/WebKitGTK packaging (`order1886-go-package.py`), `order1886-go-smoke.py`, and RX 9070 XT runtime re-verification on the final `release/v0.2.75` commit are **PENDING**.
  - Verified transfer bundle & handoff prepared: `C:\Projects\order1886-perf-evidence\v0.2.75-rc\bundle\order1886-v0.2.75-rc-linux.bundle` and [`docs/verification/V0275_LINUX_VALIDATION_HANDOFF.md`](V0275_LINUX_VALIDATION_HANDOFF.md).

---

## 5. Publication Gate Breakdown

| Gate | Status | Notes |
|---|---|---|
| **Windows build** | **PASS** | Clean `clang 23.1.6` + Go `1.25.14` / Wails `v2.17.0`, `source_dirty: false`, `66/66` native + `spirv-val` `3/3` |
| **Windows runtime** | **PASS** *(with noted limitation)* | W1 (`4/4`) & W2 (`2/2`) RTX 5050 evidence on identical `source_files_sha256` (`5bb888f2...`); post-rebuild smoke initialized Vulkan/modules before host `error 1455` commit limit; live GPU fault injection not executed |
| **Windows packaging** | **PASS** | Clean `20261209T175942Z`, `order1886-go-smoke.py` PASS, POSIX ZIP (`339` members, `0` backslashes), 10/10 original frontend embedded |
| **Windows updater** | **PASS** | `validate_windows_update.py` (`TestPackagedHelperBinaryApplies` + `14/14` contract tests, `0` skips, byte-exact rollback) |
| **Linux build** | **PENDING** | Queued on CachyOS (Ryzen 9 9900X / RX 9070 XT) via verified Git bundle |
| **Linux runtime** | **PENDING** | Prior `b2afe21` RADV 4/4 PASS; final `release/v0.2.75` CachyOS RX 9070 XT validation queued |
| **Linux packaging** | **PENDING** | Queued on CachyOS & GitHub Actions `order1886-go-linux-package.yml` (`order1886-go-smoke.py`) |
| **Linux updater** | **PASS (policy) / PENDING (tarball check)** | In-app updater intentionally disabled on Linux (`update.go`); Linux upgrades via `order1886-linux-x86_64-v0.2.75.tar.gz` / `recomplauncher.json`; upgrade over `v0.2.74` tarball queued on CachyOS |
| **Cross-platform implementation parity** | **PASS** | Audited in `RELEASE_IMPLEMENTATION_MATRIX.md`; `v0.2.75.platforms` absent so CI builds both Windows and Linux from one commit |
| **Source-to-binary integrity** | **PASS (Windows) / PENDING (Linux)** | Windows hashes verified end-to-end against `b20b84b`; Linux hashes pending CachyOS build |

---

## 6. Release Recommendation & Proposed Publication Procedure

**Overall Verdict:** **NO-GO for immediate public release** — **GO for CachyOS Linux Validation Transfer**.
*(Windows release candidate is verified, but mandatory Linux build, packaging, and RADV runtime validation on `release/v0.2.75` are PENDING. Do not publish Windows first.)*

### Proposed Publication Procedure (Only After CachyOS Passes & Owner Authorizes)
1. Complete all checks in [`docs/verification/V0275_LINUX_VALIDATION_HANDOFF.md`](V0275_LINUX_VALIDATION_HANDOFF.md) on CachyOS (`RX 9070 XT` / RADV) and commit the Linux verification record onto `release/v0.2.75`.
2. Verify `release/v0.2.75` working tree is clean (`source_dirty: false`) and `docs/releases/v0.2.75.platforms` remains absent.
3. With explicit owner authorization, push `release/v0.2.75` and tag `v0.2.75` on the final verified commit so `.github/workflows/order1886-release.yml` builds **both** `order1886-go-windows.zip`, `order1886-win-x86_64-v0.2.75.zip`, and `order1886-linux-x86_64-v0.2.75.tar.gz` (with FSR 4 v07 bundle) from the single tagged commit, generates `release-verification.json`, and publishes the verified release.
4. Post-publication: verify live updater staging (`go test -tags live ./internal/updates -run TestPublishedPreviewStages -count=1 -v`), Linux tarball extraction over `v0.2.74`, and update `README.md` download links / release table dates if needed.
