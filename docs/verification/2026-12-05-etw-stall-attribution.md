# ETW stall-attribution round (2026-12-05)

Branch `perf/stutter-frame-pacing`, runtime build `0c3b0536…` (engine `2083ef0` +
FRAME_STATS-gated instrumentation; `ORDER1886_FRAME_STATS=` off,
`ORDER1886_STAGING_COALESCE=0`). Investigation only: no engine behavior changes were
made in this round. Question on the table (from the upload-burst round): 19-23 of the
21-24 scripted-route gameplay stalls had NO runtime wait attribution - where does
forward progress actually stop during a >150 ms stall?

## Capture

One-shot elevated WPR session (profiles `CPU`, `FileIO`, `DiskIO`,
`VirtualAllocation`), scripted heavy route (`bench_ch1.py --route continue`, 240 s,
1080p, 60 FPS target, warm cache seed, playthrough save mounted). Raw evidence:
`C:\Projects\order1886-perf-evidence\etw-stall-3\` (`stalls3.etl` 3.73 GB,
43.95 M events, trace span 23:40:53-23:45:26 local; `run3/metrics.json`: 47.3 flip
FPS, p50 20.0 ms, presented worst 334.9 ms, 8 host frames >100 ms).

Stalls reproduced under tracing: frame-trace shows 7 guest-frame gaps >150 ms
(227 / 2858 / 152 / 163 / 555 / 225 / 335 ms), same class and count as the untraced
baseline (coal12: 21-24 over 100 ms) - tracing overhead neither invented nor masked
the problem.

Toolchain honesty: Windows Performance Toolkit is not installed and the SDK installer
was declined by UAC, so `tracerpt -of XML` was used (51 GB export, kept out of git).
CSV export loses the decoded payloads; XML keeps them for `SampleProf`/`FileIo`/
`Thread` but classic `CSwitch` v5 stays a 28-byte binary record - the analyzer decodes
it directly (layout validated on idle/non-idle pairs and QPC ranges; wait REASONS are
reliable, wait TIMES are not decoded). StackWalk payloads are not decodable without
WPT (`ProcessingErrorData` 111), so attribution is leaf-IP based, not full stacks.
The QPC→wall clock alignment uses the frame-trace file mtime as the last-flip anchor
(boot-time arithmetic drifted 7 h and was rejected); window-edge error is a few ms.
Analyzers: `scripts/etw_analyze_raw.py` (in git) plus the probe scripts archived with
the evidence.

## Symbolization

`llvm-addr2line` against `out/order1886-runtime.exe`; the game image was loaded at
`0x7FF78AE00000` (verified by resolving sample IPs to source lines). Hot IPs in stall
windows resolved to `GnmDriver::PerformSubmit` (command-buffer walk),
`PatchFlipRequest`, `sceGnmSetGsRingSizes`/`sceGnmSetGsShader` regions, plus system
DLL and kernel-mode IPs (`0xFFFFF806…` = GPU driver ioctls) and guest-JIT addresses
(low VAs, correctly labeled unresolved).

## Per-stall findings

| window (local) | ms | shape | attribution |
|---|---|---|---|
| 23:41:16.3 | 227 | ALL threads nearly idle (~12 samples), no file burst | pure synchronous wait at the save-mount point - same benign checkpoint-entry class as live session #2, CONFIRMED not a renderer defect |
| 23:41:48.0 | 2858 | game threads 100% busy (tid 10532: 3159 samples, 29424: 3028); 28 284 FileIo in window; 16 s zone: 19 822 Creates, 17 855 Closes, 21 431 QueryInfo, 4 785 DirEnum | checkpoint-load storm. CONFIRMED runtime-side amplifier: game thread 32320 did 2496 Create+Cleanup+Close cycles and 3359 QueryInfo on the pipeline-cache dir (`run3/probe/gpu/cache/CUSA00785/*`, `probe/gpu/shader/patch`) - per-blob `DataBase::Save/Load` opens + full `directory_iterator` scans (`cache_storage.cpp:202-298`, callers `vk_pipeline_serialization.cpp:1044/1060/1209`) |
| 23:41:50.9 | 152 | busy + 3 515 file ops | same cluster, tail |
| 23:41:51.1 | 163 | busy + 2 292 file ops | same cluster, tail |
| 23:41:51.3 | 556 | busy + 5 074 file ops | same cluster, tail |
| 23:42:38.1 | 225 | busy (525/505 samples), 3 464 file ops | load-storm aftermath; no unidentified wait |
| 23:43:59.9 | 335 | busy, same threads and same hot IPs as CONTROL windows; file ops in the 10 s zone dominated by NON-game processes (Windows SystemApps AppxBlockMap scans, tid 10476/36060/23832) | gameplay heavy frame: stage-B saturation (already the standing finding) plus external machine contention; NO new runtime defect identified |

Control windows (steady play, 3×300 ms) show the same picture as every busy stall:
threads 10532 / 27864 / 29424 / 37800 pinned at ~100% of one core each. The stalls are
that shape extended, not a wait.

Machine-noise disclosure: the s2 zone also contains 3 965 `.git` operations and
`git.EXE`/`ucrt64` loads from tooling running beside the game, and `Downloads`/
`.local` activity; the ±25 % machine noise rule from earlier rounds was in force.
Thread census for pid 4908 (from blocks with explicit ProcessID): 32320 dominant,
then 36060, 11316, 27864, 31316, 28496, 13636.

## Verdicts

1. CONFIRMED - the unattributed gameplay stalls are NOT hidden synchronization. In
   six of seven stall windows the game threads were on-CPU in the normal submit/flip
   path (control-identical). The previous rounds' "no runtime wait attribution"
   resolves to: the frame was being produced, slowly. This closes the question the
   round was authorized for.
2. CONFIRMED, actionable - the runtime's pipeline-cache persistence is a synchronous
   file-IO storm on game threads during checkpoint loads (~2 500 create/close cycles
   + thousands of metadata queries + repeated full directory scans inside a 2.9 s
   stall). It is a load-stall amplifier, not the sole cause (guest streaming and
   shader-count churn dominate the window).
3. EXTERNAL - one mid-play stall (s7) coincided mostly with other processes' disk
   activity; no runtime-side defect identified for it.
4. FLAGGED, NOT CLAIMED - 1 215 window samples (≈18 % of game-thread samples)
   symbolized to a zero-argument `fmt::v12::format` inlined in the
   `sceGnmSetGsShader`/`sceGnmSetGsRingSizes` line region. The shim logger gates
   BEFORE formatting (`ShouldLog(trace)` is false at the default level), so the
   `LOG_TRACE` macro cannot be paying that cost; the attribution is most likely -O2
   line-info smear onto adjacent inlined code in the same TU region. It needs a
   targeted disassembly/step round before any fix is claimed.

## Proposals (require architectural review; nothing implemented in this round)

- R1: pipeline-cache persistence - in-memory blob index (remove per-access
  `exists()`/reopen), directory scan once instead of per `CountBlobs`/`ForEachBlob`,
  and move new-blob writes off the game/submit path (the accepted deferred-flush /
  recorder patterns show this shape works here). Expected effect: load-window file
  storm removed; mid-play unaffected.
- R2: handle pool for repeated cache-blob reads (secondary to R1).
- R3: resolve the fmt-attribution flag (disassembly round) before proposing anything
  in the GNM setter TUs.

## Cleanup

ETW sessions: `wpr -status` = not recording; no `logman` traces remain; power plan was
and remains Balanced (`381b4222-f694-41f0-9685-ff5bb260df2e`). The 51 GB XML export
and the unusable etw-stall-1 CSV were deleted after analysis; the ETLs and every
analysis input/output are under `C:\Projects\order1886-perf-evidence\etw-stall-3\`
(`stall_analysis.json`, `analyzer_console.txt`, `fileio_deep2.txt`, `pid_tids.txt`,
`calibrate.py`, probe scripts) and `etw-stall-1\stalls.etl` kept as raw.

## fmt::format flag — RESOLVED (2026-12-05, bounded disassembly, final consolidation)

The flagged ~18% "fmt::format" samples were checked against the binary. Disassembly of
`sceGnmSetGsShader` (objdump, image base `0x140000000`, load `0x7FF78AE00000`) shows the
`fmt::v12::vformat` call sits **behind the logger gate**:
```
callq Common::Log::ShouldLog(spdlog::level)
testb %al, %al
je    <skip all formatting>          ; not-taken only if the level passes the gate
... fmt::v12::vformat setup ...       ; the flagged IP lives here
```
`ShouldLog(level) { return level >= threshold(); }` with the shim default `threshold() = warn`
(`gpu/shim/common/logging/log.cpp:9-20`, `ORDER1886_GPU_LOG` unset in the capture). `LOG_TRACE`
is level `trace` (0); `0 >= 3` is false, so the `je` skips the formatting entirely — the flagged
code is **unreachable at the runtime's log level**. `native.log` correspondingly has zero GnmDriver
trace lines. **Verdict: the samples are -O2 debug-line/skid attribution on the hot GNM-setter
region, not genuine `fmt::format` execution overhead.** No optimization is warranted; the flag is
closed without code change. (Disassembly performed on the current candidate build; the
`LOG_TRACE`→gate macro structure is identical to the capture build `0c3b0536`.)
