# NM-6 — consolidated Linux qualification (private, Issue #109)

**NM-6 reopened as NM-6-R3 (CP-105); NM-6-R3-B implemented and awaiting physical acceptance (CP-113): BUG-01 and BUG-03 fixes are committed and reviewed, BUG-02 remains open; v0.2.77 still blocks. See [NM6_R3.md](NM6_R3.md).** NM-6-R1 owner 9/9 (CP-091) stands for its tested scope. NM-6-R2 deferred, not implemented, and not a release blocker (CP-093). `PASS` applies only to the cited revision and scope. `$E` is the private evidence root in [OMP_RESUME.md](OMP_RESUME.md); no game data or raw traces are tracked.

## Physical references and reuse

| Ref | Tested source / ELF / GPU (short SHA-256s for binaries) | Owner result and independent evidence |
| --- | --- | --- |
| R4, CP-050 | `9a8075be56` / `44b4853d` / `1e51fd44` | 10/10. Authenticated `20261213T053443Z-saved`: native active, 493 applied settled rifle ADS updates, 217/217 blend updates admitted. Enemy position, chosen retail option and specific grenade/Blacksight events are owner observations. |
| R4A, CP-060 | `42ee88f279` / `b8aeb763` / `07b8e466` | Accepted **for continued development**, not full R4A. `20261213T084549Z-saved`: native owner and 783 in-scope Off updates zeroed; F1 cheat changes recorded. Separate throwables proof below. |
| Original menus, CP-072/075 | `474dbc1e8b` (pause/capture) then `b6a0b0df5e` / `9672edc0` / `6d130e8c` | Owner 12/12 then 16/16. `20261213T152404Z-native`: 12 pause cycles and 569 applied ADS samples. `20261213T155209Z-native`: actual title/pause/settings accept pulses, off-row refusals and 103 ADS samples; visual behavior and held/double-click results are owner reports. |
| Special menus, CP-081 | `1031653746` / `42e78722` / `e0bd4ea5` | Owner 12/12 after the CP-079 14/16 failure. `20261213T164543Z-native`: Gamma updates, chapter 0→1→2→1 and no chapter accept; no camera samples. Visible Gamma, Cancel/Confirm/persistence and look/ADS are owner reports. |
| Launcher NM-5D, CP-084 | `1bf761a61b` / `42e78722` / `a9a6d656` (packaged) | Owner 8/8. One launcher boot: Native effective, ADS changed to 2.00x in F1 and persisted without stale overwrite. No recorded reopen/relaunch. The no-game worker/UI probe covers the round trip and Restore Defaults in isolation. |
| NM-6 CP-086 | `ff5d22daf5` / `42e78722` / `a9a6d656` | Owner reported 17/18 PASS, launcher/F1 round trip NOT TESTED, and repeated Next clicks failed (general menu navigation partial). Authenticated launcher boot and limits below (CP-087). |
| NM-6-R1 CP-090/091 | `ca31bdfe7b` / `1d88b1c7` / `7e487d55` | Owner 9/9 on the sealed Noble package. Diagnostic boot authenticated; launcher, worker and wrapper byte-match CP-086. |

CP-086 delta from CP-084 was test pacing/mutations, launcher catalog and CPython license discovery, not runtime/GPU behavior. NM-6-R1 changes only chapter press routing, the release invariant on chapter value acknowledgement and its diagnostics/tests. CP-050 predates R4A's reader and NM-5C's SDL ownership changes; CP-075 predates special widgets; CP-081 exercises them, and NM-5D changes settings I/O and F1 copy. Carry accepted evidence only within these boundaries. No new gameplay or scheduler work is in R1.

## Requirement matrix used for CP-086

| Requirement | Accepted observation / automated evidence | CP-086 test plan (outcomes below) |
| --- | --- | --- |
| Native normal horizontal/vertical look, conventional ADS, sustained rotation entry/release, near and outside enemy aim | R4 owner and trace; camera/core/mutants; CP-075 applied ADS telemetry | One combined combat/rotation smoke, no repeat of R4 campaign. |
| Covered/uncovered aim, rapid re-entry and weapon switch | NM-4.4 owner covered/uncovered; R4 owner and camera blend tests. No final-candidate switch measurement. | Check covered and uncovered ADS, rapid re-entry and one switch. |
| Grenade aim/cancel/throw and Blacksight→rifle ADS | R4 owner; R4A owner grenades work, not stepwise; camera gates/scope unit tests | Each transition once, test that F1 policy does not interfere. |
| Checkpoint reload; cinematic and QTE input | NM-5A/B reload preserved values; adapter guards reject closed profiles. No physical cinematic/QTE result in the cited gates. | One reload; cinematic and QTE when accessible. |
| Conventional Aim Assist Off, Auto and On; hot application near a target | R4A isolated reader compared nonzero stock terms copied vs zeroed live; hardware owner session proves Off only. Unit boundaries separate conventional policy from stock outside scope. | Native Off→Auto→On→Off in one encounter. Record actual assistance separately from badges; insufficient stock terms = incomplete. |
| Controller, ownership under simultaneous devices, Native→controller→Native, idle/drift | `test_runtime_aim_assist`, real pad sample bridge tests and prior scripted proof. No physical mixed-input R4A run. | Connected physical pad and native mouse; Auto follows actual owner with retail On, switches both ways, and ignores drift/F1/menus. Check controller Off/On too. |
| Legacy mouse; retail option preservation with retail Off | R4A unit and prior instrumented legacy path, live stock flag unchanged by F1 in CP-060 backend proof; no full physical legacy/retail-Off pair. | Legacy Auto follows stock Off and On; Native/controller Auto with retail Off; F1 On overrides conventional behavior without altering retail setting, including restart. |
| F1 Controls, live sensitivity and ADS multiplier, vertical inversion, defaults and persistence | NM-5A/B live measured angles, save/reload and split settings; R4 owner sensitivity; NM-5D owner 8/8 and no-game probe. R4A default is Auto; F1 restore and restart not separately recorded on that candidate. | Live sliders/inversion, F1 Restore Defaults only resets its documented keys, nondefault Aim Assist survives exit/restart. |
| F1 open/close/capture, Insert, R3+L2, keyboard/controller, F7–F10 | CP-075/081 and NM-5D owner observations; pad/menu/capture tests. No full final hotkey/device telemetry. | Exercise F1/Insert/R3+L2 and F7–F10; check no leaked gameplay inputs and normal keyboard/pad controls. |
| Infinite Health, Infinite Ammo, One-hit Kill, and graphics.ini vs runtime.ini | NM-4.5 effects E-H1/H2/H3, runtime switch tests; NM-5A/B split persistence; CP-060 hot control evidence (not all effects). | Brief in-game on/off and settings isolation smoke. |
| Infinite Throwables | `42ee88f279`, CP-057/058: 15 aimed throws retain grenade with cheat on; off clears it; CP-060 owner accepted behavior. | One on/off regression smoke. Keep the unconfirmed pickup anomaly internal; do not reopen without new evidence. |
| Original title/pause menus; hover/click, confirmations, wheel/back | CP-072/075; menu mirror/hook/unit and no-game frontend proof; original confirm actions remain authoritative. | One title and pause check, one confirmation (cancel), wheel and right-click. |
| Special menu controls, Gamma and chapter navigation | CP-081 owner/telemetry; isolated retail Gamma setting and renderer read proof; no chapter accept dispatch. | One slider or Gamma plus chapter arrow without chapter start; no need to redo all special widgets. |
| Cursor ownership, repeated pause/resume, no click-through, Wayland fractional fullscreen and Alt-Tab | CP-075/081 along with matching 2560×1440 drawable/swapchain in CP-081; synthetic viewport and SDL input tests. | One held/double click on Resume, second pause cycle and Alt-Tab in pause/gameplay; cursor hides and gameplay look/ADS recover. |
| Launcher integration, shared runtime.ini, migration/invalid keys, stale saves and launcher↔F1 synchronization | CP-084 (owner and partial boot), launcher/F1/worker tests, frozen-worker UI probe; old settings migrated, unknown keys preserved; graphics and cheats separate. | Configure via packaged launcher, Play/F1 compare, change settings live, exit/reopen to show changes, relaunch. |
| Native/Legacy request vs effective and launch precedence | CP-084 Native activation and automated NM-5A/B override/restart tests; NM-5D launcher/F1 round-trip tests. No renderer change. | Start Legacy then request Native; require restart badge, next boot actually Native. Public default remains Legacy. |
| Launcher paths, graphics, mods and updates | Existing packaging smoke checks restricted PATH/relocation, saved settings, update preflight and UI/worker protocol; updater tests are not an installed Windows update. | Preserve selected game/update paths, graphics and bindings. Do not install an update in the owner kit. |

## CP-086 owner result and telemetry (CP-087)

Only launcher boot `20261213T204348.090161Z` recorded (120.45 s, exit 0, normal close). CP-086 package and boot receipt authenticated. Boot logs show Native effective, the Aim Assist reader, native camera adapter and 11 original-menu hooks installed, startup F1 Off at 125%/2.00x/invert off, then Infinite Health and One-hit Kill switched off. `runtime.ini` byte-matches the launch snapshot; `graphics.ini` differs in the cheat list only. No `./play` session or per-event traces were recorded. Actual per-frame assist terms/effective ownership, Off/Auto/On and device/Legacy transitions, retail preference preservation, camera and menu inputs are **not independently verified from this boot**. Earlier instrumented CP-060/backend findings still stand.

| Scope | Owner report and qualification |
| --- | --- |
| Aim Assist and input | Off, On, Auto (Native and physical controller), device switching, hot F1 switching, Legacy, and original retail option preservation reported PASS. No trace or saved change identifies those transitions; the final saved values do not disprove live round trips. |
| Gameplay and settings | Rotation/ADS, grenades/Blacksight, all four cheats, safe Pause/Resume, live F1/sensitivity, Defaults plus restart persistence, fullscreen/Alt-Tab, checkpoint loading/cinematics/QTEs reported PASS. Boot log substantiates only the items listed above. |
| General native menus | Recent repeated Next failure qualifies the general pass as partial. Do not repeat the accepted full menu and gameplay campaigns. |
| Launcher↔F1 | NOT TESTED in NM-6. NM-5D 8/8 and isolated UI/worker evidence retained, not counted as a new physical pass. |

## NM-6-R1 focused correction and retest

CP-081 trace authenticated and saves byte-match CP-087: two stock Right actions about 675 ms apart advanced 0→1→2 and Left returned to 1. The retail shared D-pad handler is the same path as keyboard/controller navigation; its current chapter index and bounds checks are separate from checkpoint Up/Down. This is evidence against a one-step progression cap in that save, not a new physical keyboard/controller test. No owner click-count timeline exists for CP-086.

The packaged CP-086 window reproduced a missing second/third action on the same arrow after discrete SDL releases: it rejected multi-click counts before hit-testing. R1 carries the distinction through the pointer bridge so only an enabled chapter arrow can use a repeat; holds, stale events, confirmations, progression locks and the neutral sample between direction presses stay guarded. Stock chapter publications refresh rows and the pointer generation. Same no-game KWin replay on R1: 10/10, including left/right repetition and alternation, boundary, off-arrow and no checkpoint accept. Focused C/C++ menu/hook/pointer/pad/mouse/camera/Aim Assist and 27 Python cases passed. Clean Noble build and portable smoke passed, including LTO; exact artifact hashes and journals in CP-090. No game was started in R1.

Kit `~/Games/order1886-nm6-r1-linux-qualification/`, `KIT-MANIFEST.sha256` `748bcf6e`. Follow its physical checklist for repeated next/previous/alternation, boundaries and locks, no activation or checkpoint move, reopen, Gamma and ordinary menus, launcher↔F1 and camera/ADS recovery. `./play` records the detailed traces; `./launch` uses normal boot logs.

**CP-091 reconciliation.** Owner reports all nine checklist items PASS. Authenticated
diagnostic boot `20261213T212206Z-saved`, 167.86 s, exit 0: ten Next and nine Previous
actions (18 grouped), 0→9→0 then reopen and Next to 1, two left-endpoint refusals, and
only horizontal arrow pulses. An explicit on-row accept is a separate dispatch. Camera:
502 normal and 381 ADS applications, six entries and six releases. Gamma and full lock
coverage remain owner observations. The launcher handoff is recorded after normal exit;
no additional boot or changes to Controls values were logged, so the bidirectional round
trip is an owner pass, not a telemetry-confirmed pass.

Aim Assist trace is F1 Off only; the stock setting was On, and all 327 recorded in-scope
term updates were effectively Off. The only ownership change was none→Native. Do not
upgrade the CP-086 owner reports of Auto, On, mixed devices, Legacy or stock preference
transitions based on this trace. CP-087 and CP-090 remain unchanged; CP-091 links the
immutable kit and new protected session archive.

## NM-6-R2 archived audit (CP-092); deferred (CP-093)

Verified the stock slot enum, script registrations and separated action-intent, request
and equipped-slot paths against the accepted R1 prepared executable/container. The audit
did not establish an authoritative player equip acknowledgement or protected-state
invalidation signal. No input implementation, wheel test passes, or R2 calibration kit.
See the [architecture findings](ARCHITECTURE.md#18-nm-6-r2-stock-weapon-selection-audit)
and `$E/nm6/R2-INVESTIGATION.md`.
The owner removed wheel cycling from v0.2.77. Preserve CP-092; do not start NM-6-R2A.

## Packaging and automated qualification

- `$E/nm6/regress-20261213T184549Z/input.log`: input regression suite exit 0, including the guarded camera mutations and input/ownership checks. C/C++ CPU test outputs in `build-test.log` passed through menu/viewport checks; the command exited 1 in the subsequent receipt step because a linked-worktree `.git` target is not mounted in the old chroot. The independent checkout below produced the receipt normally. Broad host Python invocation was not green (624 tests; 37 failures, 17 errors, 9 skipped): test imports, missing Noble runtime DSOs on Arch and unrelated renderer/toolchain/glyph failures, plus the corrected launcher catalog failure. Do not label it an all-suite pass or use it to qualify renderer/glyph work.
- Focused verification after changes: 65 Python localization/catalog/launcher/F1/worker tests and 11 packaging/receipt/RecompLauncher tests passed (`catalog-check.2Vl2dl.log`, `notice-check.b73Hsp.log`). Go launcher, updater and update-host packages passed (`go-check.svYfVU.log`). No-game browser probe against the rebuilt frozen worker persisted Native/150/80/On, showed 120% effective ADS on reload and reset to 100/60/off/Auto without changing Native (`ui.7MbCiE/run`). See CP-086 for exact artifact hashes.
- `$E/nm6/noble.eUkvBs/build.log`: clean detached checkout including six pinned submodules, Ubuntu 24.04 glibc 2.39, clang/LLVM 18, SDL3 3.2.30, fmt 9, Go 1.25.5, standalone CPython 3.13 and CI-pinned worker dependencies. Fresh native build, verified 163 GPU objects and link with LTO (PGO off), release-tagged Go launcher source build with the shipped frontend, frozen worker, bundled closure (118 libraries), portable smoke all passed. No previous kit supplied libraries. Maintainer image/runner availability and exact GitHub workflow execution are not asserted.
- Arch build had two distinct problems: loader couldn't resolve the Noble SONAMEs (`libfmt.so.9`, `libavcodec.so.60`) against the host's development environment; the supported Noble package stage resolves its own dependencies and bundles them. Standalone Python's `lib/python3.13/LICENSE.txt` wasn't found by the prefix-only notice collector; the narrow fallback is tested and the clean package collected it without copying a license into the venv. Windows packaging still stages the control schema via `--add-data` and uses the same notice collector. The reviewed Windows workflow checks MSYS2 dependencies, smoke, ABI, receipts and prior-release update; it was not executed for NM-6.

### Archived host Python failure classifications

These account for all 37 failures and 17 errors in the CP-086 archive without modifying assertions. Nine skips remain skips. No unrelated defect was changed.

| Count | Failure group | Classification and evidence |
| --- | --- | --- |
| 14 errors | `paths`, `test_content`, `test_order1886_read_backing` imports from explicit `tests.*` module invocation | Environment/invocation: bare-import helpers exist and resolve with `tests` on the search path in both matched trees. |
| 33 failures | 21 probe, 8 runtime, 4 semaphore cases exited 127 | Environment/dependency: linked Ubuntu executable/test binaries failed to load `libavcodec.so.60` in the Arch host environment. The Noble package smoke is separately green. |
| 3 errors + 1 failure | SRT ReadConst/offset order, uniform guard, image mode header compilation | Environment/dependency: missing Boost container/intrusive headers, including the standalone ordering fixture's `flat_map.hpp`. Not a rerun or renderer qualification. |
| 2 failures | Xbox glyph test (`Q` vs `Y`) and HTILE extracted-code fixture (`Ps4Stats` undeclared) | Pre-existing and unrelated: produce the same failures on the `v0.2.76` and CP-086 source snapshots with matched host command and imports. |
| 1 failure | Controls labels not in the launcher catalog | Newly introduced in NM-5D, already resolved by `6a7ae07f27`; focused catalog/launcher checks passed then and on R1. |

Journals: `$E/nm6/r1.HS9ZAM/python-classification.log`, `python-stable.log` and `python-checkout.log`. No identified relevant Python regression remains open; the broad run is still not a suite pass.

## Version compatibility

- `v0.2.76.0` **is not a compatible release tag**. `.github/workflows/order1886-release.yml` matches `vX.Y.Z` and `vX.Y.Z-go-preview.N` only; `packaging/order1886_release_receipt.py` and `launcher-go/internal/updates/release.go` reject four parts. An installed v0.2.76 updater can pick the newest eligible asset by publication time and then error on the unrecognized tag rather than skip it. Changing only new code cannot repair those clients.
- Versioned asset paths interpolate the literal tag; the Windows updater uses the fixed `order1886-go-windows.zip` asset plus a tag-bound receipt. Neither asset naming nor GitHub `ref_name` extraction normalizes the tag. Installed-current comparison uses exact source revision or build-vs-publication time, **not** numeric SemVer comparison.
- Windows resource input is `0.2.77` in the private source; the Windows assembly template appends `.0` **to the resource version only**. The public tag, filenames and updater receipt use `v0.2.77`. The real v0.2.76 packaged-helper forward update and paired package receipt still require the native Windows candidate.

## Release risk and integration

- **Linux input scope accepted.** Carry forward NM-5D 8/8 and CP-086 owner observations for Auto/On, controller handoffs, Legacy, grenade/Blacksight, and gameplay. CP-091 separately confirms repeated chapter actions and camera/ADS recovery. Do not turn a missing detailed Aim Assist/controller/launcher trace into a pass or a new failure. No Linux replay campaign is required from the recorded evidence.
- **Private source `53efcee2af9e2ab134239325774eb172275d97aa`** descends directly from the published v0.2.76 tag and its release branch (`77321152650e4ee0d4f1a6cf354361377f75cb23`). `origin/main` is a different lineage. No merge or cherry-pick is needed. Only the accepted NM commits plus the release stamp, notes and removal of file-driven motion injection advance that base. The presenter delta supplies the pointer's actual blit geometry; the swapchain delta is opt-in logging, not a change to the v0.2.76 acquire/fence lifecycle. The graphics providers, their pinned dependencies, update code, content/overlay paths, and publication gate stay on the stable base. No multiplayer/split-screen, companion, TSR, renderer rewrite, memory or PlayGo experiments, or wheel-weapon code.
- **Private package follows the supported production recipe, not the diagnostic kit.** New Linux package smoke and artifact identities are in the [RC verification record](../../verification/V0277_RELEASE_QUALIFICATION.md). No new Linux physical boot is claimed. Public defaults stay Legacy/Auto; F7/F8/F10 artifact requests and F9 FPS handler are unchanged by source inspection. Existing v0.2.76 graphics qualification remains historical, not a new renderer certification.
- **Shortest release-critical gap:** [NM-7-CI and the Wine owner gate](NM7_WINE.md). CP-095 Linux and CP-096 transfer stand. Owner-authorized Windows artifact run `49208945089` started at the exact CP-095 build source. Local test-only commits are independently verified, not part of either package's source. Require complete Windows archive, a real v0.2.76 forward update, paired receipt and owner-controlled Wine smoke. Native Windows remains untested.
