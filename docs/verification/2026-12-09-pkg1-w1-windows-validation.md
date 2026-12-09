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

---

## 4. Windows/NVIDIA Runtime Validation Evidence (Commit 4 — 4/4 Launches)

### 4.1 Launch Accounting (`4 / 4` Used — Cap Strictly Respected)

| Launch # | Arm | Build / Mode | Seed / State | Close / Exit | Result |
|---|---|---|---|---|---|
| 1 / 4 | `L1-v0274-val-resize` | `v0.2.74` (`2feb7651...`), probe, Core+Sync Val ON | Isolated `P3E-V2-MASTER` (v17) | Real `WM_CLOSE`, `rc 0` (`1391.0 ms`) | **PASS** |
| 2 / 4 | `L2-v0275-val-migrate-resize` | `v0.2.75` (`8bfd3110...`), probe, Core+Sync Val ON | Isolated `P3E-V2-MASTER` (v17) | Real `WM_CLOSE`, `rc 0` (`1390.0 ms`) | **PASS** |
| 3 / 4 | `L3-v0275-launcher-play1` | `v0.2.75` via `launcher.order1886_worker.Worker`, fresh state + 5 pre-seeded runtime-owned keys | Fresh isolated `launcher-state` | Pre-existing `exit 3` boot fault (`lock.c`) at `11 s`; 5 runtime-owned keys preserved in `runtime.ini` | **PARTIAL / PRE-EXISTING BOOT FAULT** |
| 4 / 4 | `L4-v0275-launcher-f1-v18-diag` | `v0.2.75` via `launcher.order1886_worker.Worker`, `launcher-state` + `L2` v18 cache, F7/F8/F10 + F1 open-exit + fresh `Worker` restart import | `launcher-state` + `L2/probe/gpu` | Real `WM_CLOSE` with F1 open, `rc 0` (`1203.0 ms`) | **PASS** |

### 4.2 Launch 1 (`v0.2.74`) vs Launch 2 (`v0.2.75`): Validation, Migration, Resize & Pacing

| Metric | `L1` (`v0.2.74` baseline `2feb7651...`) | `L2` (`v0.2.75` candidate `8bfd3110...`) | Delta / Verdict |
|---|---|---|---|
| `VK_LAYER_KHRONOS_validation` | Inserted on instance & device (`VK_LOADER_DEBUG=layer`) | Inserted on instance & device (`VK_LOADER_DEBUG=layer`) | Both genuinely active |
| `VUID-StandaloneSpirv-Flat-06202` (live) | **`20` lines** (`10` reports, duplicate limit hit) | **`0` lines** | **Fixed (`-100%`)** |
| Subgroup / Threading VUIDs | `0` / `0` | `0` / `0` | Clean on RTX 5050 (`maxSubgroupSize=32`) |
| Pre-existing baseline syncval lines | `30` (`10x` WRITE-AFTER-PRESENT, `10x` WRITE-AFTER-WRITE, `10x` READ-AFTER-WRITE) | `30` (exact same 3 baseline categories) | Zero new validation errors |
| Warm-up & v17 migration | `410 / 811` in `16.56 s` (`SRT fallback 401`) | `0 / 811` in `7.85 s` (**`binary version 811`**) | **100% v17 refused** |
| Resulting `.meta` versions | `871` `(11, 17)`, `0` `(11, 18)` | **`853` `(11, 18)`**, `19` untouched `(11, 17)` | **Migrated cleanly** |
| `spirv-val --target-env vulkan1.3` | **`58 / 871` FAILED** (`Flat-06202`) | **`0 / 853` v18 FAILED** (`2` failing `.spv` verified byte-identical to untouched v17 seed) | **Fixed (`0` v18 failures)** |
| Window-resize stress (`SetWindowPos`) | `20` calls, `5` distinct client sizes (`1262x673..1902x1033`), `0` crashes | `20` calls, `5` distinct client sizes, `0` crashes / `0` threading VUIDs | **PASS** |
| Steady pacing (under Core+Sync Val) | `7.17 FPS`, p50 `125.67`, p95 `225.53`, p99 `257.05`, worst `274.57 ms`, `>500`: `0` | `7.34 FPS`, p50 `141.17`, p95 `198.70`, p99 `231.03`, worst `241.54 ms`, `>500`: `0` | Matched (no regression) |
| Visual parity (`steady-0s.png`) | `1920x1080`, luma `38.36` | `1920x1080`, luma `38.38` (`mean_abs_diff = 3.58`) | Visually identical; post-resize crisp |
| Seed immutability & exit | `seed_immutable = true`, `WM_CLOSE` `1391.0 ms`, `rc 0` | `seed_immutable = true`, `WM_CLOSE` `1390.0 ms`, `rc 0` | Clean |

### 4.3 Launch 3 & Launch 4: Windows Launcher, F1 Persistence, v18 Cache Reuse & F7/F8/F10
- **Launch 3 (`L3-v0275-launcher-play1`):** Launched via `launcher.order1886_worker.Worker` with fresh settings (`display_mode=windowed`, `vsync=True`, `presentation_filter=fsr1`, `frame_rate=60`, `game_menu=True`, `show_fps=True`) and 5 pre-seeded runtime-owned keys in `runtime.ini`. Confirmed Pkg-1B Finding A preserved all 5 runtime-owned keys (`overlay_scale=150`, `overlay_corner=3`, `overlay_opacity=75`, `overlay_layout=0`, `vibration=80`) across `write_runtime_config()`. Runtime hit the pre-existing intermittent Windows `exit-3` boot fault (`Fault: execute access to 0000632e6b636f6c` = `"lock.c"`, unrelated to Pkg-1) at `11 s` before menus.
- **Launch 4 (`L4-v0275-launcher-f1-v18-diag`):** Launched via `launcher.order1886_worker.Worker` on `launcher-state` seeded with Launch 2's migrated v18 cache inside `state/gpu/native-ps4-v1-4ec4a1d78e2c65faa15a98ca`:
  - **v18 cache reuse verified:** `Pipeline warm-up: 415 of 854 pipelines in 13.44 s (0 threads)` (reused all `415` migrated non-SRT v18 pipelines; only `23` untouched v17 seed leftovers refused as `binary version 23`, plus `SRT fallback 416` under Replay-OFF; `(11, 18)` metas grew `853 -> 856`).
  - **`F7`/`F8`/`F10` diagnostics verified:** All three capture packages written cleanly under `captures/artifact/`:
    - `20261209-073056-artifact` (`F7`: 12 display + 12 output `1920x1080` raw frames + `10.62 MB` `manifest.json`)
    - `20261209-073100-clean` (`F8`: 12 display + 12 output `1920x1080` raw frames + `10.62 MB` `manifest.json`)
    - `20261209-073104-manual` (`F10`: 6 display + 6 output `1920x1080` raw frames + `10.62 MB` `manifest.json`)
  - **F1 edits & normal `WM_CLOSE` with F1 open verified:** Opened F1 (`Overlay: menu ready`, `f1-tab0-edited.png` visibly shows `V-Sync: Off` and `Upscaling: Linear`), closed via real `WM_CLOSE` (`1203.0 ms`, `last_exit = 0`) with F1 open -> logged `Window: closed by user` and `Settings: menu changes saved on exit`; `runtime.ini` persisted `vsync=0`, `presentation_filter=linear`, `sun_sync=1`, `htile_expand=1`, `menu_settings=2`, AND all 5 runtime-owned keys (`overlay_scale=150`, `overlay_corner=3`, `overlay_opacity=75`, `overlay_layout=0`, `vibration=80`).
  - **Restarted `Worker` import & next-Play round-trip verified (without exceeding 4-launch cap):** Brand-new `Worker(launcher-state, V75_ROOT)` `state.get` imported `vsync: false` and `presentation_filter: "linear"` into `settings.json`, and `write_runtime_config()` preserved both F1 changes, `sun_sync=1`, `htile_expand=1`, and all 5 runtime-owned keys in the next-Play `runtime.ini`.

---

## 5. Protected Functionality & Visual Regression Observations

- **Visual inspection (`L1` vs `L2` and `L4` screenshots):**
  - `L2/steady-0s.png` (`1920x1080`, Whitechapel courtyard): shadows, lighting, textures, flags, fountain, Galahad's coat, and `ACCELERATE` PlayStation `L`/`L3` prompt glyphs render crisply and match `L1` (`38.38` vs `38.36` luma, `mean_abs_diff = 3.58`).
  - `L2/post-resize.png`: clean, undistorted image after 20 `SetWindowPos` resizes across 5 client dimensions.
  - `L4/f1-tab0-edited.png`: clean F1 overlay (`Graphics`, `Mods`, `Debugging` tabs) showing live `V-Sync: Off` and `Upscaling: Linear` states.
  - **Explicit non-claim:** Existing facial black-dot (Issue `#27`) and interaction-glyph edge defects were **not** specifically reproduced on this Chapter I courtyard route and are **not** declared resolved by Pkg-1.
- **Protected subsystems verified intact:**
  - `sun_sync=1`, `htile_expand=1`, `frames_queued=1`, `SRT fallback replay off`, `HDR off (200/1000/80)` logged on all runs.
  - F1 menu + settings persistence (`L4` + `test_order1886_f1_persistence.py` 15/15 + `test_order1886_menu_settings.py` 12/12).
  - `F7`/`F8`/`F10` diagnostics (`L4`: all 3 capture packages written under `captures/artifact/`).
  - Issue `#91` / cache / SPIR-V / subgroup / device-loss native regression checks (`66/66` PASS).
  - Launcher (`test_order1886_launcher_layout.py` 7/7), `RecompLauncher` (`test_order1886_recomplauncher.py` 5/5), cache ABI (`test_order1886_cache.py` 21/21), and game updater (`test_game_update.py` 5/5).
  - **Experimental isolation preserved:** P3-E (`C:\Projects\order1886-perf-p0` untouched at `perf-p3e-v2-win-final` `61a61bd`), Enhanced Replay, classic pipeline cache persistence, and local multiplayer remain excluded/default-OFF; Pkg-2 not started; `PHASE2_STATUS.md` absent on `v0.2.74` base.

---

## 6. Remaining Limitations & Unverified Coverage

1. **Windows runtime device-loss fault injection not executed:** Per charter, the physical NVIDIA RTX 5050 GPU/driver was not deliberately destabilized. Device-loss state-machine logic (`WaitUntilSettled`, `ClassifyAcquire`, `ClassifyPresent`, `RecreateUnderSubmitLock`) is verified natively on Windows via `vk-device-loss-test` (`66/66` pass) and runtime fault injection (`VK_LAYER_ORDER1886_fault` -> breadcrumbs + exit 23) was verified on Linux/RADV (`r4-v18-reuse-resize-fault`); Windows runtime fault injection (including NVIDIA `VK_AMD_buffer_marker`/`VK_EXT_device_fault` breadcrumb output on live device loss) remains unverified.
2. **Second live Windows launcher restart launch constrained by 4-launch cap:** Because Launch 3/4 hit the pre-existing intermittent Windows `exit-3` (`lock.c`) boot fault at 11 s, Launch 4/4 executed the full launcher Play + v18 reuse + F7/F8/F10 + F1 open-menu `WM_CLOSE` cycle, and the subsequent launcher restart (`state.get` -> `menu_settings_import()` -> `settings.json` + next-Play `runtime.ini`) was verified directly via a brand-new `launcher.order1886_worker.Worker` instance without consuming a 5th game launch. Live second-launch rendering of persisted F1 choices was already verified on Linux (`r3-launcher-play2-restart`).
3. **Host-platform test exclusions:** `go` toolchain is not installed on this Windows host (Go launcher/updater tests not run); `draw-pipe-copies-test` is Linux-only in `build.sh`; `test_order1886_shader_cache_abi_pkg1c.py` (6 tests) skips on Windows (`libps4gpu.so` Linux ABI).
4. **`ShaderBinaryVersion` 50 (`ORDER1886_AMD_PATHS_OFF=shaderext`):** Verified via native unit test (`shader-cache-version-test`), not a separate Windows runtime launch.
5. **Pre-existing baseline defects remain open (outside Pkg-1 scope):** 3 pre-existing baseline Vulkan syncval hazards (`SYNC-HAZARD-WRITE-AFTER-PRESENT`, `SYNC-HAZARD-WRITE-AFTER-WRITE`, `SYNC-HAZARD-READ-AFTER-WRITE`), the intermittent Windows `exit-3` (`lock.c`) boot fault observed in Launch 3, and any pre-existing Issue `#27` facial black-dot/glyph defects.

---

## 7. Final Recommendation for v0.2.75

**Recommendation: `GO`** for v0.2.75 candidate progression (`pkg1-int-final` `b2afe21` / `pkg1-int-win-final`).

All four integrated packages (Pkg-1A swapchain/device-loss hardening, Pkg-1B F1 + runtime-owned settings persistence across Windows launcher Play, Pkg-1C `VUID-StandaloneSpirv-Flat-06202` elimination & subgroup-size stage gating, and Pkg-1C-V1 `ShaderBinaryVersion 18/50` + v17->v18 cache migration and reuse) passed Windows 11 / NVIDIA RTX 5050 (`621.47`) / Vulkan SDK `1.4.363.1` validation with `66/66` native checks, exact Python suite parity (`0` new failures/errors across `753` tests), `0` new Vulkan validation errors (`Flat-06202` `20 -> 0`; `0/853` v18 `spirv-val` failures), clean 20-resize stress, clean `F7`/`F8`/`F10` captures, and verified F1/launcher persistence. Explicit remaining limitations above are documented; no pushes, production merges, releases, or issue closures have been performed.




