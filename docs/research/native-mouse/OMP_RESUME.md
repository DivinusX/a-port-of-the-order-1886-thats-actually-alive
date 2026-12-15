# OMP resume: NM-6-R3 — v0.2.77 STRICT NO-GO, scripted-input defects under investigation

Standalone hand-off for a different coding agent. Issue #109, branch `research/native-pc-mouse`,
worktree `~/Projects/order1886-native-mouse` (Linux). Evidence lives OUTSIDE git in
`~/Projects/order1886-native-mouse-evidence/` (call it `$E`). Never push, merge, tag, publish or open a PR.
Never delete evidence or run dirs: make a new uniquely named dir per run (owner rule). The owner
tests physically on the desktop and asks the agent to launch kits there; do not run headless
gameplay campaigns (unit tests, builds and static checks remain fine).

## 000000. NM-6-R3 scripted gameplay input compatibility (CP-105–112)

Owner-confirmed BUG-01 (Turning Point look-to-reveal), BUG-02 (Chapter I LOOK tutorial) and BUG-03
(focus/zoom camera) make v0.2.77 a strict NO-GO. Full report, options, A3 findings and implementation
status: [NM6_R3.md](NM6_R3.md). Plan: `docs/superpowers/plans/2026-12-15-nm6-r3-b-scripted-input.md`
(amended with the CP-111 safeguards). Checkpoints `$E/checkpoints/CP-105..112.md`; decompiles, sampler
source, session analyses and TDD logs in `$E/nm6r3/`.

Diagnostics complete: sessions A, B1, B2, C1, C2, A3 sealed (MANIFESTs `f1f494f7`, `8b853333`, `b351c0c6`,
`67b9e370`, `c00e5daf`, `1ac36220`), analyses `$E/nm6r3/session-*-analysis.md`. Diagnostic kit
`~/Games/order1886-nm6r3-diagnostic/` (manifest `4d5854af`; `state-prologue/` is the Prologue copy,
`state/` keeps the Session A save).

Implemented on `research/native-pc-mouse` (base `c55289b25f`): `fa1eb42ce8` focus/zoom stick hand-off
(BUG-03), `2fb07c2ce6` native-camera-idle stick fallback with per-sample mutual exclusion (BUG-01),
`187718f74c` review follow-up (`CameraStats.focus_frames`, comment). RED/GREEN and mutation logs under
`$E/nm6r3/tdd/`; full input suite exit 0 (40 mutants killed); 72 focused Python tests OK. Independent
review (agent `R3BReview3`): no blockers; its should-fix and stale comment are applied in `187718f74c`.
BUG-02 stays **unauthorized**: A3 shows a per-frame poller, so a passive watch cannot identify the
consumer; the activity-flag hook is not proven sufficient.

Resume at the owner acceptance gate: build the kit from the clean Noble checkout
(`$E/nm6r3/build/checkout` at `187718f74c`, log `$E/nm6r3/build/noble-clean-build.log`), seal identities,
and run the physical checklist in NM6_R3.md. No push, merge, tag, PR or publication; Windows CI needs
separate authorization. The CP-095/CP-104 packages and CP-090 kit stay protected references.
Ponytail is not installed as a skill on this host; its minimal-change rules come from the owner brief.

**CP-115/116 update (2026-12-15): the acceptance gate was run.** Session
`20261215T030759Z-native-prologue` (MANIFEST `eb8c168e`, read-only): BUG-01 and BUG-03 accepted 6/6.
New BUG-04 root-caused from the sealed trace — the focus/zoom camera's entry (~0.4–0.5 s estimator
wait) and release (~0.70 s unowned after the chain breaks) blends have no mouse consumer; the settled
stick hand-off rate (~18°/s) is the "slow, stick-like" feel, and no weapon-ADS frame (aim bit 0x20)
occurs anywhere in that context. The conventional weapon-ADS gates are byte-identical to CP-090.

**CP-117/118 update: the owner authorized implementation.** Corrected in `fc4ff02359` (+ review fixes
`2f92131b21`): blend ownership via `focus_verified` (0.1 s life, `a0 >= -0.202` bound) and two
consecutive entry estimates in (-0.21, -0.19); trace bit 2; `focus_blend_frames`. R3CReview: no
blockers; S1/S2/S3 fixed RED-first. 47/47 mutants killed, full suite exit 0, 72 Python tests OK.
Sealed kit `~/Games/order1886-nm6r3-c-owner-test/` (manifest `ba30c618`, ELF `9a88b098`, receipt
`d958fc4b`, source `2f92131b21`, `source_dirty: false`): **NOT launched — physical acceptance
requires explicit current owner authorization.** Its checklist adds the required real weapon-ADS
block and 2-second F9 spacing. Resume at NM6_R3.md §NM-6-R3-C and `$E/checkpoints/CP-117.md` /
`CP-118.md`.

**CP-120–122 update (NM-6-R3-D): the CP-118 acceptance passed 21/21** (session
`20261215T045149Z-native`, MANIFEST verified, sealed read-only; telemetry cross-check at CP-120:
real weapon ADS applied, zero genuine unowned zoom-family blend frames, 0.01 s release windows).
The BUG-02 reversible look-activity experiment (CP-106 option A) is implemented (`ba05d2b15a` +
R3DReview P0 fix `2aa7dc63fa`: POST-injection stub reloads volatile args; flags-only OR, floats
untouched; 55/55 mutants, full suite exit 0, 72 Python OK). Sealed experimental kit
`~/Games/order1886-nm6r3-d-owner-test/` (manifest `1fa203b3`, ELF `82abd391`, receipt `870eb3ed`,
source `2aa7dc63fa`): **SEALED, NOT LAUNCHED — physical launch requires explicit current owner
authorization.** Checklist: §1 LOOK completion, §2 post-analog sensitivity probe (F9 brackets
mandatory), §3 protections; rollback = CP-118 kit. Resume at NM6_R3.md §NM-6-R3-D and
`$E/checkpoints/CP-122.md`.

**CP-123/124 update (R3-E): the experiment ran and failed its objective with clean separation.**
Session `20261215T061303Z-native` authenticated, sealed read-only (owner 12/17). The hook executed
and delivered activity bits during 4,020 native-application frames with a neutral stick step; LOOK
still never completed ⇒ the flag/0x400/release path is NOT the advance gate (option A refuted for
BUG-02). No duplicated rotation. Post-LOOK slow-feel = focus/zoom analog rate by design + a 227 s
unfocused stretch (native speed unchanged after refocus: 0.0226 vs 0.0133) — not device ownership.
ADS/Blacksight produced zero frames in this session (owner-reported only); pad-record absent.
Findings: `$E/nm6r3/bug02/findings-r3e.md`. **Gate for the owner:** approve revert of
`ba05d2b15a`+`2aa7dc63fa` (recommended; restores the CP-118-accepted code line) and, if BUG-02
stays open, authorize ONE read-only gdb observation of FUN_0090bc10 axis-8/9 action evaluations and
owner+0x964/0x968 snapshot floats during arrow-completed LOOK before ANY new code. No other live
work. Resume at `$E/checkpoints/CP-124.md`.

**CP-125/126 update: owner decisions applied.** The experiment is reverted (`10f6293`; code
identical to CP-118 `2f92131b21`; suite exit 0, 47/47 mutants, 72 Python OK). The read-only
observation is prepared as probe `look4` (snapshot look test FUN_006a53f0 result at both call sites;
sampler source `$E/nm6r3/nm6r3_gdb.py`, TDD `$E/nm6r3/look4/`) in the sealed kit
`~/Games/order1886-nm6r3-e-observe/` (manifest `2dbd1216`, CP-118 binaries). **Not launched — a
separate owner authorization is required.** Resume at `$E/checkpoints/CP-126.md`.

**CP-127/128 update: look4 observed.** Session `20261215T064023Z-native-gdb-look4` (sealed,
MANIFEST `4621afff`): the look test returns 1 only for arrows (354/470 vs 0/4,101 mouse); LOOK
completed during the arrows (owner). Causation is not established (the site-A consumer was a no-op;
the action map at 0x90bd1f is not separated). Proposed read-only `look5`; at the implementation gate.
Findings `$E/nm6r3/look4/findings-look4.md`. Resume at `$E/checkpoints/CP-128.md`.

**CP-129/130 update: look5 observed.** Session `20261215T065559Z-native-gdb-look5` (sealed, MANIFEST
`ad955e09`): mouse-only moves no gameplay action; arrows move 27 actions in 3 mappers. The
camera-mapper consumer is FUN_00adb7a0, and the gameplay-mapper consumer is not identified. The CP-128
snapshot signal is withdrawn because camera code reads the snapshot. Proposed read-only look6. Findings
`$E/nm6r3/look5/findings-look5.md`. Resume at `$E/checkpoints/CP-130.md`.

**CP-131 update: look6 prepared, not launched.** Read-only kit `~/Games/order1886-nm6r3-g-look6/`
(manifest `c8958c2f`); sampler TDD `$E/nm6r3/look6/` (18/18, 7/7 mutants); the signature matches only
`0x10021a9060` in the look5 data. Stop at the launch gate. Resume at `$E/checkpoints/CP-131.md`.

**CP-132 update: look6 observed.** Session `20261215T071500Z-native-gdb-look6` (sealed, MANIFEST
`a6142682`): gameplay-map consumers are name-keyed script pollers. Direction accessor 0xa13eb0 (node
FUN_007225d0 → blackboard boolean) loses one poller at LOOK completion. Proposed read-only look7. Findings
`$E/nm6r3/look6/findings-look6.md`. Resume at `$E/checkpoints/CP-132.md`.

**CP-133 update: look7 prepared, not launched.** Read-only kit `~/Games/order1886-nm6r3-h-look7/` (manifest
`a5ee8b4e`); sampler TDD `$E/nm6r3/look7/` (17/17, 9/9 mutants), verified against look6. Stop at the launch
gate. Resume at `$E/checkpoints/CP-133.md`.

**CP-134 update: LOOK gate identified.** look7 session `20261215T073140Z-native-gdb-look7` (sealed, MANIFEST
`2cbbaf5f`): input condition FUN_00b11950 (caller 0xb119e8) holds main-gameplay-map action 0xd2 past 0.4 for
≈ 0.5 s. The FUN_007225d0 node (key 0xd) is not the gate. Proposal at the gate: a Native-only mouse
direction on 0xd2. Findings `$E/nm6r3/look7/findings-look7.md`. Resume at `$E/checkpoints/CP-134.md`.

## 00000. Release qualification and NM-7-WINE (CP-093–099)

CP-091 authenticates the diagnostic boot `20261213T212206Z-saved` and freezes
the owner evidence separately from the exact CP-090 kit and source. The trace shows
repeated chapter actions in both directions, endpoint refusals, reopen, and applied
look/ADS. The launcher opened after diagnostic exit; the launcher↔F1 round trip and
Gamma remain owner-reported passes. Aim Assist records only Off and one none→Native
claim; this is not new proof of mixed-device, Auto or On behavior.

The owner closed NM-6 and **deferred NM-6-R2**. Preserve the [CP-092 inventory findings](ARCHITECTURE.md#18-nm-6-r2-stock-weapon-selection-audit);
no implementation, R2 kit or R2A. CP-087/090/091/092 stay immutable. Linux acceptance
applies to the historical `ca31bdfe7b` kit, not a new desktop run of the release archive.

The private build source `53efcee2af9e2ab134239325774eb172275d97aa` is based directly on
published v0.2.76. CP-095 seals the [Linux archive and component hashes](../../verification/V0277_RELEASE_QUALIFICATION.md).
CP-096's complete portable source bundle is under `$E/nm7-transfer-cp096/`; do not use
the older thin bundle by mistake. The Windows agent verified the transfer and clean
source; local Windows MSVC installation stopped at 1602. Do not reopen it.

Resume at [NM-7-CI](NM7_WINE.md#nm-7-ci-cp-100101). CP-099 Wine results are preserved;
do not resume full Linux cross-compilation. Owner-authorized Windows artifact run
`49208945089` was dispatched from frozen source on `qualification/nm7-v0.2.77`.
Local portability commits `5ad6e1e21c` / `3eac7f7d08` affect only tests and passed
targeted Linux ELF and Wine PE checks. They are not the build source for that run.
Keep the same source for both packages. No gameplay launch, publication, tags or PR.

## CP-090. NM-6-R1 repeated chapter correction and sealed kit

CP-086 owner reported **17/18 PASS**, launcher/F1 round trip NOT TESTED, and a repeated
next-chapter defect (general menu navigation partial). CP-087 authenticates the only
recorded 120.45 s launcher boot and preserves the exact kit/evidence; per-event Aim
Assist, ownership, transitions and clicks were not recorded. Do not reopen accepted gameplay
unless new evidence contradicts the owner. NM-5D's prior 8/8 still stands.

`ca31bdfe7b`: the sealed frontend dropped SDL grouped presses before hit-testing. Retain
fresh grouped presses only for enabled chapter arrows; keep the neutral sample after each
chapter acknowledgement. Same-progression stock actions, paired no-game frontend results,
and Python failure classifications are in the [NM-6 matrix](NM6_QUALIFICATION.md).
Runtime/GPU rebuilt in Noble; package smoke, focused regressions and no-game SDL replay passed.

Kit `~/Games/order1886-nm6-r1-linux-qualification/`, manifest `748bcf6e`; use `./play` and
`./launch` per its nine-step checklist. Exact artifact hashes in `$E/checkpoints/CP-090.md`;
protected at `$E/nm6/protected-nm6-r1-ca31bdfe/`. This exact candidate was later accepted
in CP-091; CP-093 authorizes NM-7 separately.

## CP-086. Original NM-6 Linux kit (superseded for owner testing)

Cited below is the original package baseline, not a successful physical gate.

Candidate `ff5d22daf5` (tree `75461715`); ELF `42e78722`, packaged GPU `a9a6d656`,
wrapper `7d368b75` byte-match accepted NM-5D. Launcher/worker were rebuilt in a clean
Noble checkout. Input suite, focused launcher/F1/packaging tests, portable smoke and new
worker/UI probe passed; this is not a broad host Python suite pass.
See [NM-6 qualification matrix](NM6_QUALIFICATION.md) and `$E/checkpoints/CP-086.md`.

Kit `~/Games/order1886-nm6-linux-qualification/`, manifest `326fc875`; protected
reference `$E/nm6/protected-nm6-ff5d22da/` (`a7e38706`). See CP-087 for the owner boot and
partial results. Public mouse mode stays Legacy; Aim Assist defaults to Auto.

## 00000-NM-5D-ACCEPTED. NM-5D accepted 8/8 (CP-084); NM-6 qualification authorized

Owner: CP-083 kit **8/8 PASS**; all planned feature phases complete. Accepted source `1bf761a61b`
(tree `dd933667`), artifacts and session frozen at `$E/nm5d/protected-nm5d-1bf761a/`
(IDENTITY `72802d35`). Telemetry records one launcher-started boot (31.3 s, Native effective, live
F1 ADS 2.00x saved, no later launcher overwrite); the other steps are owner reports (CP-084).
NM-6 was authorized for qualification only. Outstanding R4A checks carry into the physical
gate above. Public mouse default stays Legacy; no automatic NM-7 authorization.

## 00000-NM-5D. NM-5D implemented; launcher/F1 kit (CP-083)

Implementation `1bf761a61b` shares one schema (`scripts/order1886_mouse_controls.def`) between the
C++ settings, worker and launcher; `runtime.ini` is the only writable authority. The launcher saves
Controls there and Play no longer passes stale CLI copies over a newer F1 change. Launcher shows
the next-launch request, effective ADS and the last startup's actual mode; Restore Control Defaults
resets sensitivity/ADS/invert/Aim Assist only. Pre-NM-5D launcher-only keys migrate; unknown keys stay.
Checks: Python launcher/F1/worker/packaging (80), C++ settings, Go (incl. Python lock interop),
packaged smoke, no-game UI probe with the frozen worker (`$E/nm5d/ui-probe-20261213T183039Z`).
Kit `~/Games/order1886-nm5d-launcher-calibration/` (`./launch`, eight-step `OWNER-TEST-CHECKLIST.md`),
KIT-MANIFEST `598393e9`. Runtime ELF unchanged (`42e78722`); GPU and launcher rebuilt.
Historical kit: superseded for owner testing by CP-086. CP-084 acceptance is recorded above.

## 00000-NM-5C. NM-5C closed, NM-5D launcher integration authorized (CP-081)

Owner R1 **12/12 PASS** (`1031653746139789113ef1ce16e8d183f8308194`).
Session `20261213T164543Z-native`, exit 0, 302.0 s, seven identities, manifest `de5981a5`.
Telemetry records fourteen Gamma updates, chapter IDs 0→1→2→1 and zero chapter accepts.
Visible/persistence results and look/ADS remain the owner report; camera trace empty.
Exact source, kit and session are protected under `$E/nm5c/protected-r1-1031653746/`.
Retain CP-075 and CP-079. Do not reopen the menu or extend the unsupported widgets.
NM-5D may integrate the verified settings in the existing launcher; public Legacy and
Aim Assist Auto remain defaults. Stop at the NM-5D desktop gate.

## CP-080. NM-5C-S 14/16; Gamma and chapter arrow R1 ready

Owner CP-078: **14/16 PASS**; Gamma click/drag and previous/next chapter arrows failed.
Session `20261213T162752Z-native`, exit 0, 325.0 s, all seven identities, manifest `f8a20c69`.
Exact tested source/runtime/kit/session protected at `$E/nm5c/protected-special-32d7714e/`
(CP-079); CP-075 remains the fully accepted standard-menu recovery point. Owner reported
look and ADS pass; trace supports look (147 applied) but recorded no ADS frames.

Both failed widgets dispatched Up/Down: five Gamma pulses produced no new value, and
seven next-arrow clicks moved checkpoints instead of chapters. The retail handlers for both
expect Left/Right. Source `1031653746139789113ef1ce16e8d183f8308194` corrects only those
dispatch paths and includes the authored Gamma thumb hit area at both ends. No gameplay,
renderer, presenter, volume/sensitivity, ownership or settings persistence path changed.
An isolated retail Gamma probe confirmed the actual setting and renderer field, min/max,
cancel restores and confirm retains. Actual desktop appearance and persistence await owner.

Kit `~/Games/order1886-nm5cs-r1-calibration/`: `sha256sum -c --quiet KIT-MANIFEST.sha256`,
then `./play` on explicit authorization. ELF `42e78722`, GPU `e0bd4ea5`, wrapper `7d368b75`,
manifest `0cbce385`; exact hashes in `identity.json` and CP-080. Follow the short
`OWNER-TEST-CHECKLIST.md`; the R1 result is recorded above.

## CP-078. NM-5C CP-074 accepted; original special controls kit

CP-074 owner **16/16 PASS**. Source `b6a0b0df5e1de6ecd0e0a8921f55ccb1f0a82bb0`;
session `20261213T155209Z-native`, exit 0, 189.3 s, seven identities, manifest `a3f74bcc`.
Telemetry independently records title, pause and settings accept pulses, five off-row refusals,
818 applied look samples including 103 ADS, and chapter/confirmation opens (not each acceptance).
Protected source, exact kit and finalized session: `$E/nm5c/protected-click-b6a0b0d/` (CP-075).
Do not reopen solved fullscreen, hover, pause geometry or click-through without regression evidence.

NM-5C-S source `32d7714e064328bcfdd35565c810600b3b2622db`: original volume (0–10),
sensitivity (1–10), Gamma (0–10), verified toggle/cycle fields, chapter arrows, and
Language Confirm/Cancel. Uses authored geometry, observed settings values and stock actions;
no direct setting writes. Photo Mode, Armory, save/shoulder/touchpad and general remapping
stay on original controls. Localized Language labels are hover-only. See ARCHITECTURE and VALIDATION.

Kit `~/Games/order1886-nm5cs-special-controls-calibration/`; verify
`sha256sum -c --quiet KIT-MANIFEST.sha256`, then `./play` on explicit owner authorization.
ELF `1be04147`, GPU `e0bd4ea5`, wrapper `7d368b75`, kit manifest `1900b60e`
(complete hashes in the kit and CP-078). Focused tests, 11 retail hook sites and packaged
runtime-info passed without gameplay at assembly. Owner results and the focused retest are
above. NM-5D stays gated. Preserve accepted R4A, and never run automated headless gameplay.

## CP-074. NM-5C CP-071 accepted; original left-click kit

Owner CP-071 12/12 PASS and explicitly authorized left-click. `474dbc1e8b`, authenticated
`20261213T152404Z-native` (343.1 s, exit 0, session manifest `dcc17242`); telemetry shows
12 pause pairs, cursor/capture handoffs, 1,565 applied look samples including 569 ADS, and no
emitted accepts. Read-only source, kit and session references in CP-072. Do not reopen solved
fullscreen, hover, cursor or recapture. Keep accepted R4A intact.

`b6a0b0df5e` uses one stock Cross pulse only for a registered, available call row on the current
visible non-fading page, when the hit-test and actual highlight agree. The engine still owns
confirmation and gameplay transitions. Chapter rows track the current chapter's verified
option/value calls. Stale page, highlight, overlay and capture input is discarded. Held or
multi-click presses from menus cannot cross into gameplay as fire/ADS.

`~/Games/order1886-nm5c-left-click-calibration/` (`./play`, `OWNER-TEST-CHECKLIST.md`).
ELF `9672edc0`, GPU `6d130e8c`, manifest `3200acc9`. Unit, retail hash/prologue, accepted trace
replay and no-guest Wayland checks passed. The candidate has not booted the game; test physically
before accepting main, continue, chapter, pause/resume, settings call rows and original
confirmation. Unsupported special widgets remain keyboard/controller-only. No headless gameplay,
production changes, push, merge or publication. NM-5D remains blocked until separate owner authorization.

## 00000-R4A-accept. NM-5AB-R4A accepted for development; NM-5C authorized (CP-060)

Owner accepted the R4A candidate for continued development after the final session
`$E/owner-test-nm5abr4a/sessions/20261213T084549Z-saved` (146 s, exit 0, authenticated: manifest
`d3e1cd56`, 6/6 identities, NATIVE ACTIVE + AIM ASSIST LIVE, Off: 783/783 terms zeroed). Owner report
is recorded separately from telemetry in VALIDATION. Accepted candidate `42ee88f279` (Aim Assist
`5d76baf185` + Infinite throwables fix): ELF `b8aeb763`, GPU `07b8e466`, wrapper `7d368b75`,
KIT-MANIFEST `6d1c60a3`; protected read-only at `$E/protected-nm5abr4a-accepted-42ee88f/`
(IDENTITY.sha256 digest `4cbed702`). Do not redesign Aim Assist or the throwables fix without
regression evidence. Throwables root cause: the throw function `0x6e7ae0` emptied the hand at
`0x6e7b82`; exact 11-byte nop (CP-057).

Carried into the NM-6 final regression matrix (required before release, not blocking NM-5C; never
mark them as individually verified): native Auto/On, controller on/switching/drift, Legacy Mouse,
game setting Off with F1 Auto/On, Restore Defaults → Auto, restart persistence of a changed
choice, live F1 sliders, Blacksight → ADS and grenade aim/cancel stepwise.

Frag pickup: internal note only (not a public known issue) — not reproduced in the latest owner
test, root cause unconfirmed, investigation deferred; evidence kept (CP-058). No further work without
new evidence or owner authorization. Diagnostic kit `~/Games/order1886-nm5abr4a-diag` (gdb entry,
probe `$E/nm5r4a/cheat_gdb.py`) stays for owner-run diagnostics only.

**NM-5C (now):** make the original game menus (main, pause, settings, chapter select) work like a
native PC game with the mouse — visible cursor, hover, left-click, right-click back, wheel, correct
coordinates with letterboxing, automatic capture/release — separate from F1. Investigate the UI
architecture first (selection/focus, navigation, action dispatch, coordinates); prefer genuine
pointer interaction; if unsafe, document and propose evidence-based alternatives before any
fallback. Physical desktop tests only with owner authorization; isolated owner kit; stop at its
gate. NM-5D is not started automatically. Requirements: ROADMAP NM-5C.

## 00000-pause. CP-055 pause (throwables diagnosis), superseded by CP-057

## 00000-R4A. NM-5AB-R4A implemented; waiting for the physical owner gate (CP-054)

**Owner next step:** `cd ~/Games/order1886-nm5abr4a-owner-test && ./play`, then follow
`OWNER-TEST-CHECKLIST.md` (F1 > Controls > Aim Assist Off/Auto/On with the native mouse, the
8BitDo controller and `./legacy`; game setting On and Off; grenade/Blacksight; persistence and
Restore Defaults). Sessions land in `$E/owner-test-nm5abr4a/sessions/`. The owner asked the agent to open the kit on the desktop for testing (2026-12-13); headless runs are not wanted.

Source `5d76baf185` (implementation `ffaf147`; fixes `36f189e`, `87a595d`, `58963b7`, `5d76baf`).
Kit ELF `b8aeb763`, GPU `c99d8c07`, wrapper unchanged `7d368b75`, receipt `9dd946c7`, launcher
`order1886.py` `08c451d1`; `KIT-MANIFEST.sha256` digest `3aa8b5e9`. Design: ARCHITECTURE §16. Headless
proof: EXPERIMENTS (R4A implementation) and VALIDATION (R4A gate). Kit smoke
`$E/owner-test-nm5abr4a/verification-20261213T072422Z.U39JQ3`: identities OK, NATIVE ACTIVE + AIM ASSIST
LIVE, old runtime.ini without `aim_assist` → Auto, saved settings unchanged.

At the gate: physical controller switching and drift on the real 8BitDo are unmeasured; in the
native headless runs no enemy was near the reticle, so native-mode term zeroing is shown only by the
decision trace (the legacy gdb run shows the game zeroing and copying). If the owner reports a
failure, compare `aim-assist-trace.txt` in the session against the checklist step before changing
code. NM-5C/5D stay on hold until acceptance and explicit authorization; NM-5D reuses `aim_assist`.

## 00000-R4A-auth. NM-5AB-R4 accepted 10/10; R4A authorized (CP-050)

Owner accepted both-axis rifle ADS without enemies, facing away, and near enemies with
retail Aim Assist On and Off; rapid release/re-entry, grenade aim/cancel/throw, Blacksight
and subsequent ADS, F1/live sensitivity, and hot cheats. Do not reopen the rifle ADS fix.
Protected exact kit, source and finalized session under `$E/protected-nm5abr4-accepted-9a8075b/`.
Accepted source `9a8075be56`, ELF `44b4853d`, GPU `1e51fd44`. Authenticated session
`20261213T053443Z-saved`, exit 0, native active, all five identities and manifests passed.
The 4,096-frame trace is supporting evidence, not a substitute for the owner results.

R4A is authorized: prove the original conventional Aim Assist setter, live consumer and
effective gameplay input ownership before adding Off/Auto/On to F1 with a shared runtime.ini
preference. **Hot application is required**; no restart/checkpoint reload or retail menu
visit. Auto must preserve original physical-controller and legacy assistance, not count
menus, drift or Blacksight compatibility input as device changes. Default Auto; public
mouse default Legacy. Stop with concrete evidence if a safe backend cannot be proved.
Independent R4A owner gate; NM-5C/5D still on hold; NM-5D must reuse the preference.

Backend evidence at `$E/checkpoints/CP-053.md`: stock `settings+0xfc` bit `0x04`
reached the same live gameplay camera Off and back On without reloading. The conventional
snapshot terms are `input+0x300/+0x304`, not the generic R4 `+0x308/+0x30c` correction.
Retail setter/consumer addresses, live run logs, and limits are in EXPERIMENTS and VALIDATION.
Do not assume headless stock-menu success establishes a safe F1 backend.

## 00000-R4. NM-5AB-R4: rifle ADS candidate handoff, archived (CP-049)

**Owner next step:** `cd ~/Games/order1886-nm5abr4-owner-test && ./play`. Follow
`OWNER-TEST-CHECKLIST.md`: continuous rifle sweeps on both axes, no enemies / facing
away / passing over a potential target. Start with original Aim Assist On, then repeat
near a target with it Off. Report both; Off must not hide a failure. No desktop launch
by an agent without current authorization. State and traces are isolated; sessions
write to `$E/owner-test-nm5abr4/sessions/`. Return normally to finalize the session.

**Candidate identity:** source `9a8075be562e2093972b46496de48be8e48bd129`, ELF
`44b4853de93fa733271ed74724a2510dc1e15860d97ac3c4223655b434487eed`, unchanged GPU
`1e51fd44d885abd6ff0d57af765595286d5dc3689162d30ec9cf482635824b8b`.
`KIT-MANIFEST.sha256` verified. Linux `runtime-camera-test` passed; R3 fails nine
new moving-entry assertions in the same test. See VALIDATION for headless and physical status.

**Headless (`$E/checkpoints/CP-049.md`):** same unlocked sweep recipe with retail Off,
exit 0. Rifle entries admitted 34/35 and 35/35 updates, with one (8.5 ms) and zero blocked updates. The old
anchor still misses the weapon endpoint on the first candidate entry: approximately
`+0.309` and `+0.179` on the next two updates (expected `-0.070`). Both applied using
the independent proof. Grenade release applied 43/43; the same fast grenade re-entry
gap was already seen in R3, and no grenade logic changed. Do not infer physical
On/Off acceptance from this replay. Saved-mode `./play` headless smoke verified all
five kit identities, native activation, unchanged saved controls, startup cheats
and session manifest; watchdog exit 124 at 20 s was expected.

**Failing predicate:** `transition_accepts` stayed pending when the frozen settled
look `a0` predicted the wrong aim endpoint, even with the correct `0x2c` flags. Two R3
replay entries rejected all 35 updates each. R4 optionally proves an advancing open
weapon blend from independent camera parameters under the existing chain/controller
and profile guards. Original estimator and throw/cover/release paths preserved.
No targeting or game-side camera correction is suppressed. See EXPERIMENTS for metrics.

**R3 reference (CP-045): owner 6/7.** PASS rifle stationary entry and rotating release,
grenade rotating entry, cancellation, throw/recovery, and Blacksight plus subsequent ADS.
FAIL rifle entry while rotating in combat; owner reports no lockout when no enemies were
present. Preserve these observed passes.

**Authenticated session:** `$E/owner-test-nm5abr3/sessions/20261213T042132Z-saved`, exit 0,
720.1 s, native active, identities and session/kit manifests verified. The trace has 22,784
records; at 629.621 s, 33 consecutive pending updates (~275 ms) preceded the first admitted
rifle blend update. The raw trace has no enemy/target or discarded-delta telemetry, and its
summary does not identify grenade or Blacksight episodes; use owner observations for those passes.
Protected exact kit, source and session: `$E/protected-nm5abr3-tested-91190f4/` (ELF `fbe8ecff`,
GPU `1e51fd44`, source `91190f4243`). No physical process remains.

**Aim-assist hypothesis and R4A stop:** The original Pause → Settings → Game → Aim Assist
setting persists. Paired On/Off replays did not reproduce the long lockout on either setting
and did not verify acquisition or visibility. Generic angular corrections were observed even
with stock Off; neither those corrections nor `ps4gpu_native_mouse_active()` identify a safe
conventional-only, device-specific toggle. No F1 row or runtime.ini change was made.
R4A remains mandatory: identify the retail setter and prove the conventional-only consumer,
then verify which device owns aim before adding Off/Auto/On (default Auto) and a separate
physical gate. Do not bypass targeting or test only Off; public mouse default stays Legacy.
NM-5C and NM-5D stay on hold; NM-5D must reuse the same preference.

## 00000-R3. NM-5AB-R3: candidate at the owner gate (CP-044, archived)

**Candidate:** `91190f4243` on `research/native-pc-mouse`, runtime ELF `fbe8ecff`, unchanged
GPU `1e51fd44`. Kit `~/Games/order1886-nm5abr3-owner-test`, copied R2 save/settings and separate
state. Owner launch: `cd ~/Games/order1886-nm5abr3-owner-test && ./play`. Do not launch on the
desktop without explicit owner authorization. Follow the kit's `OWNER-TEST-CHECKLIST.md`.

**Conventional ADS entry:** 15 of 16 weapon entries after 78 s in the R2 physical trace were
fully rejected; all 15 began at quantized aim weight 1–3/200 with flags `0x12c` (normalized
`0x2c`). At 126.260 s, 35 updates / 298 ms were rejected after 0.226 rad of native yaw over
the previous eight updates. The NM-4.4 `< 0.02f` estimation floor used to close the chain.
It now waits without applying; two usable endpoint estimates still have to agree, with no
change to cover, settled guards or restricted cameras. Linux `runtime-camera-test` passed;
the same test against R2 code failed the four new high-refresh assertions.

**Separately observed entry limit:** unlocked candidate replay `r3candidate120-20261213T040324Z`
kept two 35-update weapon transitions pending, but applied nothing until settled aim. On that
run the aim bit trailed the first low-weight update; the retained look `a0` anchor did not
predict the changing blend, so the original estimate test never proved the aim endpoint.
The first sweep committed 24.3 rad in 2.4 s. One grenade re-entry likewise did not obtain a
throw-band estimate until settled. Do not treat the threshold fix as solving those cases;
loosening proof could also admit unarmed zoom or a scripted camera.

**Grenade release:** owner releases at trace 81.436 and 84.544 s had 39/39 and 59/59 eligible
updates. The first applied yaw and pitch immediately; the second had 17 eligible updates with
no applied motion. The recorded trace cannot distinguish absent input from invalid/disarmed
accumulation there. On the unlocked candidate replay, an under-motion release applied 43/43
blend updates, committed both axes on the first update and continued into ordinary look.
The unidentified `0x0c/-0.60` camera did not settle in the owner release episodes; do not
admit it speculatively. No release gate or smoother change. The reported physical pause remains unexplained.

**Verification and next step:** Kit/receipt identities, kit and smoke session manifests checked.
Headless `./play` smoke verified saved native activation (125% look/1.00x ADS) and saved cheats
at startup; watchdog stopped it at 20 s (exit 124 as expected). No gameplay or test processes
remain. Compare physical grenade release/cancel versus throw in and out of cover and rifle/pistol
entry and release during sweeps at the owner's original cap. Report weapon, stance, whether
throw or cancel, and approximate time of any pause; new traces under `$E/owner-test-nm5abr3/sessions/`.
Use `$E/nm5r3_transitions.py` and the existing R1 timeline/reconciliation. Journal and CP-043/044
are outside Git. Do not rerun accepted campaigns. NM-5C/5D remain on hold until physical
acceptance and explicit authorization. No Windows campaign, production changes or publication.

## 00000-R2. NM-5AB-R2 owner result 5/6 (CP-042, archived)

**Owner physical result (observation): 5/6 PASS.** Grenade aim outside cover works on both axes;
grenade aim from cover works; switching back to normal weapons works; Blacksight works.
**FAIL: releasing grenade aim temporarily blocks mouse movement.** Not investigated at R2 (owner
instruction). Likely area: the throw-aim release blend / the camera after the throw (input 0x0c,
a0 leaving -0.80) and the unidentified 0x0c a0 -0.60 camera seen after the weapon wheel (r2g/r2f runs);
check `python3 $E/nm5r1/timeline.py <trace> 5` around each throw_aim episode end and
`python3 $E/nm5r1/reconcile.py <trace>`.

**Tested candidate (preserved, not accepted).** Read-only `$E/protected-nm5abr2-tested-d29e009/`
(runtime ELF 29ff87b6, libps4gpu 1e51fd44, kit identity.json + manifest, source d29e009). Kit
`~/Games/order1886-nm5abr2-owner-test` (wrapper 7d368b75, ELF 29ff87b6, lib 1e51fd44,
runtime-build.json 791e8979, src 2d15e0a). Launch: `cd ~/Games/order1886-nm5abr2-owner-test && ./play`
(explicit owner authorization needed for desktop launches).

**Finalized physical session:** `$E/owner-test-nm5abr2/sessions/20261213T034659Z-saved/`,
exit 0, 373.5 s, identities and manifest verified; 2 episodes, 353 settled throw-aim frames,
353 eligible, 292 applied; 1 Blacksight episode; no F1 or cheat changes.

**Recovery baseline:** branch `research/native-pc-mouse`, HEAD `0b13d9b` over d29e009 (docs),
2d15e0a (test), b62b5b3 (fix). No game process remained after finalization.

## 0000. NM-5AB-R2 grenade aim + Claude Code handoff (archived, before owner result)

**Status.** NM-5AB-R1 (Blacksight) owner-accepted 10/10 (observation; session
`owner-test-nm5abr1/sessions/20261213T024358Z-saved` authenticated; read-only reference
`$E/protected-nm5abr1-accepted-a9b9703/`, ELF 16d527e0). Owner then reported: grenade aim from
cover PASS, outside cover FAIL. Fix b62b5b3 (+ 2d15e0a test-only). Owner kit launched on the desktop
with explicit authorization at 03:46:59 UTC (session `owner-test-nm5abr2/sessions/20261213T034659Z-saved`);
**the owner physical result is pending**.

**Identities (R2 candidate).** Kit `~/Games/order1886-nm5abr2-owner-test`: wrapper 7d368b75, runtime
ELF 29ff87b6, libps4gpu 1e51fd44 (unchanged since NM-5AB), runtime-build.json 791e8979, source
2d15e0a. Harness runtime `$E/nm5r2-runtime-b62b5b3` (same ELF/lib; its wrapper 5be8b59a is the gdb-capable
diag wrapper). Launch: `cd ~/Games/order1886-nm5abr2-owner-test && ./play` (saved mode; `./native`,
`./legacy` force a mode for one launch). Desktop launches need explicit owner authorization.

**Root cause.** Throw aim (hold D-pad down = weapon wheel -> MK IV grenade; L2 aims; R2 throws)
outside cover settles at input 0x0c (no aim bit 0x20, restricted bit 0x10 clear), blend (0,1,0),
state+0xa0 exactly -0.80. `guest_accepts_ads` admitted only 0x2c/-0.07, cover 0x2c|0x40/0x80 and the
constrained 0x1c pair, so every throw-aim frame was discarded (owner trace: 3 throws, 233 frames, 0
applied). The guest's own stick drives the yaw integrator there (legacy r2f_legacy60: step 3.225 =
dyaw -3.205), so adding native motion at the stub is the game's own path (unlike Blacksight).
**Fix.** Settled: flags == 0x0c and a0 in (-0.802, -0.798) -> admitted at the ADS multiplier. Entry:
the NM-4.4 endpoint estimate scatters +-0.005 for this camera (not a linear lerp), so two consecutive
estimates in (-0.81, -0.79) admit the blend; out-of-band resets. Release reuses the existing 0x0c rule.

**Validation (headless, gamescope).** R1 baseline r2f_r1base60: throw aim gate 0, 0 applied
(reproduced). Candidate r2f_cand60/30: throw aim gate open every frame, X motion applied 1:1 (-1.935 rad
at 60 and 30 fps), Y applied, entry blends admitted, rifle ADS and look afterwards unchanged.
Unit test `test_throw_aim` (owner-recorded entry, closed cases: 0x1c/0x11c/0x8c/0x4c/0x40c/0x20c/0x80c at
-0.80, 0x0c at -0.97/-0.60/-0.2/-0.47/+-0.01 off, post-Blacksight release, non-consecutive estimates);
host + chroot build.sh --test pass; MinGW/Wine camera test pass; 5/5 mutants killed.
**NOT TESTED headless:** covered throw (circle did not enter cover in the scene; owner: PASS before,
code path untouched), cover<->open while throw-aiming, smoke grenade (D-pad up), throw at the
NM-4.4 lockout criteria, NM-4.2 Examine/Cover replays and underground on the R2 runtime (the change
cannot reach those profiles: exact 0x0c + -0.80 only; unit-tested), kit verify.sh (not run).
Unknown camera 0x0c a0 -0.60 seen briefly after the weapon wheel (r2g/r2f) stays closed, unidentified.

**Evidence.** Journal `$E/nm5r2/JOURNAL.md`, checkpoints CP-039/CP-040 (+ CP-041 final), batches
`$E/measure/r2_batch1..3.sh`, ops `r2_gr2_ops.sh` / `r2_gr3_ops.sh` (arg native|legacy), analyzers
`$E/nm5r1/timeline.py`, `$E/nm5r1/reconcile.py` (accepted/rejected frame classes). Owner save copy
`$E/saves-nm5abr1-owner-20261213T0253` (read-only; has grenades). The kit launcher records
`ads_trace.throw_aim` (<= 50 episodes) and `ads_trace.blacksight` in session.json.

**Next agent.** (1) Wait for / ask the owner's R2 physical result; reconcile the session with
`python3 $E/nm5r1/reconcile.py <session>/camera-trace.bin` and session.json `throw_aim`. (2) If PASS:
protect the R2 reference (read-only copy like protected-nm5abr1-accepted-a9b9703), then NM-5C (menu
pointer) and NM-5D (launcher UI) only when the owner authorizes them (ROADMAP). (3) If FAIL: record
the owner's exact steps; compare the failing segment's input word / a0 / blend in the trace with the
profile above. No Windows campaign, no push/PR/tag.

## 000. NM-5AB-R1 Blacksight (Claude Code, 2026-12-13 03:00 UTC): owner-accepted 10/10

NM-5AB owner-accepted 20/20 (owner observation; authenticated sessions
`$E/owner-test-nm5ab/sessions/20261212T231045Z-saved` and `20261212T231558Z-saved`). Protected reference
CP-036, read-only copy `$E/protected-nm5ab-accepted-d4330ac/` (ELF 784a992a, libps4gpu 1e51fd44,
70dc5ba/e4ae57e/d4330ac, kit manifest). Owner report: after Blacksight ADS stops working.
Root cause (ARCHITECTURE §12, EXPERIMENTS E-R1..R8): Blacksight's target-marker bit 0x100 in
input+0x314 stays set after the ability (setter 0xaea2d0, vtable +0x260, Blacksight update
0x55064e/0x55067f/0x551b2f); the camera reads it only with restricted 0x10; the native ADS gate and
NM-4.4 chain compared the word exactly -> every 0x12c weapon aim discarded until the next Blacksight
or respawn. Pre-existing since NM-4.2/4.4 (NM-4.4 0/819 applied), not introduced by NM-5AB.
Fix 2717a38: `input_profile()` drops 0x100 only while 0x10 is clear; during the Blacksight aim camera
(0x1c/0x11c, blend 0,1,0, a0 -1.8..-0.9) the mouse drives the right stick (`camera_mouse_to_stick`,
runtime_pad.c) until 0.1 s after it. Runtime `$E/nm5r1-runtime-2717a38` (ELF 16d527e0, lib
1e51fd44 unchanged). Kit ~/Games/order1886-nm5abr1-owner-test (copied NM-5AB state/saves; launcher
`$E/owner-test-nm5abr1/nm5abr1_owner_launch.py` records a bounded per-episode Blacksight summary).
Journal `$E/nm5r1/JOURNAL.md`, checkpoints CP-036..CP-038 (CP-038 final). Harness notes: Blacksight needs ~37 s after
load (tutorial) and the meter, one use per run; gdb slows the run and the player dies without the
unlimited-health seed (`$E/nm5r1/seed-health`); the NM-4.2 replays flake when chapter-select taps land
with F1 open (control `r1_regress3.sh`). STOP at the physical gate. Not authorized: NM-5C, NM-5D,
Windows campaign, release, push/PR.


## 00. NM-5A/5B (Claude Code, 2026-12-12 23:00 UTC): owner-accepted 20/20

NM-4.4 and NM-4.5 owner-accepted 10/10 (owner observations). Protected final NM-4 reference
CP-033 (`$E/checkpoints/CP-033.md`): ELF a6df6ae1, libps4gpu 61daa78a, entry 7d368b75, 7a8a56c,
kit ~/Games/order1886-nm45-owner-test. The owner NM-4.5 session (20261212T203630Z-native, 853 s)
recorded NO F1 cheat switch (health+ammo on from start; a kit-path check proves switches are logged
on that path), so the hot-cheat items rest on the owner's word plus the headless E-H measurements.

Implemented (70dc5ba, test fix e4ae57e): F1 tab 3 "Controls" (English; no overlay localization):
mouse input mode, sensitivity (10-500%), ADS multiplier (0.10-2.00x, default 0.60), invert
vertical axis, restore control defaults. Model: ARCHITECTURE §11. Key facts:
- One store: runtime.ini. native_mouse and mouse_ads_sensitivity are runtime-owned (launcher
  RUNTIME_OWNED_SETTINGS carries them); mouse_sensitivity/mouse_invert_y are launcher settings the
  launcher imports back from a newer runtime.ini. graphics.ini (cheats) untouched by Save.
- Launch options ORDER1886_NATIVE_MOUSE / ..._ADS_SENSITIVITY decide one launch, never saved.
- Hooks only at startup after the executable check (runtime reads native_mouse itself, before
  libps4gpu loads settings). Live switch toggles adapter_live; legacy start -> Restart badge.
- ADS read live through ps4gpu_native_mouse_ads_scale on every yaw call.
Harness: `$E/measure/run_script_v3.sh` (SEED=state dir). Caveat: the probe harness rewrites
runtime.ini from its own settings, so F1 sensitivity/invert do not survive a harness restart
(the real launcher path does: kit verification step 2). Inject polls run ~140-150/s.
Results: VALIDATION "NM-5A/5B", EXPERIMENTS E-N1..N6, journal `$E/nm5ab/JOURNAL.md`.
Kit ~/Games/order1886-nm5ab-owner-test (./play saved choice, ./native, ./legacy; one state),
launcher `$E/owner-test-nm5ab/nm5ab_owner_launch.py` (records Controls lines, saved mouse keys
before/after; fixed cheat switch parsing). STOP at the physical gate: no desktop launch without
explicit authorization. Not authorized: NM-5C, NM-5D, Windows campaign, release, push/PR.


## 00. NM-4.5 (Claude Code, 2026-12-12 17:55 UTC)

NM-4 native mouse is owner-accepted 10/10 (NM-4.4, "The mouse now works as expected"; owner
observation). Protected reference CP-031: ELF a6df6ae1, libps4gpu b41bcf72, a9b2405 + 809a7a5, kit
~/Games/order1886-nm44-owner-test (binaries unchanged; states moved by owner play). Owner sessions:
owner-test-nm44/sessions/20261212T174620Z-native (127 s, exit 0, owner close, NATIVE ACTIVE, ADS
0.6; 6 entries 97/102 blend frames admitted, 6 releases 173/173, no settled aim blocked) and
20261212T174920Z-native (84 s, exit 0, no ADS; ammo switched on in F1).

Reported regression: cheats (infinite health) need a restart. Findings:
- Cheat path = F1 Mods row -> ApplyCheatToggle -> Ps4Cheats::SetEnabled (byte-checked swap via
  runtime_guest_patch, src/probe.c) -> cheat_mask -> SaveQuality (graphics.ini) -> ApplySaved at
  start. Byte-identical to v0.2.76 on this branch (no native-mouse diff touches it); the launcher
  never writes graphics.ini. Production install = b3acad17 (pre-#104 caves); #104 caves disassembled OK.
- Owner logs: both sessions' F1 switches succeeded (mask only changes after a successful patch).
- Headless effect test (owner save, real F1 keys, hw breakpoint 0x9f9256 = player health): hot on
  and off works in A production b3acad17, B v0.2.76 tag, C NM-4, D NM-4.4 mouse off, E NM-4.4 mouse
  on, and the NM-4.5 runtime; infinite ammo (0x70c038 magazine) and one-hit (0xa1059b store) too;
  persistence across restart (applied at start, then switched off in play). NOT REPRODUCED.
- Change: 7a8a56c logs each successful F1 switch ("Cheats: <id> switched on|off during play.") so
  an owner session shows it. No behaviour change. Camera code untouched (ELF a6df6ae1 unchanged).
Kit ~/Games/order1886-nm45-owner-test (libps4gpu 61daa78a), launcher owner-test-nm45 records
session.json `cheats`. Experiments E-H0..H9, matrix VALIDATION "NM-4.5". STOP at physical gate.



Assignment: seamless native ADS transitions. Protected references: NM-4 (4948990, normal look),
NM-4.2 (3454a97, covered ADS), NM-4.3 (a90f38f + 4bf195a, uncovered ADS; runtime
`$E/nm43-runtime-4bf195a`, ELF d4894ead; kit `~/Games/order1886-nm43-owner-test`).

Owner NM-4.3 physical result (owner-confirmed, 9/10 PASS): normal look, uncovered ADS H/V,
precision, sensitivity, covered ADS, cover<->uncovered transitions, shot/crosshair all PASS.
FAIL: repeated aim/release: "when I stop aiming the camera becomes stuck for about one second".

Authenticated session `owner-test-nm43/sessions/20261212T144330Z-native` (439.1 s, exit 0, closed
by owner, identities all ok, NATIVE ACTIVE, ADS 0.6, 23808 trace records).

Measured (owner trace, `$E/nm44/rel.py`): 15/15 releases are a 30-frame (500 ms at 60 fps)
look/aim blend; all 29 intermediate frames allow=0 (neither gate), committed yaw frozen.
15 entries: 18 frames (300 ms) blocked the same way. Accumulator discards on allowed=0 and
has no re-arm delay (first settled frame applies). Legacy path (nm44legacy60): the game's own
stick step continues through every blend frame and is the weight-linear lerp of look and aim
step (50/50 frame: predicted 0.02825, measured 0.02829). So the lock is adapter-induced
(hypothesis A: neither gate accepts partial blends), not a game restriction (F rejected), not
an accumulator delay (C rejected). B and D are the same mechanism as A (no owner for the
blend); E rejected (applied motion stays applied, committed yaw follows).

Fix (commits a9b2405 + 809a7a5, `src/runtime_camera.c`): transition ownership, see ARCHITECTURE §9.
A blend frame is admitted when both endpoints are proven and the chain is unbroken on the same
controller; scale = w_look + w_aim * ADS multiplier (the guest's own stick lerp). Release/re-entry:
aim endpoint proven by an admitted settled aim of the chain. Entry: cover-aim flags, or plain 0x2c
with the endpoint parameter extrapolated from state+0xa0 on two consecutive frames; plain look
flags (aim bit trailing by one frame) wait without applying. Endpoint gates untouched.

Measured lockout (requested motion, nothing applied): NM-4.3 release 29 frames 483-519 ms, entry
17-18 frames 283-300 ms, re-entry 27 frames 450 ms. NM-4.4 (809a7a5): at most 1 frame (17 ms at
60 fps, the designed first frame of an uncovered entry; 33 ms at 30 fps). Legacy has no lock.
Protections on 809a7a5: Examine and unarmed zoom 0 admitted/applied; Take Cover totals identical to
NM-4.2/4.3 (net -0.241903). Unit: 14 transition scenarios; 30 mutants killed; build-root suites,
input regressions, MinGW/Wine camera test pass. Matrix: VALIDATION.md "NM-4.4". Experiments E-T0..T6.

Runtime `$E/nm44-runtime-809a7a5` (ELF a6df6ae1, libps4gpu b41bcf72 unchanged). Kit
`~/Games/order1886-nm44-owner-test` (entry wrapper 7d368b75, src = git archive 809a7a5, states from
the NM-4.3 kit = latest save), launcher `$E/owner-test-nm44/nm44_owner_launch.py` (adds
`ads_trace.transitions`), verification `owner-test-nm44/verification-20261212T160949Z` (native
ACTIVE, legacy ACTIVE), manifest `owner-test-nm44/KIT-MANIFEST.sha256`. NM-4/4.1/4.2/4.3 kits intact.

STOP: physical owner gate. Focused sequence in the kit's OWNER-TEST-CHECKLIST.md. NM-5 waits for
NM-4.4 to pass. NOT TESTED: pistol outside cover, other weapons, uncapped engine rate, cinematics,
QTEs, F1, headless checkpoint reload in NM-4.4, real controller switching (unit only).

## 00. NM-4.3 (Claude Code, from 2026-12-12 09:45 UTC): LATEST, read first

- Owner NM-4.2 physical (session `$E/owner-test-nm42/sessions/20261212T093456Z-native`, 202 s, native
  active, identities OK): normal PASS; ADS **from cover PASS** (all sub-checks); ADS **outside cover FAIL**.
  Covered ADS is now a protected reference (ROADMAP.md).
- Trace reconciliation: settled aim (blend 0,1,0) appears with two profiles only. 0x6c: 782 frames,
  610 applied (fl 0xb), the rest no motion that frame. 0x2c: 169 frames, all blocked (fl 0x0), four
  owner-started aims (40.9 s, 58.4 s, 86.6 s, 191.4 s), each entered from normal look with the 0.5 s blend.
  The production hook does not record discarded motion, so the trace cannot show mouse during them.
- So bits 0x40/0x80 track **cover** (pistol cover 0xac, carbine cover 0x6c), not the weapon as
  NM-4.2 assumed; uncovered weapon aim is 0x2c, which unarmed zoom (Underground/tunnel) shares.
  Settings pair state+94/98 at settled aim (gdb proof logs): unarmed zoom (−0.3,−0.47) = Examine;
  cover pistol (−0.2,−0.47); cover carbine (0,0.4); hit/down camera (−0.5,−0.54); constrained (−0.5,−0.4).
- `nm43open1-20261212T094043Z`: ambush kills the headless player after leaving cover (black shots).
  `nm43tc1-20261212T094607Z`: Take Cover tutorial before equipping = unarmed zoom 0x0c (−0.3,−0.47).
- **Root cause (`nm43open2-20261212T095035Z`, gdb `nm_gdb_gate43.py` with full aim dumps `aimdump.bin`)**:
  with L2 held the carbine aimed from cover (0xac, (−0.2,−0.54)) then, cover broken, aimed in the open with
  **0x2c, (−0.5,−0.54)** for 1.8 s (shot 7b: standing, carbine raised). NM-4.2 had mislabelled this "hit
  camera". 0x40/0x80 are cover bits (carbine shows both). 0x2c is shared with unarmed zoom.
- Discriminator (dump diff over 4 armed vs 5 non-armed groups): the camera parameter **state+0xa0 = −0.07f
  (0xbd8f5c29) in every weapon aim** (pistol cover, carbine cover 0x6c/0xac, carbine open 0x2c), −0.2f in
  unarmed zoom (Underground, tunnel, tutorial) and Examine, −0.47f constrained. Same scene contrast: Take
  Cover tutorial unarmed −0.2 vs pistol −0.07. (ctl+0x12c 0.001 vs 0.1 also separates but is runtime state.)
- Fix **a90f38f**: cover rule unchanged (protected); plain 0x2c admitted only with state+0xa0 in (−0.072,−0.068).
  Unit cases + mutants `open-aim-parameter-ignored`, `open-aim-lost`, `open-aim-unarmed-band`; build.sh --test
  and input regressions pass. Diag runtime `$E/nm43-runtime-a90f38f` (ELF 62867a35…).
- Validation (a90f38f): see VALIDATION.md "NM-4.3 validation matrix" and EXPERIMENTS E-C0…C5.
- Commit 4bf195a: trace flags bits 16-31 = state+0xa0×10000 (diagnostic only). build.sh --test, input
  regressions, MinGW/Wine pass. Runtime `$E/nm43-runtime-4bf195a` (ELF d4894ead…). Final-ELF owner-save run
  `nm43final1-20261212T102810Z`: open 0x2c 158/159 applied, a0 −0.07.
- **Owner kit (physical gate)**: `~/Games/order1886-nm43-owner-test` (`./native [--ads-sensitivity X]`,
  `./legacy`, `OWNER-TEST-CHECKLIST.md`: normal → covered ADS → uncovered ADS → covered again), states from
  the NM-4.2 kit, launcher `$E/owner-test-nm43/nm43_owner_launch.py` (`ads_trace.settled_aim` per profile,
  cover/open, a0), verification `verification-20261212T102308Z`, `KIT-MANIFEST.sha256`. NM-4 shortcuts and
  NM-4.1/NM-4.2 kits unchanged (NM-4.2 = protected covered-ADS reference).
- **STOP: waiting for the owner's focused physical result.** On report: newest session's
  `ads_trace.settled_aim`; a blocked key shows the profile and a0 to investigate (e.g. another weapon).
- NM-5 requirements recorded in ROADMAP.md; do not start them yet.

## 0. NM-4.2 (Claude Code, 2026-12-12 from 08:35 UTC): LATEST, read first

- Physical NM-4.1 result (owner): normal 8/8 PASS; ADS horizontal/vertical/sensitivity FAIL
  ("crosshair cannot be moved"). Authenticated session: `$E/owner-test-nm41/sessions/20261212T083105Z-native`
  (80.3 s, source ee5404f, ELF 88bbd95b, NATIVE ACTIVE, Playthrough01 loaded, closed by user).
  The NM-4 desktop shortcuts were not used (no new NM-4 session).
- Why automated ≠ physical: every NM-4.1 armed proof was a **pistol aim from cover** (`input+0x314`
  = 0xac) or the scripted constrained aim (0x1c + `state+94/98` = (−0.5,−0.4)). The owner's save
  (snapshot `$E/saves-nm41-20261212T0832`, kit Playthrough01 sha 44c1c18e) is the rebel-ambush
  firefight with the **carbine**; L2 there settles at blend (0,1,0) with input **0x6c**, settings
  pair (0,0.4). NM-4.1 matched 0xac exactly → every frame discarded (`guest_accepts_ads`). Runs
  `nm42owner1-20261212T084320Z` (gate census, gdb `nm_gdb_gate42.py`), `nm42gate1-*` (Take Cover:
  "leaving cover" by ly/lx did not leave cover; all aims 0xac).
- Bit semantics from the controller itself (`$E/private/fun_adfc70.s`): 0x20 = aim (branch at
  `ae1385`, aim-assist select `(f&0xa0)==0x20` at `ae1e04`); 0x10 = restricted/scripted input
  (`adffb2`, `ae0f1f`); 0x400 switches the pitch source (`ae1b80`); bits 0/1 stick activity.
  Measured: 0x0c idle/pre-equip, 0x8c armed pistol in cover (no aim), 0xac pistol aim (cover),
  0x6c carbine aim (open), 0x2c unarmed zoom and hit/down camera (with (−0.5,−0.54)), 0x1c Examine/constrained.
- Fix (commit 122ae14): weapon aim admitted iff `(f & ~3 & ~0xc0) == 0x2c && (f & 0xc0) != 0`
  (+ unchanged blend (0,1,0) and the 0x1c constrained exception). Unit tests + mutants
  `weapon-bit-ignored`, `rifle-aim-lost`; `build.sh --test` all pass in the Ubuntu root
  (`$E/owner-test-nm41/build-122ae14.log`; identity step fails in chroot as always).
- Diagnostic runtime `$E/nm42-runtime-122ae14` (ELF cc54d710…, libps4gpu b41bcf72 unchanged, diag wrapper).
- Verified headless on the owner save: `nm42rifle4-20261212T090525Z` (3 s stream `nm42_stream3s.txt`
  from L2 press): 34 admitted ADS frames (trace flag 0xb), added −0.1908 rad, committed yaw
  4.6628→4.4769 and pitch moved; shots 3a→3b show the reticle view turning. The ambush breaks
  aim after ~0.5 s (hit camera 0x2c, blocked). Earlier short-stream runs rifle1–3 explain timing only.
- `$E/scripts/drive_nm.py` gained `NM_SAVES=<dir>` (read-only source copied per run).
- Regressions on 122ae14 (replay of Astra's ops, `$E/measure/nm42_regress.sh`): `nm42ex-20261212T091052Z`
  Examine 281 blocked frames, no ADS application, one normal +0.13823 after release (= E-A20);
  `nm42cover-20261212T091403Z` same applied sequence as E-A21 (normal ±0.13823, ADS 0.6× ±0.082938,
  identical sweep/stream totals; only frame batching differs).
- Commit 3193254: trace word 2 = `input+0x314` | look blend×200 <<16 | aim blend×200 <<24 (trace only).
  `build.sh --test` pass (`$E/owner-test-nm42/build-3193254.log`), `tests/run_input_regressions.sh`
  pass (-Werror, mutants killed), MinGW static camera harness passes under Wine (`wine-3193254.log`).
  Diag runtime `$E/nm42-runtime-3193254` (ELF 56526e63…). Final-ELF owner-save run `nm42final1-20261212T092516Z`:
  45/45 settled carbine ADS frames applied (0.2523 rad), hit camera 0x2c and idle blocked.
- **Owner kit (physical gate)**: `~/Games/order1886-nm42-owner-test` (`./native [--ads-sensitivity X]`,
  `./legacy`, `OWNER-TEST-CHECKLIST.md`), launcher `$E/owner-test-nm42/nm42_owner_launch.py` (records
  bounded `camera-trace.bin` and `session.json["ads_trace"]` incl. `settled_aim_blocked` profiles),
  sessions in `$E/owner-test-nm42/sessions/`, `KIT-MANIFEST.sha256`, verification
  `verification-20261212T092005Z` (native ACTIVE, legacy ACTIVE; `…T091948Z` = wrong state-root, kept).
  NM-4 desktop shortcuts and the NM-4.1 kit are unchanged.
- **STOP: waiting for the owner's focused physical ADS results.** On report: read the newest session's
  `ads_trace`; a non-empty `settled_aim_blocked` names the next unadmitted profile (verify reticle,
  legacy stick and committed pose before admitting it; never relax the blend gate).

## 1. Where things stand (NM-4.1 history)

| Item | State |
|---|---|
| NM-4 reference baseline | commit `4948990` (code identical to `70e57cb`), local branch `research/native-pc-mouse-nm4-baseline`; checkpoint `$E/checkpoints/CP-015.md` |
| Owner physical test (owner-confirmed, not measured) | normal mouse movement **8/8 PASS** ("feels like a native PC shooter"); cover, controller/mouse switching, F1/Insert/F7–F10, Alt-Tab, cinematics/QTEs, checkpoint reload, shutdown PASS; **ADS FAIL** (no rotation while aiming); pause-menu mouse not functional (NM-5). `$E/owner-test/OWNER-RESULTS-NM4.md` |
| Independently recorded | session `$E/owner-test/sessions/20261212T064042Z-native/` (activation line, hashes, settings) |
| NM-4.1 | **GO for owner physical testing only**. Runtime `ee5404fe6fbf7dbe8b15b34bacf5a73b76e15123`; CP-024 is documentation only. No owner results on this kit yet. |
| Owner kits | `~/Games/order1886-nm41-owner-test/{native,legacy}`; NM-4 and its shortcuts unchanged |

**Stop here until the owner reports.** In `~/Games/order1886-nm41-owner-test`, the owner runs
`./native` (or `./native --ads-sensitivity 0.8`) and compares `./legacy`. See
`OWNER-TEST-CHECKLIST.md`. Kit states are isolated. Sessions and manifest under
`$E/owner-test-nm41/`. The desktop shortcuts still select NM-4.
Both variants are private research artifacts, not release candidates.

## 2. NM-4 adapter recap (source)

`src/runtime_camera.c` / `.h`: verifies 4 SHA-256 code ranges of CUSA00785 01.02, then redirects two
`call` sites inside the camera controller `FUN_00adfc70` through stubs into `camera_hook()`:

| Axis | Call sites of the integrators inside FUN_00adfc70 | Hooked by NM-4 |
|---|---|---|
| Yaw (`FUN_00adcb60`) | `0xae0eec`, **`0xae11e7`**, `0xae21fb` | only `0xae11e7` |
| Pitch (`FUN_00add560`) | `0xae1b48`, **`0xae1c83`**, `0xae2218` | only `0xae1c83` |

Static reading (`$E/private/fun_adfc70.s`, objdump of the guest image; not committed):
- `0xae0eec`: follows a smoothing/spring block on `ctl+0x100/+0x104/+0x108`, passes `&local` (yaw
  value) and writes the result to `ctl+0x124`: a state-maintenance/blend path.
- `0xae21fb` + `0xae2218`: under `test $0x10,%r12b` and `!(ctl+8 & 0x20)`; call yaw then pitch with
  `ctl+0xd0`/computed pitch, and on success set flag `0x20` and copy `+0x120→+0x124`,
  `+0x130→+0x134`: a one-shot snap/re-sync (clamp to a target), not per-frame integration.
- `0xae11e7` / `0xae1c83`: the per-frame stick integration (proven NM-4, D14).
Measured in the early **yaw** census: `0xae0eec`, `0xae1b48`, `0xae21fb` had zero hits
(adssites2/3). The later armed E-A10 census confirmed both hooked sites together.

Historical NM-4 `guest_accepts()` (now `guest_accepts_look()`): first float at `rsi`
must be within 0.999…1.001. That endpoint remains unchanged. See §4 for the separate ADS gate.

## 3. NM-4.1 findings (all headless, gamescope, runtime `$E/nm4-runtime-70e57cb`)

1. **Owner save is unsuitable for ADS**: it resumes in a dining-room stealth crouch; L2 there gives a
   shoulder view with no crosshair (no weapon aim). Runs `adsdisc1/2`, `adssites1/2`. There L2+mouse
   rotates normally through `0xae11e7` (weight 1). Early test inputs had net-zero motion; use
   `$E/measure/inject_right1200.txt` (`60 20 0` = 1200 counts right, ≈79° native).
2. **Chapter I "Always a Knight" → scene "Take Cover"** via chapter select. Navigation ops in
   `$E/measure/nav_takecover.txt`. Correction E-A7: the initial under-fire L2 shoulder zoom
   reproduces the closed gate, but the game still requires Circle, wait 10 s, D-pad Left to equip.
3. **Native mode during pre-equip zoom (run `adssites3-20261212T072314Z`)**: the hooked yaw call
   still runs ~60/s with the same `ctl`, but `allowed` drops to 0. Normal look before L2:
   1200 counts turned committed yaw 1.545 → 0.163 rad. See E-A9/10 for actual armed proof.
4. **Legacy pre-equip zoom (run `adsgate1-20261212T072810Z`, gdb `nm_gdb_adsgate.py`)**: on L2 the
   normal camera's blend weight ramps 1→0 in ≈0.5 s; it stays 0 during zoom and ramps back 0→1 on
   release. Same ctl `…f1f508`, state `…f20448` (addresses vary per run). **Correction:** the input
   here was a short *legacy mouse* burst, not a sustained stick. The small yaw change does not
   establish a hidden controller. The gate still protects Examine; do not simply relax it.
5. **Excluded in E-A6**: a second direct caller of `FUN_00adfc70` at `0x6a1dc6`
   (`$E/private/dis_680000.txt` line 33116), inside the aim-driver code range (`FUN_006a1050` init,
   `R7AimInputDriver` / `R7MonocularAimInputDriver`; vtable `0x1636380`; add-angle candidates
   `FUN_006a28d0/2b70/2e10` add a float to `this+0x448/+0x44c/+0x450`). No hits during L2.

Rejected hypotheses so far: separate yaw integrator call sites (`0xae0eec`/`0xae21fb` never hit);
accumulator disarmed in ADS (arming in `gpu/shim/window.cpp:UpdateNativeMouse` is ADS-independent);
injection not delivered (consumed files `inject.txt.consumed-2` exist, normal phase applied).

## 4. CP-017 — recovered caller census, 2026-12-12 UTC

`$E/measure/adscallers1-20261212T073243Z` finished. Confirmed GDB 435908 and child 436047
against the wrapper, script and run-specific prepared image before the driver quit; both gone,
probe exit 0. No process action required. See EXPERIMENTS E-A6. **Zero** `0x6a1dc6` hits;
the other three sites each ran 4,637 times. `0xae11e7` processed sustained RX in the L2 window.
Do not infer that the normal blend going to zero disables that integrator. The first three
weights select response curves in one controller (`0xadfcef…0xadfda5`, `0xae0665…0xae0798`).
Examine D19 also reaches (0,1) so those two weights alone are NOT a safe ADS test.

CP-018: `adsproof1-20261212T073812Z` and `examineproof1-20261212T074220Z` finished (E-A7/8).
Both show the same response weights; Examine has scripted input flag 0x10. Compare against actual
equipped aim, not pre-equip zoom. See `$E/scripts/nm_gdb_adsproof.py`, run `ops.txt`, `gdb/proof.log`,
`gdb/proof.bin` and `run-work/shots/`. D21 snapshots plus D14 accumulator-only interventions;
no matrix or committed-output writes. Records `<dIQQQf` (time, phase, ctl, settings, input,
yaw step) then 0x840 ctl, 0x400 settings, 0x318 input bytes. The yaw target is already copied
to a local at the yaw call; a write there springs back. See E-A7.

CP-019: `equipproof1-20261212T074319Z` and `equipstick1-20261212T074816Z` complete. E-A9/10
supersede all interpretations of L2 alone as armed aim. **Use the latter ops.txt** through
Circle → wait 10 → Left → wait 3 → R2 → wait 3 → L2. `nm_gdb_equipped.py` records at entry,
same layout with step slot unused, actual steps in proof.log. Both axes, ammo 8→7, recoil,
impact. The `free` shot is still from cover.

Same two calls and hashes. Hook receives rdi/rsi/rdx unchanged, rcx saved xmm0, r8d axis.
NM-4 normal gate unchanged. First ADS profile: exact (0,1,0) AND `input+0x314 & ~3 == 0xac`.
No new GPU ABI: apply `ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY` (0.05…20, default 0.6) in shared
C after one take, before stashing pitch. Trace flag bit 3 = ADS. Unknown aim profiles fail closed.

CP-020: private Ubuntu build and separate `~/Games/order1886-nm41-owner-test` staged, source
and hashes in VALIDATION.md. `tests/run_input_regressions.sh` and MinGW/Wine passed, including
unknown-image fallback. Evidence `$E/owner-test-nm41`. First menu run selected V-Sync **On**
when already On: not persistence evidence. New wrapper smoke uses Left, then restart with 0.8.

CP-021: E-A11…14 (EXPERIMENTS.md) and VALIDATION.md. Take Cover 60 Hz: 0.6× both axes,
tiny/flick/stream, recoil, impact, stick then mouse, normal return and two re-entries.
E-A14 **actual** Examine negative with no replay. E-A12 verifies overlay, pause and hotkeys,
not focus loss. E-A13 is an unarmed tutorial camera replacement, not a menu checkpoint restart.
`$E/owner-test-nm41/verification-20261212T075754Z`: native twice, changed V-Sync survived
restart, legacy unaffected. `KIT-MANIFEST.sha256` and `JOURNAL.md` there in the parent directory.

CP-022: E-A15…18. 30 Hz 0.8×, simultaneous pad and native, transition discard and normal
return confirmed. No sustained focus loss under gamescope. No reticle in Good Times or
Underground. Take Cover remains in cover; returned to title and resumed, no stale ADS.
IV → Left Behind has a brief scripted reticle after the cinematic and no mouse response
on `4bccae8`. All 12 initial kit and 33 session hashes OK.

CP-023: E-A19 proves the reticle is controllable, not a cinematic lock. Admit the second
verified profile only at full aim: 0x1c ignoring stick bits AND exact `state+94/+98`
(−0.5,−0.4). Never rely on `ctl+8`: at clamp it matches Examine.

CP-024: final results in EXPERIMENTS E-A20 onward and VALIDATION CP-023. New build passed
`tests/run_input_regressions.sh` (785 reference vectors, 12 mutants), MinGW/Wine camera
harness, Chapter I Take Cover and IV Left Behind diagonals, recoil and reticle checks.
Constrained yaw: E-A23 requested −1.493 rad, committed −0.348, reversed +0.082938.
Rooftop Examine still rejects motion. Final kit `verification-20261212T082113Z` verified
hashes, native/legacy selection, 0.8 override, F1 save and restart. Unknown images:
legacy fallback. Unknown aim profiles on supported images: mouse discarded, not emulated.
Use the explicit legacy wrapper for those and collect scene, stance and weapon details.

## 5. How to run experiments

Runner (new dir per run, never reused): `$E/measure/run_script_v2.sh <label> <trace|1|off> <runtime-dir> "<ops>" [fps]`
- ops from `$E/scripts/drive_nm.py` (`wait`, `tap cross|down|right`, `gshot NAME`, `copy SRC DST`,
  `touch PATH`, `quit`); `$O` = run dir, `$W` = run-work dir; pad file `$W/pad.txt`
  (tokens like `l2`, `rx=230`; empty file releases); mouse injection file `$O/inject.txt`.
- Extra env: `export EXTRA='--env ORDER1886_NM_GDB=$O/gdb --env ORDER1886_NM_GDB_SCRIPT=<script> ...'`
  (must be exported; use diagnostic wrapper `$E/nm41-runtime-ee5404f`, never the kit for GDB).
- Outputs: `trace.bin` (32-byte records `<d f f f f I I>`: t, step_in, added, committed yaw `ctl+0xd0`,
  pitch `ctl+0xcc`, flags bit0 applied, bit1 gate allowed, bit2 seen (trace mode), bit3 ADS), `run/native.log`,
  `run-work/shots/*.png`, `gdb/*.log`.
Historical **unarmed** census, NOT an ADS test (for armed aim use E-A10 `ops.txt`):

    M=~/Projects/order1886-native-mouse-evidence/measure; RT=~/Projects/order1886-native-mouse-evidence/nm4-runtime-70e57cb
    export EXTRA='--env ORDER1886_NM_GDB=$O/gdb --env ORDER1886_NM_GDB_SCRIPT=nm_gdb_sites.py --env ORDER1886_NM_SITES=0xae11e7,0xae0eec,0xae1b48,0xae21fb'
    $M/run_script_v2.sh adssitesN 1 $RT "$(cat $M/nav_takecover.txt)"' touch $O/gdb/phase/1-normal copy '"$M"'/inject_right1200.txt $O/inject.txt wait 4 copy '"$M"'/pad_l2.txt $W/pad.txt wait 2 touch $O/gdb/phase/2-ads copy '"$M"'/inject_right1200.txt $O/inject.txt wait 4 touch $O/gdb/phase/3-adsend copy '"$M"'/pad_none.txt $W/pad.txt wait 3 quit'

Build (Ubuntu 24.04 root): `$E/scripts/enter-nm.sh`, then `CC=clang CXX=clang++ bash build.sh --test`
(identity step fails in the chroot; write identity on host). Unit tests: `tests/test_runtime_camera.c`.

## 6. At the physical gate

1. Wait for owner feedback, compare session activation and identity against VALIDATION.md.
2. Recheck normal 8/8, standing and other aim profiles, physical pad switching, actual Alt-Tab,
   direct checkpoint restart, QTEs and normal in-game exit. Headless gamescope kept X focus;
   title/resume replaced the controller, but Restart From Checkpoint was disabled.
3. Unknown profile? Require reticle, legacy stick and committed pose evidence before changing
   recognition. Do not weaken the blend gate or patch presentation matrices.
4. NM-5 (pause-menu pointer): architectural discovery only (Iggy/Flash UI, `-dbgmenumouse`, engine
   mouse device `0x90df80`, `sceMouseRead` stub `src/runtime_services.c`); no implementation.
