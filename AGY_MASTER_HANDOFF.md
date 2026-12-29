# AGY MASTER HANDOFF: THE ORDER: 1886, ACTUALLY ALIVE

Checkpoint `FORGE2-AGY-MIGRATION-CP-001`, 2026-12-28. Written by an AI agent (Claude Code) for the next agent (Google Antigravity).
You do not need the earlier conversation. Where this file and an older document disagree, trust this file, then git, then the older document.

Labels: **[M]** measured, **[C]** read in code, **[O]** the owner's observation, **[H]** hypothesis, not proven.

## 0. Start here

| | |
|---|---|
| Open this workspace | `C:\Projects\order1886-forge2` |
| Branch | `research/forge2-renderer`, from `62deeca3` |
| Game code in it | v0.2.87 release candidate: runtime from `97ed8dfa`, launcher default and Linux build files from `b7d3c519` |
| Project state | **v0.2.87 final release preparation COMPLETE — owner confirmed Windows RC2 smoothness; STOPPED at owner gate (2026-12-29).** RC2 (`df44e196…`, runtime `fd10fefc…`) preserved untouched; FORGE ON by default, `PREP_WORKERS` OFF. Mandatory Linux PGO release gate, CI contracts (22/22 + YAML), privacy audit (clean), release notes, and external Linux volunteer kit (`linux-volunteer-kit\`) ready. Proposed CI branch `ci/v0.2.87-linux-check` awaits owner approval before any push. Seal: `C:\Projects\FORGE-V0287-FINAL-PREP-RECOVERY-20261229`. |
| Your task, word for word | [docs/forge2/OWNER_BRIEF_FORGE2.md](docs/forge2/OWNER_BRIEF_FORGE2.md) |
| Why you are here | [docs/forge2/OWNER_MIGRATION_REQUEST.md](docs/forge2/OWNER_MIGRATION_REQUEST.md) |

**Exact next action:** owner reviews [V0287_RELEASE_READINESS.md](docs/forge2/V0287_RELEASE_READINESS.md) and approves (or defers) pushing `ci/v0.2.87-linux-check` for GitHub Actions Linux build/smoke verification while an external volunteer trains and qualifies the native Linux PGO profile.

## 1. Permanent owner rules

These hold in every phase until the owner changes them.

1. **No push, pull request, merge, tag, release or deployment** without explicit approval for that action. A past approval covered only its own action.
2. The owner merges. `main` is protected. Never enable auto-merge. The remote `origin` is the public repository: a careless `git push` publishes.
3. Never touch the owner's saves or settings. Test on separate copies. Never write to a player's `user/order1886`.
4. Never delete, reset, clean, overwrite or reorganize worktrees, branches, seals or evidence. Ask before deleting anything you did not create in the current task.
5. Archived evidence may share read-only files. Never use it as writable test input.
6. New features are **OFF by default**. No visual quality traded for speed. No invented motion vectors or hidden validation errors.
7. Evidence only: never invent measurements, hashes or results. Separate measured, estimated and unknown. "Builds and tests pass" does not prove a rendering fix.
8. An optimization is accepted at **3% or more lower frame time**, with the 95% interval clear of 0 and identical images. State the bar before measuring.
9. Measure with Native Thread Sync on, in demanding gameplay, on mains power. No menus or empty areas. No redundant long campaigns.
10. Incremental local commits, recovery checkpoints about every 10 to 15 minutes of active work, an independent review per code checkpoint, updated `HANDOFF.md`, `PHASE2_STATUS.md` and `AGENT_RESUME.md`. Call AI reviewers AI.
11. Keep: F1 menu and its persistence, F6 to F10, Native Mouse, Shader Look-Ahead, Frame Pacing, Thread Sync, mutex correction, CLARITY fixes, Windows and Linux.
12. Keep the six-core protection of commit `730899a2`. Never replace sleeps with unrestricted busy waiting.
13. Multiplayer, cinematic control, Native Settings and CLARITY Phase III stay out of scope until the owner starts them.
14. No system-wide GPU clock, power or driver changes. No UAC bypass. No untrusted dependencies.
15. Never close the owner's programs. Stop only what you started, by process id.
16. No proprietary game files, secrets or bulky evidence in git. Private diagnostics stay private. No screenshot that shows the desktop.
17. Respect stop gates: finish the authorized step, report, wait.
18. Talk to the owner in Spanish when asked; technical documents stay in English. The owner prefers short, plain reports that say what was not checked.
19. Code adopted from another project: verify the licence, credit the author, record exact commits. No blind merges.
20. **Mandatory benchmark configuration verification from runtime logs (added 2026-12-29 after FR-CP-008 audit):** Never trust environment variable names or `.ini` files alone. Every benchmark leg MUST verify directly from `runtime-stdout.log`: exact `Upscaler:` line and DLSS dispatch count (`ORDER1886_UPSCALER=off`, NOT `ORDER1886_TSR_PROVIDER`), exact render/output dimensions, exact `VideoOut: vblank ... Hz, frame limit ... FPS` (`ORDER1886_SETTINGS_MENU=0, ORDER1886_FPS_LIMIT=240, ORDER1886_VBLANK_HZ=480`; limit 0 shows frames only on 480 Hz ticks and rounds frame times to 2.08 ms), exact `native frame pacing` / `native thread sync` (`ORDER1886_NATIVE_FRAME_PACING=0, ORDER1886_WAKE=1`), `Swapchain: VSync`, and `GPU: draw preparation workers:`.
21. **Platform parity (owner, 2026-12-29):** accepted FORGE optimizations are on by default on Windows and Linux, with a rollback switch. Each platform gets its own LTO + PGO build, qualified on that platform. Rejected and experimental work stays off. *Oh, The Humanity!* is the only performance benchmark. A meaningful Linux regression blocks the release. Never claim equal FPS on different hardware.

## 2. SAFETY: read before starting any game program

- **Closing a build older than `32f9bdcb` with DLSS on can fault the NVIDIA driver.** That includes v0.2.86 (probable, from its code), previews 2, 5, 6 and 7, and every older `use.exe`.
- On 2026-12-28 at about 22:43 **Windows crashed with a blue screen** (0x119) during a test that repeated that fault on purpose. That test is the probable cause; the dump (`C:\Windows\Minidump\122826-14390-01.dmp`) was not analysed. **Never repeat it.**
- `exit_test.py` and similar scripts may only be used with fixed builds.
- During FR-CP-001 and FR-CP-002 the owner forbids launching the game at all.

## 3. Identities

### Products

| | Source | Runtime SHA-256 (start) | State |
|---|---|---|---|
| Public release v0.2.86 | tag `v0.2.86` = `4178fc9b3608028544c33f411845762abb590d37` | | published 2026-12-28, Windows and Linux |
| Owner copy A | v0.2.86 source, built on this PC | `c9372957049e9ae0` | baseline; do not use DLSS in it |
| **Owner copy B, preview.8** | `bd8116e54d22fd07e6e43d2cf690367d126ede96` | `5b2baca9151ebacbca4914866f32eaea10ccc7164b96c392e88b36221c7ae59a` | installed, current candidate |
| Previous B, preview.7 | `503d9f08` | `4e0ccf3ef146c15b` | unsafe backup, programs renamed to `.unsafe` |

- Start copy B: `C:\Projects\order1886-tsr-owner-test\2-B-TSR-CANDIDATE.cmd`. Only the owner starts it.
- Package zip: `fe316e3bfbd13c288da396076e1bfe1d3aad99510e805f096d4d3ce03d1e69f0`, in the TSR-CP-007 seal.
- **PGO profile of copy B:** SHA-256 starts `87f1016f3974`. In `C:\Projects\order1886-forge-evidence\pgo-cp003` and in the TSR-CP-007 seal. `pgo/` is git-ignored, so git alone cannot rebuild copy B.

### Worktrees

All were clean on 2026-12-28 23:31 except one. They share one repository and one stash: never use bare `git stash`.

| Path under `C:\Projects` | Branch | HEAD |
|---|---|---|
| **`order1886-forge2`** | `research/forge2-renderer` | this checkpoint |
| `order1886-forge` | `research/tsr-cp006-owner-faults` | `62deeca3` |
| `order1886-tsr-v0286` | `research/forge-plan` | `5efb84a2` |
| `order1886-npo-bindless` | `research/smooth-npo-bindless` | `cf18c27e` |
| `order1886-npo-cp021` (CP-021 to 023) | `research/npo-cp023-guest-mutex` | `1f27f000` |
| `order1886-npo-cp024` | `fix/npo-cp024-guest-mutex` | `f8c5ae5c` |
| `order1886-npo-cp024-linux` | `fix/npo-cp024-linux-test` | `269e956a` |
| `order1886-npo-cp025` | `research/npo-cp026-readiness` | `3db3a042` |
| `order1886-npo-cp027` | `research/npo-cp027-native-integration` | `87a7371b` |
| `order1886-npo`, `-npo-c2`, `-npo-prof` | early NPO and the stage B profiler | `16e0c7af`, `26148d86`, `612ae345` |
| `order1886-nfp` | `research/smooth-native-frame-pacing` | `69449674` |
| `order1886-smooth` | `research/smooth-05-early-builds` | `2849ddf3` |
| `order1886-v0286-main-docs` | `docs/record-v0.2.86` | `08b49cd9`, **not pushed** |
| `order1886-tsr` (older TSR investigation) | `research/native-temporal-super-resolution` | `b6bc2e75` |

- `order1886-tsr` has two **untracked** documents, not written in this work: `docs/tsr/TSR_RENDER_RESOURCE_MAP.md` and `TSR_TEMPORAL_INPUT_CONTRACT.md`. Leave them; copies are in this checkpoint's seal. The owner calls that investigation unverified.
- Release worktrees for v0.2.83 to v0.2.85 also exist and are clean.
- Remotes: `origin` is the public GitHub repository; `local` is another folder on this PC.
- The project `CLAUDE.md` names `JulioCacko/The-Order-1886_pc` as `origin`. That is the upstream project's text; here `origin` is `DivinusX/a-port-of-the-order-1886-thats-actually-alive`.

### Recovery

- Seals: `C:\Projects\<name>-RECOVERY-<date>` for SMOOTH, NFP, NPO-CP-001 to 027, FORGE-CP-002 to 004, TSR-CP-001 to 007, CLARITY, CL-FACE, SR and AMM; also `FORGE-CLOSURE-20261228`, `NPO-CP-027-RELEASE-READINESS-20261227` and `V0286-RELEASE-PREP-20261228`. **Read-only.**
- Verify: `sha256sum -c SHA256SUMS.txt` inside a seal (`SHA256SUMS` in TSR-CP-001). TSR and FORGE seals verified on 2026-12-28.
- This checkpoint: `C:\Projects\FORGE2-AGY-MIGRATION-CP-001`, with a git bundle, documents and the PGO profile.
- Evidence: `C:\Projects\order1886-forge-evidence`, `order1886-tsr-evidence`, `order1886-npo-evidence`, `order1886-smooth-evidence`.

## 4. Status by project

| Project | State |
|---|---|
| SMOOTH I, CLEANUP, Shader Look-Ahead | done; Look-Ahead released in v0.2.85 |
| NPO (native performance) | closed; its accepted results are in v0.2.86 |
| Mutex correction, Frame Pacing, Thread Sync | released in v0.2.86; the last two are optional and off by default |
| TSR (super resolution) | works on Windows, in copy B; not released |
| FORGE | **closed**; accepted result: LTO and PGO |
| **FORGE II (renderer modernization)** | authorized for FR-CP-001 and 002, documents only; not started |
| CLARITY Phase III, Native Settings | waiting for the owner |
| Startup crash, about 1 launch in 13 | open, old, cause unknown; the owner has set it aside |

FORGE's closure says "no stage 4". The later FORGE II brief authorizes an audit and design of that area. It does not authorize code.

## 5. TSR preview.8

**Contents:** DLSS and FSR 3.1 super resolution with real reduced render size, jitter, full-resolution HUD, live switching in F1; FSR 4 needs a restart and device support; LTO and PGO; compute pipe (off).
Reports: `docs/tsr/TSR_CP001` to `CP007`.

**Two owner-found faults, fixed** (`docs/tsr/TSR_CP006_OWNER_FAULTS_FIXED.md`):

1. *Exit 23 with 1920 output.* Prepared at 1920, the game reopens the display when its output size differs from it; our live resize changes that size. Fix: clear the game's flag at device + 0x13664 before resizing (`gpu/shim/ps4_render_size.cpp`). [M]
2. *Driver fault on closing.* The process ended with DLSS work in flight. Fix: `FinishGpu()` in `gpu/shim/ps4gpu.cpp` takes `Scheduler::submit_mutex`, calls `waitIdle` on a helper thread and waits at most 2 s. Old build 4 of 4 faults, fixed builds 0 of 9. [M]

**What happens when the 2 s expire** (asked in brief section 9) [C]: it logs `GPU: still busy after 2 s, closing anyway` and exits. **GPU work is not known to be finished, so the driver fault is still possible in that case.** The message has not appeared in any test. A better answer belongs in the FORGE II shutdown design.

Review notes left open:
- A game function at 0x8a9c20 can set the flag of fault 1 again; no caller was found.
- FSR 4 slot recovery calls `vkQueueWaitIdle` without the submit lock (`order1886_fsr4.cpp:398`). It is old and rare.
- Guest `exit`, the crash handler, exit 23 and a killed process do not wait for the GPU.
- `runtime_restart` has no caller.

**Newest session of copy B**, 23:17 to 23:29, not started by the agent: 700 s, 1920 output, live mode changes, exit 0, no driver fault. [M]
Log: `B-TSR-candidate\The Order 1886\user\order1886\logs\20261229T041754.649285Z-boot.log`. It is **probably** the "Oh, The Humanity!" session of the brief; confirm with the owner. Its verdict on preview.8 is not recorded.

**Release blockers** (full list: `docs/forge/FORGE_CLOSURE.md`):

1. The owner accepts copy B.
2. 30-minute session, F1 settings over a restart, 8 threads, more live switching.
3. A traceable PGO build: PGO, LTO and profile hash in `runtime-build.json`, profile versioned, stale profile detected, and the CI Windows build using it. Not needed without PGO.
4. Linux: this combined code was never built there. Physical Linux/AMD play is also pending; the owner has no access to that PC now.
5. Independent review of the final diff.
6. Version, README, CHANGES, release notes with limitations.
7. The owner's approval.

**Open decision for the owner:** v0.2.86 probably has the closing fault with DLSS on. The fix is small and separate, so a correction release is possible.

## 6. What limits the frame

Threads: **A** `shadPS4:GpuCommandProcessor` decodes guest commands; **B** `ps4:DrawRec` prepares draws; the **recorder** writes Vulkan commands; then the GPU.

Street scene, CP-021, **before** Thread Sync, PGO and TSR, ms per frame [M]:

| | ms |
|---|---:|
| Frame (2,616 draws, one main submission) | 19.69 |
| A work, polling included | 15.54 |
| A waiting for B | 3.34 |
| B work (emission 3.21, everything else 11.85) | 15.06 |
| Recorder, idle 81% | 3.73 |
| GPU busy / idle | 12.50 / 7.19 |

- The GPU cannot start the frame until B has finished recording it. The CPU never waited for the GPU there.
- With Thread Sync, 1 ms added to A costs the frame about **0.32 ms**, and to B about **0.37 ms** (each ± 0.06). Savings may not mirror this. **Never add the threads' times together as frame savings.**
- **Correction:** older text says B is "95-98% busy". That count includes polling. Function samples show B waiting 18 to 22% and A 11 to 13%.

Function shares, sampled [M]. A and most B rows: PGO build. Rows marked *: plain build.

| Thread A | | Thread B | |
|---|---:|---|---:|
| Constant copies (`CollectRingBindings`) | 21% | Texture binding | 31% |
| `SearchBinaryInfo` | 14% | Buffer binding | 13% |
| Shader variant keys (`StageSpecialization`) | 11% | Descriptor binding | 10% |
| All of `PostDraw`* | 36% | Image barriers* | 10.5% |

`GraphicsPipelineKey::operator==` near 13% is a **profiler artefact**, not a cost.

**Resolution does not lift the CPU limit** [M, TSR-CP-004]: super resolution cuts GPU work, but in the street frame rate stops rising below Balanced.

## 7. Experiments: do not repeat without a new hypothesis

| Idea | Result | Decision |
|---|---|---|
| PGO with LTO | -8.4% frame time on v0.2.86; copy B -10.9% against preview.6 | **accepted** |
| Thread Sync, direct wake-ups | -5.2% ± 1.0 on 16 threads, -3.6% ± 1.9 on 12, -1.9% on 8; +5.6% (slower) on 6 with the draw pipe forced | **accepted**, off by default, inactive below 12 threads |
| Frame Pacing | steadier at a frame limit; no gain shown in play | accepted, off by default |
| Compute pipe | -2.97% | off, not recommended |
| Faster shader marker search | -1.9% | reverted |
| Emission split, B to recorder | 1.53 ms moved returned 0.64% | NO-GO |
| Bindless textures | neutral; slot-ring overwrite and table exhaustion open | closed, off |
| Buffer lookup memo / descriptor pools / image barrier fast path | -0.3% / +0.7% / -3.3% FPS | closed |
| Preparation workers (`ORDER1886_PREP_WORKERS`) | +1.2% at best; malformed descriptors seen | closed |
| Per-draw texture helper thread | slower, 34.1 to 32.4 FPS | closed |
| Repeated memory walk | never runs in the street | nothing to save |

Lesson: small memos do not move the frame, and handing work over draw by draw costs what it saves, because both sides touch the same data.

## 8. The owner's current observation

"Oh, The Humanity!", 1920x1080 output, Thread Sync on [O]:

| | FPS | Frame | GPU | CPU |
|---|---:|---:|---:|---:|
| DLSS off | 49 | 20.5 ms | 43% | 42% |
| DLSS Ultra Performance | 44 (about 46 sustained) | 22.9 ms | 32% | 36% |

- **One screenshot each, not a benchmark.** Do not call the mission CPU-bound until it is confirmed.
- DLSS being slower at low GPU load is unexplained. [H] The scene moments may differ, or the extra replayed HUD and composition draws of TSR may add CPU work in B. `vk_order_tsr.cpp` `AfterDraw` is the place to read.
- When runs are allowed again: use this mission next to the street, same checkpoint and view, DLSS off and on, alternating, with the timeline tools. First use the existing log.

## 9. FORGE II: objectives and starting points

**Objective:** find out whether structural changes to the host renderer can lower the CPU time per frame, and design the smallest architecture that does. A partial replacement or a NO-GO are valid answers. Do not promise 60 FPS: from 44 FPS that needs 6.06 ms off the critical path.

Unproven starting points, not findings [H]:

1. A and B are almost equally loaded, so improving one alone returns about a third of what it saves. A design must shorten **both**, or let frames overlap more without added latency.
2. Work must move in **batches with captured, immutable state**, not per draw. That is where the earlier helpers failed.
3. The caches are the hard part. `docs/parallel_gpu.md` states that the buffer, texture and pipeline caches, the per-draw flags in `Image` and shared `Shader::Info` data are single-threaded by design, and that barriers assume one ordered stream.
4. Guest memory changes during the frame (DMA, WriteData, constant dumps), so early preparation can read stale data.
5. `BufferCache` calls into the texture cache in at least seven places and the reverse also happens (FORGE plan, section 3). Every such call needs an ordering rule.
6. The recorder is idle about 80% of the time, so parallel Vulkan recording alone is unlikely to help.
7. Splitting the frame's single submission could let the GPU start sooner, but the GPU was already waiting for the CPU in the street; check the critical path before proposing it.
8. Section 6 is older than PGO and TSR. State that in the performance budget instead of re-measuring; measuring needs new authorization.

Suggested switch from the brief: `ORDER1886_FORGE_RENDERER=1`, off by default. It fits the existing `ORDER1886_*` names; no code uses it yet as far as this work knows. Check with grep.

**Read in this order**

| Topic | Where |
|---|---|
| Guest command decoding (A) | `gpu/shadps4/video_core/amdgpu/liverpool.cpp`, `.h` |
| Draw hand-over, preparation (B) | `gpu/shadps4/video_core/renderer_vulkan/vk_draw_pipe.h`, `vk_rasterizer.cpp` |
| Recording, submission, `submit_mutex` | `vk_scheduler.cpp`, `.h`, same folder |
| Pipelines, descriptors, barriers | `vk_pipeline_cache.cpp`, `vk_graphics_pipeline.*`, `vk_runtime.cpp` |
| Caches | `gpu/shadps4/video_core/buffer_cache`, `texture_cache` |
| Presentation, device loss | `vk_presenter.*`, `vk_swapchain.cpp`, `vk_device_loss.h` |
| Upscaling | `vk_order_resolve.cpp`, `vk_order_tsr.cpp`, `vk_upscale_providers.cpp`, `gpu/shim/ps4_render_size.cpp` |
| Notes | `docs/parallel_gpu.md`, `docs/RENDERER_ARCHITECTURE_ATLAS.md`, `docs/forge/FORGE_PLAN.md`, `docs/forge/FORGE_CP001_CP002_REPORT.md`, `docs/forge/FORGE_STAGE3_GATE.md` |
| Timeline, benchmark | `C:\Projects\order1886-npo-cp021\docs\npo\NPO_CP021_FINAL_REPORT.md`, `NPO_CP022_FINAL_REPORT.md`, `NPO_CP023_FINAL_REPORT.md` |
| Bindless closure | `C:\Projects\order1886-npo-bindless\docs\npo\NPO_CP020_FINAL_REPORT.md` |
| Early NPO attribution | `docs/npo` in `order1886-npo`, `-npo-c2`, `-npo-prof` |
| Frame Pacing, SMOOTH | `docs/smooth` in `order1886-nfp` and `order1886-smooth` |
| Release state of the native features | `C:\Projects\order1886-npo-cp027\docs\npo\NPO_CP027_RELEASE_READINESS.md`, `V0286_PUBLICATION_GATE.md` |
| Upstream projects (Igor, Julio) | `docs/tsr/TSR_CP004_BOTTLENECK_AND_UPSTREAM.md`; mirrors in `C:\Projects\order1886-upstream-audit` |

## 10. Build, test and package

**Not allowed during FR-CP-001 and FR-CP-002.** For later:

- Toolchain: MSYS2 in `C:\msys64`, clang64, clang 23.1.6; sourced by `msys2-env.sh`. Go and Wails: `C:\Projects\order1886-npo-evidence\cp027-pkg\toolchain`. Python 3.13.17: `%LOCALAPPDATA%\Programs\Python\Python313`.
- **`order1886-forge2` has no submodules, no `out/` and no `pgo/`.** Initialise submodules from `C:\Projects\order1886-forge` as `CLAUDE.md` explains, not from the network.
- Build and native tests, from the worktree root in Git Bash: `bash build.sh --test`. Expected on `bd8116e5`: 78 of 78.
- Python tests, with the Windows Python and never with MSYS2 first on `PATH`: `python -m unittest discover -s tests`. Expected: 840 run; known failures, 3 of these 4 on 2026-12-29 (the first did not fail):
  `test_names_come_from_the_players_language_and_a_wrong_key_is_refused`, `test_keyboard_labels_follow_bindings`,
  `test_htile_buffer_materialization_tracks_cpu_access`, `test_every_referenced_path_exists`.
- The `blob-index` native test fails now and then. `compute-pipe-test` is only in the Linux list of `build.sh`.
- Release build: `ORDER1886_LTO=ON ORDER1886_PGO=use`, with the versioned profile in `gpu/profiles/<platform>` ([build](docs/order1886-build.md)). A new profile rebuilds everything. Copy B used the older `pgo-cp003` files in `pgo/`. Example: `order1886-forge-evidence\pgo_build6.sh`.
- Check the line `LTO requested ON, effective ON`. Preview.6 was once built without LTO unnoticed.
- Local package: `order1886-tsr-evidence\cp002_package.ps1 -Tree <worktree> -Version <name>`; needs a clean tree and an LF checkout (`core.autocrlf=false`).
- Install and backup example: `order1886-forge-evidence\install8.py`. Test a package on a separate copy first (`smoke8.py`, `kit_play7.py`).
- Release: pushing a `v*` tag makes it public at once; CI then builds a hidden draft, and the owner approves it on GitHub. See `docs/agents/release.md` and `V0286_PUBLICATION_GATE.md`.

## 11. Automation and profiling

In `C:\Projects\order1886-forge-evidence` unless noted. **All start the game except the reports.**

| Script | Use |
|---|---|
| `forge_run.py TAG EXE name:width:seconds[:KEY=VALUE,...]` | one automated session per leg; restores the street save first; Thread Sync on |
| `..\order1886-tsr-evidence\tsr_run.py` | the runner beneath it; own stage and state |
| `pgo_pairs.py`, `pool.py` | alternating build comparison and its statistics |
| `forge_sample.cpp`, `forge_report.py`, `stacks.py` | function sampler and reports |
| `exit_test.py` | closing test; **fixed builds only** |
| `..\order1886-npo-evidence\run_npo_cp021.py`, `run_npo_cp022.py`, `cp021_pool.py` | live A/B inside one run (`ORDER1886_AB`) and full-frame timeline (`ORDER1886_TIMELINE`). They need the instrumented code of `research/npo-cp021-measurement` or `npo-cp022-wakeups` |

- Leg keys: `ACT=move|stand|keys`, `NAV=chapter2`, `VAL=1` (Vulkan validation), `DUMPS=n`, `SAMPLE=s`.
- Switches: `ORDER1886_WAKE=1` (Thread Sync), `ORDER1886_COMPUTE_PIPE=1`, `ORDER1886_UPSCALING_CYCLE=<s>:<provider>+<mode>/...`, `ORDER1886_GPU_BREADCRUMBS=1`. The launcher removes inherited `ORDER1886_*` variables.
- RenderDoc, captures and debugging: `CLAUDE.md`.

## 12. Traps that already cost time

- Automated play moves the checkpoint in the test save. Restore the street save before each run.
- The first run after the PC rests is several FPS faster. Discard it, and alternate builds.
- Battery power ruined earlier owner comparisons. Check mains power first.
- Comparisons between restarts are weak; a live switch inside one run resolves about 1.3% in 120 s.
- A launcher log's last-write time is seconds after the game ends. Use the session length printed in the log.
- A shared shader cache between modes hid the bindless fog bug.
- Black pictures in long automated sessions were the game's death screen.
- Tests that only used 3840 output missed the 1920 fault. Test 1920, 2560 and 3840.
- Heredocs in Git Bash can collapse backslashes. Write such files with an editor.
- A script named like a Python module (`dis.py`) in the evidence folder breaks the runners.
- The `rtk` tool on this PC shortens command output. Use `rtk bypass <command>` when exact output matters.
- Vulkan claims need the specification: queues are externally synchronized; here everything goes through `Scheduler::submit_mutex`.

## 13. Decisions that were only in the conversation

- The `main` documents update for v0.2.86 (`docs/record-v0.2.86`, `08b49cd9`) is ready; the owner answered **"Not yet"**. Ask before pushing.
- `ci/npo-cp024-linux` and `ci/npo-cp027-linux` stay on GitHub until the owner says to delete them.
- The owner said the PGO copy B (preview.7) "feels faster". No verdict on preview.8 is recorded.
- The owner edited the public v0.2.86 notes to add a performance section with two gameplay screenshots (44 and 61 FPS), described as illustrative. They are not a controlled result.
- Linux/AMD play is deferred until the owner has that PC; v0.2.86 shipped with it stated as a limitation.
- The owner wants few, focused tests. Long sessions only for a candidate that has shown value.
- The last two code edits in `bd8116e5` were tested but not independently reviewed.

## 14. Roadmap after or beside FORGE II

- **Native Mouse:** released since v0.2.77. The NM-5 camera and input compatibility research is separate and still listed as active: `docs/research/native-mouse/`, worktree `C:\Projects\order1886-nm5`, evidence `order1886-nm5-evidence`. Not reviewed in this work. Existing mouse behaviour must not change.
- **Native Settings:** the owner has named it and said not to start it. **No scope is written down anywhere this work looked.** Ask the owner for it; do not invent one. The public roadmap's "PROJECT F1 INTEGRITY" may be related, unconfirmed.
- The public roadmap also names "Renderer 2.0" (Phase VIII, proposed v0.3.0). Whether FORGE II is that project is for the owner to say.
- Waiting: TSR release, a v0.2.86 correction, CLARITY open tracks, startup crash, Linux/AMD, multiplayer research.

## 15. Uncertainties

- Every performance figure comes from one laptop (i5-13450HX, RTX 5050 Laptop, Windows 11), mostly one street.
- No full timeline exists for the current build (Thread Sync, PGO and TSR together) or for "Oh, The Humanity!".
- Linux and AMD: no play test. The TSR, FORGE and closing-fix code has never been built on Linux.
- Four other driver faults since December 26 were not explained.
- The blue screen's cause is probable, not proven.
