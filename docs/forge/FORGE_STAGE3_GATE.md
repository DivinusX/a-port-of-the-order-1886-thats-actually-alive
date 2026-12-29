# FORGE stage 3 gate: is one cost still worth 3%?

2026-12-28. Measurement only, no game code changed. Program: owner kit B, `v0.2.86-tsr-preview.7` (`4e0ccf3ef146c15b`). Street, DLSS Ultra Performance to
3840, Native Thread Sync on, two 45 s samples of both threads (12,835 and 12,951 per thread). Sampled runs 56.3 and 57.2 FPS, 57.8 without the sampler.

## Verdict: CONDITIONAL GO

One candidate, `AmdGpu::SearchBinaryInfo` (`regs_shader.h:224`), is expected to save **about 3.3% of frame time, range 2.5% to 4.2%**. It can miss the bar.

| Thread A cost, with callees | Plain build (CP-001) | This build, two samples |
|---|---|---|
| SearchBinaryInfo | 11.4% | 14.3%, 14.2% |
| - of which its word-by-word loop | | about 13.5% |
| Shader variant keys (StageSpecialization) | 13.3% | 10.6%, 10.8% |
| Constant copies (CollectRingBindings) | 21.7% | 21.1%, 21.2% |
| Waiting | 13.1% | 11.8%, 11.2% |

- For most draws the search does not hit its fast path: it walks the shader's code word by word until it finds the marker.
- **A faster loop is enough; the cache proposed in CP-001 is not needed.** Checking four words at a time is stateless and returns the same address, so
  it has no stale-entry risk. Standalone test (`scan_bench.cpp`): 3.4 to 4.4 times faster for 64 to 4,096 words, the same answer in 20,000 random cases.
- Estimate: 14.3% x (1 - 1/3.4) x 0.32 = 3.3%. The range uses the CP-001 delay share of 0.26 to 0.38, measured on an older program. If the search cost
  nothing at all, the gain would be about 4.6%.
- The test compares isolated loops. The game's own loop, built with the profile, may already be faster than the one in the test.
- `GraphicsPipelineKey::operator==` shows 12 to 13% here and 13.4% in the plain sample. **This is a profiler artefact**: the samples below it belong to other functions.
  The byte comparison itself is about 0.5%.
- Thread B (waiting 22%): no single new cost. Texture binding 31%, buffer binding 13%, descriptor binding 10%.

## If approved

1. Replace the loop only, keep the fast path, the 0x4000-word limit and the failure message. Blocks aligned to 16 bytes, so no read crosses into another page.
2. Test: same address as the old loop for random starts, lengths and near misses.
3. Rebuild with LTO and PGO, 8 alternating pairs in the street. Keep it only at 3% or more with the interval clear of 0.

If it misses, stage 3 ends: no other single cost here is both large and cheap to remove.
