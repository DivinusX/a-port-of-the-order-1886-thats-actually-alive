# Native PC mouse roadmap (Issue #109)

Order: NM-4 native mouse movement and ADS passed the owner's physical gate (NM-4.4, 10/10, 2026-12-12).
NM-4.5 (hot cheat activation) passed the owner's physical test 10/10; NM-5A/5B (F1 Controls tab,
persistence) passed 20/20; NM-5AB-R1 (Blacksight) passed 10/10. NM-5AB-R2 (grenade aim outside
cover) scored 5/6; NM-5AB-R3 scored 6/7. NM-5AB-R4 passed 10/10; NM-5AB-R4A was accepted by the
owner for continued development (CP-060). NM-5C is authorized and in progress; NM-5D waits for its own authorization.
All existing engineering, checkpoint, regression and release-authorization rules still apply.

## Protected references (owner-confirmed physical)

- NM-5AB-R4: owner 10/10, source `9a8075be56`, ELF `44b4853d`, GPU `1e51fd44`.
  Read-only kit, source and session: `$E/protected-nm5abr4-accepted-9a8075b/` (CP-050).

- NM-5AB-R1 Blacksight (runtime ELF 16d527e0 + libps4gpu 1e51fd44, 2717a38/a9b9703): owner 10/10.
  Read-only copy `$E/protected-nm5abr1-accepted-a9b9703/`.

- NM-5AB (runtime ELF 784a992a + libps4gpu 1e51fd44, 70dc5ba/e4ae57e/d4330ac, CP-035/CP-036): owner
  20/20 (Controls tab, live sensitivity/ADS/invert, defaults, live mode switch, persistence, F1
  capture, ADS transitions, cheats, F1 input, controller). Read-only copy
  `$E/protected-nm5ab-accepted-d4330ac/`.

- NM-4 normal mouse look (commit 4948990): 8/8 PASS, "feels like a native PC shooter".
- NM-4.4 native mouse (runtime ELF a6df6ae1, commits a9b2405 + 809a7a5, CP-031): 10/10 PASS,
  "The mouse now works as expected" (normal look, covered/uncovered ADS, ADS entry/release,
  rapid aim/release, re-aim during transitions, smooth sensitivity, no jumps, no residual motion).
- NM-4.5 hot cheats (runtime ELF a6df6ae1 + libps4gpu 61daa78a, 7a8a56c, CP-033): owner 10/10
  (health/ammo/one-hit on/off in play, throwables, mouse/ADS, F1). The recorded owner session
  holds no F1 cheat switch (cheats on from start); the hot switch is measured headless (E-H1..H8).
- NM-4.2 ADS from cover (runtime 3193254): horizontal, vertical, sensitivity 0.6, small corrections,
  flicks, shot/crosshair correspondence and repeated aim/release all PASS.

## NM-5AB-R4 (accepted 10/10): combat-dependent rifle ADS entry

R3's only physical failure was rifle ADS entry while rotating with enemies present (owner
observation). CP-045 protects the exact R3 reference. R4 (`9a8075be56`) admits independently
verified advancing open-weapon blends when the old look anchor cannot prove the endpoint.
Retail aim assist is unchanged; its association with the owner's failure is unconfirmed.
Owner accepted clear/off-target/near-target rifle ADS with retail On and Off, two-axis and
rapid transitions, grenade and Blacksight paths, F1 sensitivity and hot cheats. Do not reopen
this fix without new regression evidence. See VALIDATION for owner and trace records.

## NM-5AB-R4A (owner-accepted for development, CP-060): hot conventional Aim Assist

F1 Off / Auto / On, default Auto; Auto must preserve original legacy and physical-controller
assistance and suppress it only for active native-mouse aim. Prove the original setter,
conventional-only consumer and stable device ownership before changing camera state.
Live gameplay updates without restart, reload or retail menu navigation are mandatory.
Show effective runtime status, use runtime.ini, and restore Auto via Default Controls.
Public mouse mode remains Legacy. Do not interfere with Blacksight, grenade/QTE/cinematic
or scripted cameras. Stop at approval if a safe live/backend or device split cannot be proven.
R4A has a separate owner gate; NM-5D exposes the same preference through the launcher backend.
Implemented in `5d76baf185` (ARCHITECTURE §16): verified reader override at `ae8713`, Auto
ownership with hysteresis, F1 status and persistence; headless proof in EXPERIMENTS/VALIDATION.
Accepted candidate `42ee88f279` (adds the Infinite throwables fix), protected at
`protected-nm5abr4a-accepted-42ee88f`. Steps not individually executed on the desktop move to the
NM-6 final regression matrix (required before release, not blocking NM-5C): Aim Assist Auto/On with
the native mouse, controller on/switching/drift, Legacy Mouse, game setting Off with F1 Auto/On,
Restore Defaults → Auto, restart persistence of a changed choice, F1 sensitivity sliders live,
Blacksight → ADS and grenade aim/cancel stepwise.

## NM-5AB-R3 (owner 6/7): ADS transitions

`91190f4243` keeps the chain pending below the 2% estimate floor. Stationary rifle entry, rotating
release, grenade entry/cancel/throw and Blacksight/subsequent ADS passed.

## NM-5AB-R2 (tested, not accepted): grenade aim outside cover

Fix `b62b5b3` admits the exact throw-aim profile (`0x0c`, a0 -0.80) and its entry. Owner confirmed
grenade aim inside and outside cover; releasing aim was reported to pause mouse movement. The
tested ELF `29ff87b6` and kit are preserved as the R2 reference (CP-042).

## NM-5AB-R1 (passed 10/10, owner observation): Blacksight

Owner: after Blacksight, ADS stops working. Cause: a stale Blacksight target-marker bit (0x100) in the
camera input word, which the native gates matched exactly (since NM-4.4). Fix 2717a38: ignore it
where the game does (restricted bit clear), and hand the mouse to the stick during the Blacksight aim
camera. Headless validated (VALIDATION "NM-5AB-R1"). Kit ~/Games/order1886-nm5abr1-owner-test.
Owner physical gate passed 10/10; NM-5C/5D remain on hold.

## NM-5A/5B (passed 20/20, owner observation): F1 Controls tab and live, persistent mouse settings

Implemented 70dc5ba (+ e4ae57e test fix). Controls tab (mode, sensitivity, ADS, invert, restore
defaults), one store (runtime.ini), live atomics, launch options win for one launch only, live
mode switch when the adapter was installed at startup, otherwise Restart. Headless validated (see
VALIDATION "NM-5A/5B"). Kit ~/Games/order1886-nm5ab-owner-test. Owner 20/20.
Not authorized: NM-5C (menu pointer), NM-5D (launcher UI), Windows campaign, release.
Limitation: F1 is English only ("Controles" needs an overlay localization layer).

## NM-4.5 (passed 10/10, owner observation): cheats switched during play

Owner report: cheats (infinite health) appear to need a restart. Headless measurement on the owner
save: hot on/off works in every configuration (public v0.2.76, owner production b3acad17, NM-4,
NM-4.4 mouse off/on); not reproduced. Diagnostic only: F1 switches are now logged (7a8a56c).
Physical gate pending. No speculative menu pointer work (NM-5C) during NM-4.5.

## NM-4.4 (passed 10/10, protected)

Keep the mouse live through aim entry/release blends (lockout was 300/500 ms, now <= 1 frame).
Protected references: NM-4 normal look, NM-4.2 covered ADS, NM-4.3 uncovered ADS.

## NM-4.3 (passed 9/10, protected)

Extend native ADS to aiming outside cover. Owner result for NM-4.2: "When I am in cover and aim,
it works well, but otherwise it does not."

## NM-5: owner-approved requirements, recorded 2026-12-12, scheduled after NM-4.5 (movement/ADS gate passed)

### NM-5A: F1 Controls tab

- New tab in the existing F1 menu named "Controls", localized ("Controles" in Spanish).
- Keep the original F1 interface and every existing tab and function (the F1 menu is protected,
  see CLAUDE.md).
- Native mouse input on/off; normal mouse sensitivity; independent ADS multiplier (default 0.60);
  invert Y; restore control defaults; clear indication of native vs legacy mouse mode.
- Evaluate separate horizontal and vertical sensitivity, and input device preferences, where the
  existing architecture supports them.
- Apply immediately during gameplay whenever that is safe, without a runtime restart.

### NM-5B: Settings persistence

- Use the existing settings persistence; stay backward compatible with existing config files.
- Keep the launcher and in-game settings in sync, with one configuration source and no
  inconsistent values.
- Preserve the owner-confirmed normal mouse feel and covered ADS behavior.

### NM-5C: Original game menu pointer (authorized 2026-12-13, CP-060)

- Investigate real mouse navigation in the pause menu, main menu, settings and chapter select.
  Do not assume touchscreen emulation is needed.
- First discover the UI architecture: focus management, selection state, action dispatch and
  hit testing. Implement no speculative UI hook before its correctness is established.
- Targets: visible cursor while in menus; hover selection; left-click activation; right-click or
  Escape for back; wheel scrolling; correct coordinate mapping across resolutions and aspect
  ratios; automatic cursor capture and release; no weapon fire or gameplay input leaking while in
  menus; works alongside keyboard, physical controllers and the F1 overlay.
- Prefer genuine pointer interaction over controller-button emulation where the architecture
  supports it. If the original UI cannot safely support genuine pointer interaction, document the
  limitation and present evidence-supported alternatives before any fallback.
- Menus: main, pause, settings, chapter select. Separate from F1; F1, F7–F10 tools, settings
  persistence, launcher and the public Legacy default stay intact.
- Regressions to prevent: weapon fire from menu clicks, camera movement in menus, stale mouse
  motion on return to gameplay, F1/menu conflicts, broken keyboard/controller navigation, capture
  failures, Aim Assist and hot cheat regressions.
- Physical desktop testing with owner authorization only; no headless campaigns. Isolated owner
  kit; stop at its physical gate. NM-5D is not started automatically.
- CP-072: CP-071 fullscreen, menu hover, cursor/capture and resume behavior accepted 12/12.
  Owner explicitly authorized left-click.
- CP-074 accepted 16/16 on the desktop; guarded stock accept and click-through protection are
  frozen at `b6a0b0df5e` (CP-075). Owner authorized investigation and extension of special controls.
- **NM-5C-S (CP-078):** owner 14/16 PASS, except Gamma and chapter arrows. Preserve the
  authenticated result and tested kit (CP-079); the phase is not yet accepted.
- **NM-5C-S-R1:** owner accepted 12/12; CP-081 protects the exact tested source, kit and
  session. NM-5C closed. Photo Mode, Armory, save lists, shoulder/touchpad and arbitrary
  remapping retain original controls.

### NM-5D: Launcher integration

Owner authorized NM-5D in CP-081. Keep public Legacy and Aim Assist Auto defaults.
Use the existing launcher and runtime.ini shared with F1; no launcher redesign.
Stop at the physical owner gate; leave outstanding R4A checks in NM-6.
Implemented in `1bf761a61b` (CP-083) and accepted by the owner 8/8 (CP-084): one control schema,
runtime.ini as the only writable authority, launcher status and Restore Control Defaults.

- Expose the verified native mouse settings in the existing launcher, without redesigning it.
- One shared configuration model for Linux and Windows.

### NM-6: Final Linux qualification (authorized 2026-12-13, CP-084)

Stabilization only. Requirement-to-evidence matrix, deferred R4A physical checks (above), focused
integration regression, packaging reproducibility, v0.2.76.0 version audit, isolated kit, stop at the
physical gate. No new features; NM-7 (Windows) waits for explicit authorization.

CP-086: owner reported 17/18 PASS and launcher/F1 round trip NOT TESTED; repeated
next-chapter clicking makes general menu navigation partial. CP-087 preserves the run.
CP-090 sealed the NM-6-R1 kit; CP-091 accepted it **9/9 owner PASS**. See the
[qualification matrix](NM6_QUALIFICATION.md) for independently authenticated evidence.

### NM-6-R2: Native Mouse Weapon Cycling — DEFERRED (CP-093)

CP-092 traced stock direct selection without establishing the player equip acknowledgement
and lifetime boundary. No implementation, no physical R2 failure, no R2A. Preserve the
research for a future independent decision. Not a v0.2.77 requirement.

### NM-7-WINE: Windows package qualification on CachyOS

CP-095 Linux and CP-096 source transfer are accepted. After Windows MSVC installer
1602, the owner moved qualification to [isolated Wine](NM7_WINE.md), not new
implementation. Keep `53efcee2af` frozen. Use the existing Windows artifact CI for
the complete runtime, worker and MSVC-built DLSS bridge. Resolve Windows test-host
findings only with owner authorization; no test weakening. Finish the actual v0.2.76
forward update, paired receipt and 14-step owner Wine smoke. Native Windows remains
separate and untested.

### v0.2.77 publication — not authorized

Final GO requires clean paired packages, passing applicable gates and separate owner
authorization. Wine does not substitute for native Windows; the owner decides on any
remaining native hardware risk. Only publish after the README history, CHANGES.md and
release body agree; use the actual publication date and verify public links. No features
beyond the frozen Native Mouse scope.
