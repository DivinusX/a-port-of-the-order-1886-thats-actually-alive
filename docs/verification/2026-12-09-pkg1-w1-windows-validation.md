# PKG-1-W1 — v0.2.75 Windows/NVIDIA Integration Validation

**Project:** The Order: 1886 — Actually Alive
**Worktree:** `C:\Projects\order1886-int-v0.2.75` (isolated; `C:\Projects\order1886-perf-p0` preserved untouched at `perf-p3e-v2-win-final` / `61a61bd`)
**Branch:** `validation/v0.2.75-pkg1-windows` (start tag `pkg1-int-win-start` at `b2afe21`)
**Raw evidence (outside Git):** `C:\Projects\order1886-perf-evidence\pkg1-w1\`

---

## 1. Bundle Import & Baseline Verification (Commit 1)

- **Bundle path:** `C:\Users\jcipa\OneDrive\Documentos\v0.2.75-pkg1-windows.bundle` (`119,783` bytes)
- **Verified SHA-256:** `b71e44b288cdffac7eef2f71af6a245498bf7ed0aa15fa9015cb45f3515c82ec` (exact match)
- **Prerequisite check:** Local repo initially lacked prerequisite `cbf8f7ee42ef81c860625050fb4dfe2801be7575` (`release/v0.2.74`); fetched read-only from `origin` (`refs/heads/release/v0.2.74:refs/remotes/origin/release/v0.2.74`), after which `git bundle verify` passed cleanly (`is okay`).
- **Imported references (all 8 refs imported without modifying existing research branches/tags):**
  - `refs/heads/integration/v0.2.75-pkg1` -> `b2afe218a1d6480b90c4772d27bb6f1231672581`
  - `refs/tags/pkg1-int-final` -> `b2afe218a1d6480b90c4772d27bb6f1231672581`
  - `refs/tags/pkg1-int-pre-runtime` -> `8bd60af2963efd3ddf61d138770c1a263e6ea5e6`
  - `refs/tags/pkg-1a-final` -> `7c6dbcb3ec69b6fd98363ac71c4bb0bff3ac3f0a`
  - `refs/tags/pkg-1a-v1-final` -> `f2793fd13733e291d104701aa5dbaa860d105355`
  - `refs/tags/pkg-1b-final` -> `d042192817e424a40801831ae4f08d1654f70a7d`
  - `refs/tags/pkg-1c-final` -> `3abc80713ff6ba579226819500fd968a781393ce`
  - `refs/tags/pkg-1c-v1-final` -> `3f383a3c0c6a957284f83b010ccf771b55e7d890`
- **Integrated delta (`cbf8f7e..b2afe21`):** 33 files changed (+2,897 / -43 lines), covering Pkg-1A (device-loss & swapchain sync), Pkg-1B (F1 settings persistence across launcher Play), Pkg-1C (SPIR-V vertex-input Flat fix & subgroup-size stage gating), and Pkg-1C-V1 (`ShaderBinaryVersion 18/50` + cache migration).
- **Submodules:** All 6 submodules (`fsr-vulkan`, `imgui`, `magic_enum`, `miniz`, `xbyak`, `LibAtrac9`) initialized cleanly to exact pinned commits.
- **Verified Windows/NVIDIA environment:**
  - OS / CPU / GPU: Windows 11, Intel Core i5-13450HX, NVIDIA GeForce RTX 5050 Laptop GPU, driver `621.47`.
  - Vulkan SDK: `1.4.363.1`; `VK_LAYER_KHRONOS_validation 1.4.363` confirmed available via `vulkaninfo --summary`.
  - RTX 5050 subgroup/fault capabilities (`vulkaninfo`): `subgroupSize = 32`, `minSubgroupSize = 32`, `maxSubgroupSize = 32`, `subgroupSizeControl = true`, `requiredSubgroupSizeStages: count = 14`; fault/marker extensions `VK_AMD_buffer_marker` (rev 1), `VK_EXT_device_fault` (rev 2), `VK_NV_device_diagnostic_checkpoints` (rev 2).
- **Experimental isolation verified:** P3-E worktree untouched (`61a61bd`, `perf-p3e-v2-win-final`); Enhanced Replay, classic pipeline cache, and experimental multiplayer absent/default-OFF (`PHASE2_STATUS.md` absent on `v0.2.74` base).

---

## 2. Build Identities & Automated Test Results (Commit 2)

### 2.1 Clean Build & Source Receipts (Windows CLANG64 `clang 23.1.6`)

| Build | Worktree | `source_revision` | `source_dirty` | `runtime_sha256` | `source_files_sha256` | Native Checks |
|---|---|---|---|---|---|---|
| **v0.2.74 baseline** | `C:\Projects\order1886-v74-baseline` | `cbf8f7ee42ef81c860625050fb4dfe2801be7575` | `false` | `2feb7651c5a0bc580e57ec6d35c37f0a8315382c98d5ecd5a9049e396e1aaae6` | `4c8065f6663ccfa9252022db9bc7188d247f42b63eff94d7de80cb413bbeeb7f` | **`62 / 62` PASS** |
| **v0.2.75 candidate** | `C:\Projects\order1886-int-v0.2.75` | `f3f3922355302f14bc7bd8138a7e8a5c13716387` (code identical to `b2afe21`) | `false` | `8bfd3110ad5c3bde4ccd3535ccdb8eef62c1052ef979beb56dfa5a5b238b13f7` | `5bb888f20a68148e5600220d780df58a188ada0dc156ce40f8fb9e116cda3123` | **`66 / 66` PASS** |

*(Receipts regenerated with Windows `git` + MSYS2 CLANG64 `clang` on PATH so MSYS2 POSIX filemode artifacts do not mark clean submodules dirty.)*

### 2.2 Native Suite (`./build.sh --test`), SPIR-V & Device-Loss Review
- **`build.sh --test` (v0.2.75):** **`66 / 66` PASS** (exit `0`, log `C:\Projects\order1886-perf-evidence\pkg1-w1\build-v0.2.75.log`), adding all 4 new Pkg-1 native tests on top of v0.2.74's `62 / 62`:
  - `vk device loss: ok` (`tests/test_vk_device_loss.cpp`): verifies `ClassifyWait` / `WaitUntilSettled` (stops immediately on `VK_ERROR_DEVICE_LOST` or other fatal errors, retries only `eTimeout`), `ClassifyAcquire` / `ClassifyPresent` (no recreate loop on `eErrorDeviceLost`), and `RecreateUnderSubmitLock` mutual exclusion with concurrent submitters.
  - `spirv stage builtins: ok` (`tests/test_spirv_stage_builtins.cpp`): verifies `Flat` omitted on vertex-stage `SubgroupLocalInvocationId`/`SubgroupLtMask` and preserved on fragment/compute.
  - `vk subgroup size: ok` (`tests/test_vk_subgroup_size.cpp`): verifies subgroup-size-64 requirement is only requested on stages listed by device `requiredSubgroupSizeStages` when `maxSubgroupSize >= 64`.
  - `shader cache version: ok (binary version 18)` (`tests/test_shader_cache_version.cpp`): verifies `ShaderBinaryVersion = 18` default and `50` (`18 + 32`) with `ORDER1886_AMD_PATHS_OFF=shaderext`, plus refusal of v17/short metas.
  - Windows-runnable Issue `#91` / GPU / cache regression suite (`blob-index-test: OK`, `async-pipeline-cache-test: OK`, `texture-cache-budget-test: OK`, `order-spirv-test`, `order-shader-math-test`, `pipeline-binary-cache-test`, `pipeline-binary-initialization-test`, `replay policy: ok`, `wave-stats-test: ok`, `frame-capture-test ok`): **ALL PASS** (`draw-pipe-copies-test` is Linux-only in `build.sh`).
- **Independent `spirv-val.exe --target-env vulkan1.3` check (Vulkan SDK `1.4.363.1`):**
  - Dumped `stage-modules/{vertex.spv, fragment.spv, compute.spv}` from `spirv-stage-builtins-test.exe`: **`3 / 3` PASS (`rc = 0`)**.

### 2.3 Python Suite Parity (`unittest discover -s tests`) & Targeted Gates
Full comparison recorded at `C:\Projects\order1886-perf-evidence\pkg1-w1\python-compare.json`:
- **v0.2.74 baseline (`cbf8f7e`):** `728` tests run, `2` failures, `3` errors (`47` skipped).
- **v0.2.75 candidate:** `753` tests run (`+25` new Pkg-1 tests), `2` failures, `3` errors (`15` skipped).
- **Exact parity diff by test ID and exception signature:** **`0` new failures, `0` new errors** (`only_in_v0.2.75 = {}`, `only_in_v0.2.74 = {}`). All 5 pre-existing Windows test issues are identical in v0.2.74 and v0.2.75:
  1. `test_cached_image_reused_only_while_source_and_output_match` (`FileNotFoundError` prepared `boot.bin`)
  2. `test_original_profile_never_touches_missing_derived_image` (`FileNotFoundError`)
  3. `test_names_come_from_the_players_language_and_a_wrong_key_is_refused` (`ModuleNotFoundError: cryptography`)
  4. `test_keyboard_labels_follow_bindings` (pre-existing diff `+ Y`)
  5. `test_htile_buffer_materialization_tracks_cpu_access` (`compile_and_run` pre-existing Windows failure)
- **Targeted suites (`-v`):**
  - `test_order1886_f1_persistence.py`: `15 / 15 OK`
  - `test_order1886_subgroup_stage_policy.py`: `4 / 4 OK`
  - `test_order1886_recomplauncher.py`: `5 / 5 OK`
  - `test_order1886_menu_settings.py`: `12 / 12 OK`
  - `test_order1886_launcher_layout.py`: `7 / 7 OK`
  - `test_order1886_cache.py`: `21 / 21 OK`
  - `test_game_update.py` (with `PYTHONPATH=tests`): `5 / 5 OK`
  - `test_order1886_shader_cache_abi_pkg1c.py`: `6` Linux-specific ABI tests cleanly skipped on Windows (`the Linux ABI covers the separate GPU library`).
  - Go launcher/updater unit tests: `go` toolchain not installed on this Windows host (recorded as limitation).

---

## 3. Pre-Runtime Checkpoint & Harness Verification (Commit 3 — 0/4 Launches)

Harness created outside Git at `C:\Projects\order1886-perf-evidence\pkg1-w1\pkg1_w1_run.py`.
Harmless-window dry-run (`dryrun-01`, `0/4` game launches consumed) passed **9/9** gates:

- `v0.2.74_build_ok = true` (`2feb7651...`, `source_dirty: false`)
- `v0.2.75_build_ok = true` (`8bfd3110...`, `source_dirty: false`)
- `validation_layer_ok = true` (`VK_LAYER_KHRONOS_validation 1.4.363`)
- `spirv_val_exists = true` (`C:\VulkanSDK\1.4.363.1\Bin\spirv-val.exe`)
- `v17_seed_exists = true` (`P3E-V2-MASTER`, `871` `.meta` files verified `(11, 17)`)
- `worker_state_get_ok = true` (`launcher.order1886_worker.Worker` verified on isolated state)
- `resize_stress_ok = true` (`SetWindowPos` verified `4` distinct client sizes)
- `shot_ok = true` (`PrintWindow` capture valid after resize)
- `wm_close_rc0 = true` (`94.0 ms`)

### Planned 4-Launch Bounded Matrix
1. **Launch 1/4 (`L1-v0274-val-resize`):** v0.2.74 (`2feb7651...`), Core+Sync Vulkan validation ON (`VK_LOADER_DEBUG=layer`), isolated v17 seed copy, Chapter I gameplay + 20-step window-resize stress, real `WM_CLOSE`.
2. **Launch 2/4 (`L2-v0275-val-migrate-resize`):** v0.2.75 (`8bfd3110...`) under matched conditions, identical isolated v17 seed copy, Core+Sync Vulkan validation ON, verify v17 -> v18 migration (`binary version` refusals, `(11, 18)` metas, `0` `Flat-06202`, `0/N` `spirv-val` failures), 20-step window-resize stress, real `WM_CLOSE`.
3. **Launch 3/4 (`L3-v0275-launcher-play1`):** v0.2.75 via actual Windows launcher backend (`launcher.order1886_worker.Worker`) with fresh isolated state, pre-seeded 5 runtime-owned keys, and Launch 2's v18 cache; open F1, change `vsync` (Off), `presentation_filter` (Linear), and `mouse_look` (On), close normally via `WM_CLOSE` **with F1 open**, verify saved settings.
4. **Launch 4/4 (`L4-v0275-launcher-play2`):** Brand-new `Worker` process restart on Launch 3's state, verify F1 settings imported to `settings.json` and active live + all 5 runtime-owned keys preserved, verify v18 cache reuse (`0` `binary version` refusals), trigger and verify `F7`/`F8`/`F10` diagnostic capture packages, real `WM_CLOSE`.


