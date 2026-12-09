# Pkg-1 integration (v0.2.75 candidate): Pkg-1A + Pkg-1B + Pkg-1C/V1

Status: **COMPLETE: GO for Windows validation** on Linux/RADV (`integration/v0.2.75-pkg1`, tag `pkg1-int-final`).

| | |
|---|---|
| Base | `cbf8f7e` (v0.2.74, tag `pkg1-int-start`) |
| Integrated packages | Pkg-1A (`pkg-1a-v1-final` `f2793fd`), Pkg-1B (`pkg-1b-final` `d042192`), Pkg-1C/V1 (`pkg-1c-v1-final` `3f383a3`) |
| Integration merges | `f569253` (Pkg-1A), `c8d6626` (Pkg-1B), `8bd60af` (Pkg-1C/V1; `HANDOFF.md` + `build.sh` conflicts resolved by union) |
| Pre-runtime tag | `pkg1-int-pre-runtime` (`8bd60af`, before any launch) |
| Environment | CachyOS, Ryzen 9 9900X, RX 9070 XT / RADV, gamescope 3.17.0 / KDE Wayland |
| Evidence (outside Git) | `~/Projects/order1886-int-evidence/` |

## Recovery note

Initial integration merges, native build/test (`8bd60af`), Python suite parity check, and stage SPIR-V extraction were completed prior to cross-agent takeover, with **0 of 4** runtime launches used (`~/Projects/order1886-int-evidence/{build-test.log,python-int-v0.2.75.*,stage-modules}`). Remaining validation (all 4 runtime launches, documentation, and verified Windows Git bundle) was completed from `pkg1-int-pre-runtime` without restarting integration.

## Build and executable identity (`8bd60af`)

Built via `bash build.sh --test` (clang 23.1.5, deps `~/Projects/order1886-deps/install`, LTO on, PGO off; `out/runtime-build.json`):

- `source_revision`: `8bd60af2963efd3ddf61d138770c1a263e6ea5e6` (`source_dirty: false`)
- `out/order1886-runtime`: SHA-256 `33befe8a55491258a99847b47dbffc7146e39ade91f28e412dd8ce456a61e83b`
- `out/gpu/libps4gpu.so`: SHA-256 `fe7305312074a44afb6d55db391f9d334f0439064e4adb97e3b643f4bf49cd32`

## Native and Python gates (`8bd60af`)

| Gate | Result | Notes |
|---|---|---|
| `bash build.sh --test` | **PASS** (exit 0) | All native tests pass, including `draw pipe copies: ok` (Issue #91 Stage A/B), `vk device loss: ok`, `spirv stage builtins: ok`, `vk subgroup size: ok`, `shader cache version: ok (binary version 18)`, `order-spirv-test`, `order-shader-math-test`, `blob-index-test`. (One earlier run `build-test.flake1.log` hit a pre-existing `blob-index-test` `TestConcurrent()` timing flake reproduced under CPU load on baseline `cbf8f7e` as well: 34 pass / 6 fail.) |
| `ShaderBinaryVersion` | **Verified** (`18` / `50`) | `ShaderBinaryVersion = 18u`; `CurrentShaderBinaryVersion()` returns `18` default and `50` (`18 + 32`) when `ORDER1886_AMD_PATHS_OFF=shaderext` is active (`vk_pipeline_serialization.cpp`, `test_shader_cache_version.cpp`). |
| Stage SPIR-V check | **PASS** | `stage-modules/{vertex,fragment,compute}.spv` pass `spirv-val --target-env vulkan1.3`. |
| Python `unittest discover -s tests` | **Match baseline** | `753` run (`728` baseline + `25` new Pkg-1B/1C/1C-V1 tests), `3` failures, `5` errors, `28` skipped. Normalized failure/error IDs and exception signatures (`python-int-v0.2.75.norm`) have 0 diff against `cbf8f7e` (`python-pkg1a-baseline-tree.norm`). |
| Targeted Python suites (`-v`) | **PASS** | `test_order1886_f1_persistence.py` (15), `test_order1886_shader_cache_abi_pkg1c.py` (6), `test_order1886_subgroup_stage_policy.py` (4), `test_order1886_recomplauncher.py` (5): `30/30 OK`; `test_order1886_menu_settings.py` + `test_order1886_launcher_layout.py`: `19/19 OK`. |

## Runtime validation (4 of 4 launches; RX 9070 XT / RADV, CachyOS)

| # | Arm / harness | Purpose | Key results |
|---|---|---|---|
| 1 | `r1-v17-migrate`, gamescope headless 1920x1080, probe, 60 FPS, FSR1, `in_game_menu=1`, `ORDER1886_VK_VALIDATION=1`, `ORDER1886_WAVE_STATS=1`, v17 seed (`l2-baseline/gpu`) | v17 rejection, SPIR-V validation, gameplay/QTE/F1 | **PASS** (exit 0). Warm-up `0 of 347` (`refusals: binary version 347`); 451 `.meta` rewritten as `(11, 18)`; **0/451** `spirv-val` failures; **0 `VUID-StandaloneSpirv-Flat-06202`** (only pre-existing `VkRenderingInfo-imageView-09429` x20, `vkCreateDevice-ppEnabledExtensionNames-01387` x2); wave 64 across all stages; `sun sync 1, htile expand 1, frames queued 1`, `SRT fallback replay off`; 14,801 presents, median 16.695 ms (p95 29.207, p99 30.946, 5 >50 ms). F1, cinematic, and QTE screenshots verified. Seed manifest (`seed-l2-baseline.sha256`) unchanged before/after. |
| 2 | `r2-launcher-play1`, gamescope headless 1920x1080, `launcher.order1886_worker` (`drive_pkg1b.py`), no `settings.json`, pre-seeded 5 runtime-owned keys | Real launcher Play #1 (Pkg-1B Finding A + Finding B + F1 edit) | **PASS** (exit 130 on stop). Title screenshot shows FPS card at bottom-right single-row scaled (`overlay_corner=3`, `overlay_layout=0`, `overlay_scale=150`). F1 toggled `vsync=0`, `presentation_filter=linear`, `hdr_knee=85`, `show_fps=0`; `Settings: menu changes saved on exit`; `runtime.ini` kept all 4 F1 edits (`menu_settings=2`) and all 5 runtime-owned keys. |
| 3 | `r3-launcher-play2-restart`, gamescope headless 1920x1080, **fresh** `python3` `launcher.order1886_worker` on state `s2` | Actual launcher restart F1 persistence + launcher v18 reuse + F7/F8/F10 | **PASS** (exit 130 on stop). Restart created `settings.json` with imported F1 changes (`vsync: false`, `presentation_filter: "linear"`, `hdr_knee: 85`, `show_fps: false`), preserved all 5 runtime-owned keys in `runtime.ini`, and rendered persisted settings live (no FPS card on title; F1 UI shows `V-Sync: Off`, `Upscaling: Linear`, `Highlight start: 85%`, `Settings: ... highlights from 85%`). Warm-up reused launcher v18 cache: `98 of 115 pipelines in 0.01 s`, **0 `binary version` refusals** (`SRT fallback 17` only); resulting 150 `.spv` pass `spirv-val` 0/150 failed, all `(11, 18)`. F7 (`artifact`), F8 (`clean`), F10 (`manual`) capture packages written cleanly. Temporary `pkg1b-test-game` deleted after run. |
| 4 | `r4-v18-reuse-resize-fault`, KDE Wayland windowed, probe, 60 FPS, FSR1, `in_game_menu=1`, `--cache-seed` from `r1` (v18), `VK_LOADER_LAYERS_DISABLE=~implicit~`, `VK_LAYER_ORDER1886_fault` (`present`), `ORDER1886_GPU_BREADCRUMBS=1` | Probe v18 reuse + Pkg-1A swapchain resize storm + device-loss breadcrumbs/exit 23 | **PASS** (exit 23 as designed). Warm-up `219 of 365 pipelines in 0.08 s`, **0 `binary version` refusals** (`SRT fallback 146` only); 795 `.spv` pass `spirv-val` 0/795 failed, all `(11, 18)`; wave 64 across 512 pipelines; 6,309 presents, median 16.665 ms (p95 16.765, p99 17.175, 5 >50 ms); **60/60 `Recreate the swapchain`**, 0 `Skipping frame`. Triggered fault injected **1** `vkQueuePresentKHR -> VK_ERROR_DEVICE_LOST` (no retry), printed `GPU breadcrumbs: device lost; last started #4128229, last completed #4128229, last recorded #4129661`, asserted in `vk_swapchain.cpp:177 Present`, and exited **23**. |

## Protected functionality check

- F1 open/close/save/restart persistence and settings (`vsync`, `presentation_filter`, `hdr_knee`, `show_fps`, runtime-owned keys): **verified**.
- F7 / F8 / F10 artifact/clean/manual captures: **verified** (Launch 3).
- Issue #91 Stage A/B synchronization (`draw-pipe-copies-test`), `SunUploadPieces`, HTILE (`htile expand 1`), `frames queued 1`, `sun sync 1`, shadows, cinematics, QTEs, saves (copied isolated per run): **verified**.
- Enhanced Replay (`SRT fallback replay off`) and persistent classic `VkPipelineCache`: remain default-OFF; P3-E-V2 untouched.
- Launcher / `RecompLauncher` (`test_order1886_recomplauncher.py` 5/5) / updater: intact; `tools/` not packaged.
- `PHASE2_STATUS.md` absent on `v0.2.74` base; experimental multiplayer remains isolated and unreleased.

## Windows validation bundle & handoff

- Bundle: `~/Projects/order1886-int-evidence/v0.2.75-pkg1-windows.bundle` (verified with `git bundle verify` and test clone).
- Windows validation must run:
  1. `bash build.sh --test` (must pass `vk-device-loss-test`, `shader-cache-version-test`, `spirv-stage-builtins-test`, `vk-subgroup-size-test`, `draw-pipe-copies-test`) and Python suite (`test_order1886_f1_persistence.py`, `test_order1886_shader_cache_abi_pkg1c.py`, `test_order1886_subgroup_stage_policy.py`, `test_order1886_recomplauncher.py`).
  2. v0.2.74 cache seed -> `binary version` refusals, no `Flat-06202`, clean restart v18 reuse.
  3. Launcher round trip (F1 change -> exit -> launcher restart -> Play -> persisted live).
  4. Window resize + device-loss exit 23 check (note NVIDIA RTX 5050 lacks `VK_AMD_buffer_marker`, so empty breadcrumbs with exit 23 are expected; check `vulkaninfo` for `requiredSubgroupSizeStages` and NVIDIA fault extensions).

## Remaining limitations

- Linux/RADV (RX 9070 XT) only; Windows/NVIDIA/Intel validation pending the bundle handoff above.
- `ShaderBinaryVersion` 50 (`ORDER1886_AMD_PATHS_OFF=shaderext`) verified by unit test (`shader-cache-version-test`), not a separate runtime launch.
- Live HDR switching remains blocked by title behavior (never changes guest output colorimetry, as recorded in `pkg-1a-v1-final`); `acquire` and `destroy` device-loss paths remain unit-tested/reviewed.
- Release documentation (`README.md`, `CHANGES.md`) intentionally untouched (not a published release).
