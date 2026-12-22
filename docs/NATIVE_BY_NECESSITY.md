# Native by Necessity (NbN)

**Official Technical Pillar — *The Order: 1886 — Actually Alive***

> **Preserve the original vision. Replace the incompatibilities.**

## Purpose

*Native by Necessity* (NbN) is the engineering standard used in **PROJECT CLARITY** when translating PlayStation 4 (GCN/GNM) rendering behavior to modern PC Vulkan hardware. Rather than adding broad emulation hacks, speculative shader rewrites, global pipeline barriers, or artificial compute workloads, NbN isolates the **exact** hardware or API incompatibility and applies the **smallest semantically equivalent PC-native replacement**.

## Core Principles

1. **Preserve the original vision.** Never clamp lighting, alter artistic tone, drop effects, or hide defects with post-process masks.
2. **Evidence before intervention.** Localize defects to the exact render target, pass boundary, draw/dispatch producer, and shader instruction before modifying rendering code.
3. **Minimal, exact replacement.** When a guest shader construct relies on GCN-specific execution guarantees (such as lockstep wavefront convergence inside a waterfall loop), replace only that construct on the exact verified shader(s).
4. **Independent rollback and cache isolation.** Every NbN replacement ships with an independent opt-out selector (`=0` restores original lowering) and an isolated shader-cache suffix so stale pre-fix blobs cannot contaminate new builds and rollbacks stay clean.
5. **Honest verification.** Distinguish confirmed defects from legitimate visual effects (e.g., gunfire/muzzle flashes), report unverified platforms explicitly, and never claim cross-platform qualification without physical testing on that platform.

## Phase I Root Cause Summary (v0.2.82)

Both major Phase I visual corruption defects shared the same underlying GCN-to-Vulkan incompatibility:

- Guest vertex shaders contain **GCN waterfall loops** built from `OpGroupNonUniformBallot` + `OpGroupNonUniformBallotFindLSB` + `OpGroupNonUniformBroadcast` (`ReadFirstLane` / `ReadLane`) to deduplicate SSBO struct reads across lanes.
- On host GPUs without guaranteed subgroup maximal reconvergence around those loops (verified on NVIDIA RTX 5050 Laptop GPU), cross-lane divergence causes lanes to read corrupt or mismatched SSBO struct indices.
- For both verified shaders, replacing `EmitReadFirstLane` and `EmitReadLane` with per-invocation identity (`return value;`) makes every invocation read its own index directly in a single iteration with zero cross-lane divergence and exact guest semantics.

| Defect ID | Symptom | Target Shader | Switch (Default ON) | Cache Suffix |
|---|---|---|---|---|
| **CLARITY-01A** | Atrium black-frame, black-geometry & shadow flickering | `VS 0x1077f760` (`SwStage::Vertex`) | `ORDER1886_VS1077_PER_INVOCATION` | `-vs1077pi` |
| **CLARITY-01B** | Chapter IV chromatic / rainbow vertex explosions & screen washes | `VS 0x5c48f680` (`SwStage::Vertex`) | `ORDER1886_VS5C48_PER_INVOCATION` | `-vs5c48pi` |

Default production cache namespace in `v0.2.82`: `CUSA00785-vs1077pi-vs5c48pi`. Original `CUSA00785` caches remain untouched for clean rollback.

## Phase II Root Cause Summary (v0.2.83)

- Skinned characters are drawn twice: a depth prepass, then a colour redraw that is depth-tested against it. Both vertex shaders decode bone weights with `UnpackUnorm4x8`.
- Vulkan states no precision for that instruction. NVIDIA 621.47 compiles it as `byte * 0x3b808081` in some shaders and `byte * 0x3b808080` in others. The two passes then disagree at single vertices, the redraw's triangles fail the depth test, and the background shows as black polygons.
- `EmitUnpackUnorm4x8` now emits four `OpBitFieldUExtract`, one `OpConvertUToF` and one `OpFMul` by `0x3b808081` decorated `NoContraction`. This applies to every shader that uses the instruction, because the disagreement is a property of the instruction and not of one shader.

| Defect ID | Symptom | Scope | Switch (Default ON) | Cache Suffix |
|---|---|---|---|---|
| **CLARITY-02** | Black polygons and holes on character skin and faces | Every `UnpackUnorm4x8` | `ORDER1886_UNORM8_DECODE_N1` | `-unorm8n1` |

Default production cache namespace in `v0.2.83`: `CUSA00785-vs1077pi-vs5c48pi-unorm8n1`. The three switches are independent, and each of the eight combinations has its own folder.

## Validation Criteria

An NbN fix is eligible for production release only when:

1. Causal localization proves the target shader sits on the exact earliest corrupted render stage.
2. Semantic audit verifies the transformed SPIR-V passes `spirv-val` and preserves legitimate shader outputs (no `QuadBroadcast`/`Shuffle`/`ShuffleXor`/`GroupAny` regressions).
3. Controlled A/B owner gameplay verifies defect elimination (Arm A reproduces; Arm B eliminates with sustained exposure and zero new regressions).
4. Integration lands in an isolated release branch with only the validated change—never merging research diagnostics or rejected experiments.

## See Also

- [NATIVE_COMPATIBILITY_REGISTRY.md](NATIVE_COMPATIBILITY_REGISTRY.md)
- [RENDERER_ARCHITECTURE_ATLAS.md](RENDERER_ARCHITECTURE_ATLAS.md)
