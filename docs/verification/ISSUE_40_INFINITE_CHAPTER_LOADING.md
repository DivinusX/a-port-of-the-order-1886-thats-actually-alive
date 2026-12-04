# Issue #40 — Infinite chapter loading

## Scope and baseline (2026-12-04)

Investigation branch: `fix/issue-40-infinite-chapter-loading`, dedicated worktree
`~/Projects/order1886-issue40-loading`. Latest public release verified through GitHub:
[v0.2.70](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.70),
published 2026-12-04 04:05:53 UTC, stable/non-prerelease. Annotated tag peels to
`69bc506684d8ac8464ffc9d9ba31ca761fd6b769`; `c00c400` is subsequent publication documentation,
not the published runtime source. Branch starts at the exact tag, not divergent main.
All existing worktrees were inspected non-destructively. Existing untracked `build.log`
in the v63 recovery tree and `launcher-go/build/entry/` in Issue #77 remain untouched.
No AGENTS.md or PHASE2_STATUS.md is tracked in this production source. CHANGES.md is on
the separate public-documentation lineage; its v0.2.70/v0.2.69 entries were read without merging it.

Local machine: Ryzen 9 9900X, CachyOS Linux 7.3.7, RX 9070 XT (RADV GFX1201).
Reporter: kevnician, Linux/RTX 5070 Ti, CUSA00076 APP_VER 01.02. Local game is CUSA00785
APP_VER 01.02, INSTALL_DIR_SAVEDATA CUSA00035. Reporter checkpoint has **not** been supplied.
Raw issue/upstream evidence and all private artifacts live outside source:
`~/Projects/order1886-issue40-evidence/`.

## Reporter evidence (not a local reproduction)

Read the complete issue and comments, including
[Nov30 report](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/40#issuecomment-7272393641)
and [latest reproduction](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/40#issuecomment-7369015725).
Chapter I, Elementary, My Dear Perceval: after cutscene/autosave, transition never completes.
Affected Nov30 00:22:06 checkpoint subsequently hangs on Continue. Earlier Ever Watchful
checkpoint worked on v0.2.63. Reproduced at 30 FPS, async shaders on, anisotropy 1.
Latest log: read-only Playthrough00 mount line 1981; first empty error line 2027;
MsgDialog progress opens line 30029. Thus error flood **precedes** dialog opening.
202,018,621 errors and 4.6 GB reported; no device loss, compilation failure, fatal archive
failure or PrEfIxArchive text. F1/F9 and spinner remain active. These observations do not
establish a shader, dialog, GPU or particular synchronization cause.

## First-error emitter — STATIC-VERIFIED

Ghidra analysis of the local unmodified extracted eboot ELF, SHA256
`6dc44b3c959cc2ad5444bd50da56119b2faa32b52ba669c953f14a46dbb3da60`:

- String `\nEncountered an error:` at ELF virtual address/RVA `0x149dedf`.
- Its direct cross-reference is inside unnamed guest function `FUN_007f61f0`
  (`0x7f61f0`–`0x7f64eb`), not the shader-recompiler logger.
- Function ignores error handles 0 and -1; for other handles, severity bit 8 prints
  the prefix via `FUN_008062c0` / `FUN_00806380`, then dispatches through an error
  object's virtual methods. Static callers span multiple guest functions.
- Nearby `PrEfIxArchive Error:` string alone does not prove this is an archive failure.
- Actual *failing runtime caller*, error handle, thread and preceding host operation
  remain unconfirmed until the error is observed dynamically. Addresses above apply
  only to this identified ELF, not assumed to every edition.

## Release boundaries

No v0.2.71 publication, tag, PR or issue closure authorized. Preserve v0.2.70 shadows,
bidirectional host-copy publication, shader precompile/replay policy, content validation,
F1, saves, mods and launcher/updater behavior. Independent Issue #77, Policy B, recovery
and multiplayer branches are excluded. No save repair or guest-instruction bypass.

## Confirmed subsystem findings

### Event flags — IMPLEMENTED / REGRESSION-VERIFIED

This runtime uses its own C implementation (`src/runtime_event_flag.c`), not upstream
shadPS4's EventFlagInternal. The upstream reports
[#5705](https://github.com/shadps4-emu/shadPS4/issues/5705) and
[#5706](https://github.com/shadps4-emu/shadPS4/issues/5706) were read in full.
The TH_PRIO comparator was independently reversed here: larger numeric guest priorities
were selected first. Insertion now uses ascending numeric priority, keeping arrival order
for equal priorities. `runtime_thread_priority()` supplies the stored guest priority,
not the host scheduler priority. TH_FIFO and bitmask semantics are unchanged.

The repeated-Set defect does **not** apply: satisfied waiters are unlinked under the
event mutex before notification, not left eligible until their thread resumes. Tests
park actual condition-variable returns while releasing that same mutex, then issue the
second Set before the waiter resumes runtime code. No semaphore-count substitution.
Other deterministic cases cover both priority arrival orders, equal priorities/FIFO,
AND/OR, CLEAR_PAT/CLEAR_ALL, multiple consumers, immediate satisfaction, cancellation,
deletion and controlled timeout interleavings. Linux monotonic and Windows realtime
deadline paths share the ordering/consumption logic; native Windows execution is pending.

Negative control uses the exact public `69bc506:src/runtime_event_flag.c` with the new
production-implementation fixture, in the private evidence directory: exit 134 at the
priority-winner assertion. Corrected implementation passes that fixture. This proves an
event-flag bug, **not its causal relationship to the Perceval transition**.

### SaveData and MsgDialog — STATIC-VERIFIED; loading cause unconfirmed

SaveData operations are synchronous host directory/file work, with no registered
asynchronous completion queue to drain. Mount/Umount install/remove guest mappings;
guest files and sibling `.sce_sys` metadata are separate. Read-only mount is appropriate
for loading an existing checkpoint; the mount log alone does not establish deserialization
or file-content validity. The implementation currently logs read-only mode without enforcing
it, ignores mount-publication failure, and can lose metadata-write/delete failures. These
are recorded source hazards, not established causes here; no speculative save repair,
serialization rewrite, ownership change or personal-save modification was made.

Imported MsgDialog UpdateStatus maps through the actual production NID resolver.
Progress Open sets RUNNING, a 100% update leaves it RUNNING, explicit guest Close sets
FINISHED, and GetResult before completion returns NOT_FINISHED. Registered GetStatus/
GetResult names without a known imported NID are not proof of guest use. Progress requires
the guest's real work to finish; no automatic Close, synthetic success or arbitrary timeout
was added. Latest reporter timing rules out dialog Open as the first error-flood trigger,
but does not prove the dialog is otherwise fully correct.

One diagnostic-only defect was confirmed and fixed: ProgressBarSetMsg tracing formatted
the caption as `%s`, dereferencing a pointer the production operation does not read.
It now prints `text_ptr=%p`. Exact-public-source negative control: diagnostics off passes,
diagnostics on segfaults (139) on the unreadable-caption regression. Corrected actual-NID
resolver fixture passes both modes. Existing save restore and bounded SaveTrace tests pass.

## Bounded diagnostic implementation

- `order1886.run_process` drains the real child's merged output pipe. The C guest write
  still executes its real syscall and preserves partial counts/errors. Aggregation happens
  **after** that output, not by fabricating successful guest writes.
- Only exact LF bytes `\nEncountered an error:\n:\n` are aggregated. First four retained;
  subsequent repeats counted; summaries at most once per five seconds plus the final total.
  Meaningful/nonempty errors, CRLF, invalid UTF-8 bytes, unrelated messages and incomplete
  EOF prefixes remain intact. Stream-fragment matching holds at most 24 pending bytes.
- Opt-in `ORDER1886_DIAG_SAVE=1` adds at most eight prefix samples with monotonic timestamp,
  thread, mapped image identity, write return address, the emitting thread's last 16
  file-adapter results, and at most 16 frame-pointer candidates. These are **not** a certified
  unwind, a guest status code, or necessarily the last API of any subsystem. Missing or
  exhausted samples do not prove absence. Normal production diagnostics remain off.
- Existing save/dialog tracing retains its 128-line-per-API cap. File history is TLS,
  bounded and records raw host results before existing guest error adaptation; no file
  contents or save bytes are captured. Speculative frame reads recover through the existing
  loader fault path; compiler barriers keep the recovery pointer installed across loads.
- `tools/order1886_loading_report.py` extracts bounded first-error context, service/callsite
  samples, aggregation summaries and final log context from a graphics-probe run. It excludes
  arbitrary environment variables and save contents, replaces the local home path, and
  refuses to overwrite an existing output. Inspect the artifact for personal paths before sharing.

Synthetic log-growth measurement (not gameplay): 200,000 exact messages, 5,000,000 input
bytes → 280 output bytes, 199,996 suppressed, 0 pending bytes, 0.0332 seconds on this host.
This reduces repetitive diagnostic disk growth; it does **not** prove loading completion.

## Local runtime verification — RUNTIME-VERIFIED, not reporter reproduction

All runs use disposable copies outside source, 30 FPS, async shaders on, anisotropy 1,
FSR3/vsync, native 1920-wide rendering, F1 enabled and Enhanced Replay off.
Public runtime wrapper SHA256:
`7d368b75930fa8b1241c87dc5631da01704380f7aeb00a9b807f4d9fa4d857c2`;
its executable SHA256:
`a79bb44690be19f5459cbe10187d7aeaa1e41cd4a2478da7492af1c3f6e07bba`.
Candidate executable:
`205a5bda5250d3e329145bd03f88410e38c9226e9fce58b53a7b46b5e75c8eb5`;
GPU library:
`4230565c7cf672fe2e28daa16e62a32800a1fa5f37eb3838fd0a4413fa51aa13`.
Candidate receipt records the precommit dirty `b4e2764` build snapshot, source hash
`eafc86841271d47f0dc8b15d3972334c70c8c3ebc841f81b226ab91170a64969`;
that implementation is committed through `b07aade8d0`. This is a local diagnostic build,
not a clean official package receipt or a portable Linux distribution claim.

| Evidence run | Path actually exercised | Result |
|---|---|---|
| `baseline-select` | Initial menu navigation only | Probe limit reached; not a chapter-loading reproduction |
| `baseline-perceval` | Chapter selection → Elementary, My Dear Perceval | Cutscene runs; normal exit before its end; zero empty errors |
| `baseline-transition` | Same selected scene, allowed to finish naturally | Chapter II title/council cinematic reached; Playthrough08 and Profile saved/unmounted; exit 0 |
| `baseline-continue-warm` | Full process restart, Continue from that generated checkpoint | Chapter II council cinematic, observed within 40 seconds of Continue input; exit 0 |
| `candidate-continue-warm-f1` | Identical checkpoint/cache seed, candidate, F1 smoke | Chapter II council cinematic; exit 0; no empty errors/device loss |
| `candidate-continue-cold-restart` | Same copied checkpoint, fresh cache, persisted runtime.ini without regeneration | Chapter II council cinematic; exit 0; no empty errors/device loss; FPS setting retained |

The natural baseline transition was visible by the 150-second post-selection capture;
that interval includes the Perceval cutscene and is **not** a loader-performance measurement.
Warm baseline/candidate each actually replayed 469/1103 pipelines, refusing 634 SRT
fallback variants with policy off. Cold restart had no warm-up summary.
This establishes neither a loading-speed improvement nor an RX 5070 Ti result.

Generated checkpoint: CUSA00035/Playthrough08, metadata `CHAPTER II - Evidence`;
SYSTEM.DAT SHA256 `e215d3bdbb23b247d45eeb6a0a5a8c0f764097c3d1e0a39e4c9e158cb5724abd`.
It stayed byte-identical across baseline and both candidate Continue runs. Personal-save
before/after hash manifests match in every copying harness run. Original eboot SHA256
remains `88feb1604e2ca60160b492da7ad23c1f6fa20f6be0aec59b23c708de7c50e112`.
No save editing, repair, dialog forcing or chapter skip was used to complete the transition.
No candidate runtime process remained after normal exits.

**Important limit:** entering the ending via chapter selection is not a playthrough of
the preceding Chapter I gameplay/autosaves. The reporter's checkpoint was not tested.
Chapter II's cinematic is legitimate progression, but this bounded run did not continue
through that entire chapter into later interactive gameplay or validate its next checkpoint.
No stall reproduced; consequently no stalled CPU/GPU samples, failing operation, actual
first-error runtime caller/status/thread or chapter-loading root cause is established.
Those remain **PENDING REPORTER VALIDATION**, not inferred from the independent flag fix.

### F1

Actual candidate UI screenshots inspected under `candidate-continue-warm-f1/work/`:
Graphics (30 FPS, upscaling, HDR controls), Mods/cheats, input-captured, game-pause,
resumed, F9 FPS-on/FPS-off, and exit-menu-open. Options input was captured while F1
was open and opened the game's pause screen after F1 closed. FPS counter was changed
live to On, then the runtime exited normally with F1 still open; runtime.ini saved
`show_fps=1`. Cold fresh-process restart copied that exact configuration without
rewriting it; `persisted-fps.png` shows On and the game surface shows the FPS card.
The actual launcher importer returned `show_fps: true` against a disposable pre-session
settings snapshot; this is importer verification, not a claim of clicking the Go UI.
No native Windows/controller/HDR-output revalidation is claimed.

## Focused checks

Each changed component was checked after its own final edit; the final native build and
CPU fixture run followed the last source edit. Raw logs are outside tracked source.

| Check | Observed result |
|---|---|
| `bash build.sh` (local GCC 16, existing dependency prefix/workarounds) | PASS |
| `test_issue40_native.py` | PASS: four production C fixtures, diagnostics off/on |
| `test_issue40_report.py` | 2 PASS |
| `test_order1886_guest_log.py` | 12 PASS |
| `test_order1886.py` | 36 PASS, one existing prepared-image fixture error |
| `test_order1886_precompile.py` | 16 PASS |
| `test_order1886_save_trace.py`, `test_savedata_restore.py` | Both PASS |
| `test_order1886_run_report.py`, `test_probe.py` | 3 PASS / 17 PASS |
| `test_order1886_worker.py`, `test_order1886_worker_protocol.py` | 21 PASS / 8 PASS |
| `test_order1886_release_receipt.py`, `test_order1886_recomplauncher.py` | 2 PASS / 5 PASS |
| `test_issue92_content_validation.py` | 19 PASS, one environment skip |
| `draw-pipe-copies-test` | PASS, both publication directions preserved |
| MinGW cross-compilation: probe.c, runtime_file.c, runtime_services.c, event fixture | PASS |
| Windows event-flag executable under Wine | PASS; **not native Windows gameplay** |

Existing failure exercised: `test_cached_image_reused_only_while_source_and_output_match`
expects a derived boot.bin its mocked preparation does not create. It is one of the
previously documented baseline failures; unchanged. The other documented failures and
GCC 16 selective-readbacks baseline were not rerun or modified. Initial verification
also exposed and corrected a new diagnostic helper's compiler-elided recovery-pointer
installation; invalid-frame recovery now passes optimized production-helper tests.
Missing fsr-vulkan initialization was corrected locally; no dependency revision changed.

Actual process-output negative control (200,000 messages plus a meaningful fatal line):
old production runner wrote 5,000,292 bytes, candidate 572 bytes; both preserved the fatal
line and exit 23. Times were 0.0080 / 0.0524 seconds: aggregation adds CPU work and bounds
disk growth; no gameplay/performance improvement is claimed from this synthetic workload.

## Recovery checkpoints and integration readiness

- `b4e276482b`: production/reporter/guest-emitter evidence checkpoint.
- `6a84941690`: priority ordering and deterministic consumption/lifetime regressions.
- `ff3e1c4b08`: pointer-safe MsgDialog caption diagnostics and real-resolver regression.
- `8c329eeae5`: exact empty-error aggregation and process-lifecycle regressions.
- `b07aade8d0`: bounded loading callsites/file history/report extraction.

Original hotfix, published release, Issue #77, Policy B and recovery/multiplayer branches
remain isolated. Renderer/shadow quality and SunUploadPieces/sun_delivered, bidirectional
host-copy handoffs, replay off-by-default/refusals/cache ABI, original save/game files,
content validation, RecompLauncher and updater implementation are not replaced.
No new Windows package, updater-native run or native NVIDIA gameplay verification is claimed.

**Ready:** review/integrate the independently regression-verified priority correction and
bounded diagnostics. **Not ready to declare Issue #40 fixed:** failing reporter operation
and affected-checkpoint progression are unconfirmed. No public release, RC, tag, PR, push,
issue comment or issue closure was performed. Personalized response and bounded capture
procedure: `docs/verification/ISSUE_40_REPORTER_RESPONSE.md`.
