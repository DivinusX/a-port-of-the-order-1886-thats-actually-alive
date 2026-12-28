# Native temporal super resolution: verification, 2026-12-28

Implementation: [docs/tsr/TSR_CP002_IMPLEMENTATION.md](../tsr/TSR_CP002_IMPLEMENTATION.md). One Windows laptop, RTX GPU, on mains power, 1920x1080
window, frame limit above the measured rates, automated input, one machine and driver. Raw data and images are local, in
`C:\Projects\order1886-tsr-evidence`.

## Speed, 4K output

Official = the v0.2.86 runtime. Order: official, candidate, candidate mirrored, official. Values are the runs in order.

| Mode (scene width) | Cutscene FPS | Cutscene 1% low | Street FPS | Street 1% low | Street GPU load |
| --- | --- | --- | --- | --- | --- |
| Official v0.2.86, 3840 | 41.3, 42.0 | 31.3, 32.3 | 37.0, 37.4 | 33.2, 33.1 | 97% |
| Candidate, feature off, 3840 | - | - | 37.3 | 33.4 | 97% |
| DLSS Quality (2560) | 49.2 | 33.8 | 43.2 | 33.4 | 94% |
| DLSS Performance (1920) | 59.2, 59.5 | 34.8, 35.8 | 44.4, 45.1 | 30.4, 32.6 | 79% |
| DLSS Ultra Performance (1280) | - | - | 45.1 | 33.5 | 67% |
| FSR Quality (2560) | - | - | 45.3 | 36.1 | 92% |
| FSR Performance (1920) | 65.2, 65.1 | 36.8, 37.2 | 44.6, 43.8 | 31.5, 29.2 | 71% |
| DLSS Native AA, 1920 output | - | - | 45.7 | 31.5 | 62% |
| Official v0.2.86, 1920 | 73.5 | 38.7 | 46.1 | 33.2 | 57% |

- Cutscene (GPU-limited): DLSS Performance +43%, FSR Performance +56%, DLSS Quality +18%.
- Street (CPU-limited once the scene is smaller): Performance modes about +20%. No mode passes the 46 FPS this
  scene reaches at 1920, because the CPU sets the pace there. Its 1% lows do not improve.
- Single runs (no comma) show direction only. The official 1920 street run is from the interrupted first campaign.
- VRAM: 3.85 GB official 3840; 3.2 Quality; 3.0 to 3.1 Performance; 2.9 Ultra Performance (street).

## The scene work really shrinks

GPU timestamps, same street, `ORDER1886_GPU_PROFILE=1`, single runs:

| | Official path 3840 | DLSS Performance | FSR Performance |
| --- | --- | --- | --- |
| Main scene pass | 3840x1600, 2.57 ms | 1920x800, 1.12 ms | 1920x800, 1.14 ms |
| Output-size draws added | - | 0.93 ms | 0.93 ms |
| All GPU work per frame, idle excluded | about 26.8 ms | 17.5 ms | 16.1 ms |

The GPU clock was lower in the scaled runs (2.38 and 2.27 against 2.73 GHz), so the real saving is larger than the times show.

## Temporal correctness

- **Jitter, 1:1.** With the correct sign the image does not follow the jitter: slope (pixels per pixel) DLSS -0.33 +/- 0.48
  and -0.13 +/- 0.51, FSR 0.05 +/- 0.39 and 0.06 +/- 0.20. With the sign reversed on purpose FSR follows it: 0.42 and 0.78.
  The correct sign is also the sharper one (gradient 1.856 against 1.740 DLSS, 1.818 against 1.703 FSR). The DLSS slope is loosely bounded.
- **Detail, 1920 to 4K, still street** (gradient): native 4K 3.399, DLSS 3.279, FSR 3.030; reversed sign 2.909 and 2.889.
- **Camera cut** in Chapter II, captured frame by frame: no ghost of the previous shot. The first frame is shown at the scene size.
- **Validation layer:** 0 errors with DLSS and with FSR, 1920 to 3840.
- Viewed: street standing and moving, cutscene, letterbox and subtitles. Known differences are listed in the implementation record.

## Packaged launcher, menu and hotkeys

- Played from the packaged launcher: official at 3840; DLSS Performance (1920x800 to 3840x1600), FSR Balanced (2256x940 to
  3840x1600), DLSS Quality at a 1920 output (1280x533 to 1920x800), and Off, which writes no `tsr` line. All closed normally.
- F1 opens, closes and shows the mode's render width; a changed setting was in `runtime.ini` after the session. F7, F8 and F10
  wrote their captures; F9 hides and shows the overlay.

## Stability

Two 15-minute runs of automated combat, 1920 to 3840: FSR 54,000 frames, DLSS 50,400 frames. Both closed normally, with no device
loss, and used 3.06 and 3.16 GB of VRAM on average. Ammunition, prompts, subtitles and damage effects were drawn. The player
dies repeatedly there: about 7 seconds of black before the reload, the same as in v0.2.86, recorded for comparison.
No longer run, and no owner play, yet.

## Tests

- Native checks 78 of 78. `blob-index-test` failed once and passed on the next run: a known intermittent failure in v0.2.86.
- Python: 833 run, 4 failures, all four also on unmodified v0.2.86.
- Independent AI review: no blocker, seven findings, all addressed. The fixes were not reviewed again.
