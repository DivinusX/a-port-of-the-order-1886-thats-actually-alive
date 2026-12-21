# Native Compatibility Registry

Permanent ledger of verified *Native by Necessity* (NbN) replacements, rejected hypotheses, and preserved independent findings for *The Order: 1886 — Actually Alive*.

## Production NbN Replacements (Active in v0.2.82)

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

## Excluded / Rejected Experiments (NOT in v0.2.82)

| Experiment | Checkpoint | Result & Disposition |
|---|---|---|
| `ORDER1886_VSF529_PER_INVOCATION` (`VS 0xf52924c3`) | `CP-060` (`CL-E54`) | Rejected — did not eliminate `CLARITY-01B`. |
| `ORDER1886_MAXIMAL_RECONVERGENCE` (all VS) | `CP-062` (`CL-E55`) | Rejected — did not eliminate `CLARITY-01B`; broad scope closed. |
| `ORDER1886_INDIRECT_BARRIER_FIX` (`eIndirectCommandRead`) | `CP-089` (`CL-E71`) | Skipped Arm B — `0/949` `VS 0xad441fb1` draws used count buffers or hit the new `AccessBuffer` path. |
| `ORDER1886_INDIRECT_ZERO_FIRST_INSTANCE` | `CP-093` (`CL-E73`) | Rejected — `366/366` GPU-confirmed activations yet `10` events / `3 GLOBAL` persisted in `4.2 s`. |
| `ORDER1886_GEO_POSITION_CHECK` / BDA ring | `CP-074` (`CL-E60`) | Diagnostic only — `574,000+` vertex positions verified finite; excluded from production. |
| `ORDER1886_CHROMA_DETECT` / `RT_STAGE_DUMP` / `GEO_PROBE` | `CP-054..CP-105` | Research diagnostics only — excluded from production. |
| `CLARITY-02` (facial rendering) | Separate branch | Deferred to Phase II — excluded from `v0.2.82`. |

## Preserved Independent Non-01B Findings

- **CL-E72 Indirect Command Stride Overlap (`CP-091`):** *The Order: 1886* packs `DrawIndexIndirect` structs consumed by `VS 0xad441fb1` at a `16 B` (`0x10`) stride, whereas `ClampIndexedIndirect` / `liverpool.cpp` treats them as `20 B` (`5` dwords), causing `orig[4]` (`firstInstance`) to read the next record's `indexCount` (`28/28` exact match). Verified **not** to cause `CLARITY-01B` (`CL-E73`). Preserved for future compatibility work; not modified in `v0.2.82`.
