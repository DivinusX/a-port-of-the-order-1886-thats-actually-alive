# Ready-to-post response to kevnician — Issue #40

Thanks for keeping the affected 00:22:06 checkpoint and separating the first error from
MsgDialog opening. That ordering matters: the error starts **before** the dialog.

Could you first confirm whether the same checkpoint still stalls on
[v0.2.70](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.70)?
Please keep your original save backup untouched; do not delete caches or regenerate saves.

I confirmed that the empty prefix is emitted by the game's error-object reporter, not
by the shader logger. I also found and fixed an independent event-flag priority-ordering
bug in this runtime. A deterministic test fails on the public implementation and passes
with the correction. The upstream repeated-Set bug does not apply to our implementation.
**I have not established that the priority bug causes your loading hang.**

Locally, the public v0.2.70 build progressed from chapter selection's Elementary, My Dear
Perceval cutscene into Chapter II, created a checkpoint, and loaded that checkpoint after
a full restart. This was CUSA00785/RX 9070 XT, not your CUSA00076/RTX 5070 Ti save. It does
not invalidate your reproduction or prove the issue fixed.

A focused candidate and bounded diagnostic workflow are prepared locally on
`fix/issue-40-infinite-chapter-loading` (implementation checkpoint `b07aade8d0`). They are
not a new public release. The owner can provide the private source bundle/local build;
a compatible Linux build must be used rather than assuming a CachyOS binary works on every distro.

When that candidate is available to you:

1. Test **a copy** of the affected checkpoint, using a separate state directory. Keep
   30 FPS, asynchronous shaders on, anisotropy 1, FSR3/vsync, and Enhanced Replay off for
   the initial comparison. Keep the same settings/cache policy in both builds.
2. Try Continue. If useful, compare a separate copy of the earlier Ever Watchful checkpoint.
   Do not overwrite either original to obtain this comparison.
3. Record whether loading reaches actual playable gameplay, whether the spinner disappears
   naturally, and whether a subsequent checkpoint saves and reloads after another process restart.
   A smaller log or a working F1 menu alone is not a successful progression result.
4. If it still stalls, close normally after about 20–30 seconds of the established stall;
   there is no need to wait for another multi-gigabyte log. Send the small loading report
   described below, not your entire log or game files.

## Bounded diagnostic capture from the candidate source checkout

Use the real candidate `out/order1886-runtime`; the ordinary stable launcher does not pass
arbitrary shell diagnostic variables through. The existing graphics probe explicitly injects
`ORDER1886_DIAG_SAVE=1`. Before running, copy only the intended savedata into a **new** state
directory outside the game installation. Choose new paths for `--output-dir` and report output.
The original savedata directory must never be used as `--state-dir`.

```sh
python3 tools/order1886_graphics_probe.py \
  --game-dir /path/to/extracted-game \
  --runtime out/order1886-runtime \
  --state-dir "$HOME/order1886-issue40-copy" \
  --output-dir "$HOME/order1886-issue40-capture" \
  --timeout 180 --frame-rate 30 --upscaler fsr3 \
  --setting in_game_menu=1 --setting async_shaders=1 --setting anisotropy=1 \
  --setting replay_srt_fallback=0 --env ORDER1886_REPLAY_SRT_FALLBACK=0 \
  --env ORDER1886_DIAG_SAVE=1

python3 tools/order1886_loading_report.py \
  --run-dir "$HOME/order1886-issue40-capture" \
  --output "$HOME/order1886-issue40-report.json"
```

The 180-second probe limit is a safety stop, not a completion mechanism; it force-stops an
unfinished diagnostic process. Prefer normal window close after observing the stall, and
use copies because a forced stop can interrupt their writes. The report includes bounded
save/dialog results, error-prefix samples, thread/address/frame-pointer candidates and
suppressed-message totals. Frame-pointer candidates may be incomplete; no guest error
status is fabricated. Please inspect the report for personal paths before sharing it.

The exact empty two-line repetition is counted and aggregated; meaningful errors remain.
We will not auto-close MsgDialog, bypass guest error handling, force chapter progression,
or modify your save to conceal the failure.

No save transfer is needed for the initial check. If the diagnostic evidence still cannot
identify the failing operation, a voluntary **private** transfer of only the affected
checkpoint may help; never upload unrelated personal data, credentials or proprietary game files.
Issue #40 remains open pending evidence of genuine progression and successful Continue.
