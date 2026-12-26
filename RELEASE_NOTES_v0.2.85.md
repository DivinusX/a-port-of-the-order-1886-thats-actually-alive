# Release Notes — `v0.2.85` (Release Candidate)

## Feature: Native Shader Look-Ahead

`v0.2.85` integrates **Native Shader Look-Ahead** (Level 2, enabled by default) to reduce first-visit scene-load stalls caused by synchronous pixel-shader translation.

- **How it works:** Submitted graphics command buffers are scanned on the submitting thread for unseen pixel shaders. Up to **4 bounded background worker threads** (512 queued, 512 prepared, 64 MiB cap) translate pixel shaders ahead of their draw into finished Vulkan shader modules.
- **Exact equivalence & safety:** A prepared shader is used only when bytecode, registers, every flattened descriptor-table word, and image-mapping answers match the draw identically. Any mismatch or speculative failure falls back cleanly to the standard synchronous path with no cache poisoning or termination.
- **Balanced compile-wait budget:** Returns `1/4` (`0.25`) of saved translation time to `CompileWaitBudget`, matching the engine's normal `(now - last) / 4` refill rate instead of overshooting at `1/2`.
- **Instant rollback:** Set `ORDER1886_SHADER_LOOKAHEAD=0` to disable look-ahead and return immediately to exact `v0.2.84` synchronous-analysis behavior with zero cache invalidation.
- **Shader-cache compatibility:** 100% compatible with `v0.2.84` shader caches (verified byte-for-byte identical across `2,791/2,791` cached and `10,253/10,253` packed pixel shaders).

## Controlled Benchmark Improvements (`SMOOTH-06D`, `C1–C7 PASS`)

| Metric | `v0.2.84`-equivalent (`OFF-B1`) | `v0.2.85` (`L2`, `0.25`) | Change |
|---|---:|---:|---:|
| **Initial scene freeze (frame 1)** | `1,951 ms` | `981.5 ms` | **`-49.7%`** |
| **Time lost in hitches (60 s)** | `1,291 ms` | `871 ms` | **`-32.5%`** |
| **Cumulative missing-object duration (60 s)** | `305.4 s` | `106.1 s` | **`-65.3%`** |
| **P99.9 frametime (60 s)** | `131.7 ms` | `92.6 ms` | **`-29.7%`** |

### Disclosures & Scope of Measurements
- **Tested scene:** *The Puppet Queen* (initial load + 60 s hands-off window), `n = 2` runs per arm on **prepared (warm) NVIDIA driver pipeline cache**.
- **Tested hardware:** Windows 11, NVIDIA GeForce RTX 5050 Laptop GPU (driver `621.47`), 144 Hz display, mains power.
- **Engine-side metrics:** Reported frame times and percentiles are engine-side intervals (display/scanout CSV was unavailable during those captures).
- **Multi-chapter soak (`SMOOTH-06E`):** 19.8 min unrestricted play (`69,548` frames, `1,357–1,397` unique programs / `1,000+` outside *The Puppet Queen*): `2,330` pixel shaders finished ahead, `0` late, `0` failed, `0` refused, `0` F3 owner-reported stutters, `0` crashes/errors, `0` unfinished cache files.
- **Not claimed:** This release does **not** claim universal performance gains across all scenes/hardware, complete elimination of all stutters (vertex shaders and Vulkan pipeline builds remain on their existing paths), or native screen-level frame-pacing improvements.

## Known Limitations
- Pre-existing `v0.2.84` boot crash (`632e6b636f6c`, exit code 3) is unchanged.
- A hung shader translator can still block shutdown.
- A translator reading invalid memory can still crash (0 observed in `37,092` random-table runs).
- Linux (`RX 9070 XT`) physical build and validation are required before final public release.
- See `THIRD_PARTY_NOTICES.md` for required FFmpeg / x264 / x265 licensing and attribution actions prior to public binary distribution.

## Preserved Behavior
Both CLARITY phases (`VS 0x1077f760`, `VS 0x5c48f680`), Native Mouse, F1 menu, existing hotkeys, cinematics, audio, QTEs, Vulkan synchronization, and player save data remain preserved. Native Cache Scheduling, SMOOTH-05B, Native Frame Pacing, and speculative pipeline preparation are **not** included.
