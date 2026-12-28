# TSR-CP-001: architecture audit and feasibility of native temporal super resolution

2026-12-28. Baseline: tag `v0.2.86`, commit `4178fc9b`, branch `research/tsr-v0286`. Documentation only: no
runtime, launcher or packaging file changed.

Marks: **[C]** read in the source, **[M]** measured for this checkpoint, **[D]** vendor documentation,
**[E]** estimate, **[H]** hypothesis still to test.

## 1. Verdict

**CONDITIONAL GO for one prototype, default OFF, at 4K output only.**

- DLSS and FSR run today at 1:1. They replace the game's anti-aliasing and save no scene rendering. **[C]**
- Real super resolution is feasible with a small change, because the frame has a narrow place to cut it:
  three full-screen draws and the HUD after the last HDR image. **[C]** It is small, not trivial: section 6 lists seven pieces.
- It pays only where the GPU is the limit. On the test laptop, 1280, 1920 and 2560 wide all run at about
  50 FPS; only 3840 is GPU-limited, at 37 FPS. **[M]**
- The condition is camera jitter. The game has none, and without it the providers have no new sub-pixel detail
  to rebuild. The hook left in the rasterizer is dead code and does not fit this game as written. Gate 1 (section 8)
  tests jitter at 1:1 before any scaling code is written.

Symbols: **R** scene size the game renders, **T** size the provider outputs, **B** the game's display buffer,
**W** the window. Genuine super resolution needs R < T, with nothing between T and the window shrinking back to R. **On a 1920x1080 window a 3840 output is shrunk to 1920**, so it
is supersampling there; the full benefit needs `output_res=3840x2160` and a 4K display.

## 2. Verified current architecture

| Question | Answer |
| --- | --- |
| Internal size (R) | The launcher patches a prepared copy of the executable at launch (`scripts/order1886_resolution.py`): width 1280 to 4640, multiples of 16. Scene is 2.4:1 (1920x800), or 16:9 with that option. **Changing it needs a relaunch.** B shrinks or grows with it. **[C]** |
| Output size (W) | `output_res` only sizes the presenter's frame. FSR 1 or linear scaling stretches B, HUD included, to it. **[C]** |
| Where providers run | `vk_order_resolve.cpp`, right after the game's temporal resolve (cs `92311aca`). The result is copied over the game's own R-sized output. **[C]** |
| Do they cut scene work? | **No.** The context is created with `max_render = output`; sizes that differ are rejected. The game's resolve still runs as well. **[C]** |
| Old scaling code | `SceneTargets`, `TemporalUpscaler`, `CameraMotion` and `ObjectMotion` are inert stubs (`order1886_render_baseline.h`). Their call sites in the rasterizer and presenter remain. **[C]** |
| Launcher | "Upscaler quality" exists but only Native can be chosen. `jitter` is forced off in `ps4_settings.cpp`. **[C]** |

Frame order, from `docs/order1886-frame-map.md` and the HDR design notes:

```
G-buffer, depth, light lists, SSAO -> shadows -> MSAA lighting -> TEMPORAL RESOLVE (#75, providers today)
 -> motion blur -> depth of field -> luminance -> bloom
 -> TONEMAP ps 4403da37 -> FXAA ps 2b1826e7 -> LETTERBOX ps a41511a2 -> HUD -> presenter
    ^ proposed cut: everything left of it stays at R, everything right of it runs at T
```

## 3. Provider inputs

| Input | State today | Needed for R < T |
| --- | --- | --- |
| Scene color | Real. Linear HDR RGBA16F; the prep pass resolves the MSAA samples with luma weights | Same data, from the image the tonemap reads |
| Depth | Real. MSAA sample 0 only | Usable; edges of hair and foliage are a risk |
| Motion vectors | Real, per object. Decoded to pixels, current to previous, which is what both SDKs expect **[C][D]** | Usable. Saturates beyond 16 px per frame |
| **Camera jitter** | **Missing; zero is reported** | **Required.** Both SDKs specify a sequence of 8 x (T/R)^2 phases **[D]** |
| Exposure | Exists (1x1 R32F) but is not passed; both providers use auto exposure | Optional. DLSS prefers the real value for presets J and K **[D]** |
| History reset | First frame, resize, or a gap over 250 ms | **Camera cuts are missing** |
| Capture point | Velocity and depth are read at #75 | **Prepare inputs at #75, dispatch later.** The game reuses GPU memory between passes, so velocity may be overwritten before the tonemap **[H]** |
| Reactive / T&C masks | Missing | Optional in FSR. NVIDIA says not to use its equivalent with current models **[D]** |
| Near, far, FOV | Placeholders (0.1, 1000, 0.7) | Find the real values, or show they do not matter |
| Mip bias | Zero; the sampler hook exists | log2(R/T) - 1, for example -2.0 at Performance **[D]** |
| MSAA | 2x on this host | Resolved before the provider. On AMD's Windows driver the runtime itself chooses 1x, because that driver misreads MSAA depth (`ps4_msaa_default.h`); then **the hook never recognises the scene** **[C]** |

SDKs: DLSS 310.9.16 with preset K (the guide read is 310.6.0), FSR 3.1.4 from FidelityFX SDK 1.1.4, and FSR 4 v07.
All three modules already accept render < output. **[C]** NVIDIA's defaults differ by mode: K for DLAA, Quality and
Balanced, M for Performance, L for Ultra Performance; the bridge always uses K. **[C][D]** Linux has no DLSS bridge.

## 4. Where the frame can be cut

The three shaders after the last HDR image were decompiled from an existing cache:

| Draw | How it reads its input | At T |
| --- | --- | --- |
| Tonemap `4403da37` | Scene, bloom and lens by normalised UV; depth by pixel position | Works with a T-sized scene; depth needs the position correction and stays R-sized. Film grain cells become T/R pixels wide |
| FXAA `2b1826e7` | Color by normalised UV | **Does not work as is:** its edge step is a texel size from the game's constant buffer, still R-sized |
| Letterbox `a41511a2` | Pixel position and size constants | Works with the position correction |

**FXAA:** the smallest answer is to leave it out at T, since the provider already anti-aliases, and let the letterbox read
the T tonemap. Whether the two images use the same color encoding must be checked. **[H]** The alternative is a patched constant buffer.

**The position correction already exists.** Every pixel shader that reads its x or y position multiplies it by `1920 / scene_size.x` and
`1080 / scene_size.y` (push constant, currently 0, meaning "no change"). Passing `1920 * T/R` and `1080 * T/R` maps
T pixels back to R positions, with no shader recompilation. **[C]** Untested at runtime. **[H]** The value is a whole number, so
it is exact for 1920 to 3840 but rounded for sizes such as 2256. The rasterizer also resets it on each pass, so it must be set after that.

Options compared:

| Cut | Placement | Work to change | Verdict |
| --- | --- | --- | --- |
| At the resolve (#75) | Best by both guides | About 50 later passes, several of them compute, must run at T | Later refinement |
| **Before the tonemap** | HDR, before tonemapping as NVIDIA requires. AMD would put blur, depth of field and bloom after it **[D]** | Tonemap, letterbox, the HUD, the display buffer; FXAA left out at T | **Recommended** |
| After FXAA | 8-bit image | Slightly less | Rejected: loses HDR input |
| Guest at T, host renders the scene smaller | n/a | Proxies for every MSAA and compute pass | Rejected: the donor's version slowed down copying proxies back |

Cost of the recommended cut: motion blur, depth of field and bloom work at R on a jittered image. Shimmer in blurred
areas and bloom is the main quality risk. **[H]**

## 5. Performance opportunity

Automated Puppet Queen scene, standing still, RTX 5050 Laptop, i5-13450HX, mains power, uncapped. One run per cell of
25 s; 11 of 11 runs exited cleanly. Runtime `c9372957`, built from `c7da7174`, whose `gpu` and `src` trees are identical to v0.2.86 (same git tree IDs). GPU work is the built-in pass timer without idle time. The GPU changes its clock with load, so
"adjusted work" is ms x average clock (million cycles). It is an approximation.

| Render width | Plain FPS | GPU busy | GPU clock | GPU work | Adjusted work | Limited by |
| --- | --- | --- | --- | --- | --- | --- |
| 1280 | 50.8 | 51% | 1714 MHz | 11.3 ms | 22.6 | CPU |
| 1920 | 50.4 | 62% | 1999 MHz | 13.5 ms | 27.6 | CPU |
| 2560 | 50.7 | 82% | 2479 MHz | 16.3 ms | 40.1 | CPU |
| 3840 | **36.9** | 97% | 2736 MHz | 27.1 ms | 74.0 | **GPU** |

(Clock and busy are from the plain runs; work and its clock from the profiled runs.)

At 1920 the providers cost about 1.3 ms (DLSS) and 1.1 ms (FSR 3.1) including the prep pass and copy. **[M]**

Expected result per mode **[E]**. The clock is the main uncertainty, so each saving is a range:

- **Low end:** milliseconds as measured, with no credit for the lower clock.
- **High end:** clock-adjusted work, which assumes everything scales with the core clock. Memory-bound work does not: a
  fixed 512x512 shadow pass took 0.205 ms at 2046 MHz and 0.242 ms at 2734 MHz.

Both add the DLSS cost scaled with output pixels and an allowance for the draws at T.

| Output | Mode | R | GPU work saved | FPS on this laptop (now 37 at 3840) |
| --- | --- | --- | --- | --- |
| 3840 | Quality 1.5x | 2560 | 12% to 24% | about 42 to 48 |
| 3840 | Balanced 1.7x | 2256 | 17% to 32% | about 45 to 50 |
| 3840 | Performance 2x | 1920 | **22% to 40%** | about 47 to 50 |
| 3840 | Ultra Performance 3x | 1280 | 31% to 47% | about 50 (CPU limit) |
| 2560 | Quality 1.5x | 1712 | up to about 17% | **No gain** (CPU limit) |
| 1920 | Quality 1.5x | 1280 | about 0% | **No gain** |

One run per size: profiled and plain FPS at the same size differed by up to 9%, so "about 50" is no finer than that.

- **1080p gains nothing here.** The provider costs about what the smaller scene saves.
- **2560 may save power and heat, not add FPS**, on this laptop. A weaker GPU could gain; that is untested.
- R cannot go below 1280, so 1920 supports Quality only, and 2560 stops at Performance.
- The laptop's window was 1920x1080. A 3840 output is useful with a 4K display or supersampling.

What scales with R: G-buffer, depth, lighting, resolve, half-size particles, depth of field, bloom. What does not:
shadow maps (512 and 1024), luminance, and most CPU work. The game also uploads and downloads one scene-sized HDR image
each frame (0.36 ms at 1920, 1.41 ms at 3840), which shrinks with R as well. **[M]**

## 6. Proposed architecture

**Answer to A, B or C:** all three in part, each kept small.

- **A, extend the providers:** pass separate render and output sizes; fix error handling.
- **B, resolution management:** only at the cut. The scene side already works through the executable patch.
- **C, temporal integration:** jitter, history reset, mip bias, and removing the game's own temporal resolve.

One **resolution controller**, shared by every provider:

1. **Launcher:** from output size and mode, compute R (width rounded to 16, at least 1280) and prepare that image, as
   the Render resolution option does today. Modes that would need less than 1280 are not offered. A change needs a relaunch.
2. **Runtime:** read R from the real scene image and T from the requested output. Give out the x and y ratios, jitter
   phase, mip bias, position correction and reset. Nothing else computes a ratio.
3. **Provider interface:** the existing one; no second rendering path for DLSS or FSR.

Frame flow when it is on:

1. Apply one jitter offset per frame through the viewport hook. Its conditions must be rewritten: it matches one depth image,
   so half-size passes are missed; it skips small direct draws; and the scene depth is only learned at the first lighting draw,
   after the G-buffer, so the previous frame's must be used. Shadow and full-screen passes stay unjittered.
2. At #75 use the existing sample resolve without history (`order_clean_resolve.comp`), so the game's history does not
   average the jitter away. Today it is switched off whenever a provider is on, and during frame captures; both must change.
3. Also at #75, prepare and keep the depth and motion inputs. At the tonemap, run the provider R -> T on the image the
   tonemap is about to read.
4. Let the game's three draws run at R unchanged, because two
   compute passes of the next frame read the FXAA result. Repeat the tonemap and letterbox at T into host images.
5. Draw the HUD at T and present the T image through the existing `DisplayOverride` hook.

**Fallback:** with the feature off, no path changes. If a provider fails while it is on, present the game's own B with FSR 1.

## 7. Risks

| Risk | Handling |
| --- | --- |
| Jitter makes equal-depth redraws disagree, causing flicker (issue #27) | Same offset for the whole frame; gate 1 |
| The next frame reads an R image that is now jittered and has no temporal resolve | Compare those two passes' output in gate 1; if it matters, feed them a downscaled T image |
| Drivers may ignore fractions of a pixel in the viewport | Check `viewportSubPixelBits` (not read anywhere today); refuse the mode if it is too low |
| Shaders rebuild position from pixel coordinates without knowing the jitter | Error is at most half a pixel; compare SSAO and light edges in gate 1 |
| Shimmer in bloom and depth of field | Gate 2; if it fails, move the cut to #75 |
| HUD draws have their own scale and scissor, and some HUD masks are drawn off-screen at scene size | Prototype the HUD last; test menus, subtitles and prompts; those masks may stay softer |
| HDR gain and compose assume one size | HDR forced off with the mode in the prototype |
| F7, F8 and F10 capture B; the override path skips that dump | Must capture T before qualification |
| Ghosting on particles, glass, fast turns (motion saturates) and camera cuts | Cut detection; masks only if evidence asks |
| A provider error after commands were recorded | Drop those commands; today they are submitted |
| AMD Windows (MSAA collapsed to 1x) | Recognise a 1x scene, or report the mode as unavailable |
| Linux | FSR only; unqualified until the AMD PC is available |
| Different R means different prepared images | Existing launcher mechanism; about 70 MB each |

NTS, NFP, the mutex fix, Shader Look-Ahead, Native Mouse, CLARITY fixes, F1 and saves are not on any changed path. The
prototype must show that with the feature off the recorded passes are the same as v0.2.86.

## 8. First prototype (TSR-CP-002) and acceptance

Scope: Windows, FSR 3.1 and DLSS, 3840 output, Performance (R = 1920). One environment switch, OFF by default. No launcher
or F1 control, frame generation, HDR or 16:9. Tests set `output_res=3840x2160`; images are judged from dumps of T, because
shots of a 1920x1080 window cannot show the difference.

**Gate 1, jitter at 1:1.** Stop if any fails.
- Still scene: the provider converges, with no shaking, and thin edges improve over v0.2.86 DLAA in matched shots.
- Reversing the jitter sign makes it clearly worse, which proves the sign.
- No new flicker, black pixels or depth mismatch; Vulkan validation reports 0 errors.

**Gate 2, R 1920 -> T 3840.** Pass only if all hold.
- A capture proves R-sized scene passes, a T-sized provider output, and no R-sized image between it and the window.
- In the GPU-limited scene, FPS is at least 15% above native 3840 in repeated alternating runs. This is the main test.
- GPU work falls by at least 15% in plain milliseconds and 25% adjusted for clock. Both are reported.
- Matched shots (still, camera turn, character, particles, menu, subtitles) beat 1920 with FSR 1 and show no fault
  that native 3840 lacks.
- HUD is drawn at T.
- Switch off: same passes as v0.2.86 and unchanged tests. F1, F7 to F10 and saves work.

**NO-GO** if gate 1 cannot be made stable, or if gate 2 misses either performance bar. A pass covers Performance mode only;
Quality saves less and needs its own measurement.

## 9. What was not checked

- Jitter, the position correction, leaving FXAA out and the HUD at T have not been run.
- "The game has no jitter" rests on earlier shader analysis and the code, not on a new capture.
- One still scene, one laptop, one run per size. No fast motion, combat, AMD, Linux, or physical 4K display.
- The DLSS 310.9 guide was not available; 310.6 was used. The Khronos page confirmed what `viewportSubPixelBits` means,
  but not its minimum.
- The earlier TSR notes (`C:\Projects\order1886-tsr`, untouched) were used as leads only. They concluded "no-go for
  scaled gameplay today". That is still true of v0.2.86 as shipped; the cut before the tonemap is new here.

Independent AI review: one round. It accepted the cut and found four gaps in the first draft of the plan (FXAA's texel size, the
clean resolve being disabled with a provider, the jitter hook's conditions, and the window size), plus an over-optimistic saving.
All are corrected above; the corrected text was not reviewed again.

Evidence: `C:\Projects\order1886-tsr-evidence` (`tsr_cp001_gpu.py`, `cp001_report.py`, `cp001-summary.json`, `cp001-runs`).
Sources: [DLSS guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS_Programming_Guide_Release.pdf),
[FSR 3.1.4 upscaler](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v1.1.4/docs/techniques/super-resolution-upscaler.md),
[Vulkan limits](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceLimits.html).
