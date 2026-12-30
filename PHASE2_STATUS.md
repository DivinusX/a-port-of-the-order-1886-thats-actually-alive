# PROJECT FORGE II / TSR status

**Community Integration (`CI-CP-002`, `integration/v0.2.88-community` based on `v0.2.87`) — COMPLETE locally, STOPPED at owner gate (2026-12-30).** Extended temp `ORDER1886_GPU_USER_DIR` to official Linux launcher (`7bf04f0`), initialized only `fsr-vulkan`, passed 117/117 Python + 4/4 Go packages, passed independent review with all 3 actionable P1s fixed (`d0c959b`), drafted [v0.2.88 changelog](docs/releases/v0.2.88.md) crediting Xarishark. Real worker JSON-RPC + real runtime Native Mouse boot (`rc=0`, `shadPS4_in_HOME=False`) PASS. Note: RecompLauncher desktop app not installed on this Linux host. See top of [HANDOFF.md](HANDOFF.md). Seal: `oth-work/ci-cp002-seal/`.

**Community Integration (`CI-CP-001`, `integration/v0.2.88-community` based on `v0.2.87`) — COMPLETE locally, STOPPED at owner gate (2026-12-30).** PR #149 (accepted w/ symlink hardening `1aa75dd`), PR #148 (accepted w/ atomic cross-launcher sync & 1280px doc `3fc3ecc`), PR #150 (prepared separately on `docs/recomplauncher-badge` `8efccf5` off `origin/main`). Go 4/4 packages PASS, Python 115/115 runnable PASS, real Linux runtime/launcher/sync checks PASS. See top of [HANDOFF.md](HANDOFF.md). No merge/push/tag/publish; no renderer or PGO changes.

**v0.2.87 — PROJECT FORGE, STOPPED at the publication gate (2026-12-30).** Owner accepted rc3. State and CI: top of [HANDOFF.md](HANDOFF.md).

**v0.2.87 final Windows candidate rc3 COMPLETE locally (2026-12-30).** New profile, 0.001% discarded with the Boost version it was trained with. Same OTH speed as RC2 within the error, 0 validation errors, 82/82 native tests. Linux accepted (CI `52684993361`). Report: [V0287_RELEASE_QUALIFICATION.md](docs/forge2/V0287_RELEASE_QUALIFICATION.md).

**v0.2.87 final release preparation COMPLETE — STOPPED at the owner gate (2026-12-29).** Owner played Windows RC2 (`df44e196…`, runtime `fd10fefc…`) and confirmed improved smoothness and reduced stuttering. No native Linux machine currently available; Linux PGO release gate, CI contracts (22/22 tests, 6/6 YAML), RC2 privacy audit (clean), release notes (`README.md`, `CHANGES.md`, `docs/releases/v0.2.87.md`), and external volunteer kit (`linux-volunteer-kit\`) are ready. Checklist & proposed CI branch (`ci/v0.2.87-linux-check`, NOT pushed): [V0287_RELEASE_READINESS.md](docs/forge2/V0287_RELEASE_READINESS.md). Seal: `C:\Projects\FORGE-V0287-FINAL-PREP-RECOVERY-20261229`.

**v0.2.87 release candidate, Windows side COMPLETE, STOPPED at the owner gate (2026-12-29).** Package `df44e196…` (`b7d3c519`), runtime `fd10fefc…` (`97ed8dfa`). FORGE renderer on by default. Mandatory and open: Linux LTO + PGO and AMD RX 9070 XT qualification ([handoff](docs/LINUX_RX9070XT_VALIDATION.md)), the owner's play test. Report: [V0287_RELEASE_QUALIFICATION.md](docs/forge2/V0287_RELEASE_QUALIFICATION.md). Seal: `C:\Projects\FORGE-V0287-RC-RECOVERY-20261229`.

**PROJECT FORGE II (`FR-CP-008` Audit Follow-Up): COMPLETE — STOPPED at owner gate (2026-12-29).** Independent GPT-6.2 Sol audit confirmed prior `FR-CP-007`/`FR-CP-008` runs executed **DLAA (`1920x800 native`) + `120 FPS / 480 Hz`** (`ORDER1886_TSR_PROVIDER=off` ignored; runtime reads `ORDER1886_UPSCALER=off` and `ORDER1886_SETTINGS_MENU=0` is needed for `frame limit 0 FPS`). Verified Upscaler-OFF warmed counterbalanced `BENCH-CH06-S01-OTH` (`runs-cp008-audit`, `76.1–76.7 °C`): **A (`FR-CP-006 PGO`, `7598ad89`, `PREP=0`) `58.11 FPS` (`62.3% > 16.67 ms`)** > **C (`FR-CP-008 PGO`, `32ef5f82`, `PREP=1`) `57.92 FPS` (`64.6% > 16.67 ms`, `+0.89%` vs B — below 3% bar, `+11.2%` CPU)** > **B (`FR-CP-008 PGO`, `PREP=0`) `57.41 FPS` (`66.3% > 16.67 ms`)**. **Keep `FR-CP-006 PGO` as best binary, preserve P1-5 fix (`0829676c`), keep `PREP_WORKERS=0` default.** Permanent rule: verify `Upscaler:`, DLSS dispatches, `VideoOut: frame limit`, `NFP/NTS`, `VSync`, and `draw preparation workers` directly from `runtime-stdout.log` on every benchmark leg. Report: [FR_CP008_CONSOLIDATION_REPORT.md](docs/forge2/FR_CP008_CONSOLIDATION_REPORT.md) §7. Seal: `C:\Projects\FORGE2-FR-CP008-AUDIT-RECOVERY-20261229`.

**PROJECT FORGE II (`FR-CP-008` P1-5 fix, fresh PGO & combined qualification — labels audit-corrected to DLAA + 120 FPS cap): STOPPED at owner gate (2026-12-29).** P1-5 `SrtWalkerSignalHandler` shared-JIT hazard resolved via disjoint immutable worker arena (`0829676c`, independent AI review PASS 0 P0/0 P1, 7/7 SRT tests). Fresh multi-chapter PGO (`ch0`+`ch1`+`ch3`, 9,305 frames, `e6ae2387...`, excluding OTH/street) -> `bin-fr-cp008\use.exe` (`32ef5f82`, **`78/78` native tests**): **OTH `55.85 -> 57.93 FPS`** (`+3.72%` vs FR-CP-006 PGO, `+6.40%` 1% low, `-5.55%` p99; `+0.75%` vs same-binary `PREP=0` `57.50 FPS`), **street** flat (`57.49 / 57.61 / 57.34`), **`VAL=1` 0 VUID errors**, **30-min OTH soak `96,646` frames / flat `2,365.8 MiB` VRAM / `GRACEFUL`**, **0** driver faults. Standalone owner kit `kit-fr-cp008-standalone\` + `launch-fr-cp008-test.bat` smoke-tested clean (F1 + DLSS/FSR + saves; FR-CP-006 kit unchanged). Report: [FR_CP008_CONSOLIDATION_REPORT.md](docs/forge2/FR_CP008_CONSOLIDATION_REPORT.md). Seal: `C:\Projects\FORGE2-FR-CP008-RECOVERY-20261229`.

**PROJECT FORGE II (`FR-CP-007` Track A / Track B implementation): COMPLETE — Track A REJECTED (`77327212`), Track B ACCEPTED (`eb027565`, OFF by default) — STOPPED at owner gate (2026-12-29).** Reviewed `LTO=ON, PGO=off` binary (`655e1be8`, `78/78` native tests, AI design + code reviews with all 4 P0 + 6 P1 resolved): **Track A (`RO_BUF_MEMO`)** `-3.1%` OTH (`51.85` vs `53.54`) -> reverted; **Track B (`ORDER1886_PREP_WORKERS=1`)** **OTH `53.79 -> 56.52 FPS`** (`+5.09%` FPS / `-4.90%` mean ms / `-4.65%` p50 / `+5.28%` 1% low / `99.99%` hit rate), **street `52.54 -> 53.84 FPS`** (`+2.47%`), **8-thread affinity** clean fallback to `0 workers`, **`VAL=1` 0 VUID errors**, visually identical, **0 new driver faults**. FR-CP-006 `use.exe` (`7598ad89`) untouched. Report: [FR_CP007_IMPLEMENTATION_REPORT.md](docs/forge2/FR_CP007_IMPLEMENTATION_REPORT.md). Seal: `C:\Projects\FORGE2-FR-CP007-RECOVERY-20261229`.

**PROJECT FORGE II (`FR-CP-006` overnight qualification): ALL GATES PASS — STOPPED at owner gate (2026-12-29).** `PGO=use` (`7598ad89`): **`78/78` native tests**, **`VAL=1`+DLSS 0 VUID errors**, **30-min OTH soak `103,098` frames / `57.42 FPS` / `72.6 °C` / `GRACEFUL`**, **0 new GPU event-log faults**. 1080p OTH peak **`60.04 FPS` (`off`)**; TSR audit proved `order_tsr_math.h:49` clamps 1080p presets to `1280x720`, while 4K DLSS scales **`45.09 -> 53.78 -> 56.43 FPS` (`+25.1%`)**. `FR-CP-007` design ready (no code edits). Reports: [FR_CP006_OVERNIGHT_QUALIFICATION_REPORT.md](docs/forge2/FR_CP006_OVERNIGHT_QUALIFICATION_REPORT.md), [FR_CP007_PARALLEL_PREP_DESIGN.md](docs/forge2/FR_CP007_PARALLEL_PREP_DESIGN.md). Seal: `C:\Projects\FORGE2-FR-CP006-OVERNIGHT-RECOVERY-20261229`.

**PROJECT FORGE II (`FR-CP-006` PGO re-qualification & consolidation): COMPLETE — STOPPED at owner gate (2026-12-29).** Fresh multi-chapter PGO (`ch0`+`ch1`+`ch3`, SHA-256 `b57e761c...`, strictly excluding OTH and street) on accepted Phase 1 (`7e45644f`, `LTO=ON`): **OTH `53.71 -> 58.64 FPS`** (`+9.2%` / `-8.4%` p50, peak `59.02`), **street `54.15 -> 60.24 FPS`** (`+11.2%` / `-10.5%` p50), `VAL=1` **0 VUID errors**, all legs GRACEFUL. Cumulative vs `FORGE=0`: **+26.1% OTH / +17.8% street**. Launcher: `launch-fr-cp006-test.bat`. Report: [FR_CP006_PGO_CONSOLIDATION.md](docs/forge2/FR_CP006_PGO_CONSOLIDATION.md). Seal: `C:\Projects\FORGE2-FR-CP006-RECOVERY-20261229`.

**PROJECT FORGE II (`FR-CP-005` Stage B modernization): COMPLETE — STOPPED at owner gate (2026-12-29).** Phase 1 baseline (`d0268a3f` / `667b4c95`, LTO ON, PGO off) confirmed: OTH `46.51` -> **`54.21 FPS`** (`+16.6%` / `-14.5%` p50), street `51.13` -> **`54.40 FPS`** (`+6.4%`), 8-thread `53.40 FPS`, `VAL=1` 0 VUID errors. All three FR-CP-005 candidates (`VkDescriptorUpdateTemplate` crash in `nvoglv64.dll`, HTILE seqlock `52.92 FPS`, inline `Runtime::Transit` `53.44 FPS`) were independently AI-reviewed (2 P1 + 4 P2 fixed), rejected, and reverted cleanly to `d0268a3f`. Report: [FR_CP005_STAGE_B_REPORT.md](docs/forge2/FR_CP005_STAGE_B_REPORT.md). Seal: `C:\Projects\FORGE2-FR-CP005-RECOVERY-20261229`.

**PROJECT FORGE II (`FR-CP-003` safety + OTH baseline, `FR-CP-004` Phase 1 prototype): COMPLETE, independently AI-reviewed (1 P0 + 2 P1 fixed), STOPPED at owner gate.** Matched `BENCH-CH06-S01-OTH` A/B (same LTO non-PGO binary, `ORDER1886_FORGE_RENDERER=0` vs `1`): **`44.96` -> `54.23 FPS` (`-17.1%` frame time / `-3.77 ms`)**, `TextureSetMemo` `95.4%` hits, VVL 0 errors, visually identical. Reports: [FR_CP003_SAFETY_AND_OTH_BASELINE.md](docs/forge2/FR_CP003_SAFETY_AND_OTH_BASELINE.md), [FR_CP004_PHASE1_REPORT.md](docs/forge2/FR_CP004_PHASE1_REPORT.md). Seals: `C:\Projects\FORGE2-FR-CP003-RECOVERY-20261229`, `C:\Projects\FORGE2-FR-CP004-RECOVERY-20261229`.

**PROJECT FORGE II (`FR-CP-001` audit, `FR-CP-002` design):** COMPLETE and accepted (CONDITIONAL GO for Candidate E).

Prior migration checkpoint (`FORGE2-AGY-MIGRATION-CP-001`): verified clean at `ab9443d9`. See [AGY_MASTER_HANDOFF.md](AGY_MASTER_HANDOFF.md).

TSR-CP-007 (copy B preview.8 with both fixes): installed, waiting for the owner's play test. See [report](docs/tsr/TSR_CP007_TEST_COPY.md).

TSR-CP-006 (two owner-test faults): fixed and tested. See [report](docs/tsr/TSR_CP006_OWNER_FAULTS_FIXED.md).

PROJECT FORGE: closed, PGO accepted. See [closure](docs/forge/FORGE_CLOSURE.md).

FORGE-CP-003 (test copy with TSR, LTO and PGO): ready, waiting for the owner's play test. See [report](docs/forge/FORGE_CP003_TEST_COPY.md).

PROJECT FORGE (separate from TSR): stages 1 and 2 complete, profile-guided build passes the 3% rule, off by default; waiting for the owner. See [report](docs/forge/FORGE_CP001_CP002_REPORT.md).

TSR-CP-005 (memory walk, compute pipe): complete, about 3% and under the bar, off by default; waiting for the owner's play test. See [report](docs/tsr/TSR_CP005_COMPUTE_PIPE.md).

TSR-CP-004 (bottleneck and upstream audit): complete, CPU-limited; next optimization needs the owner's approval. See [report](docs/tsr/TSR_CP004_BOTTLENECK_AND_UPSTREAM.md).

TSR-CP-003 (live switching in F1): implemented and tested on one Windows laptop, waiting for the owner's play test. See [docs/tsr/TSR_CP003_LIVE_SWITCHING.md](docs/tsr/TSR_CP003_LIVE_SWITCHING.md).

TSR-CP-001 (architecture audit): complete, CONDITIONAL GO. See [docs/tsr/TSR_CP001_ARCHITECTURE.md](docs/tsr/TSR_CP001_ARCHITECTURE.md).

TSR-CP-002 (implementation, DLSS and FSR 3.1, off by default): implemented and tested on one Windows laptop. Waiting for the owner's play
test. See [docs/tsr/TSR_CP002_IMPLEMENTATION.md](docs/tsr/TSR_CP002_IMPLEMENTATION.md).

---

# Native PC mouse research status (Issue #109)

**Current private phase:** NM-6-R3-E (CP-134), v0.2.77 **STRICT NO-GO**, at the implementation
authorization gate. look7 (session `20261215T073140Z-native-gdb-look7`, sealed) identified the LOOK gate:
input condition FUN_00b11950 "hold direction ≈ 0.5 s" on main-gameplay-map action 0xd2. Proposed: a Native-only
mouse-direction value on action 0xd2 only. Previous (CP-129–130), at the implementation
authorization gate. CP-118 acceptance **21/21 PASS** remains the baseline (kit `ba30c618`, source
`2f92131b21`); the BUG-02 experiment is reverted (`10f6293`). Read-only look5 (session
`20261215T065559Z-native-gdb-look5`, sealed): mouse-only moves no gameplay action (0 edges, 32 s); arrows
move 27 actions in 3 mappers; camera-mapper consumer FUN_00adb7a0 identified; gameplay-mapper consumer
not; snapshot signal withdrawn (camera code reads it). Proposed next: read-only look6. Details: [NM6_R3.md](docs/research/native-mouse/NM6_R3.md) §NM-6-R3-D. Earlier: CP-095 Linux accepted; NM-7-CI artifact runs `49208945089`/`49210859542`; those packages are historical references, not final candidates. NM-6-R2 deferred, no R2A.
NM-5D accepted 8/8 (`1bf761a61b`, protected `nm5d/protected-nm5d-1bf761a/`). NM-5C-S-R1 accepted 12/12 (CP-081).
R1 `1031653746` and its session are protected at `nm5c/protected-r1-1031653746/`.
Historical baselines CP-075/079 remain protected; NM-5C is closed.
NM-5AB-R4A accepted by the owner for continued development: candidate `42ee88f279` (live Aim Assist
`5d76baf185` + Infinite throwables fix), protected at `protected-nm5abr4a-accepted-42ee88f`.
CP-086 owner reported 17/18 PASS, launcher/F1 round trip NOT TESTED, and a repeated chapter
failure (CP-087). See [NM-6 matrix](docs/research/native-mouse/NM6_QUALIFICATION.md) for the partial
result, R1 correction, and owner-vs-trace reconciliation.
Default Aim Assist Auto, public mouse mode Legacy. Frozen source `53efcee2af`.
See the [Wine and Windows artifact build handoff](docs/research/native-mouse/NM7_WINE.md).
Publication is not authorized.

NM-4.1 private native ADS research (2026-12-12). Start at `docs/research/native-mouse/OMP_RESUME.md`
for the checkpoint, physical gate and scope. Evidence outside Git:
`~/Projects/order1886-native-mouse-evidence`. Nothing pushed;
the CI workflow change is local only. Native motion is off by default (`ORDER1886_NATIVE_MOUSE=1`).

| Phase | Status |
|---|---|
| NM-0 recovery | done |
| NM-1 baseline | done (host; guest 30 / 60 / 120 Hz) |
| NM-2 camera investigation | done (integration point proved causally) |
| NM-4 prototype | owner: normal 8/8 PASS, ADS FAIL; baseline `4948990` protected |
| NM-4.1 | `ee5404f`, Take Cover and constrained ADS, private kit `~/Games/order1886-nm41-owner-test` |
| NM-5C original-menu cursor | Accepted through NM-5C-S-R1, CP-081 |
| NM-6 final Linux scope | NM-6-R1 9/9, CP-091; wheel cycling deferred |
| NM-7 Windows | Authorized native artifact CI; validate Windows ZIP, updater, paired receipt and owner Wine smoke |

# v0.2.75 Release Recovery & Candidate Status (`PHASE2_STATUS.md`)

- **Branch / Worktree:** `release/v0.2.75` at `C:\Projects\order1886-v75-rc`
- **Previous Published Stable:** `v0.2.74` (`ba61e28`, `origin/release/v0.2.74` `cbf8f7e`)
- **Base Candidate Anchor:** `6432a55` (`pkg1-int-w2-final`, integrating `b2afe21` `pkg1-int-final` + W1 `2fe4582` + W2 `6432a55`)
- **Rejected Redesign Preserved Separately:** `feat/royal-archives-launcher` (`ac48d36` at `C:\Projects\order1886-royal-archives`)
- **Excluded Experimental Branches Preserved Separately:** `validation/p3e-v2-windows` (`61a61bd`), `perf/parallel-draw-recording` (`f348fa2`), `fix/runtime-boot-fault` (`a978be7`), experimental multiplayer (absent)

## Recovery & Release Milestones

| Milestone | Status | Notes |
|---|---|---|
| 1. Recovery and candidate identification | **DONE** | Worktree created from `6432a55`, submodules initialized, no active builds, prior worktrees preserved |
| 2. Complete implementation inventory and traceability matrix | **DONE** | Created `docs/verification/RELEASE_IMPLEMENTATION_MATRIX.md` (25 items audited) |
| 3. Resolution of verified integration discrepancies & release prep | **DONE** | Integrated `36f6a46` (`order1886_zip.py`), `703209b` (`--windows-only` support), `wails.json` `0.2.75`, and accurate release docs; original frontend 0 diff vs `v0.2.74`; tagged `v0.2.75-rc-prebuild` |
| 4. Clean rebuild and source-to-binary verification | **DONE** | `66/66` native PASS (`db835ea0...`), `spirv-val` `3/3` PASS, clean package `20261209T175942Z` (`68ad82b3...`, `source_dirty: false`), 10/10 original frontend files embedded verbatim |
| 5. Regression testing, runtime and package verification | **DONE** | Go suites PASS, Python `756` (0 new fails) + `92/92` targeted PASS, packaged original UI PASS, `v0.2.74->v0.2.75` updater gate PASS; live smoke hit host `error 1455` (`ERROR_COMMITMENT_LIMIT`), W1/W2 RTX 5050 evidence identical (`source_files_sha256`) |
| 6. Final release candidate report | **DONE** | Updated `RELEASE_IMPLEMENTATION_MATRIX.md`, created `V0275_LINUX_VALIDATION_HANDOFF.md` & `RELEASE_INTEGRITY_FINAL_REPORT.md`, tagged `v0.2.75-rc-final`, verified Linux transfer bundle; awaiting CachyOS validation & owner authorization |
| L1. Linux: bundle, source identity, worktree (CachyOS) | **DONE** | Bundle 154,377 B / `e7333dee…` verified; `release/v0.2.75` at `/home/pixel/Projects/order1886-v75-rc-linux`; tag `v0.2.75-linux-validation-start` |
| L2. Linux: clean native build | **DONE** | `619cfd2` (Linux packager fix), runtime `aac9f823…`, `source_dirty: false`, reproducible |
| L3. Linux: regression suites | **DONE** | 30/30 native, `spirv-val` 3/3, Go, Python 756 (0 new failures vs v0.2.74) |
| L4. Linux: RX 9070 XT runtime & performance | **DONE** | R1 (VVL, v17 → v18), R4 (60 resizes + device-loss injection), perf/memory equal to v0.2.74 |
| L5. Linux: package, upgrade, F1 persistence, captures, launcher UI | **DONE** | Local package smoke; tarball upgrade from v0.2.74; R2/R3 packaged worker; F7/F8/F10; WebKitGTK Home page |
| L6. Gates & release docs | **DONE** | All gates PASS (`RELEASE_INTEGRITY_FINAL_REPORT.md` §5); release notes, CHANGES, README updated |
| L7. Publication | **IN PROGRESS** | Push `release/v0.2.75`, tag `v0.2.75`, CI both platforms, verify public assets (`V0275_CROSS_PLATFORM_RELEASE_REPORT.md`) |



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

## NM-5A/5B (2026-12-12): F1 Controls tab and live, saved mouse settings (owner 20/20)

NM-4.4 and NM-4.5 owner-accepted 10/10 (observations; protected final NM-4 reference CP-033).
70dc5ba + e4ae57e add F1 tab 3 "Controls" (mouse input mode with Active/Restart/Unavailable
status, sensitivity, ADS multiplier, invert vertical axis, restore control defaults). One store
(runtime.ini), live, saved on F1 close; launch options decide one launch only; cheats stay in
graphics.ini. F1 re-check done headless: open/close via F1 keys, live settings, persistence across a
restart, Mods/Controls alternation; Insert, R3+L2, controller and focus loss are owner checklist
items. Kit ~/Games/order1886-nm5ab-owner-test (ELF 784a992a, libps4gpu 1e51fd44). Details:
docs/research/native-mouse/OMP_RESUME.md §00, VALIDATION.md "NM-5A/5B". NM-5C/5D not authorized.

## NM-5AB-R1 (2026-12-13): Blacksight (owner 10/10)

NM-5AB owner-accepted 20/20 (observation; protected reference CP-036, ELF 784a992a / libps4gpu
1e51fd44). Reported: after Blacksight, ADS stops working. Cause, from the owner trace, headless
reproductions and the guest code: Blacksight leaves its target-marker bit 0x100 set in the camera
input word, the game ignores it outside restricted cameras, and the native ADS gate (since NM-4.4)
matched the word exactly. 2717a38 ignores the bit only while the restricted bit is clear, and lets
the mouse drive the right stick during the Blacksight aim camera (the game turns that camera only
from the stick). Measured headless: ADS after Blacksight applied (233/871 frames at 60 fps; NM-5AB and
NM-4.4 0), 30 fps and early termination OK, guest stick input during Blacksight as in legacy mode;
NM-4.4 lockout, Examine, Take Cover and unarmed zoom identical to baseline. Kit
~/Games/order1886-nm5abr1-owner-test (ELF 16d527e0, libps4gpu 1e51fd44). Details:
docs/research/native-mouse/OMP_RESUME.md §000 (R1), VALIDATION.md "NM-5AB-R1". NM-5C/5D not authorized.

## NM-5AB-R2 (2026-12-13): grenade aim outside cover, at the owner physical gate

NM-5AB-R1 Blacksight owner-accepted 10/10 (observation; protected reference
protected-nm5abr1-accepted-a9b9703, ELF 16d527e0). Reported: grenade aim outside cover ignores the
mouse. Cause: throw aim settles at camera input 0x0c with parameter -0.80, which the native ADS gate
did not admit. b62b5b3 admits that exact profile (and its entry blend); measured headless: mouse X
applied 1:1 at 60/30 fps in throw aim (R1: 0), rifle ADS and look unchanged. Covered throw not
re-tested headless. Kit ~/Games/order1886-nm5abr2-owner-test (ELF 29ff87b6, libps4gpu 1e51fd44),
launched for the owner 2026-12-13 03:46 UTC. Handoff: docs/research/native-mouse/OMP_RESUME.md §0000.
