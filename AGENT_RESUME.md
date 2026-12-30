# AGENT_RESUME: PROJECT FORGE II (current)

**Current: Community Integration (`CI-CP-003`) — SAFELY SUSPENDED, pushed to `integration/v0.2.88-community` only (2026-12-30).** Standalone `v0.2.88` postponed; will be consolidated into **PROJECT FOUNDATION** (separate workspace/brief). Preserved: Windows package `c298d483…` (reused qualified `v0.2.87-rc3` runtime `f7fcec7f…`, 750 files, portable & shutdown smoke PASS), owner-test launcher `C:\Projects\order1886-v0288-owner-test\PLAY-V0288-COMMUNITY.cmd`, commit `cb8dc0fc` (Windows `test_order1886_input.py` fix), all 4 Zacharias Xenakis commits (`ef71fec6`, `3d1b1adf`, `8eb05305`, `1cb4e2f3`), separate README branch `origin/docs/recomplauncher-badge` (`8efccf52`), and PRs #148/#149/#150 kept **OPEN** with closure messages in [HANDOFF.md](HANDOFF.md). Pending for PROJECT FOUNDATION: owner gameplay test, RecompLauncher desktop GUI qualification, and CI on tip containing `cb8dc0fc` (do not duplicate queued runs `52792960368`, `52792960471`, `52794844459`). Seals: `C:\Projects\CI-CP-003-WINDOWS-RECOVERY-20261230`, `C:\Projects\CI-CP-003-SUSPENSION-RECOVERY-20261230`. No merge, tag, publish, or PR close.

**Prior: Community Integration (`CI-CP-002`), STOPPED at the owner gate (2026-12-30).** Worktree `order1886-v0.2.88-community` on `integration/v0.2.88-community` (from `v0.2.87` `00a6b63`). All CI-CP-002 code fixes (`7bf04f0`, `d0c959b`), `fsr-vulkan` submodule init, 117/117 Python + 4/4 Go tests, real worker JSON-RPC + runtime Native Mouse check, independent review, and [v0.2.88 changelog](docs/releases/v0.2.88.md) are done. RecompLauncher desktop app is not installed on this Linux host. No merge, push, tag, publish, renderer edit, or PGO retrain. State & Windows checklist: top of [HANDOFF.md](HANDOFF.md). Seal: `oth-work/ci-cp002-seal/`.

**Prior: Community Integration (`CI-CP-001`), STOPPED at the owner gate (2026-12-30).** Worktree `order1886-v0.2.88-community` on `integration/v0.2.88-community` (from `v0.2.87` `00a6b63`). PR #149 (`ef71fec`, `3d1b1ad`, `1aa75dd`) and PR #148 (`8eb0530`, `1cb4e2f`, `3fc3ecc`) integrated with Zacharias Xenakis authorship preserved; PR #150 prepared separately on `docs/recomplauncher-badge` (`8efccf5` off `origin/main`). No merge, push, tag, publish, renderer edit, or PGO retrain. State & Windows checklist: top of [HANDOFF.md](HANDOFF.md). Seal: `oth-work/ci-cp001-seal/`.

**Prior: v0.2.87 — PROJECT FORGE, STOPPED at the publication gate (2026-12-30).** The owner accepted Windows rc3 and approved the push to `ci/v0.2.87-linux-check` only. Merge, tag and publication need his explicit approval. State and CI: top of [HANDOFF.md](HANDOFF.md).

**Prior: v0.2.87 final Windows candidate rc3 COMPLETE locally (2026-12-30).** Branch `release/v0.2.87-windows-final`, worktree `C:\Projects\order1886-v0287-final`. New PGO profile `9fdd1f2b…` (0.001% discarded), runtime `f7fcec7f…`, package `6398d2f0…`, both from `f6a018ea`. Linux is accepted; do not touch it.

**Prior: v0.2.87 final release preparation COMPLETE, STOPPED at the owner gate (2026-12-29).** Owner played Windows RC2 (`df44e196…`, runtime `fd10fefc…` from `97ed8dfa`, package source `b7d3c519`) and confirmed improved smoothness and reduced stuttering. CI contracts (22/22 + YAML), mandatory Linux PGO release gate, RC2 privacy audit (clean), docs (`README.md`, `CHANGES.md`, `docs/releases/v0.2.87.md`), and volunteer Linux kit (`C:\Projects\order1886-forge-evidence\release-v0287\linux-volunteer-kit\`) are ready. **Do not push/merge/tag/release without explicit owner approval.** Read [V0287_RELEASE_READINESS.md](docs/forge2/V0287_RELEASE_READINESS.md). Seal: `C:\Projects\FORGE-V0287-FINAL-PREP-RECOVERY-20261229`.

**Prior: v0.2.87 release candidate, Windows side COMPLETE, STOPPED at the owner gate (2026-12-29).** Package `df44e196…` (`b7d3c519`), runtime `fd10fefc…` (`97ed8dfa`). FORGE renderer on by default. Mandatory and open: Linux LTO + PGO and AMD RX 9070 XT qualification ([handoff](docs/LINUX_RX9070XT_VALIDATION.md)), the owner's play test. Report: [V0287_RELEASE_QUALIFICATION.md](docs/forge2/V0287_RELEASE_QUALIFICATION.md). Seal: `C:\Projects\FORGE-V0287-RC-RECOVERY-20261229`.

**Prior: `FR-CP-008` Audit Follow-Up COMPLETE (2026-12-29) on `research/forge2-renderer` (`0829676c` code unchanged). STOPPED at owner gate.** Independent audit confirmed prior `FR-CP-007`/`FR-CP-008` runs executed **DLAA + 120 FPS cap** (`ORDER1886_TSR_PROVIDER=off` ignored; must pass `ORDER1886_UPSCALER=off` + `ORDER1886_SETTINGS_MENU=0, ORDER1886_FPS_LIMIT=0, ORDER1886_VBLANK_HZ=480, ORDER1886_NATIVE_FRAME_PACING=0`). Verified Upscaler-OFF counterbalanced OTH (`runs-cp008-audit`, `76.1–76.7 °C`): **A (`FR-CP-006 PGO`, `7598ad89`, `PREP=0`) `58.11 FPS` (`62.3% > 16.67 ms`)** beats **B (`FR-CP-008 PGO, PREP=0`) `57.41 FPS`** and **C (`FR-CP-008 PGO, PREP=1`) `57.92 FPS` (`+0.89%` vs B, below 3% bar, `+11.2%` CPU)**. Keep **FR-CP-006 PGO** as current fastest binary, **preserve P1-5 immutable SRT walker fix (`0829676c`)**, keep `ORDER1886_PREP_WORKERS=0` default. **Permanent rule:** always verify `Upscaler:`, `0` DLSS dispatches, `VideoOut: vblank/frame limit`, `NFP/NTS`, `VSync`, and `draw preparation workers` directly from `runtime-stdout.log`. Read [FR_CP008_CONSOLIDATION_REPORT.md](docs/forge2/FR_CP008_CONSOLIDATION_REPORT.md) §7. Seal: `C:\Projects\FORGE2-FR-CP008-AUDIT-RECOVERY-20261229`.

**Prior:** `FR-CP-008` initial consolidation (labels audit-corrected to DLAA + 120 FPS cap) on `research/forge2-renderer` (`0829676c`). P1-5 `SrtWalkerSignalHandler` shared-JIT hazard resolved via disjoint immutable worker arena (`GetImmutableSrtWalker`, AI review PASS 0 P0/0 P1, 7/7 SRT tests). Fresh multi-chapter PGO (`e6ae2387...`, excluding OTH/street) built `bin-fr-cp008\use.exe` (`32ef5f82`, `78/78` native tests): **OTH `55.85 -> 57.93 FPS`** (`+3.72%` vs FR-CP-006 PGO, `+0.75%` vs same-binary `PREP=0` `57.50`), **street** flat (`57.34–57.61`), **`VAL=1` 0 errors**, **30-min OTH soak `96,646` frames `GRACEFUL`**, **0** driver faults. Standalone owner kit `kit-fr-cp008-standalone\` + `launch-fr-cp008-test.bat` verified clean (FR-CP-006 kit unchanged). Read [FR_CP008_CONSOLIDATION_REPORT.md](docs/forge2/FR_CP008_CONSOLIDATION_REPORT.md). Seal: `C:\Projects\FORGE2-FR-CP008-RECOVERY-20261229`.

**Prior:** `FR-CP-007` COMPLETE (2026-12-29) on `research/forge2-renderer` (`eb027565`). Track A (`ORDER1886_FORGE_RO_BUF_MEMO`) rejected (`-3.1%` OTH) and cleanly reverted (`77327212`). Track B (`ORDER1886_PREP_WORKERS=1`, default OFF) independently AI-reviewed (4 P0 + 6 P1 fixed in `eb027565`), verified on `LTO=ON, PGO=off` (`655e1be8`, `78/78` native tests): **OTH `53.79 -> 56.52 FPS`** (`+5.09%` / `-4.65%` p50 / `+5.28%` 1% low), **street `52.54 -> 53.84 FPS`**, **8-thread** fallback `0 workers`, **`VAL=1` 0 VUID errors**, visually identical. FR-CP-006 `use.exe` (`7598ad89`) untouched. Read [FR_CP007_IMPLEMENTATION_REPORT.md](docs/forge2/FR_CP007_IMPLEMENTATION_REPORT.md). Seal: `C:\Projects\FORGE2-FR-CP007-RECOVERY-20261229`.

**Prior:** `FR-CP-006` overnight qualification ALL GATES PASS (2026-12-29) on `research/forge2-renderer`. `use.exe` (`7598ad89`): `78/78` native tests, `VAL=1`+DLSS 0 VUID errors, 30-min OTH soak `103,098` frames / `57.42 FPS` / `GRACEFUL`, 0 new driver faults. 1080p peak **`60.04 FPS` (`off`)**; TSR audit proved `order_tsr_math.h:49` clamps 1080p presets to `1280x720`, while 4K DLSS scales `+25.1%`. Read [FR_CP006_OVERNIGHT_QUALIFICATION_REPORT.md](docs/forge2/FR_CP006_OVERNIGHT_QUALIFICATION_REPORT.md) & [FR_CP007_PARALLEL_PREP_DESIGN.md](docs/forge2/FR_CP007_PARALLEL_PREP_DESIGN.md). Seal: `C:\Projects\FORGE2-FR-CP006-OVERNIGHT-RECOVERY-20261229`.

**Prior:** `FR-CP-006` COMPLETE (2026-12-29) on `research/forge2-renderer` (`C:\Projects\order1886-forge2`). Fresh multi-chapter PGO (`ch0`+`ch1`+`ch3`, excluding OTH and street; `b57e761c...`) on accepted Phase 1 (`7e45644f`, `LTO=ON`): **OTH `53.71 -> 58.64 FPS`** (`-8.4%` p50, peak `59.02`), **street `54.15 -> 60.24 FPS`** (`-10.5%` p50), `VAL=1` **0 VUID errors**. Cumulative vs `FORGE=0`: **+26.1% OTH / +17.8% street**. Read [FR_CP006_PGO_CONSOLIDATION.md](docs/forge2/FR_CP006_PGO_CONSOLIDATION.md). Seal: `C:\Projects\FORGE2-FR-CP006-RECOVERY-20261229`.

**Prior:** `FR-CP-005` COMPLETE (2026-12-29) on `research/forge2-renderer` (`C:\Projects\order1886-forge2`). Phase 1 (`d0268a3f` / `667b4c95`, LTO ON, PGO off) confirmed on OTH (`46.51` -> **`54.21 FPS`**, `-14.5%` p50), street (`51.13` -> **`54.40 FPS`**), 8-thread (`53.40 FPS`), and `VAL=1` (0 VUID errors). All three FR-CP-005 candidates (`DESC_TEMPLATE`, `BUF_FAST`, `BARRIER_FAST`) were independently AI-reviewed, rejected (`DESC_TEMPLATE` faulted in `nvoglv64.dll`; `BUF_FAST`/`BARRIER_FAST` showed no gain over `p1`), and reverted cleanly. Read [FR_CP005_STAGE_B_REPORT.md](docs/forge2/FR_CP005_STAGE_B_REPORT.md). Seal: `C:\Projects\FORGE2-FR-CP005-RECOVERY-20261229`.

**Prior:** `FR-CP-003` (shutdown safety + `BENCH-CH06-S01-OTH` baseline) and `FR-CP-004` (Phase 1 behind `ORDER1886_FORGE_RENDERER=1`, default OFF) COMPLETE and independently AI-reviewed on `research/forge2-renderer` (`C:\Projects\order1886-forge2`). Matched OTH A/B (LTO ON, PGO off): `44.96` -> `54.23 FPS` (`-17.1%` frame time), VVL 0 errors, visually identical. Read [FR_CP004_PHASE1_REPORT.md](docs/forge2/FR_CP004_PHASE1_REPORT.md). Seal: `C:\Projects\FORGE2-FR-CP004-RECOVERY-20261229`.

Prior migration baseline: [AGY_MASTER_HANDOFF.md](AGY_MASTER_HANDOFF.md) (`ab9443d9`).

Newest: TSR-CP-007, copy B preview.8 installed: [report](docs/tsr/TSR_CP007_TEST_COPY.md). Wait for the owner's play test.

Newest: TSR-CP-006, both owner-test faults fixed, branch `research/tsr-cp006-owner-faults`: [report](docs/tsr/TSR_CP006_OWNER_FAULTS_FIXED.md).

PROJECT FORGE is closed: [closure](docs/forge/FORGE_CLOSURE.md). Do not resume it. Wait for the owner's play test of copy B.

Newest: FORGE-CP-003 test copy, branch `research/forge-cp003-tsr-pgo`: [report](docs/forge/FORGE_CP003_TEST_COPY.md). The owner says it feels faster. Stage 3 closed, under 3%: [report](docs/forge/FORGE_CP004_MARKER_SEARCH.md). Wait for the owner.

Newest: PROJECT FORGE stages 1 and 2, code on `research/forge-cp002-pgo`: [report](docs/forge/FORGE_CP001_CP002_REPORT.md), [plan](docs/forge/FORGE_PLAN.md). Wait for the owner before stage 3.

Newest: TSR-CP-005, compute pipe behind an OFF switch, branch `research/tsr-cp005-compute-pipe`: [report](docs/tsr/TSR_CP005_COMPUTE_PIPE.md). PROJECT FORGE is separate and not started.

Newest: TSR-CP-004, bottleneck and upstream audit, branch `research/tsr-cp004-bottleneck`: [report](docs/tsr/TSR_CP004_BOTTLENECK_AND_UPSTREAM.md). No code change yet.

Newest: TSR-CP-003, live switching, branch `research/tsr-live-switching`: [docs/tsr/TSR_CP003_LIVE_SWITCHING.md](docs/tsr/TSR_CP003_LIVE_SWITCHING.md).

Read the top section of `HANDOFF.md`, then [docs/tsr/TSR_CP002_IMPLEMENTATION.md](docs/tsr/TSR_CP002_IMPLEMENTATION.md). State: TSR-CP-002 is
implemented and waits for the owner's play test. No push, merge, tag or release. The sections below belong to older projects.

---

# AGENT_RESUME — `CL-E86` Pre-Reboot (`release/v0.2.82-rc`, `CLARITY-CP-113`)

**Active task:** `CL-E86` — Clean Environment Qualification (**post-reboot**). Publication remains on **HOLD**.
**Runtime:** `C:\Projects\order1886-v0282-rc\out\order1886-runtime.exe` (`5d1e3e5f2b4682a03ba394af9129fd175a9d500966a605568b9a7a762fda80c9`).
**Checkpoints:** `CLARITY-CP-108` (RC build), `CP-109` (`CL-E83`), `CP-110` (`CL-E83R`), `CP-111` (`CL-E84` `v0.2.81` match), `CP-112` (`CL-E85` earlier-save match), `CP-113` (pre-reboot bundle).
**Evidence dirs:** `C:\Projects\order1886-clarity-evidence\cl-e83-rc-validation`, `cl-e83r-warm-validation`, `cl-e84-ctrl-both-off`, `cl-e84-ctrl-v0281`, `cl-e85-save-discriminator` (includes `current-savedata-backup`).
**After reboot:** see `CURRENT_TASK.md`. Create a brand-new isolated `v0.2.82-rc` test dir (fresh user dir, empty shader & pipeline caches, fresh production settings, copy only owner `savedata`, F1 on, zero `ORDER1886_VS*` or diagnostic overrides, auto-updates off). Do **not** touch original saves, existing caches, research kits, or installed `v0.2.81`.

---

# AGENT_RESUME — Native PC Mouse Input (Issue #109, NM-6-R3; v0.2.77 STRICT NO-GO)

Read this first when resuming. Phase status: `PHASE2_STATUS.md`; details: `docs/research/native-mouse/`.
Current phase: [NM-6-R3-E](docs/research/native-mouse/NM6_R3.md#nm-6-r3-d--bug-02-look-activity-experiment-cp-120122)
at **CP-134, at the implementation authorization gate**. The owner-authorized read-only look7 ran
(session `20261215T073140Z-native-gdb-look7`, exit 0, sealed, MANIFEST `2cbbaf5f`). **LOOK gate
identified:** input condition FUN_00b11950 (caller 0xb119e8, type "hold direction ≥ def+0x3c s",
aggregator 0xb12460) on main-gameplay-map action **0xd2** (signed X). Left drove it to −1 at 28085.205, and the
poller stopped ≈ 0.5 s later, when the owner saw LOOK complete. The FUN_007225d0 node (key 0xd, blackboard key
0x94ab2a21fae34e45) never resolves its key, so it is not the gate. Proposal: a Native-only, mouse-motion-gated
value sign(dx)×1.0 on action 0xd2 only. Findings `$E/nm6r3/look7/findings-look7.md`. No code without owner GO.
Earlier (CP-132): the owner-authorized read-only `look6` ran
(session `20261215T071500Z-native-gdb-look6`, exit 0, sealed, MANIFEST `a6142682`). Gameplay-map consumers
are name-keyed script pollers; reader stacks are in `$E/nm6r3/look6/findings-look6.md`. The direction
accessor 0xa13eb0 (±0.4 → −1/0/+1), used by script node FUN_007225d0 to write blackboard booleans, loses
one poller exactly at LOOK completion, while all other readers stay flat. LOOK needed right AND left.
Proposal: read-only look7 (action ID + node of each 0xa13eb0 call), then a Native-only mouse-direction
contribution to exactly those gameplay-map action(s). No launch or code without owner GO.
Earlier (CP-131): look6 kit `~/Games/order1886-nm6r3-g-look6/` (manifest `c8958c2f`); sampler TDD 18/18, 7/7 mutants.
Background (CP-130): owner-authorized read-only `look5` ran
(session `20261215T065559Z-native-gdb-look5`, exit 0, sealed, MANIFEST `ad955e09`; kit
`~/Games/order1886-nm6r3-f-look5/`, manifest `34be4a87`). Mouse-only: 0 gameplay-action edges in 32 s
(coverage ~12 samples/s per action). Each arrow press moves 27 actions in 3 mappers: gameplay mapper
(212 actions; 22 at −1, ID 0x50 at +1) and two 8-action camera mappers (IDs 3/7; read by FUN_00adb7a0,
the controller's look input). Gameplay-map consumers are NOT identified. **CP-128 correction:** camera
code also reads the snapshot (0xae043d, 0xae0f3e), so the snapshot signal is not rotation-neutral and is
withdrawn. Proposal: read-only `look6` (gameplay-mapper consumer watches), then a gameplay-map-only
directional contribution for the identified consumer. No launches without new owner GO. Findings
`$E/nm6r3/look5/findings-look5.md`. Do NOT add hooks, force completion, emulate sticks globally or touch
sensitivity. The CP-126 revert (`10f6293`, code == CP-118 `2f92131b21`) stands.
CP-118 acceptance stands **21/21 PASS** (session 20261215T045149Z-native sealed). The D experiment
session 20261215T061303Z-native (12/17, sealed) refuted the activity-flag path; findings
`$E/nm6r3/bug02/findings-r3e.md`. Kits: CP-118 `~/Games/order1886-nm6r3-c-owner-test/` (manifest
`ba30c618`, accepted baseline) — untouched; D kit `~/Games/order1886-nm6r3-d-owner-test/`
(`1fa203b3`, historical); E observe kit above. Sampler source + TDD: `$E/nm6r3/nm6r3_gdb.py`,
`$E/nm6r3/look4/`. HEAD = docs commit after `10f6293`; worktree clean; no live processes. The zoom
hold rate (~18°/s, stick) is unchanged by design; never conflate it with weapon ADS. Old v0.2.77
packages are historical references, not final candidates.

- Branch `research/native-pc-mouse`, worktree `~/Projects/order1886-native-mouse`, based on
  `v0.2.76` = `7732115`. Never merge/push/tag/PR; never touch main, release, PKG-2, Renderer 2.0,
  PlayGo #40, runtime-stability or multiplayer worktrees.
- Evidence (outside Git): `~/Projects/order1886-native-mouse-evidence`
  - `checkpoints/CP-*.md` — timestamped recovery checkpoints (newest = current state)
  - `scripts/` — boot_imports.py, vtable_relocs.py, dump_image.py, nm_gdb_sampler.py,
    nm_analyze_samples.py, nm1_host_transfer.cpp, drive_nm.py
  - `ghidra/` — COPY of the existing Ghidra project (`nm.gpr`), headless scripts, decompiles
  - `private/` (mode 700) — guest image dump and disassembly: never commit, never distribute
  - `diag-runtime/bin` — release bin copy; wrapper execs gdb when `ORDER1886_NM_GDB` is passed
    with `--env`; ELF/libps4gpu byte-identical to the release
  - `runs/` — headless runs (`<name>`, `<name>-work`, `<name>-gdb`, `<name>-state`)
- Accepted menu baselines: CP-074 16/16, protected at `nm5c/protected-click-b6a0b0d`.
  CP-078 14/16, Gamma and chapter arrows failed, protected at `nm5c/protected-special-32d7714e/`.
  R1 `1031653746` physically accepted 12/12 and protected at `nm5c/protected-r1-1031653746/`
  (CP-081). NM-5C closed. NM-5D accepted 8/8 (`1bf761a61b`, CP-084,
  `nm5d/protected-nm5d-1bf761a/`). CP-086 17/18 owner PASS reported; launcher/F1 round trip
  not tested and repeated chapter navigation defective (CP-087). R4A gameplay modes and
  ownership are owner-reported without detailed trace. Do not reopen accepted behavior.
  NM-6-R1 `ca31bdfe7b` accepted 9/9 at CP-091. CP-090 is the immutable kit; CP-091 adds
  protected owner sessions with the telemetry limits in `OMP_RESUME.md` and the NM-6 matrix.
- Owner rules: launch kits on desktop only with explicit current owner authorization; no
  automated headless gameplay. Aim Assist Auto; public mouse default Legacy. NM-6 closed;
  NM-6-R2 deferred, unimplemented and not a blocker (CP-093); retain CP-092, no R2A.
- v0.2.77 private build source `53efcee2af`, not this later documentation commit.
  [NM-7-CI](docs/research/native-mouse/NM7_WINE.md#nm-7-ci-cp-100101) uses the
  approved native artifact workflow (`49208945089`), not local MSVC setup or
  full cross-compilation. Preserve CP-095/099. Test-only fixes are separate from
  artifact provenance. Only the dedicated CI branch/workflow is authorized remotely.

## State at CP-008 (2026-12-11)

- NM-0…NM-2 complete; the architecture gate has been reached. Report: ARCHITECTURE §4–6.
- Camera controller `FUN_00adfc70(ctl, settings, input)`, called at `0xae8f30` from `FUN_00ae8eb0`;
  yaw accumulator `ctl+0x120/+0x124` → `+0xd0`; pitch `ctl+0x130/+0x134` → `+0xcc`. Causal proof:
  E-D14b/c (evidence `$E/scripts/`: nm_gdb_camwrite2.py, nm_gdb_camwrite3.py).
- Do not start NM-4 without owner approval.

## State at CP-012 (2026-12-12)

- NM-4 done to the owner physical-test gate. Code: `gpu/shim/ps4_native_mouse.h` (core),
  `src/runtime_camera.c` (adapter; table CUSA00785 01.02; stubs at `0xae11e7` yaw, `0xae1c83` pitch;
  guest yaw sign −1), `gpu/shim/window.cpp` (producer, arming, dev injection), `src/runtime_pad.c`
  (ownership). Tests: `tests/test_native_mouse_core.cpp`, `tests/test_runtime_camera.c`,
  `tests/mutate_runtime_camera.sh` (9 mutants).
- Build on this host: `scripts/enter-nm.sh` (evidence dir) into the Ubuntu 24.04 root, `CC=clang
  CXX=clang++ bash build.sh --test`; the identity step needs host git.
- Measurement: `measure/run_measure_v2.sh <label> <1|trace> <fps> <runtime-dir> [vsync]` makes a
  NEW `<label>-<UTC>` directory per run (never reuse or delete); runtimes are assembled per commit
  as `nm4-runtime-<commit>/` (reflink copy of diag-runtime with the two binaries replaced).
  Analysis (evidence `$E/scripts/`, not in Git): nm_analyze_measure.py, nm_sequence_metrics.py.
- Pause: E-P1 supersedes the E-D18 reading; the pause menu runs no camera update.
- Open: cover, aiming, QTEs, in-game cinematics, traversal; other editions; NM-5 cursor.

## State at CP-014 (2026-12-12): owner physical-test kit

- Kit `~/Games/order1886-nm4-owner-test`: `bin/` (70e57cb ELF + libps4gpu, production wrapper,
  kit receipt `runtime-build.json`; the stale diagnostic receipt kept as `runtime-build.diag-7732115.json`),
  `src/` (`git archive 70e57cb` of order1886.py, scripts, launcher, tools, patches), `state-native/` and
  `state-legacy/` (copies of the production `user/order1886` minus logs/prepared; frame_rate 60),
  `OWNER-TEST-CHECKLIST.md`, `set-mouse-sensitivity.sh`.
- Shortcuts `~/Desktop/The Order 1886 - Native Mouse Test.desktop` / `- Legacy Mouse Test.desktop` run
  `owner-test/nm4_owner_launch.py --mode native|legacy` (evidence dir): it extends the backend
  allowlist in-process by ORDER1886_NATIVE_MOUSE and runs the Play backend path; per session
  evidence in `owner-test/sessions/<UTC>-<mode>/`, summary `owner-test/sessions.log`.
- Verification (headless): `owner-test/verification/`, with state copies in
  `owner-test/verification-states/`. Journal: `owner-test/JOURNAL.md`. Kit hashes: `owner-test/KIT-MANIFEST.sha256`.
- Next: wait for the owner's physical results; do not start NM-5; no code change without approval.


## NM-4.1 (2026-12-12): model hand-off

Owner physical test: native movement 8/8 PASS, ADS FAIL. NM-4 baseline 4948990 (branch
research/native-pc-mouse-nm4-baseline). NM-4.1 runtime `ee5404f` integrates equipped and
constrained aim on those two calls. `~/Games/order1886-nm41-owner-test` is separate; old desktop
shortcuts remain NM-4. Resume from `docs/research/native-mouse/OMP_RESUME.md` for gate and limits.


## NM-4.2 (2026-12-12)

NM-4.1 physical ADS FAIL traced to the owner's carbine aim profile (input 0x6c) being rejected; fixed in
122ae14 (weapon aim by the controller's aim bit + weapon bit), trace profile word in 3193254. Owner kit
`~/Games/order1886-nm42-owner-test`; waiting for the focused physical ADS test. Resume: `docs/research/native-mouse/OMP_RESUME.md` §0.


## NM-5 requirements (owner-approved 2026-12-12, scheduled after NM-4.3)

NM-5A F1 Controls tab ("Controles"), NM-5B settings persistence, NM-5C original game menu pointer, NM-5D launcher
integration. Full text: `docs/research/native-mouse/ROADMAP.md`. Do not start before uncovered ADS passes physically.


## NM-4.3 (2026-12-12)

Owner NM-4.2: covered ADS PASS, uncovered FAIL. Uncovered aim reports plain 0x2c (0x40/0x80 are cover bits);
fixed in a90f38f by admitting 0x2c only with the weapon-aim camera parameter state+0xa0 = -0.07. Kit
`~/Games/order1886-nm43-owner-test` (runtime 4bf195a) awaits the physical test. Resume: OMP_RESUME.md §00.

## NM-4.4 (2026-12-12): seamless ADS transitions, at the owner physical gate

Owner NM-4.3: 9/10 PASS; FAIL repeated aim/release (camera stuck after releasing aim). Measured on
the owner trace: every release blend (500 ms, 29 frames) and entry blend (300 ms) discarded the mouse
because neither endpoint gate admits partial blends; the game itself keeps the stick live. Fix
a9b2405 + 809a7a5: transition ownership with proven endpoints and the guest's weight lerp. Lockout
now <= 1 frame (was 29). Kit `~/Games/order1886-nm44-owner-test`, runtime ELF a6df6ae1. Details:
docs/research/native-mouse/OMP_RESUME.md §000, VALIDATION.md "NM-4.4". NM-5 still deferred.

## NM-4.5 (2026-12-12): hot cheat activation, at the owner physical gate

NM-4 mouse accepted 10/10 (NM-4.4 = protected reference CP-031). Reported: cheats need a restart.
Headless, measured on player health/ammo/enemy health with real F1 key presses: hot on/off works in
every configuration (production b3acad17, v0.2.76, NM-4, NM-4.4 mouse off/on); not reproduced.
7a8a56c logs each F1 cheat switch for the next owner session. Kit ~/Games/order1886-nm45-owner-test.
NM-5A/5B wait for this gate. Details: docs/research/native-mouse/OMP_RESUME.md §000.
