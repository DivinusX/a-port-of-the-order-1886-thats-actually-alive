# Pkg-1C: SPIR-V decorations (G3-F01) and required subgroup size (G3-F02)

Status: CORRECTED (`3ed39ca` G3-F01, `5707b7a` G3-F02); cache assessed (`0e13614`); PRE-RUNTIME CHECKPOINT, no game launched yet.

| | |
|---|---|
| Baseline | v0.2.74, `cbf8f7e` (tag `pkg-1c-start`) |
| Branch / worktree | `fix/pkg-1c-spirv-correctness`, `~/Projects/order1886-pkg1c` |
| Audit | `gpu-audit-g8-final` (`8f860ae`): G3-F01, G3-F02, gate GV1 |
| Corpus | `~/Projects/order1886-g3-evidence/scratchpad-g3/`: `spv/` (690 G2-V1 modules), `spvall/` (2,917 cached modules), `censusall.json` |
| Tools | SPIRV-Tools v2026.4 (`spirv-val`, `spirv-as`); Khronos validation layer 1.4.363; RX 9070 XT, Mesa 26.3.1 RADV, Vulkan 1.4.363 |
| Evidence (outside Git) | `~/Projects/order1886-pkg1c-evidence/` |

Not in scope: Wave64 lowering (G3-F03 and the rest), facial artifacts, temporal reconstruction,
Renderer 2.0. Pkg-1A, Pkg-1B and P3-E are not merged into this branch.

## G3-F01: `Flat` on a vertex-stage input built-in

**Reproduction** (`val-*-vulkan1.3.txt`). Command: `spirv-val --target-env vulkan1.3 <module>`.
The default (universal) environment does not apply Vulkan rules and passes all modules.

| Corpus | Failed | Rule |
|---|---|---|
| G2-V1, 690 modules | **39 / 690**, all Vertex | `VUID-StandaloneSpirv-Flat-06202` (each module's only error) |
| Full cache, 2,917 modules | **124 / 2,917**, all Vertex | `VUID-StandaloneSpirv-Flat-06202` (only error) |

**Instruction:** `OpDecorate %SubgroupLocalInvocationId Flat` on
`%SubgroupLocalInvocationId = OpVariable %input_u32 Input` (`BuiltIn SubgroupLocalInvocationId`), in
an `OpEntryPoint Vertex` module.

**Rule:** the `Flat` decoration must not be used on `Input` variables in the Vertex execution model
(06202). Census of the full corpus: 124 Vertex modules and 1,725 Fragment modules declare the
variable with `Flat`; no module declares `SubgroupLtMask`.

**Rule per stage**, measured with `spirv-val` on minimal modules (`flat-rule/`), with the variable
loaded in each case:

| Stage | With `Flat` | Without `Flat` |
|---|---|---|
| Vertex | 06202 error | valid |
| Fragment | valid | **04744 error** (integer fragment inputs must be `Flat`) |
| GLCompute, Geometry, TessellationEvaluation | valid | valid |

**Emitter:** `EmitContext::DefineInputs` (`shader_recompiler/backend/spirv/spirv_emit_context.cpp:312–322`)
decorates `SubgroupLocalInvocationId` (when `info.uses_lane_id`) and `SubgroupLtMask` `Flat` in
every stage. `SwStage::Vertex` maps one-to-one to `ExecutionModel::Vertex` (`emit_spirv.cpp:404`).

**Planned correction:** leave out `Flat` on these two built-ins only when `sw_stage ==
SwStage::Vertex`. Fragment keeps it (04744 requires it). Compute, geometry and tessellation keep
it too, so their SPIR-V stays byte-identical. No user interpolation decoration
(`DefineInputs` attribute inputs, the integer-input pass, AMD/NVIDIA interpolation workarounds) is
touched. The built-in's value is unaffected: interpolation decorations do not apply to vertex
inputs.

## G3-F02: required subgroup size 64 on stages the device does not list

**Source.** `GraphicsPipeline` (`renderer_vulkan/vk_graphics_pipeline.cpp:337–342`) chains
`VkPipelineShaderStageRequiredSubgroupSizeCreateInfo{64}` onto **every** graphics stage whenever
`Instance::IsSubgroupSize64Supported()` (`subgroupSizeControl && maxSubgroupSize >= 64`). The compute
pipeline (`vk_compute_pipeline.cpp:29–33`) does the same for its single compute stage.

**Rule:** `VUID-VkPipelineShaderStageCreateInfo-pNext-02755` says that when the structure is chained,
`subgroupSizeControl` must be enabled and `stage` must be a bit of `requiredSubgroupSizeStages`.

**Device (RADV, `vulkaninfo`):** `minSubgroupSize 32`, `maxSubgroupSize 64`,
`requiredSubgroupSizeStages = FRAGMENT | COMPUTE | TASK | MESH` (`0xf0`). **VERTEX, TESSELLATION and
GEOMETRY are not listed**, so every vertex (and tessellation or geometry) stage the runtime creates
violates 02755 on this device. COMPUTE is listed (the spec's required-limits table gives
`VK_SHADER_STAGE_COMPUTE_BIT` as the minimum of `requiredSubgroupSizeStages` when
`subgroupSizeControl` is supported; the correction checks the bit anyway).

**Why no run reported it.** No `native.log` in any evidence set contains 02755. A minimal
standalone pipeline (`sgtest.c`, vertex-only, dynamic rendering) under the same 1.4.363 layer
produces no message for a vertex-stage request of 64. It also produces none for an invalid size of
48, while the same layer does report a zero-size buffer (`VUID-VkBufferCreateInfo-size-00912`). The
layer contains the 02755 text but did not apply it to this pipeline. The defect is therefore a
static spec violation that this validator version does not detect; it is not a runtime-observed
error.

**Effect on RADV today** (`sgtest_exec.c`, `VK_KHR_pipeline_executable_properties`): the vertex
executable is compiled at **subgroup size 64 both with and without the request**. RADV's default
pre-rasterization wave size is 64, so dropping the invalid request does not change wave width on
this driver. The audit classifies all 124 vertex modules' subgroup operations as size-agnostic
waterfall loops (`Ballot`, `FindLSB`, `Broadcast`, `BroadcastFirst`).

**Planned correction:** chain the request only onto stages whose bit is in
`requiredSubgroupSizeStages`. The same 64 is still requested wherever the device allows it
(fragment on RADV; every stage on a device that lists them). Compute keeps its request, unchanged.
Subgroup size control is not disabled anywhere. A shader whose stage cannot be pinned keeps
whatever width the driver picks, as on v0.2.74 in practice. Wave64 assumptions in those stages
remain the Pkg-3 lowering question (G3-F03), unchanged.

## Shader-cache facts (assessment follows in its own commit)

- `ShaderBinaryVersion = 17` (`vk_pipeline_serialization.cpp:37`) is written into each shader's
  `.meta`. A mismatch refuses the cached module (`:684`). The `.spv` modules themselves are cached
  (`gpu/<abi>/cache/<TITLE_ID>/0x<hash>_<perm>.spv`). **With the version unchanged, a v17 cache
  replays the uncorrected vertex modules.**
- The launcher puts each build's cache in its own directory
  (`_shader_cache_abi`: SHA-256 of runtime + `libps4gpu.so` → `native-ps4-v1-<24 hex>`,
  `order1886.py:229`). Bundled seeds are refused unless built for that exact ABI
  (`scripts/order1886_cache.py:273`). A launcher user therefore never replays another build's
  modules.
- Paths that can replay old modules: the probe's `--cache-seed`, and a runtime started directly
  with a shared `ORDER1886_GPU_USER_DIR`. Pkg-1C validation uses cold, isolated caches for both arms.
- The required subgroup size is not part of SPIR-V or of a cached key; pipelines are created every
  run (pipeline binary cache disabled by default), so G3-F02 takes effect without any cache change.

## Corrections

| Finding | Commit | Change |
|---|---|---|
| G3-F01 | `3ed39ca` | `spirv_emit_context.cpp` `DefineInputs`: `Flat` on `SubgroupLocalInvocationId` / `SubgroupLtMask` only when `sw_stage != SwStage::Vertex` |
| G3-F02 | `5707b7a` | new `vk_subgroup_size.h` (`SubgroupSize::CanRequire`); `Instance::CanRequireSubgroupSize64(stage)`; `vk_graphics_pipeline.cpp` chains the 64 request only when it returns true. Compute (`vk_compute_pipeline.cpp`) unchanged. |

Tests:
- `spirv-stage-builtins-test` builds real `EmitContext` modules for vertex, fragment and compute.
  It checks `Flat` per built-in and stage, and its modules pass `spirv-val --target-env vulkan1.3`.
- `vk-subgroup-size-test` covers RADV's measured properties, all-stage devices, no
  `subgroupSizeControl`, 32-lane and 8–32-lane devices, a minimum above 64, a non-power-of-two size,
  and stage masks.
- `tests/test_order1886_subgroup_stage_policy.py` pins the graphics and compute call sites, the
  compute-only Wave64 lowering, and the vertex-only `Flat` exception.
- Native suite `build.sh --test`: exit 0 after each commit, with `draw pipe copies: ok` (#91).

## Shader-cache compatibility assessment

| Item | Finding |
|---|---|
| `ShaderBinaryVersion` | 17, unchanged on this branch. It is written to every `.meta`; a different value refuses the cached module. |
| What G3-F01 changes in the cache | Only vertex `.spv` modules that use the lane ID (124 of 2,917 in the audit corpus) lose one `OpDecorate … Flat`. Fragment, compute, geometry and tessellation modules are byte-identical (the decoration is kept there). |
| What G3-F02 changes | Nothing cached: the request is not part of SPIR-V, `.meta` or the pipeline key (`PipelineKeyVersion` 8 unchanged). Pipelines are created every run; the pipeline-binary cache and persistent `VkPipelineCache` are default-off. |
| Pipeline keys | Unchanged; no key field depends on either fix. |
| Launcher (Play, RecompLauncher) | Safe without a version change. Each build's cache lives in `gpu/native-ps4-v1-<SHA-256 of runtime + libps4gpu.so>`; a Pkg-1C build gets a new directory, older ones stay for rollback, and seeds for another ABI are refused (`tests/test_order1886_shader_cache_abi_pkg1c.py`). |
| Paths that **would** replay old modules | A runtime started directly with a shared `ORDER1886_GPU_USER_DIR`; `tools/order1886_graphics_probe.py --cache-seed` with an older cache; a cache copied by hand. Those would load v17 vertex modules with the invalid `Flat`. That is functionally harmless (drivers ignore it), but it keeps the 06202 validation error and makes the fix look ineffective. |
| Validation in this package | Cold, isolated caches for both arms; no `--cache-seed`. |

**Requirement before release integration (owner approval needed):** bump `ShaderBinaryVersion`
17 → 18 together with this change, so that no path can mix old and new vertex modules. Cost for
launcher users: none beyond what the per-build ABI directory already does (a new build already
starts its own cache). Cost on the replay paths above: one recompilation. No production cache is
deleted or migrated by this branch, and the version is not changed here.

## Pre-runtime checkpoint (committed and tagged `pkg-1c-pre-runtime` before the first launch)

Static gates, all before any launch:

| Gate | Baseline `cbf8f7e` | Candidate `0e13614` |
|---|---|---|
| `build.sh --test` (native suite, Linux) | built; suite passes | exit 0. One earlier run aborted in `blob-index-test` ("duplicate write timed out", a timing deadline under build load). It passed 10/10 on each tree in isolation and on the rerun. Log kept as `candidate-head-build-test.flake1.log`. |
| #91 Stage A/B (`draw-pipe-copies-test`) | ok | ok |
| New tests | — | `spirv-stage-builtins-test`, `vk-subgroup-size-test`, two Python files (8 tests): ok |
| Python suite | 728 run; 3 failures, 5 errors, 28 skipped | 736 run; the same 3 failures and 5 errors (same IDs and normalised signatures; pre-existing, environment-bound), 28 skipped |
| spirv-val vulkan1.3, test modules | — | vertex, fragment and compute modules from `EmitContext`: valid |

Binaries (`out/runtime-build.json`, `source_dirty: false` for both):

| Arm | Runtime SHA-256 | `gpu/libps4gpu.so` SHA-256 |
|---|---|---|
| Baseline `cbf8f7e` (`~/Projects/order1886-pkg1a-baseline-tree/out/`) | `aa51ffe4a0f7ab22…` | `e7cbb5a70bb84c2f…` |
| Candidate `0e13614` (`~/Projects/order1886-pkg1c/out/`) | `13b01b3e1408aa05…` | `a3e34fe83e7822c6…` |

The runtime ELF differs only in its embedded build identity; the renderer change is in the GPU library.

**Launch plan (at most 4, invalid attempts included; RX 9070 XT, RADV, CachyOS).** Each launch runs
`tools/order1886_graphics_probe.py` from its arm's own tree. The tools are identical at both
commits. It goes through `~/Projects/order1886-pkg1c-evidence/drive_pkg1c.py` (a copy of Pkg-1A's
driver; `PKG1C_TREE` selects the tree). Common settings:
- gamescope, game-only `gamescopectl` screenshots;
- a fresh state directory per arm, with savedata copied in (never the player's `user/order1886`);
- 60 FPS, FSR1, `in_game_menu=1`, the same input script.

Each run's cache is its own `<run>/gpu` directory.

1. **Baseline, cold cache.** Khronos validation 1.4.363 (`ORDER1886_VK_VALIDATION=1`) and
   `ORDER1886_WAVE_STATS=1`. Script: title, F1 open/close, Continue into gameplay, gameplay shots,
   F1 in gameplay, SIGTERM.
2. **Candidate, identical to 1.**
3. **Candidate, cache reload.** Seeded only from run 2's own cache (generated by the candidate). No
   validation, wave stats on. Longer gameplay for frame pacing; F1, glyphs, cinematic/QTE.
4. **Baseline, cache reload.** Seeded from run 1's own cache, otherwise identical to 3 (the
   performance pair). If any earlier launch is invalid, run 4 repeats it instead and the
   performance pair is dropped.

Pass criteria:
- Runs 1/2: `VUID-StandaloneSpirv-Flat-06202` present in the baseline log and absent from the
  candidate's.
- No new validation message ID in the candidate.
- The wave-size histograms agree per stage (vertex at 64 on both).
- Both arms' cached `.spv` modules are revalidated with `spirv-val --target-env vulkan1.3`:
  - the candidate has 0 Flat-06202;
  - fragment and compute modules are byte-identical across arms where the hashes match;
  - vertex modules differ only by the removed `OpDecorate … Flat`.
- Screens: no visual difference in matched scenes; F1 opens and closes; glyphs readable; no
  pipeline creation errors, device loss or `SRT offset failure`.
- Runs 3/4: frame-time distributions comparable.
