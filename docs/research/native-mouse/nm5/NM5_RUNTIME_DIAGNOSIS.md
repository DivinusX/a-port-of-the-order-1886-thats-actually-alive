# NM-5B runtime diagnosis — R01 + R02 (session 20261220T030929Z, Windows, v0.2.80 package)

**Package identity:** runtime `d49b2a863bb7596df7818fa9896d2282d9e2df97d04673dceb6afaf43c185afc`
(== package-manifest; sidecar source `1a0bc79d`, clean); CUSA00785 01.02; prepared image
`6574cf5f…`; isolated state `C:\Games\order1886-nm5-diag`; native forced by launch option only
(`runtime.ini` copy shows `native_mouse=0` preserved; owner settings borderless/60/16:9/fsr1).
Boot log confirms all three installs: Aim Assist override, camera adapter (2 sites + LOOK 0xd2),
menu pointer. Launch1 faulted pre-menu (known intermittent; recorded invalid, relaunch worked).
Trace: 32-byte camera records, 18 944 total, wall clock 03:09:34→03:21:33Z, gaps as listed.
Analyzer: `tools/nm5_trace_analyze.py`.

## Diagnostic checklist per context (supervisor's six questions)

| Question | R01 Tesla scoped rifle | R02 TS-28 Monocular |
|---|---|---|
| Host mouse deltas received? | **Yes (derived):** `native_armed=1` through the window; same accumulator pipeline applied 3 020 frames outside it; owner actively turned. No host-side drop (no menu/focus event inside window). | Same; window 605.6–684.1 rel s, armed until session end. |
| Native camera hooks execute? | **Yes** — 6 782 camera-update records during 308.2–421.8 (rel s), continuous 60 fps. | **Yes** — 3 080 records 605.6–684.1. |
| Specific gate/profile rejects? | **Yes:** player-camera state is **muted** — all three response weights ≈ 0 (`pad` word 0x0000; b0/b1 fields zero), `input+0x314 = 0x0000` (later 0x01/0x02 = stick bits), `a0 = 0.0000`. No gate can admit; `allowed` bit never set. | **Yes, same family:** weights 0, `input+0x314 = 0x0000` and **`0x0010` (restricted bit, 546 frames)**, a0 = 0. One stray `admit 0xc/a0=+0.475` frame at segment edge. |
| Accumulator consumed despite rejection? | **Yes — code-proven mechanism, trace-consistent:** `Accumulator::Take` exchanges x/y **before** the `!allowed` return (ps4_native_mouse.h:74-83); every rejected frame ran the take; `got` bit 0 = no angle delivered, i.e. motion **drained to nothing** every update. | Same. |
| Legacy mouse→stick simultaneously suppressed? | **Yes:** `camera_native_idle` false (updates flow, no >0.25 s gap in-window), `camera_mouse_to_stick` false (no hand-off bits) ⇒ `runtime_pad.c:343` withholds mouse from right_x/right_y. Only buttons keep their mapping. | Same. |
| Specialized camera consumes stick input? | **Yes:** rejected frames carry non-zero game `step_in` (22 at window end — owner arrow-steered the scoped view, their report: “arrows worked… Mouse native no”). | **Yes, directly evidenced:** 228 rejected frames carry arrow `step_in`; committed yaw swept **1.37 rad** within the rejected tail — view demonstrably steered by the stick path while the gate rejected mouse. |

## Verdicts (per scenario, independently)
- **R01 — H1 CONFIRMED as the failure mechanism (in the H1/H2 family, H2 variant excluded as
  decisive):** the scoped tutorial runs with the player camera's own input-response weights at 0
  (a scripted/dedicated view is visible); the verified integrators keep firing, so neither the idle
  fallback nor any gate engages, and mouse motion is taken-and-discarded each frame. Not needed
  to identify *which* camera object renders the scope — the fix surface is the player controller's
  hand-off, since the **view follows the right stick** (owner + trace). H5 (tutorial action gate)
  not needed to explain the report; no evidence sought further.
- **R02 — H1 CONFIRMED, same mechanism, own signature (`0x10` restricted bit, a0=0):** independent
  capture shows the same muted-weights/drain/suppression chain; monocular provably stick-steered.
  **Shared root cause established by evidence** (same predicate family), with distinct observable
  profiles (0x0000 vs 0x0010).
- **H3 (different consumer invisible to hooks): REFUTED as primary** — hooks fire throughout both
  windows; view motion appears in committed yaw. **H4, H7: REFUTED** (installs logged; profile
  absent on that channel). **H6: not observed** at R01 exit (look resumed admitting after scope-out;
  one pending-estimate cluster `0x0c/a0≈-0.006` at entry = normal NM-4.4 chain behavior). **H8:
  REFUTED in-window** (no menu/focus change between 308–422 / 606–684).
- Residual instrument limit: `b[2]` never recorded; immaterial — all settled gates require
  `b[0]≈1` or `(0,1,0)`, which the zero-weight state fails regardless of `b[2]`.

## Minimal correction proposal (NM-5C, NOT implemented)
Precedent-proven pattern (Blacksight R1, focus/zoom R3): extend the existing **hand-off predicate**
— a new measured state `guest_scripted_muted_camera()`: same-controller updates, all three response
weights ≈ 0, `input+0x314 ∈ {0x00,0x10}` after `input_profile()` masking (0x01/0x02 stick bits are
already masked), a0 = 0 — asserts `camera_mouse_to_stick()` with the existing 0.1 s expiry and the
existing CP-111 mutual exclusion. Effect: in these views the mouse drives the right stick exactly
as in Legacy (the game's own steering path); everywhere else unchanged. Scope: one predicate +
hand-off timer reuse in `src/runtime_camera.c`; tests: rejected-zero-weight frames must set
`camera_mouse_to_stick()` while `step_in` passthrough and all existing admission rows stay intact
(mutants: hand-off never clears after un-mute; mask lets 0x20/0x40/0x80 through). No gate bypass,
no delta double-application (pad already starts stick periods from a cleared sample).
Fallback if owner rejects stick-emulation semantics for these views: keep dead-mouse and document
(brief §7 order permits true-native only if it existed — the dedicated view has no host-visible
native channel; stick is its own input).

## Expected regression risks
- Cinematics/QTEs may present the same zero-weight muted profile → mouse would steer the stick
  during them (Legacy-equivalent; the game gates consumption upstream). Must verify QTE + one
  cinematic in NM-5D; pre-register the profile census during more scripted scenes before coding.
- Entry/exit boundary frames of the mute state must not double-apply (chain bits + take-once make
  this the same invariant NM-6-R3-C already tested).
- Aim Assist Auto scope unaffected (0x20 aim bit absent in both profiles ⇒ already out of scope).
- F1/menu behavior untouched (host-side arming already outside this predicate).
