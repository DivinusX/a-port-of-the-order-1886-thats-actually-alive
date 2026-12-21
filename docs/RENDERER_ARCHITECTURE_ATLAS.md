# Renderer Architecture Atlas

Verified rendering pipeline map of *The Order: 1886* (`CUSA00785`, v01.02) on Vulkan, established during **PROJECT CLARITY Phase I** (`CL-E57` through `CL-E81`). Guest render-target addresses below are representative identifiers from Chapter IV (*Basement & Lycan Encounters*) and are **not** assumed invariant across chapters or allocations.

## Frame Pass Order (High Level)

```text
[Draws 0..31]      Shadow maps / mipmaps / probes / LUTs
[Draws 32..700]    Early geometry / G-buffer / Z-prepass (RT ~0x104bc98000, VS 0x1077f760)
[Draws 701..1080]  Secondary geometry pass (RT ~0x1057340000, VS 0xf8ac0d69 / VS 0x9c12d52b)
[Draws 1081..1551] Main HDR lighting pass (RT ~0x1055100000, 2x MSAA HDR color)
[Draws 1553..1615] Half-resolution HDR pass (RT ~0x1050160000, 960x540, 1x RGBA16F)
                   ├── Initial 3-4 draws:
                   │   ├── VS 0xe5979e2b / FS 0x9e98cf77
                   │   ├── VS 0xbe371fd1 / FS 0xc9f22c76
                   │   └── VS 0x5c48f680 / FS 0xdb6852e5   <-- CLARITY-01B origin (20/20)
                   ├── VS 0x170474b8 / FS 0xfd7df5bc (~13 draws)
                   └── VS 0x8c8a4817 / FS 0xa6e55bd3 (~30 draws)
[Draws 1616..1849] Pass 3 — Final HDR composition (RT ~0x1055100000)
                   ├── 3A (146 draws): entry VS 0xfd7e121b / FS 0x51426c44
                   ├── 3B (36 draws):  entry VS 0xca23f108 / FS 0xbf34f95d, 0x6f514a79
                   └── 3C (37 draws):
                       ├── Particle indirect draws: VS 0xad441fb1 / FS 0xdf91b0d2, 0x96b4876f
                       ├── Direct draws: VS 0x8c8a4817 / FS 0xa6e55bd3
                       └── Final draw: VS 0x0ece32eb / FS 0x7b95d387
                           (bilateral depth-aware upsample of fs_img2 = RT 0x1050160000)
[Compute Resolve]  CS 0x92311aca -> pre-resolve output RT ~0x1049c00000
```

## Key Verified Shader & Resource Facts

- **`VS 0x1077f760` (`CLARITY-01A`):** Early geometry / Z-prepass vertex shader; waterfall loop fixed by per-invocation lowering (`-vs1077pi`).
- **`VS 0x5c48f680` / `FS 0xdb6852e5` (`CLARITY-01B`):** Half-resolution HDR (`960×540` 1× `RGBA16F`) producer; contains three GCN waterfall loops reading `48 B` structs from `ssbo_4`. Fixed by per-invocation lowering (`-vs5c48pi`).
- **`VS 0x0ece32eb` / `FS 0x7b95d387`:** Clean half-res → full-res bilateral depth-aware upsample consuming `fs_img2` (`RT 0x1050160000`). Not defective; it faithfully projected `CLARITY-01B` corruption from half-res onto the full-res HDR target.
- **`CS 0x92311aca`:** Temporal resolve compute shader writing `RT 0x1049c00000`. Not defective; corruption was already present in its 2× MSAA HDR input.
- **`VS 0xad441fb1`:** 32-particle-page, `100 B`-stride indirect particle shader (`index_limit=54`, `max_count=1`, `has_count_buffer=0`, `ClampIndexedIndirect` verified `0/749` mismatches).
- **`VS 0x9c12d52b`:** Attribute-less vertex shader reading `%gl_VertexIndex` + `%srt_flatbuf` (`0` subgroup ops, `2` loops).

## Evidence Anchor

All causal proofs for this atlas are preserved in recovery checkpoints `CLARITY-CP-050` through `CLARITY-CP-107` and evidence directories `cl-e52` through `cl-e81` outside Git.
