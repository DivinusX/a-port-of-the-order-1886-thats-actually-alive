# TSR-CP-004: why Ultra Performance is no faster, and what upstream has

2026-12-28. RTX 5050 Laptop, i5-13450HX (16 threads), mains power. Investigation only: no source file changed.

## Answer

**The game is limited by the CPU, not by the render size.** Super resolution works and does cut GPU work, but from about
Balanced downwards the CPU cannot prepare frames faster than about 46-50 FPS in the test street, so the GPU just waits longer.
Native 1920 already runs at that same limit, which is why changing modes from there shows nothing.

## Measurements

Same street spot, gameplay, standing still, 3840-wide output, limit 120, thread sync and frame pacing off. FPS: run 1 / run 2 (run 2 had the
GPU timer on). About 6 s per mode, after the switch. GPU work: last 5 s window of each mode in run 2.

| Mode | Scene size | FPS | GPU work per frame |
|---|---|---|---|
| Native 3840 | 3840x1600 | 36.6 / 35.9 | 27.6 ms |
| DLAA | 3840x1600 | 32.2 / 31.6 | 31.8 ms |
| DLSS Quality | 2560x1067 | 43.6 / 43.3 | 23.2 ms |
| DLSS Balanced | 2256x940 | 48.6 / 47.0 | 20.1 ms |
| DLSS Performance | 1920x800 | 49.3 / 47.8 | 18.4 ms |
| DLSS Ultra Performance | 1280x533 | 49.8 / 47.6 | 15.3 ms |
| FSR Native AA | 3840x1600 | 31.1 / 30.9 | 32.6 ms |
| FSR Quality | 2560x1067 | 45.2 / 45.0 | 21.7 ms |
| FSR Balanced | 2256x940 | 45.4 / 47.2 | 19.3 ms |
| FSR Performance | 1920x800 | 46.3 / 48.3 | 16.0 ms |
| FSR Ultra Performance | 1280x533 | 46.0 / 48.3 | 14.1 ms |

- Sizes come from the provider's log line and from the render passes the GPU timer saw, so the scene really is drawn smaller.
- Between DLSS Performance and Ultra Performance the GPU saves 3.1 ms and its idle time grows by 3.0 ms. FPS does not move.
- Some idle figures for the other modes include the switch itself and are not quoted. Differences of 1-3 FPS are noise.

**Regression check**, 30 s each, 1920 native, order official-new-new-official: v0.2.86 48.4 and 49.2 FPS; candidate with TSR
off 49.8 and 49.5. No regression.

**Owner sessions.** Two candidate sessions (09:46 and 09:49). DLSS ran at 1280x533, 1920x800, 2256x940 and 2560x1067, each
rebuilt to about 3840x1600. FSR was not used. **Native thread sync and native frame pacing were both off.** The kit does not
record frame times, so FPS per mode is not known for those sessions.

## Where the CPU time goes

- One thread decodes the game's GPU commands (stage A), another prepares draws (stage B). Each is needed in turn, and the
  whole scene is one submission. The CP-021 timeline, in the same scene, gave a 19.7 ms frame: 15.5 ms work in stage A
  (including polling), 15.1 ms in stage B, 3.3 ms of A waiting for B, GPU idle 7.2 ms.
- Total CPU use is only about 20% of 16 threads. More cores do not help; these two threads do.
- With detailed timers on (which slow the game to 31 FPS and inflate stage B), at Ultra Performance: stage B busy 95%; A waiting for B
  about 50% of the time, of which 40-43 points at graphics label waits and 7-10 points at compute packets.
- Not the cause: submission (0.2 ms), or upscaler overhead (GPU work falls overall in every reduced mode).

**Native thread sync** at Ultra Performance: off 44.3 and 49.3 FPS, on 50.0 and 50.0. The first pair differs by 13%, the
second by 1.4%, so this run cannot size the gain. The larger CP-022 campaign did: frame time -5.2% +- 1.0 on 16 threads.

## Upstream audit

Read-only, code not executed. Both repositories are GPL-2.0, the same licence and shadPS4/BBPort lineage as ours. Igor's work is already
credited in `README.md` and `notices/ATTRIBUTION.txt`.

| | Igor Augusto (TOport) | Julio Cacko |
|---|---|---|
| Head read | `45d12a7995bb`, 2026-12-02, v0.2.0 | `37482884cf72`, 2026-11-07 |
| Relation | shared ancestor, several fixes ported before | the 25 newest commits of `main` are all in our history |
| Reduced scene | smaller proxy images, copied to and from full-size ones | none; native-size DLSS/FSR in place of the resolve |
| Providers | DLSS, FSR 4 | DLSS, FSR 3.1 |
| Motion, depth, exposure | same decoding; our prep shader is ported from it | same origin |
| Camera jitter | none (0) | none (0) |
| History reset | after a gap over 250 ms | not compared |
| Output above 1080p | finished frame, HUD included, upscaled again | not compared |
| Mode change | chosen at start | not compared |

Ours adds jitter, texture LOD bias, camera-cut reset, tonemap and HUD at output size, and live switching. Nothing in either
super resolution is worth taking. FSR 4 is present in ours but does not start on this PC.

**Reported speed.** Igor's 120 FPS captures are from an RTX 5090 with a Ryzen 9 9950X3D. His RTX 2060 / i5-10400F figures are
about 40-45 FPS at Quality and up to about 80 at Performance, at 1080p. Other hardware, other scenes: they do not show that his
renderer is faster than ours. His build was not run here.

**What he has and we do not: the compute and command pipes.** On by default through `fast_loading`, parts `ade`.
Compute packets and readback commands no longer make stage A wait for stage B each time.

| Commit (2026-10-14) | Change |
|---|---|
| `ed9f27d5c35e0b5acfbe62c718188f02b0cea77f` | compute queues in the pipe |
| `5351b7b5cd7d3d9cdbb81d338f1b9cc6796bba24` | labels written when reached; deferring them hung loading |
| `8a6309c9277e07fc8027078441a64d44167031db` | graphics waits yield to compute queues first |
| `7400e7881dccb806bbd9d07a27aa8c0a717a47ca` | readback commands in order |
| `323724f331ec2ac48a481596b00097fcc6c8419e` | small DMA fills count as known values |
| `0c5bc7c36cfbf186237cc548138ac148be55b10e` | a switch per part, to find lost scene content |

- About 230 added lines in total; our tree already has the ordered queue and pending labels they build on.
- We skipped them in October (`docs/verification/2026-10-21-toport-performance.md`): the profile then showed no time there. CP-021
  later measured 3.3 ms of waiting, which reopens the question.
- **Expected gain is modest.** 3.3 ms is a ceiling, and stage B's own work remains. His default still waits at compute
  label and data writes. The commits quote no speed figure.
- **Risk is real:** his own history mentions a loading hang and lost scene content.

Second, unmeasured difference: `7aad56ef1112f84f3aa026e44d00a1d0de4f41eb` skips a per-draw memory walk that ours still does
(`SynchronizeDmaBuffers`). It saved him about 1 s of CPU per 5 s in an alley. Whether it costs anything in our build is not
known: count it before porting.

Not to take: his plain yield loops (they burn a core, against `730899a2`; our thread sync does the job) and his reduced-scene proxies.

## Next step

1. No code: turn on **Native Thread Sync** (System > Advanced), and use Quality or Balanced. Lower modes cost image quality
   for no speed on this PC.
2. Next optimization: count the memory walk, then try the compute pipe behind an off-by-default switch, with attribution.
   Keep it only if frame time falls at least 3% with thread sync already on, and images, loading and long sessions are clean.
3. If neither reaches 3%, stage B's per-draw work is what is left, and the earlier NPO attempts at it were neutral.

## Limits

One PC, one street, standing still; short runs. Igor's build was not run. Compute-pipe gain is an estimate from waits, not a
measurement. No independent review of this report.

Evidence: `C:\Projects\order1886-tsr-evidence` (`cp004-owner`, `runs-n1`, `runs-m1/modes`, `runs-m2/modes`, `runs-st`,
`b.log`, `m.log`, `cp004_*.py`). Upstream copies: `C:\Projects\order1886-upstream-audit`.
