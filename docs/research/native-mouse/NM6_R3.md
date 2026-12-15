# NM-6-R3 — Scripted gameplay input compatibility (private, Issue #109)

**v0.2.77 STRICT NO-GO.** Three owner-confirmed defects block release. This phase is authorized for
evidence, static investigation, design and test planning only: no production code change, no
gameplay launch by the agent. Checkpoints CP-105 to CP-107 in `$E/checkpoints/` (`$E` as in
[OMP_RESUME.md](OMP_RESUME.md)). Guest addresses are CUSA00785 01.02 image RVAs. Decompiles of this
phase: `$E/nm6r3/ghidra/`. Wheel weapon cycling stays deferred (CP-092).

The old Linux and Windows v0.2.77 packages (CP-095, CP-104, run `49210859542`) are invalid as final
release candidates and stay protected as historical references. Their qualification does not carry
over to modified source.

## Summary

| Defect | Status | First divergence |
|---|---|---|
| BUG-02 LOOK tutorial | **Mechanism confirmed**, consumer not yet identified | `src/runtime_pad.c:337`: Native mode keeps mouse motion out of `right_x/right_y`; every original look-intent consumer sits upstream of the native camera injection |
| BUG-01 QTE look-to-reveal | Same host mechanism by source; QTE consumer and gate state **unconfirmed** | Same; whether the QTE camera admits native motion is unknown |
| BUG-03 ADS after scripted focus | **Root cause unconfirmed**; four ranked hypotheses with discriminating evidence | Unknown until the diagnostic session |

No physical telemetry of any of the three defects exists: the two 2026-12-14 sessions in `$E` are 23 s
and 5 s boots. Owner reports are the ground truth for the symptoms.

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

## Correction options (evaluated, not implemented; BUG-03 options to be added after Sessions B/C)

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
