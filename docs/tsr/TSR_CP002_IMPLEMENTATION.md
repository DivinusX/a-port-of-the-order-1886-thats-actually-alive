# TSR-CP-002: native temporal super resolution, implementation

> Settings and relaunch rules below were replaced by [TSR-CP-003](TSR_CP003_LIVE_SWITCHING.md).

2026-12-28. Branch `research/tsr-v0286`, from tag `v0.2.86` (`4178fc9b`). Experimental, **off by default**.
Measurements and images: [docs/verification/2026-12-28-tsr-super-resolution.md](../verification/2026-12-28-tsr-super-resolution.md).
Design background: [TSR_CP001_ARCHITECTURE.md](TSR_CP001_ARCHITECTURE.md).

Symbols: **R** the size the game renders its scene at, **T** the size the provider outputs, **B** the game's display buffer.

## What a frame does with the feature on

1. **Jitter.** Every scene draw is shifted by a sub-pixel offset through the viewport: Halton (2,3), `8 * (T/R)^2`
   phases. The scene starts at the first draw that uses the scene's depth target. Shadow maps and other sizes, and
   full-screen passes, are not shifted; half-resolution particles get half the shift.
2. **Temporal resolve** (`cs 92311aca`). The provider's inputs are prepared here, as in v0.2.86. At R = T the provider
   runs here. At R < T the game continues with this frame's samples resolved without history.
3. **Tonemap** (`ps 4403da37`). At R < T the provider turns the HDR scene the tonemap reads into a T-sized image. The
   tonemap draw is then recorded a second time, at T, reading that image.
4. **FXAA** (`ps 2b1826e7`) is replaced by a copy at T: the provider has already removed the edges.
5. **HUD, subtitles, letterbox** are recorded a second time at T, with their own stencil masks.
6. **The presenter** shows the T-sized image.

The game's own R-sized draws all still run. They feed later frames and HDR, and they are what is shown in menus and
movies, on the first frame after a camera cut, and if the provider fails.

## Decisions and the evidence behind them

| Decision | Why |
| --- | --- |
| The jitter is subtracted from the motion vectors in `order_resolve_prep.comp` | The game's velocity shaders take the current position from `gl_FragCoord` and the previous one from an unjittered matrix, so the shift is inside every velocity. Before the fix the image followed the jitter by about one pixel per pixel. A velocity of exactly zero is the clear value and is left alone. |
| History is reset when a tonemap arrives without a temporal resolve before it | The game itself leaves the resolve out of the first frame after a camera cut. Its shader has no reset input. Captured on a real cut in Chapter II. |
| Draws are recorded again at T, instead of enlarging the game's targets | Three full-screen draws and the HUD follow the last HDR image. Everything else stays as it was. |
| The mode is chosen in the launcher and needs a relaunch | The render size is part of the prepared executable. |
| T-sized display image has one fixed format | Buffers that differ only in format would otherwise make a new image every frame, which once ran HDR out of device memory. |
| A mode is refused when the PC cannot run its provider | Otherwise the small scene would be shown stretched. DLSS needs an RTX GPU and Windows. FSR is refused on a Windows PC with only AMD graphics: the driver path does not give the providers the scene. |

## Modes

Launcher: Graphics, Image quality, **Super resolution (experimental)**, with FSR 3.1 or DLSS chosen under Upscaling.

| Mode | Ratio | 3840 output | 2560 output | 1920 output |
| --- | --- | --- | --- | --- |
| Off (default) | - | Render resolution setting, no jitter: v0.2.86 | same | same |
| Native AA / DLAA with jitter | 1.0 | Render resolution setting | same | same |
| Quality | 1.5 | 2560 | 1712 | 1280 |
| Balanced | 1.7 | 2256 | 1504 | 1280 |
| Performance | 2.0 | 1920 | 1280 | 1280 |
| Ultra Performance | 3.0 | 1280 | 1280 | 1280 |

1280 is the smallest width the game can be prepared for. FSR 4 is not offered: the provider did not start on the test
PC, so nothing about it is verified.

Settings: `upscale_preset` in the launcher's `settings.json`, `tsr=<output width>` in `runtime.ini` (absent when off).
Diagnostics, environment only: `ORDER1886_TSR`, `ORDER1886_TSR_NO_JITTER`, `ORDER1886_TSR_JITTER=-1|0` (what the provider
is told), `ORDER1886_TSR_LOD_BIAS`, `ORDER1886_FRAME_DUMP_COUNT`.

## Known limitations

- **Depth of field and motion blur run at R**, before the provider. Blurred backgrounds are softer than in native 4K, and
  the dotted pattern of the game's own motion blur is more visible on fast objects, most with FSR.
- **The first frame after a camera cut** is shown at R.
- **HUD drawn off-screen first, or with indirect draws,** keeps the game's size or would be missing at T. None was seen.
- **HDR output** computes its highlight boost at R. It was not tested: no HDR display.
- Camera near, far and field of view given to FSR are placeholders, as in v0.2.86.
- Not run on Linux or AMD. Not tested in the 16:9 mode.

## Rollback

Set Super resolution to Off. To remove the code, revert the commits after `v0.2.86` on this branch.
