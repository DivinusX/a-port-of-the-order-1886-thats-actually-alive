# Issue #91: native Windows replay validation before policy B

Policy A (v0.2.68 preparation) keeps SRT-fallback replay opt-in. Policy B remains available on
`fix/issue-91-rendering-performance`; do not abandon or silently promote it.

## Machines

Run independently on an AMD RDNA 2 Windows machine (preferably the reporter's RX 6600) and an
NVIDIA Windows machine. Record the GPU, VRAM, Windows build, driver version, executable and GPU
library SHA256, clean source revision and all effective settings. Pascal is not fully supported;
record it separately rather than treating one newer NVIDIA GPU as Pascal validation.

Never reuse another GPU/driver's cache as a compatibility assumption. Never delete the player's
cache, saves or settings. Use a copied save, isolated state directory, and a fresh cache folder;
retain every run directory. Do not enable breadcrumbs, validation, RADV-style submission waits,
or other timing diagnostics for the primary comparison.

## One compatible warm seed, two replay policies

1. Build/package the chosen commit for native Windows. Keep the same runtime, driver and game
   build for the comparison. Use the existing graphics probe from the matching checkout:

   ```powershell
   python tools/order1886_graphics_probe.py --game-dir C:\Games\OrderDump `
     --runtime C:\Issue91\bin\order1886-runtime.exe --state-dir C:\Issue91\state `
     --output-dir C:\Issue91\runs\cold-evidence --timeout 300 --frame-trace `
     --frame-rate 60 --env ORDER1886_REPLAY_SRT_FALLBACK=0
   ```

   Navigate to Chapter II "Evidence" and let it run for at least 200 s after confirmation.
   The resulting run's `gpu` directory is the seed. First-visit translations are expected.
2. Copy that seed for every subsequent run with `--cache-seed C:\Issue91\runs\cold-evidence\gpu`.
   Alternate `--env ORDER1886_REPLAY_SRT_FALLBACK=0` and `=1`, two runs per policy. Keep output
   directories unique. Do not reuse an output directory enriched by the preceding run.
3. Retain `native.log`, `run.json`, and `frame-trace.csv`, plus the timestamp of chapter-select
   confirmation. Count `TranslateProgram` lines using the established Issue #91 convention;
   report the exact `Pipeline warm-up: N of M pipelines` and refusal-policy lines.
4. Analyze `host_present` intervals in the same 0-190 s window after selection, excluding
   intervals whose endpoint is marked loading. Report p50/p95/p99, maximum, strict counts
   `>33.33 ms` and `>100 ms`. The old `over_33_3` metric means `>36.663 ms`, not `>33.33 ms`.
   Do not discard long scene-start intervals or substitute whole-session measurements.

The RX 9070 XT/RADV reference (0 translations/631 pipelines versus 338/325) is not an assertion
about the counts or performance on these machines. Report actual counts, refusals and errors.

## Bounded hang and visual checks

- Prologue "Desperate Measures": 10 replay-off and 10 replay-on fresh-process warm-cache starts,
  40 s after selection each, normal asynchronous submissions. Predetermine counts and retain all
  runs. A hang or crash is a failure to investigate, not a sample to exclude.
- Repeat representative Chapter IX "A Case of Arson" gameplay with FSR 4 requested and disabled;
  verify the log says whether FSR 4 actually started or fell back. Capture the rifle/Triangle
  pickup prompt, lycan Cross, subtitles, and Prologue Turning Point glyphs. A world-anchored
  pickup Triangle is not the reported persistent centre-screen Triangle defect.
- F1: use `--setting in_game_menu=1` for a probe session (the normal launcher enables the menu).
  Open/close in gameplay, Graphics and Mods tabs, FPS counter, input restoration, persist a
  harmless setting, restart, and confirm the launcher agrees. Also exit once with F1 open.
- Log GPU timeout/device-lost separately from guest faults. Exit 23 is not exit 3. On a new hang,
  retain the original log and OS event/driver-reset details; reproduce with the committed
  breadcrumbs diagnostic only as a separate diagnostic run if supported. Do not suppress it.

## Promotion gate

Attach measurements and screenshots, including unsuccessful runs and first-start fallbacks.
Zero observed hangs is evidence for the tested configuration, not universal reliability. Policy B
requires explicit owner acceptance after reviewing native Windows AMD and NVIDIA results.
Issue #91 remains open for the persistent Triangle, exit 3, RX 6600 performance, and campaign-wide
stutter outside these scenes. The existing reporter request stays in the evidence directory.
