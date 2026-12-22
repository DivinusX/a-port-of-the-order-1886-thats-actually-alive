# Native Compatibility Registry

Permanent ledger of verified *Native by Necessity* (NbN) replacements, rejected hypotheses, and preserved independent findings for *The Order: 1886 — Actually Alive*.

## Production NbN Replacements (Active in v0.2.83)

### CLARITY-01A — `VS 0x1077f760` Per-Invocation Waterfall Lowering
- **Symptom:** Intermittent black-frame flickering, black geometry explosions, and abnormal shadow flickering (reproduced prominently at the Atrium window in *Just Another London Morning*).
- **Root Cause:** GCN waterfall loop (`ReadFirstLane` / `ReadLane`) divergence in `SwStage::Vertex` shader `0x1077f760`.
- **Replacement:** Return `value` directly in `EmitReadFirstLane` and `EmitReadLane` for `SwStage::Vertex` with `pgm_hash == 0x1077f760ULL` (`gpu/shadps4/shader_recompiler/backend/spirv/emit_spirv_warp.cpp`).
- **Default:** **ON** (`v0.2.82+`). Rollback: `ORDER1886_VS1077_PER_INVOCATION=0`.
- **Shader Cache Suffix:** `-vs1077pi`.
- **Source Commit (research):** `f15557b999aca62ff397b3089e082cf420ea7f59` (`CL-E47`).
- **Validation:** Positive controlled A/B (`CL-E48`), multi-chapter owner validation (`CL-E49R`, `CLARITY-CP-052`).

### CLARITY-01B — `VS 0x5c48f680` Per-Invocation Waterfall Lowering
- **Symptom:** Intermittent multicolored/rainbow vertex explosions, diagonal streaks, and full-screen cyan/blue/violet washes (reproduced prominently in Chapter IV — *Basement & Lycan Encounters*).
- **Root Cause:** Three identical GCN waterfall loops (`OpGroupNonUniformBallot` + `BallotFindLSB` + `Broadcast`) in `SwStage::Vertex` shader `0x5c48f680` reading `48 B` structs from `ssbo_4`. Zero `QuadBroadcast`, `Shuffle`, `ShuffleXor`, or `GroupAny` operations.
- **Replacement:** Return `value` directly in `EmitReadFirstLane` and `EmitReadLane` for `SwStage::Vertex` with `pgm_hash == 0x5c48f680ULL` (`gpu/shadps4/shader_recompiler/backend/spirv/emit_spirv_warp.cpp`).
- **Default:** **ON** (`v0.2.82+`). Rollback: `ORDER1886_VS5C48_PER_INVOCATION=0`.
- **Shader Cache Suffix:** `-vs5c48pi` (combined default: `CUSA00785-vs1077pi-vs5c48pi`).
- **Source Commit (research):** `e110157b145d8aab8f6458e26f0b56eb9c1a0152` (`CL-E81`).
- **SPIR-V Check:** `0x000000005c48f680_0.spv` shrunk `39,952 B → 39,880 B`, `OpGroupNonUniformBroadcast: 3 → 0`, `spirv-val --target-env vulkan1.3 rc=0`.
- **Validation (`CL-E81`, `CLARITY-CP-107`):**
  - **Arm A (`=0`):** `8` chromatic events (`2 GLOBAL`, `6 LOCAL`) in `3.3 s`.
  - **Arm B (`=1`):** `0` chromatic artifacts and `0 GLOBAL_CHROMA_SPIKE` over `9m25s` (`rc=0`, ~10 min gameplay); `13/13` detector triggers confirmed as legitimate gunfire/Atrium lighting effects.

### CLARITY-02 — Exact UNORM 4x8 Decode
- **Symptom:** Black polygons and holes on character skin and faces (Lycan, Galahad, Tesla, Agamemnon).
- **Root Cause:** NVIDIA 621.47 compiles `UnpackUnorm4x8` with `0x3b808081` in the depth prepass shaders and `0x3b808080` in the redraw shaders (`0x4aa766b7`, `0xc9d055e8`, `0x0e4fee1c`, `0x418001f4`, `0x214f9747`, `0xe27c881c`). Skinned positions differ, and the depth test rejects redraw triangles. Why the driver picks the lower constant in these shaders is not established.
- **Replacement:** `EmitUnpackUnorm4x8` emits `OpBitFieldUExtract` ×4, `OpConvertUToF` and a `NoContraction` `OpFMul` by `0x3b808081` (`gpu/shadps4/shader_recompiler/backend/spirv/emit_spirv_bitwise_conversion.cpp`).
- **Default:** **ON** (`v0.2.83+`). Rollback: `ORDER1886_UNORM8_DECODE_N1=0`. Emitter and cache folder share one selector function (`gpu/shadps4/shader_recompiler/unorm_decode.h`).
- **Shader Cache Suffix:** `-unorm8n1` (combined default: `CUSA00785-vs1077pi-vs5c48pi-unorm8n1`).
- **Source Commit (research):** `9fc1ecd8` (`CL-FACE-E22`).
- **Checks:** all 256 byte values correct in every component on the GPU; 237 shaders without half floats keep bit-identical outputs; all 247 affected cached shaders pass `spirv-val`.
- **Validation (`CL-FACE-CP-038`), same build, Chapter IV Lycan:**
  - **Arm A (`=0`):** 5,039 skin pixels failed the depth test, 57 holes of 12 pixels or more, three captured frames.
  - **Arm B (`=1`):** 0 pixels, 0 holes, two captured frames; owner session of 994 s across four scenes without black polygons.
- **Formal limit:** Vulkan leaves the rounding direction of `OpFMul` to the implementation unless `RoundingModeRTE` is requested. Tested on one GPU and driver.

## Excluded / Rejected Experiments (NOT in v0.2.83)

| Experiment | Checkpoint | Result & Disposition |
|---|---|---|
| `ORDER1886_VSF529_PER_INVOCATION` (`VS 0xf52924c3`) | `CP-060` (`CL-E54`) | Rejected — did not eliminate `CLARITY-01B`. |
| `ORDER1886_MAXIMAL_RECONVERGENCE` (all VS) | `CP-062` (`CL-E55`) | Rejected — did not eliminate `CLARITY-01B`; broad scope closed. |
| `ORDER1886_INDIRECT_BARRIER_FIX` (`eIndirectCommandRead`) | `CP-089` (`CL-E71`) | Skipped Arm B — `0/949` `VS 0xad441fb1` draws used count buffers or hit the new `AccessBuffer` path. |
| `ORDER1886_INDIRECT_ZERO_FIRST_INSTANCE` | `CP-093` (`CL-E73`) | Rejected — `366/366` GPU-confirmed activations yet `10` events / `3 GLOBAL` persisted in `4.2 s`. |
| `ORDER1886_GEO_POSITION_CHECK` / BDA ring | `CP-074` (`CL-E60`) | Diagnostic only — `574,000+` vertex positions verified finite; excluded from production. |
| `ORDER1886_CHROMA_DETECT` / `RT_STAGE_DUMP` / `GEO_PROBE` | `CP-054..CP-105` | Research diagnostics only — excluded from production. |
| `ORDER1886_FS1038_PER_INVOCATION`, `ORDER1886_FACE_DEPTH_FIX`, equal-depth variants | `CLARITY-02` research branch | Not the cause of the black polygons; superseded by the UNORM decode. Excluded from production. |
| Character detector, stage dump, depth probe | `CLARITY-02` research branch | Research diagnostics only — excluded from production. |

## Preserved Independent Non-01B Findings

- **CL-E72 Indirect Command Stride Overlap (`CP-091`):** *The Order: 1886* packs `DrawIndexIndirect` structs consumed by `VS 0xad441fb1` at a `16 B` (`0x10`) stride, whereas `ClampIndexedIndirect` / `liverpool.cpp` treats them as `20 B` (`5` dwords), causing `orig[4]` (`firstInstance`) to read the next record's `indexCount` (`28/28` exact match). Verified **not** to cause `CLARITY-01B` (`CL-E73`). Preserved for future compatibility work; not modified in `v0.2.82`.
