# NM-6-R3 — Scripted gameplay input compatibility (private, Issue #109)

**Status at CP-134 (2026-12-15):** CP-118 acceptance stands **21/21 PASS**; the BUG-02 experiment
is reverted (`10f6293`). Read-only look4–look7 are sealed. **LOOK gate identified:** input condition
FUN_00b11950 "hold direction" on main-gameplay-map action 0xd2, which the native mouse never moves. See
[NM-6-R3-D](#nm-6-r3-d--bug-02-look-activity-experiment-cp-120122). v0.2.77 remains NO-GO; BUG-02 open.

**v0.2.77 STRICT NO-GO.** Three owner-confirmed defects block release. Diagnostics are complete
(Sessions A, B1, B2, C1, C2; CP-105 to CP-110 in `$E/checkpoints/`, `$E` as in
[OMP_RESUME.md](OMP_RESUME.md)). No production code has changed. Guest addresses are CUSA00785 01.02
image RVAs. Decompiles of this phase: `$E/nm6r3/ghidra/`. Wheel weapon cycling stays deferred (CP-092).
Implementation plan: [NM-6-R3-B](../../superpowers/plans/2026-12-15-nm6-r3-b-scripted-input.md).

The old Linux and Windows v0.2.77 packages (CP-095, CP-104, run `49210859542`) are invalid as final
release candidates and stay protected as historical references. Their qualification does not carry
over to modified source.

## Consolidated results (CP-110)

| Check | Native | Legacy mouse | Arrow keys (right stick) |
|---|---|---|---|
| LOOK completes | FAIL (A, nm41safety) | PASS (C2) | PASS (A, nm41examine) |
| EXAMINE view moves | FAIL (A: adapter closed) | PASS H/V (C2) | — |
| Post-focus zoom moves | FAIL (A: −0.20 discarded) | PASS H/V, recovery PASS (C2) | — |
| Turning Point indicator, glyph, completion | FAIL (owner; B2 Intuition 0.0 while mouse-only) | PASS 5/5 (C1) | PASS (B1, B2) |

Sessions (all MANIFEST-verified, read-only): A `20261215T002806Z-native-gdb` (f1f494f7), B1
`20261215T004913Z-native-prologue` (8b853333), B2 `20261215T005336Z-native-prologue-gdb-qte` (b351c0c6),
C1 `20261215T005722Z-legacy-prologue` (67b9e370), C2 `20261215T010102Z-legacy` (c00e5daf; one 3.9 s RMB hold
with full-range mouse stick). Analyses `$E/nm6r3/session-*-analysis.md`.

**BUG-01 Turning Point.** Owner: Native mouse does not move the indicator; arrows and Legacy mouse do.
Telemetry: in the Prologue the player controller ran 7 times in total and the hooked camera never ran (B2,
B1); the Intuition component's gameplay-map right-stick values followed the arrows exactly (V = +1.0 while
Up was held) and stayed 0.0 in the mouse-only phase. Confirmed root cause: the QTE is steered by the
right-stick pad input (direction and magnitude); Native keeps the mouse out of `right_x/right_y`
(`runtime_pad.c:337`) and the native camera path is idle there, so the mouse has no route. Exact consumer:
**not identified** — no read of the local IntuitionHorizontal entry during the QTE, so Intuition is a
verified carrier of the stick value, not proven to be the QTE's reader. Activity flags cannot help: the
stick component does not run there. Correction: feed the shaped mouse to the stick while the native
camera has no consumer (plan Task 2).

**BUG-03 focus/zoom.** Owner: weapon in hand, RMB zooms, the mouse cannot move the view; Legacy moves it.
Telemetry: (0,1,0), parameter −0.20, profile 0x0c (0x1c in EXAMINE), adapter allowed=0 every frame; the
camera controller and integrators run. Confirmed root cause: the adapter has no gate for this
player-controlled camera and Native withholds the mouse from the stick. Exact consumer: the guest camera
controller's stick path (E-A7, C2). Admitting −0.20 in the direct adapter is **not** proven safe
(E-A7's yaw field write settled back; sensitivity, clamps and blends unmeasured); the Blacksight stick
hand-off is proven by C2. Correction: plan Task 1.

**BUG-02 LOOK.** Owner and telemetry as above; completion coincided with stick flags 0x6, profile 0x1f,
`owner+0x90` 0x400 and nonzero snapshot floats. Confirmed root cause at the input boundary. Exact
consumer: **not identified**; no direct reader of the watched fields appeared. The activity-flag hook is
sufficient only if the consumer reads the flags or what `FUN_00ae83c0` derives from them (profile bits
0/1, 0x400, look-at release); it is insufficient for the snapshot look tests or a gameplay-map action, and
feeding the stick there would rotate the camera twice. One passive rooftop session (A3: watch reads of
`owner+0xc6c`, `owner+0x90` and the link-followed IntuitionHorizontal entry while LOOK completes with
arrows) decides it. Static leads: `FUN_00d0fe20` and `FUN_002f77d0` read 0x400.

**Recommendation:** GO for NM-6-R3-B Tasks 1–2 (BUG-03, BUG-01). NO-GO for BUG-02 implementation until A3
identifies the consumer or the owner accepts option A as an experiment with physical acceptance.

## Summary (CP-105, superseded by the consolidated results above)

| Defect | Status | First divergence |
|---|---|---|
| BUG-02 LOOK tutorial | **Mechanism confirmed**, consumer not yet identified | `src/runtime_pad.c:337`: Native mode keeps mouse motion out of `right_x/right_y`; every original look-intent consumer sits upstream of the native camera injection |
| BUG-01 QTE look-to-reveal | Same host mechanism by source; QTE consumer and gate state **unconfirmed** | Same; whether the QTE camera admits native motion is unknown |
| BUG-03 ADS after scripted focus | **Root cause unconfirmed**; four ranked hypotheses with discriminating evidence | Unknown until the diagnostic session |

## Input path (verified in source and in earlier dynamic runs)

```
SDL motion (window.cpp:294-302) ─┬─ Ps4Mouse::input   (legacy shaped stick sample, computed in both modes)
                                 └─ Ps4NativeMouse::accumulator (native counts)
scePadReadState → sample_host (runtime_pad.c:283-343)
   Native: mouse sample NOT merged into right_x/right_y (337-340), except settled Blacksight
   RMB → L2 (342), LMB → R2 (341) in both modes
guest pad poll 0x90ce80 → device table → action evaluator FUN_0090bc10 (only reader, E-D3b/E-D8)
   ├─ gameplay map: 22 per-context actions on pad axis 8 (and 9) (E-D4/E-D6)
   └─ small stick map → stick component FUN_00adb7a0 at owner+0x860
        flags owner+0x948: bit 0x2 |x| > FLT_EPSILON, bit 0x4 |y| > FLT_EPSILON (after radial dead zone 0.15)
        output owner+0x950/0x954
player controller FUN_00ae83c0 (per frame, before the camera)
   0xae83f6-0xae8423  owner+0x90 bit 0x400 = stick active
   0xae8429-0xae84e4  look-at request (owner+0x80)+0x4c8: bit0 active → profile 0x10, aim bits 0x20/0x40/0x80
                      suppressed; bit1 = release when (owner+0x948 & 6) != 0, i.e. when the player moves the stick
   0xae8672-0xae869a  profile (input+0x314 = owner+0xc6c) bits 0x1/0x2 = stick activity
   0xae86a0-0xae86b8  snapshot owner+0x964/0x968 ← component output
       readers: camera FUN_00adfc70, FUN_00ae2b00, look tests FUN_006a53f0 / FUN_006ab0d0 (|v| > 0.01)
camera controller FUN_00adfc70 → integrators 0xae11e7 / 0xae1c83  ← camera_hook adds native motion HERE
```

Native motion therefore reaches only the integrator step. The stick component, its activity flags,
profile bits 0/1, the look-at release and the gameplay-map actions see neutral input in Native mode.
Legacy mouse, the physical right stick and the arrow keys all reach them through `right_x/right_y`.

Other authenticated facts used below:

- Camera-state constructor `FUN_002e6720` sets the request flags to 3 (active, release on stick).
  `FUN_002e8e20` copies a whole request (bit 2 = entity target; bit0 cleared if the target is missing).
- Hint look `R7HintLookInputDriver` update `FUN_0057a830`; `FUN_0057b490` raises the script event
  `HintLookPressed`. On L2 release it writes the global request block (`DAT_016b5948`+0x498..0x4c8)
  ending with `(old & ~3) | 2` (inactive).
- `0xaea310`/`0xaea360` set and clear profile 0x200 with a focus target; `0xaea2d0` is the R1 0x100 setter.
- QTE reticle UI `FUN_00309c60` (`DisplayQTEReticle`) is driven by `FUN_00a41e30`/`FUN_00a42360`; the
  input condition that reveals it was not located statically.

## BUG-02 — Chapter I LOOK tutorial

**Reproduction.** Chapter I rooftop, "LOOK — Use R to look around". Native mouse turns the view; the
prompt stays. Right stick or arrow keys complete it and the EXAMINE prompt ("Hold L2 and use R to
focus on details and identify distant objects") follows.

**Confirmed observations (historical, authenticated, no new run).**
- `measure/nm41safety-20261212T075633Z` (Native, runtime `4bccae8`): seven native injections of
  (120,−80) counts turned the camera (`shots/normal.png` → `final.png`); LOOK still shown after 55 s.
- `measure/nm41examine-20261212T080040Z` used `pad ly=0,rx=200 3` (3 s of right stick) and moved
  LOOK → EXAMINE (`shots/normal.png`); the ten `nm42ex-*` runs use the same route step.
- `nm42ex-20261213T021146Z` trace: rooftop profile 0x1c from scene start, **0x1f** (activity bits set)
  only during the stick hold (162.3–165.3 s), back to 0x1c after; Examine gated (no native additions).

**Root cause.** Confirmed at the host boundary: Native mode gives the original look-intent consumers
no input. Which guest condition acknowledges the tutorial is **not identified**: candidates are the
stick activity flags (owner+0x948, profile bits 0/1, owner+0x90 0x400), the snapshot look tests, or a
gameplay-map look action. Session A below distinguishes the first two from the third.

**Session A3 (CP-111, `$E/nm6r3/session-A3-analysis.md`).** Passive look3 probe on the unchanged baseline
(session `20261215T012457Z-native-gdb-look3`, MANIFEST `1ac36220`, read-only): read watches on the profile
word `owner+0xc6c`, on `owner+0x90`, and on the IntuitionHorizontal blackboard value (link 0, watched
`0x10021c83f0`). The owner reproduced the defect: about 10 s of native mouse left LOOK open; the arrow phase
set stick flags 0x6 with `out=(±1.000,…)`, profile 0x1f and `owner+0x90` 0x400, and the next RMB entered
EXAMINE, i.e. LOOK had completed. **No new guest reader** of the profile word, `owner+0x90` or
IntuitionHorizontal appeared during completion: the readers are the same per-frame pollers as before (the
camera code, `FUN_00ae8eb0`/`FUN_00ae83c0`, and the stick-active getter `0xaea2b0` =
`(owner+0x90 >> 10) & 1`, vtable slot +0x290, about 3 calls per frame, seen from `FUN_006fb0e0`).
IntuitionHorizontal was read once, at the level load (`0x9ea81b`).

Conclusion: the LOOK acknowledgement is a **per-frame poller**, not a reader that starts reading when the
stick moves. A passive watch cannot discriminate among pollers, so the consumer remains **not identified**.
The activity-flag hook (option A) is sufficient only if that poller reads the stick-derived signals
(`owner+0x948` bits, profile bits 0/1, `owner+0x90` 0x400, or the look-at release); it cannot help the
snapshot look tests (`FUN_006a53f0`/`FUN_006ab0d0`, floats) or a gameplay-map action. BUG-02 stays
unauthorized for implementation; settling it needs an intervention experiment (production hook judged in a
physical gate) or a heavier dynamic campaign.

## BUG-01 — QTE look-to-reveal

Native neutralization is unconditional outside Blacksight, so a QTE that reads any of the upstream
signals cannot see the mouse. Two facts are unknown: which signal the QTE reads (direction matters,
so activity flags alone may be insufficient), and whether the QTE camera admits native motion at all
(if closed, the mouse currently does nothing during the QTE). Shared root with BUG-02 is established
only at the "no intent upstream" level, **not** at the guest-consumer level.

## BUG-03 — Native mouse: non-combat focus/zoom camera (reclassified CP-109; was "ADS lost after the focus")

Host path is mode-independent: RMB → `Ps4Mouse::input.Button` (`window.cpp:316-317`) → L2 bit and
`l2=255` (`runtime_pad.c:342`). Mouse buttons are cleared on every capture change
(`ps4_mouse.h:111-119`, `:142`). No adapter state survives a settled look: `transition` restarts on
the next settled look, `stick_until_us` only follows Blacksight (`runtime_camera.c:486-506`).

Hypotheses, most to least supported. None is confirmed.

| # | Hypothesis | Evidence for | Discriminator |
|---|---|---|---|
| H3a | A release-on-stick look-at request stays active after the focus. Profile keeps 0x10 and never gets the aim bit, so `guest_accepts_ads`/`transition_accepts` (`runtime_camera.c:319-352`, `:398-416`) reject every ADS frame; physical stick or arrows would release it | Authenticated release predicate at `0xae8439`; constructor default 3; Native never sets `owner+0x948 & 6` | Session A state.log `request=0x03`, `profile` with 0x10 during RMB, trace aim blend; step 7 (one arrow tap) restores ADS |
| H3b | Post-focus ADS uses an unmeasured restricted profile (e.g. 0x3c) or parameter that the exact gates refuse | Rooftop is restricted (0x1c) throughout; precedent: R1 0x100 marker | camera-trace profile/a0 at the failing ADS, independent of step 7 |
| H3c | Original tutorial gating: L2 raises the reticle only after one R2 shot (E-A9) | Seen in another chapter's tutorial | Step 8; same in Legacy (Session C) |
| H3d | Host routing: a queued RMB-up dropped at a route change (`window.cpp:290`) while `Capture()` returned early (`ps4_mouse.h:113`) | Code path exists; no evidence it occurs here | pad-record L2 bit stays set after release |

**Session A update (CP-108, `$E/nm6r3/session-A-analysis.md`).** H3a is rejected for this scene: the
rooftop request was 0x05 (no release-on-stick bit), released by script before the ADS attempts, and the
profile was 0x0c. H3d is rejected: every RMB hold reached the guest pad as L2. H3b does not apply: no
weapon-aim profile occurred. H3c is not supported: an R2 shot came first. **Leading hypothesis H3e:** every
post-focus RMB hold blended to (0,1,0) with camera parameter −0.20 and profile 0x0c, which is the unarmed
zoom / Examine camera, not weapon ADS (−0.07, aim bit 0x20). The adapter deliberately leaves that camera
closed (E-A7/E-A14: injected yaw settles back there), and Native mode keeps the mouse out of the stick, so the
zoom view does not follow the mouse; Legacy and the stick can pan it. Confirmation needs the owner's view
(weapon drawn or not) and Session C.

**Reclassification (CP-109).** The owner saw a weapon in hand and a visible zoom on RMB, but the mouse could
not move the view. Retail context: Chapter I "Ever Watchful" restricts combat; weapon inspection is scripted.
The trace agrees: (0,1,0) at −0.20 without the aim bit is the player-controlled focus/zoom camera, the same
profile as EXAMINE, whatever is in Galahad's hands. "Unarmed zoom" was an inaccurate label. The camera
controller and both integrator calls run on every zoom frame, and E-A7 shows the original stick turning this
camera through those calls. The adapter discards every such frame (`guest_accepts_look` needs weight 1;
`guest_accepts_ads` admits 0x0c only at −0.80 and 0x2c only at −0.07; `transition_accepts` never proves an
aim endpoint), and Native keeps the mouse out of the stick, so this legitimate camera has no input path.
Firing, the aim bit and mission restrictions are out of scope. Session C2 checks the Legacy side.

Guest-side distinctions measured so far (blend = state floats 0..2, parameter = `state+0xa0`, profile = `input+0x314 & ~3`):

| Context | Blend | Parameter | Profile | Native today |
|---|---|---|---|---|
| Exploration look | (1,0,0) | −0.12…+0.475 | 0x0c, 0x1c in restricted scenes | admitted |
| Focus/zoom (EXAMINE, non-combat zoom) | (0,1,0) | −0.20 | 0x0c / 0x1c | **discarded, no stick** |
| Conventional ADS | (0,1,0) | −0.07 | 0x2c (+0x40/0x80 cover) | admitted |
| Constrained aim | (0,1,0) | — | 0x1c with (−0.5,−0.4) at `state+0x94` | admitted |
| Throw aim | (0,1,0) | −0.80 | 0x0c | admitted |
| Blacksight | (0,1,0) | −1.70…−0.97 | 0x1c / 0x11c | mouse → stick hand-off |
| Blends between them | partial | lerp | — | admitted only between proven endpoints |
| Weapon inspection, Turning Point, cinematics | not measured | | | Session B/C |

## Correction options (CP-106 evaluation; for BUG-01/03 superseded by the consolidated results and plan)

**A. Native look intent at the stick-component boundary (recommended candidate).** One more verified
call site in the existing camera install: the `call FUN_00adb7a0` at `0xae83ea` inside `FUN_00ae83c0`
(preceded by `lea 0x860(%rbx),%rdi`). After the original returns, a SysV hook ORs bit 0x2 / 0x4 into
`component+0xe8` per axis when Native is active and the shaped mouse sample that `sample_host`
already computes and discards (`ps4gpu_mouse_sample`, `runtime_pad.c:332`) is deflected on that axis.
- Ownership: no new state. Intent comes from the existing `Ps4Mouse::input` sample, which capture
  loss, F1, menus and focus loss already clear. Floats `+0xf0/+0xf4` are never written, so the camera
  snapshot and the integrator step are unchanged: **no double rotation path**.
- Covers profile bits 0/1, owner+0x90 0x400 and the look-at release exactly as a stick does
  (H3a, and BUG-02 if its consumer reads these). It carries no direction and does not reach the look
  tests or gameplay-map actions.
- Transitions: OR only, one frame after the motion (controller runs before the camera). Legacy is
  untouched (hook inert; the mouse is already in the stick). Controller flags are preserved.
- Testability: synthetic component buffers in `tests/test_runtime_camera.c`, the existing
  all-or-nothing install tests and `tests/mutate_runtime_camera.sh`. Cross-platform: same stub
  discipline and guest-ABI coverage as the two current sites.

**B. Mapped action pathway.** If Session A shows no new reader of the stick signals when LOOK
completes, the consumer is a gameplay-map action. Feeding intent only to that map would need a hook
in `FUN_0090bc10` that tells the gameplay map from the small stick maps: more invasive, map objects
are recreated per level. Pursue only with a second diagnostic (rotating action watches, E-D6 method).

**C. Context-specific stock stick fallback.** The existing Blacksight hand-off
(`camera_mouse_to_stick`) proves the pattern: route the shaped mouse stick only while a verified
guest camera state holds and the native take is closed, so nothing rotates twice. Viable for the QTE
if its camera is gate-closed and needs direction. Not applicable to BUG-02 (the rooftop look gate is
open). Needs a measured QTE profile; "any closed gate" is too broad (Examine, unarmed zoom, entry frames).

**D. Intent through the stick, motion through the integrator.** Feed the shaped mouse stick in Native
mode and replace the guest's stick-derived step at the existing integrator hook when the physical
stick is idle. Covers every consumer with direction, but reintroduces right-stick emulation globally
(excluded by the owner) and risks the guest ramp tail adding motion after the mouse stops. Rejected
unless A, B and C all fail.

Decision rule after the diagnostic: readers of `stickflags` at LOOK completion → A; request 0x03
and step 7 restores ADS → A also fixes BUG-03; no stick reader → B investigation; QTE direction with a
closed gate → C for that profile only.

## Regression tests (write RED first; finalize after the root causes are confirmed)

Scripted look (A):
- Install: the third call site is byte-verified with the other two; a mismatch installs nothing
  (fails today: two sites); add a mutant for the new window.
- Hook: (128,128) → flags unchanged; x-only → 0x2; y-only → 0x4; both → 0x6; an axis byte at 128
  leaves its bit unchanged (the guest also sets a bit per axis above FLT_EPSILON); physical flags
  preserved; floats bit-exact unchanged. Direction of the shaped sample follows Invert Y as today.
- No stale intent: capture loss, F1 open, menu page and focus loss clear the sample → next call unchanged.
- Legacy and adapter-inactive: hook does nothing; `runtime_pad.c` still keeps the mouse out of
  `right_x/right_y` in Native except Blacksight.
- Release predicate oracle (from `0xae8439`): request 3 + intent → released on the next frame.

Scripted ADS recovery (after H3 confirmation): focus entry, RMB press/hold/release on L2 only, return
to look, immediate settled 0x2c / 0x6c / 0xac ADS admitted, repeated focus cycles, no L2 left set, no R2
edge, no camera jump (applied steps equal the pre-focus scale), covered/uncovered blends unchanged.

Existing protections to re-run unchanged: input regression suite, camera tests and mutants, Aim
Assist Off/Auto/On, grenades, Blacksight, hot cheats, F1 persistence, menu pointer and chapter arrows,
cursor lifecycle, keyboard/controller, launcher Controls, fullscreen/Alt-Tab.

## Diagnostic kit (sealed; launch requires owner authorization)

`~/Games/order1886-nm6r3-diagnostic/`, KIT-MANIFEST `7d53fd8e`. Reflink copy of the protected CP-090
kit (re-verified intact, `748bcf6e`). Unchanged runtime ELF `1d88b1c7`, GPU `7e487d55`, launcher,
worker. Kit-only changes: wrapper `248e582a` (opt-in gdb branch, probes unaffected), `owner_launch.py`
`aba5a242` (evidence to `$E/nm6r3/sessions/`, `--gdb`, `ORDER1886_PAD_RECORD`), sampler
`nm6r3_gdb.py` `c44a2051` (source `$E/nm6r3/nm6r3_gdb.py`): player-controller state on change, readers
of owner+0x948 and owner+0x964, access to the request flags, CLOCK_MONOTONIC (same clock as
`camera-trace.bin`). Smoke: sampler loaded and exited with the `--runtime-info` probe only.

Sessions (full steps in `OWNER-DIAGNOSTIC-CHECKLIST.md`): **A** `./diagnose-native-gdb` — LOOK with the
mouse, then 2 s Right Arrow; EXAMINE with RMB; post-focus ADS ×3; one arrow tap, ADS ×3; LMB then
ADS ×3. **B** `./diagnose-native` — the look-to-reveal QTE with mouse, then arrows. **C**
`./diagnose-legacy` — LOOK, EXAMINE, ADS after focus and the QTE with the mouse only.

**Session A results.** `20261215T002806Z-native-gdb`: mouse-only LOOK (1,600+ applied native samples) left
the stick flags at 0 and L2 ignored; 2 s of arrows set flags 0x6 / profile 0x1f, and EXAMINE was available
on the next RMB. No new reader of `owner+0x948`, `owner+0x964` or the request flags appeared at LOOK
completion, so the consumer is among the per-frame look tests, readers of profile bits 0/1 or `owner+0x90`
0x400, or a gameplay-map action: still to be distinguished. EXAMINE ran with the adapter closed (mouse
cannot move the focus view).

## NM-6-R3-B implementation status (CP-112)

Branch `research/native-pc-mouse`, base `c55289b25f` (the amended plan):

| Commit | Scope | Tests |
|---|---|---|
| `fa1eb42ce8` | BUG-03 `guest_focus_zoom` + hand-off through the existing `stick_until_us`, trace bit 7 | RED 7 failures (`$E/nm6r3/tdd/task1-red.log`) → GREEN (`task1-green.log`); 5 new mutants |
| `2fb07c2ce6` | BUG-01 `camera_native_idle` (0.25 s), `camera_note_stick_owned`, `Ps4Mouse::Input::DiscardMotion` + `ps4gpu_mouse_discard_motion`, pad routing | RED (`task2-red.log`: undeclared symbols, `right_x==200` assertion, missing `DiscardMotion`) → GREEN full input suite (`task2-green-suite.log`, `input regressions: all native tests passed`); 4 more mutants (`task2-mutants.log`) |

Mutation check: 39 mutants, all killed. Focused Python (launcher Controls, F1 persistence, in-game menu,
menu settings, setting plumbing, worker, worker protocol): 72 tests, OK (`tdd/focused-launcher-f1-menu.log`);
`mouse-settings-test` exit 0. No production change for BUG-02.

Owner safeguard implemented as designed (CP-111): every Native stick sample notes ownership, the next yaw
update takes with `allowed = 0`; each stick period starts from a cleared mouse sample (buttons kept). Aim
Assist scope still reads `camera_mouse_to_stick()` only, and controller claims come from the physical pad
before any merge, so the fallback is never controller evidence.

### Artifacts and owner gate (CP-113)

Independent review (`R3BReview3`) found no blockers; its should-fix (`CameraStats.focus_frames`) and stale
comment are applied in `187718f74c`, and the suite was re-run after that fix (all native tests passed, 40
mutants killed, 72 focused Python tests OK).

Owner acceptance kit `~/Games/order1886-nm6r3-b-owner-test/` (KIT-MANIFEST `b6c7b9eb`, 550/550 verified):
runtime ELF `1b6e2e9cc8f1ebfaf1d292d48d947198ce7e2dc7cedeb96b1e50c43552bbc10a`, packaged GPU
`10cfb2a4b6988154d2190be0a20dc982542cad2bf9304a329671e4a466b06780`, receipt `eda6cfd38a0a6c16b0b1d726ff9b2a70b60f1ef7d1b02957ce7680ad804e799c`
(tool-generated; source `187718f74c`, `source_dirty: false`, Ubuntu clang 18.1.3, LTO on, PGO off), wrapper
`7d368b75930fa8b1241c87dc5631da01704380f7aeb00a9b807f4d9fa4d857c2` unchanged, FSR providers unchanged.
Clean-checkout Noble build, not the worktree tree. `OWNER-TEST-CHECKLIST.md` covers BUG-01, BUG-03 (with the
known-open BUG-02 line) and the protection set.

## NM-6-R3-C — owner acceptance outcome and BUG-04 (CP-115/116)

The kit was launched by the owner 2026-12-15 03:08 UTC; session
`$E/nm6r3/sessions/20261215T030759Z-native-prologue` (exit 0, 1362.4 s, MANIFEST `eb8c168e`, read-only;
analysis `$E/nm6r3/acceptance-1-analysis.md`). Owner results: **BUG-01 6/6 PASS, BUG-03 6/6 PASS**
(both physically accepted), BUG-02 unchanged (arrows still required; the controlled activity-flag
experiment stays deferred), and a **new defect BUG-04**: "conventional ADS" significantly slower with a
stick-emulation feel, plus a brief camera freeze after releasing RMB. v0.2.77 remains STRICT NO-GO.

BUG-04 diagnosis (trace-only; full evidence `$E/nm6r3/bug04/findings.md`, scripts `trace_analyze.py`,
`trace2.py`–`trace4.py`, hashes `checkpoint-hashes-cp115-116.txt`):

- **No weapon-ADS frame exists in the whole session**: zero aim-bit (0x20) frames; all nine RMB episodes
  settle at blend (0,1,0), parameter −0.20, profile 0x0c/0x1c — the focus/zoom camera family. Checklist
  §3.2 was exercised in Prologue/Chapter-I contexts where the game does not produce the weapon ADS
  camera (−0.07/0x2c).
- The slow hold is the **intended** BUG-03 stick hand-off: 1,452 focus frames at guest stick rate
  ≈18°/s (mean |step_in| 0.0053 rad) versus native look ≈75°/s (saved ADS multiplier 2 ⇒ ≈150°/s);
  profile bits 0/1 during them prove the mouse drove the stick.
- Root cause of the regression feel — **the camera family's blends have no mouse consumer**: the entry
  blend waits in the weapon/throw estimator (490 entry-wait frames, ~0.4–0.5 s, motion taken and
  dropped), and after the last focus frame the hand-off expires (+100 ms) while the return blend runs
  unadmitted — `transition.chain` was already broken by the un-owned focus frames — giving a measured
  **~0.70 s mouse-dead window on every release** (9/9 episodes; one 2.44 s).
- The conventional weapon-ADS path itself is **not** a regression: `guest_accepts_ads`, the scale
  selection and `transition_accepts` are byte-identical to CP-090 `ca31bdfe7b`, and the accepted-era
  trace `measure/nm44fix60-20261212T150922Z` shows settled ADS 72/72 applied, blend frames 193/194,
  no release gaps — that behavior is unchanged in this build.

**Correction implemented under the CP-116 authorization (`fc4ff02359`, review fixes `2f92131b21`):**
the focus/zoom hand-off now covers the camera's own blends. `guest_focus_zoom` keeps the settled
gate; a partial blend additionally joins the hand-off when it shows the zoom profile (0x0c/0x1c
after `input_profile`), weights summing to one with `b2=0`, on this controller, and either
(i) release side: a focus frame settled within the hand-off's own 0.1 s life and `a0 >= -0.202`
(throw/Blacksight parameters never match), or (ii) entry side: two consecutive endpoint estimates
in (-0.21, -0.19) against the settled look (wider than the settled band because the estimate
scatters, the `throw_aim_estimate` precedent; first frame of the measured curve sits below the 0.02
usable floor). Trace bit 2 marks focus-blend frames in production runs (trace-only keeps bit 2 =
"would have been taken"); `CameraStats.focus_blend_frames` counts them. Weapon ADS gates, all
scaling, `transition_accepts`, the idle fallback and CP-111 mutual exclusion are unchanged; blends
carrying aim/cover/mark bits are deliberately not handed off (conservative, pre-patch behavior).
Independent review R3CReview: no blockers; S1/S2/S3 fixed with RED tests, N4/N5 documented, N6
covered. Verification: runtime_camera all passed, 47/47 mutants killed, full input suite exit 0,
72 focused Python tests OK, mouse-settings exit 0.

Owner acceptance kit `~/Games/order1886-nm6r3-c-owner-test/` (KIT-MANIFEST
`ba30c618382c01aa9ad790dac55b77bb8f1fe507f6c40e66b55c4784db304c58`, 550/550 verified): runtime ELF
`9a88b0984f0708cbdf1a972606c11eeb210237a52fd6743a0095d6e55da1788f`, receipt `d958fc4b…`
(source `2f92131b21`, `source_dirty: false`, clean Noble checkout build), wrapper/GPU/FSR/launcher/
worker byte-identical to the accepted R3-B kit; `OWNER-TEST-CHECKLIST.md` adds a required real
weapon-ADS block (§2) — the acceptance session never reached a weapon-ADS camera — plus corrected F9
bracketing. **Not launched: the owner acceptance gate is next.** The hold-phase stick rate (~18°/s)
is unchanged by design; this build closes only the transition windows.

Windows: no CI run, no package; the code is platform-neutral C/C++ with the existing portable tests.

## NM-6-R3-D — BUG-02 look-activity experiment (CP-120–122)

**CP-118 acceptance completed (owner, session `20261215T045149Z-native`, MANIFEST verified, sealed
read-only): 21/21 PASS — BUG-01, BUG-03 and the BUG-04 transitions are physically accepted.**
Telemetry cross-check (CP-120): real weapon ADS occurred and applied (3,197 settled frames at
`0x2c`/−0.07 plus cover `0x6c`/−0.170, 2,053 applied, 804 admitted blend frames, release→applied
0.01–0.04 s); 1,551 focus-blend hand-off frames (bit 2), post-episode dead windows 0.01 s ×8 (was
~0.70 s); genuine unowned zoom-family blend frames: **0** (the 48 counted dropouts are 24 designed
sub-floor first-estimate frames plus 24 Blacksight-entry frames, which are deliberately excluded).
Blacksight/idle behavior unchanged. Owner-attested-only judgments and the absent pad record are
recorded as such; the new "controller-like sensitivity after analog" report shows no host hand-off
or drop signature in those windows — unsettled from this data, folded into the experiment checklist
(§2, F9-bracketed). Sensitivity distinction preserved: the zoom hold remains the analog stick rate.

**BUG-02 experiment (owner-authorized, reversible, CP-106 option A):** commit `ba05d2b15a` adds a
third verified hook — the player controller's stick-component call (`0xae83ea -> FUN_00adb7a0`,
window `0xae83e3+32` hashed, all re-verified against the prepared image before implementing).
POST-injection stub form (the original recomputes `component+0xe8` = `owner+0x948` fresh; the hook
runs after it, before the consumer at `0xae83f6`): ORs bit 0x2/0x4 per axis from the accepted native
mouse's own shaped stick sample when its deflection exceeds the guest radial dead zone 0.15. Output
floats are never written → the snapshot and integrator cannot double-rotate; inert in legacy,
trace-only and after capture loss; level-semantics consumers only (`0xae8439` release, `0x400`,
profile bits masked by `input_profile`). Rollback = launch the CP-118 kit.

Independent review (R3DReview) confirmed the guest semantics (per-axis FLT_EPSILON after the radial
gate; every path to the single `ret` recomputes flags, so bits cannot stick) but found one real
blocker — the stub handed the hook the original's clobbered `rdi` — plus an unpinning test. Fixed
RED-first in `2aa7dc63fa` (slot reload before the hook call; asm fake mirroring the clobbering
contract + rax sentinel; new mutant `stick-rdi-not-reloaded`). Verification: runtime_camera all
passed, 55/55 mutants killed, full input suite exit 0, 72 focused Python OK, mouse-settings exit 0,
`camera_verify` OK against the real image (5 ranges, 3 sites).

**Experimental kit `~/Games/order1886-nm6r3-d-owner-test/`** (manifest `1fa203b3…` 550/550, ELF
`82abd391…`, receipt `870eb3ed…` from `2aa7dc63fa` clean Noble build, wrapper/GPU/FSR/launcher/
worker byte-identical to the accepted CP-118 kit, untouched state): **sealed, NOT launched — the
owner brief stops here.** `OWNER-TEST-CHECKLIST.md` `9e4e98cc…`: §1 LOOK mouse-only completion +
no double rotation, §2 the post-analog sensitivity probe (mandatory F9 brackets), §3 full
protections including Legacy inertness.

**R3-E result (session `20261215T061303Z-native`, 12/17, sealed; findings
`$E/nm6r3/bug02/findings-r3e.md`):** the experiment **failed its objective but fully executed**:
4,020 frames show the hook ORing profile bits 0/1 during native application with a neutral stick
step, and the profile/0x400/release consumers read those bits (they run after the stub) — LOOK
still never completed ⇒ **the activity-flag path is NOT the tutorial's advance gate** (CP-106
option A refuted for BUG-02; execution failure excluded). No duplicated rotation (0 anomaly
frames; owner agrees). The post-LOOK "slow sensitivity" = the focus/zoom hand-off analog rate by
design plus a 227 s unfocused stretch (capture lost; native speed after refocus 0.0226 >= 0.0133
pre) — **not a device-ownership transition**. ADS/Blacksight produced zero frames this session
(owner-reported only); pad-record again absent (F9 unpressed).

**Owner decisions at the CP-124 gate (CP-125/126).** (1) The experiment is **reverted** in
`10f6293`; src/tests/gpu are byte-identical to the CP-118 line `2f92131b21`; full input suite exit 0,
47/47 mutants (the CP-118 count), 72 focused Python tests OK. (2) One read-only observation is
prepared. Static reading of the snapshot look test `FUN_006a53f0` refines its question: it returns 1
iff |owner+0x964| or |owner+0x968| > 0.01 (constant `0x143b648` = 0.01), else via a second magnitude
path; the native mouse never writes those floats by design. Callers: `FUN_006ab0d0` at `0x6ab33b`
(on 1 it zeroes object+0x57c..0x587, an idle/elapsed reset) and `0x6ad1ef`. Probe `look4` (evidence
sampler, TDD against real gdb with a fake inferior: 9/9 checks, 3/3 sampler mutants killed, old probes
unaffected) logs that test's result at both call sites. Kit `~/Games/order1886-nm6r3-e-observe/`:
CP-118 binaries byte-identical, only the sampler, the probe option and the `diagnose-native-gdb-look4`
wrapper added; manifest `2dbd1216…` (551 entries), identity `a56fd517…`; checklist: one F9-bracketed
block (mouse only 20 s → idle → arrows until LOOK completes → idle → one EXAMINE). **Launch requires
a separate owner authorization.** Outcome rule: 1-results only during the arrows plus completion after
a steady run at one site ⇒ the gate is snapshot stick magnitude (only the owner-excluded option D could
feed it ⇒ accepted-limitation decision); otherwise a mapped gameplay action remains the candidate.

**look4 result (CP-127/128; session `20261215T064023Z-native-gdb-look4`, exit 0, sealed, MANIFEST
`4621afff`; findings `$E/nm6r3/look4/findings-look4.md`).** Owner: LOOK stayed open mouse-only and
completed during ~1.5 s of arrows (F9 used: one bracket). Site A returned 1 on 0/4,101 mouse-class
calls and 354/470 stick-class calls; site B (0x6ad1f4) was never called. **Correlation strong;
causation not established:** site A's 1-branch zeroes object+0x57c..0x587, which were already zero at
all 27 edges (a no-op here), and the snapshot's three float readers are |x| > 0.01 tests that write no
tutorial state. The arrows also drive the gameplay action map (FUN_0090bc10 stores each action's
max-|binding| value at action+0x64, 0x90bd1f), which this run cannot separate from the snapshot.
**Narrow compatibility signal** (native mode, mouse-motion frames only: sign·0.02 into
owner+0x964/0x968 after the controller's copy; rotation, integrator and sensitivity untouched):
feasible and rotation-neutral on static evidence, distinct from global stick emulation, but not
justified until the consumer is identified. **Proposal at the gate:** read-only `look5`, a hardware
breakpoint at 0x90bd1f logging action-value edges by index, plus site A and the controller (3 of 4
registers). Audio anomaly (dialogue inaudible under gdb): no audio errors in the boot log; recorded,
not investigated.

**look5 result (CP-129/130; session `20261215T065559Z-native-gdb-look5`, exit 0, sealed, MANIFEST
`ad955e09`; findings `$E/nm6r3/look5/findings-look5.md`).** Sampler TDD: 21/21 fake-guest checks, 8/8
mutants killed, old probes unaffected. Owner: native camera PASS, mouse-only LOOK FAIL, arrow LOOK PASS
(first taps), EXAMINE PASS; post-LOOK sensitivity and audio not tested. **Mouse-only: 0 action edges in
32 s** over 250 actions (~12 samples/s per action at duty 8; sufficient for continuous mouse look).
**Every arrow press moves 27 actions in the same frame as the snapshot:** gameplay mapper `0x10021a9060`
(212 actions; 22 to −1.0, ID 0x50 to +1.0 for Right) and camera mappers `0x10021cade8`/`0x10021cc108`
(IDs 0–7; ID 3 −1, ID 7 +1). The camera mapper is read by `FUN_00adb7a0` (0xadbb3f; called from the
controller), the controller's look-input source, so the snapshot is downstream of it. Gameplay-mapper
consumers were **not observed**: its IDs are data-driven (no constant lookups), the two watches went to
the camera mapper, and they covered the value field only (most static consumers test the pressed bit at
+0x60). **Correction to CP-128:** camera code reads the snapshot through `owner+0x958` (0xae043d angle
computation, 0xae0f3e magnitude → camera-state branch), so a snapshot signal would alter camera behaviour;
it is withdrawn. **Proposal at the gate:** read-only `look6`. It finds the gameplay mapper by inventory
signature, with no arrow input so LOOK stays open, then watches its action-array field and the
flags+value of IDs 0x50/0x6. After that, the narrowest gameplay-map-only directional contribution for the
identified consumer: Native mode, mouse-motion frames only, no pad, camera-mapper, snapshot or sensitivity
change.

**look6 prepared (CP-131; not launched).** Owner GO for build/verify/kit only. Probe `look6` in the
evidence sampler:
- **Discovery:** a breakpoint at `0x90bd24` builds per-mapper ID inventories and selects the mapper with
  ≥200 actions containing 0x6, 0x50 and 0xd2, so no arrow input is needed. Against the sealed look5
  inventory, exactly one of 10 mappers matches (`0x10021a9060`), and every watch address is 8-aligned.
- **Watches:** the next controller call disables discovery and arms three read watches. `map6` watches
  mapper+0x50, the action array every ID lookup reads; it is duty-cycled to 1 frame in 8, because the
  evaluator reads it once per action. `a50` and `a6` watch action+0x60..0x67 (pressed-bit flags and
  value) and stay on.
- **Verification:** fake-guest TDD (`$E/nm6r3/look6/`): RED → GREEN 18/18; 7/7 mutants killed and
  verified as applied; look5, look4 and the old probes still pass.
- **Kit:** `~/Games/order1886-nm6r3-g-look6/` (CP-118 binaries and saves; manifest `c8958c2f…`, 551
  entries; identity `1b77bdf3…`); checklist: no arrows before step 3.

Launch requires explicit owner authorization. (Launched at CP-132; result below.)

**look6 result (CP-132; session `20261215T071500Z-native-gdb-look6`, exit 0, sealed, MANIFEST
`a6142682`; findings `$E/nm6r3/look6/findings-look6.md`).**
- **Run:** discovery found the gameplay mapper with no input (`0x10021a8fe0`, 211 actions; 0 late
  discovery stops). The owner saw LOOK stay open with the mouse and complete only after moving right
  **and** left.
- **Action semantics:** action 0x50 is non-directional (+1 for both directions). Action 0x6 is signed X.
  Correction: the look5 burst with 22 actions at −1 was a **Left** press.
- **Readers:** every gameplay-map consumer queries a named action (128-bit key) through accessors
  0xa13eb0–0xa147xx. Callers (reader stacks): FUN_007225d0 (← 0x722047 ← 0x6a1e1e), 0x7221e3
  (← 0x722053 ← 0x6a1e1e), 0x2df6dd, 0x4eb2b7, Intuition 0x5a413e, and 0x6b6020 once near exit. None
  reads actions 0x50/0x6.
- **What stopped at completion:** the direction accessor 0xa13eb0 returns +1/−1 when the action value is
  beyond ±0.4. FUN_007225d0 uses it to write `dir > 0` into the script blackboard (FUN_00a194e0, key
  node+0x228). This accessor fell from a steady 13.6 to 12.5 calls per sampled frame between 27108.9 and
  27109.9 s, right after the right/left sequence, while every other reader stayed flat. One such node
  ended when LOOK completed.
- **Still unknown:** which named action (or left/right pair) it polls.
- **Proposal:** read-only look7 with breakpoints at 0xa13fde (action ID) and 0x722601 (node, key, result).
  Then the minimal change: a Native-only, mouse-direction value of at least 0.4 on exactly those
  gameplay-map action(s). No pad, camera-mapper, snapshot or sensitivity change.

**look7 prepared (CP-133; not launched).** Owner GO for build/verify/kit only.
- **Probe `look7`:** AccessorBP at 0xa13fde records the action the direction accessor resolved by name,
  with the caller from [rbp+8]. It logs each new poller with its stack, direction edges (±0.4), and the
  pollers that stop in each 1 s window. NodeResultBP at 0x722601 records each FUN_007225d0 node with its
  name key (+0x1a0), blackboard key (+0x228), its own resolved action, and changes of its result.
- **Why every call is attributed:** 0xa13eb0 has 34 static call sites, and look6 kept only the first
  stack per PC.
- **Fake-guest TDD (`$E/nm6r3/look7/`):** RED → GREEN 17/17; 9/9 mutants killed and verified as applied.
  Two survivors on the way (caller-blind and stale node/action pairing) were closed by adding those
  orderings to the fake, not by weakening checks.
- **Verified against sealed look6 (`verify-vs-look6.txt`):** 0xa13fde lies only on the exact-match exit,
  every look6 call reached the ID search, and the expected load is ≤ ~2,600 stops/s.
- **Kit:** `~/Games/order1886-nm6r3-h-look7/` (manifest `a5ee8b4e…`, CP-118 binaries and saves); held
  Right/Left alternately until LOOK completes. Launch requires explicit owner authorization.

**look7 result (CP-134; session `20261215T073140Z-native-gdb-look7`, exit 0, sealed, MANIFEST `2cbbaf5f`;
findings `$E/nm6r3/look7/findings-look7.md`).** The owner saw LOOK complete during the first Left hold.
- **The gate:** caller 0xb119e8 in **FUN_00b11950** polls actions **0xd2** and **0xd3**. Both are in the main
  gameplay map; in look5, 0xd2 was one of the 22 signed horizontal actions.
- **The moment of completion:** 0xd2's direction became −1 at the Left press (28085.205). The 0xd2/0xd3
  poller stopped ≈ 0.5 s later, and calls/s fell from 1,320 to 1,080. That is look6's 13.6 → 12.5 drop.
- **Mechanism (static):** an entry of type A accumulates time while the action's direction is non-zero
  (|value| ≥ 0.4, either sign) and resets to zero on any frame at 0. It is satisfied once the held time
  reaches def+0x3c (≈ 0.5 s, inferred from rates). The aggregator at 0xb12460 combines the entries' sticky
  flags, and def+0x14 bit 0x20 marks completion.
- **Correction to look6:** the FUN_007225d0 node (0x10022b43a0, key 0xd, blackboard key
  0x94ab2a21fae34e45) never resolves its key and always returns 0, so it is not the gate. Its look6
  attribution came from the first-hit stack.
- **Other actions:** 0x9f is the L2/RMB action; 0xd4 belongs to the next prompt.
- **Open:** how 0xd2 and 0xd3 are grouped into conditions, and 0xd2's readers beyond the direction accessor.
- **Proposal:** in Native mode only, while the mouse moves horizontally, set action 0xd2 to sign(dx)×1.0
  with a ≈ 0.1 s hold. No pad, camera-mapper, snapshot or sensitivity change. Check 0xd2's readers first or
  inside the experiment kit.

