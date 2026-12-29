# v0.2.87 release candidate: Windows qualification

2026-12-29, by an AI agent (Claude Code). Branch `research/forge2-renderer`. Nothing was pushed, tagged, merged or published.

**Verdict: the Windows candidate passes every automated gate. The release is not ready:** Linux and AMD must be qualified on real hardware
([handoff](../LINUX_RX9070XT_VALIDATION.md)) and the owner must play and approve it.

## Identity

| | |
|---|---|
| Package | `order1886-win-x86_64-v0.2.87-rc2.zip`, SHA-256 `df44e196bf198e50ac8128e3fb3a17e77db1504657b4f21d6f221cf89f9f05ec`, from `b7d3c519` |
| Runtime | SHA-256 `fd10fefcef79d5d5d94ab16a1a8dec225835563600dd5245fafee600be499f7f`, from `97ed8dfa`, clean tree |
| Build | clang 23.1.6, `x86_64-w64-windows-gnu`, ThinLTO, PGO used, 0.004% of the profile discarded |
| PGO profile | `gpu/profiles/windows/order1886-clang-23.1.6.proftext`, SHA-256 `50c569916d8c1b0e47fe598fbce4f8c3fa2f0b64537f75a95b3e0efb3692d7ee` |
| Training | chapters 0, 1 and 3, 13,150 frames, FORGE on, workers 0, upscaler off (0 dispatches). OTH and the street scene left out |

The commit after the runtime changes only the launcher, the Linux build files and tests, so the package carries the tested runtime byte for byte.
The package manifest names `b7d3c519`, `bin/runtime-build.json` names `97ed8dfa`.

## Performance: BENCH-CH06-S01-OTH

i5-13450HX, RTX 5050 Laptop, driver 621.47, mains power. 1920x1080 in and out, upscaler off with 0 dispatches, V-Sync off, thread sync on,
frame pacing off, workers 0, one Triangle press. Settings read back from each run's log. Runs of 60 s in mixed order.

`FPS_LIMIT=240`, not `0`: with 0 the runtime shows frames only on 480 Hz ticks, which rounds every frame time to 2.08 ms. The limit is
never reached. Earlier FORGE II reports used 0; their numbers are not comparable with these.

| Average of the runs | Candidate, FORGE on | Candidate, FORGE off | FR-CP-006 (`7598ad89`) |
|---|---:|---:|---:|
| Runs | 4 | 3 | 4 |
| Average FPS | 61.6 | 56.9 | 60.3 |
| Best 5 s, FPS | 62.5 | 57.7 | 61.1 |
| 1% low / 0.1% low, FPS | 50.7 / 47.2 | 46.6 / 41.9 | 50.2 / 47.2 |
| Mean frame time, ms | 16.23 | 17.58 | 16.59 |
| P50 / P95 / P99 / P99.9, ms | 16.11 / 17.83 / 19.10 / 20.56 | 17.43 / 19.18 / 20.61 / 22.17 | 16.49 / 18.07 / 19.31 / 20.61 |
| Frames over 16.67 ms | 24% | 89% | 40% |
| GPU load / clock / power / temp. | 78% / 2388 MHz / 47 W / 75 °C | 72% / 2217 MHz / 43 W / 73 °C | 76% / 2346 MHz / 46 W / 74 °C |
| CPU load / clock / package power | 39% / 3729 MHz / 54 W | 37% / 3757 MHz / 55 W | 38% / 3737 MHz / 54 W |
| Video memory / memory, MiB | 2274 / 3202 | 2279 / 3388 | 2275 / 3142 |

| Comparison | Frame time | |
|---|---:|---|
| FORGE on, same program | −7.7% ± 3.4 | proven |
| FORGE on, thread sync off (what a new player gets) | −9.3% ± 10.3 | 3 of 3 runs faster than all 3 without; interval not clear of 0. 57.3 against 51.9 FPS |
| Lock-free constant copies, switched inside a run | −3.15% ± 0.42 | proven |
| PGO, same source, 3 runs each | −8.0% | 17.94 to 16.50 ms |
| Candidate against FR-CP-006 | −2.2% ± 2.5 | **not proven** |
| Candidate against v0.2.86 | | **not measured** |

The same program varies by about 2% between launches, so differences of 1 to 3% need a switch inside one run.

**Upscalers** (one run of 25 s each, for function; the FPS are a guide only):

| Output | Mode (scene width) | FPS |
|---|---|---:|
| 1920x1080 | off / DLAA / DLSS Quality (1280) / DLSS Ultra Performance (1280) | 62.2 / 61.8 / 61.7 / 59.3 |
| 1920x1080 | FSR 3.1 native / FSR 3.1 Quality (1280) / FSR 4 native | 59.3 / 58.9 / 60.2 |
| 3840x2160 | DLSS Quality (2560) / Balanced (2256) / Performance (1920) / Ultra Performance (1280) | 44.9 / 49.6 / 54.1 / 58.9 |
| 3840x2160 | FSR 3.1 Performance (1920) / Ultra Performance (1280) | 57.3 / 60.6 |

`OrderTsrMath::RenderWidth` never goes below 1280, so at 1920 output every mode below native costs the same, and the processor is the limit.

## Gates

| Gate | Result |
|---|---|
| Native tests on the exact runtime | 82 of 82 |
| Python suite (`b7d3c519`) | 840 run, 32 skipped, 3 failures, all known from before: `test_keyboard_labels_follow_bindings`, `test_htile_buffer_materialization_tracks_cpu_access`, `test_every_referenced_path_exists` |
| 30-minute OTH session, uninterrupted | 110,717 frames, 61.5 FPS, longest frame 23.0 ms, 61.7 FPS in the first five minutes and 61.2 in the last, normal exit |
| Vulkan validation | 0 errors: plain OTH, and 16 live upscaler and size changes |
| 8 threads (affinity) | 54.9 FPS, thread sync refuses to start and says so, normal exit |
| Live switching in play | 18 changes between DLSS, FSR 3.1 and off, normal exit |
| Closing under load | 4 of 4 with DLSS at 4K output; 6 of 6 OTH runs at 4K closed normally, GPU load 82% to 98% |
| Process exit during play | old code: heap corruption and abort, 2 of 2. New code: 5 of 5 with the right code (test build with a trigger, not the packaged file) |
| Street, walking and turning, DLSS Quality, frame pacing on | 60.0 FPS at a 60 FPS limit, normal exit |
| Windows event log since 14:15 | 0 driver, display, power, hardware, crash or hang entries |
| Package | 749 files match the manifest; 116 modules, no missing DLL; starts with only Windows on `PATH` |

**Through the packaged launcher:** F1 and its five tabs, F7 to F10, live and saved changes (V-Sync, upscaler, sharpening, mods, mouse mode,
frame rate, framing), 16:9 and original framing, frame pacing on, 2560x1440 and 3840x2160 output, FSR 3.1, FSR 4, DLSS, keyboard, sound,
saves loaded, exit code 0 every time. In the clean kit the running game's environment shows FORGE on and preparation workers 0.

**Not tested by hand:** a physical controller (scripted pad input was used), mouse movement in Native Mouse mode (the adapter installs and play is
normal), HDR output, how it sounds. These are for the owner.

## Reviews

Independent AI reviews, no human review:

| Scope | Verdict |
|---|---|
| Lock-free copies, two reviews | approved after fixes |
| `11c3b4f4..477541fb` | approve with notes: no P0. Stale-profile loophole fixed in `303f639f`; release notes now exist |
| v0.2.86 to `477541fb`, risk paths | approve with notes: no P0. Exit crash (P1) reproduced and fixed in `97ed8dfa` |
| `97ed8dfa` | no P0 or P1. One P2 accepted, see [known issues](../KNOWN_ISSUES.md) |

`b7d3c519` (the default and the Linux build files) was not reviewed by another agent. Its settings tests pass.

## Decisions

- **Accepted:** lock-free constant copies, clean exits, versioned PGO, FORGE on by default (owner, 2026-12-29).
- **Rejected:** sharing identical constant copies, −0.33% ± 0.72, reverted.
- **`vkGetPipelineKeyKHR` crash:** a stack overflow by one word inside NVIDIA driver 621.47 when it is asked for the global key. The validation layer
  name `LAYER_NV` was a false lead. Pipeline binaries are off by default.
- Still off: preparation workers, compute pipe, frame pacing, thread sync. Thread sync is not FORGE work; the owner's own settings have it on.

## Reproduce

[Build](../order1886-build.md), [release steps](../agents/release.md). In a clean clone with `core.autocrlf=false`, submodules included:

```bash
ORDER1886_LTO=ON ORDER1886_PGO=use bash build.sh --test
```

The program contains a build time, so another build has another hash. Evidence: `C:\Projects\order1886-forge-evidence\release-v0287` (`rb.py`, `kit.py`,
`rc2perf.json`, `rc2sr.json`, `rc2safe.json`, `rc2def.json`, `rc2soak.json`) and the recovery seal `C:\Projects\FORGE-V0287-RC-RECOVERY-20261229`.
