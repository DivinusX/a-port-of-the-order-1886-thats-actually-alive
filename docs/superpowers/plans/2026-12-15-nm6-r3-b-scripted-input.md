# NM-6-R3-B Scripted Input Compatibility Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Restore native-mouse control of the Prologue Turning Point (BUG-01) and of the player-controlled focus/zoom camera (BUG-03) without touching the direct native camera path; BUG-02 is gated on one identification step.

**Architecture:** Two narrow extensions of the existing, owner-accepted Blacksight stick hand-off. (1) While the guest holds the settled focus/zoom camera (blend (0,1,0), camera parameter −0.20, profile 0x0c or 0x1c), the adapter takes and discards native motion as today and hands the mouse to the right stick for 0.1 s, exactly like Blacksight. (2) While the hooked camera integrators have not run for more than 0.25 s (the accumulator's own staleness bound), the native adapter has no consumer, so the pad feeds the shaped mouse to the right stick as Legacy does. The direct injection, every gate and Aim Assist scope stay unchanged.

**Tech Stack:** C11 runtime (`src/`), C++ SDL3 host shim (`gpu/shim/`), plain C test harnesses run by `tests/run_input_regressions.sh`.

**Spec:** `docs/research/native-mouse/NM6_R3.md` (Consolidated results and correction architecture) and owner brief "NM-6-R3 — Final Diagnostic Results and Architecture Review".

## Global Constraints

- No firing enablement, no forced aim bit 0x20, no mission or QTE requirement bypass; the player must steer and press Square.
- Do not globally reintroduce right-stick emulation; mouse-to-stick only in the two contexts above (plus existing Blacksight).
- Native camera precision, weapon ADS (covered/uncovered), transitions, grenades, Blacksight, Aim Assist Off/Auto/On, device ownership, F1 persistence, menu pointer, capture lifecycle, keyboard and controller unchanged.
- No guest writes; no new hook sites for BUG-01/03.
- CUSA00785 01.02 only; unverified builds keep today's behavior.
- Linux and Windows share the code; tests must pass as Linux ELF and Windows PE (existing harness rules).
- RTK bypassed (`RTK_DISABLED=1`) for hashes, traces and failing test output.

## Review Focus

- Frame hitch longer than 0.25 s during normal look: mouse feeds the stick for at most the hitch; the next camera update discards stale native motion, so no double rotation. Test: idle → update → pad no longer merges.
- Releasing RMB from focus/zoom: the hand-off must end within 0.1 s of the last focus update and look must apply native motion at 1x on the first settled look. Test in Task 1.
- Weapon zoom profile 0x2c at −0.20 (measured E-A16/19, not physically tested in R3): must stay closed (no hand-off) in this change. Test in Task 1.
- Menus, F1 and Alt-Tab while the camera is idle: the shaped mouse sample is already cleared by capture loss and the F1 neutral pad, so idle fallback must not move menus. Test in Task 2 (overlay/capture neutral).
- Physical stick deflected while idle fallback is active: the larger deflection per axis wins (existing merge rule), controller ownership claims unaffected. Test in Task 2.

---

### Task 1: Focus/zoom stick hand-off in the camera adapter (BUG-03)

**Files:**
- Modify: `src/runtime_camera.c` (new `guest_focus_zoom`, `camera_hook` hand-off, trace bit 7)
- Modify: `src/runtime_camera.h` (append `focus_frames` to `CameraStats`)
- Modify: `tests/test_runtime_camera.c` (new `test_focus_zoom_handoff`; update the Blacksight table row `{0, 1, -0.2f, 0x1c, 0}`)
- Modify: `tests/mutate_runtime_camera.sh` (three mutants)

**Interfaces:**
- Produces: `static int guest_focus_zoom(uint64_t state, uint64_t input)` (1 when blend exactly (0,1,0), `state+0xa0` in (−0.202, −0.198), `input_profile(input)` is 0x0c or 0x1c); `CameraStats.focus_frames`; unchanged `int camera_mouse_to_stick(void)` now also true for 0.1 s after a focus/zoom update.

- [ ] **Step 1: Write the failing test** `test_focus_zoom_handoff`, using `tframe` and `camera_reset_for_tests`:
  - `tframe(7, 0, 1, -0.2f, 0x0c, 1, &p) == 0 && p == 0`, then `camera_mouse_to_stick() == 1` and `camera_stats().focus_frames == 1` (post-focus zoom, Session A/B1).
  - Same for flags 0x1c (EXAMINE) and 0x0f/0x1f (stick-activity bits ignored).
  - No hand-off (`camera_mouse_to_stick() == 0`, `focus_frames` unchanged): `(0,1,-0.2,0x2c)`, `(0,1,-0.2,0x8c)`, `(0,1,-0.2,0x40c)`, `(0,1,-0.2,0x3c)`, `(0.01,0.99,-0.198,0x0c)`, third weight 0.01, a0 −0.21 and −0.19.
  - Unchanged admits with no hand-off: weapon ADS `(0,1,AIM_A0,0x2c)` returns 0.005 at ADS 0.5; throw `(0,1,-0.80,0x0c)` returns 0.005; constrained `(0,1,-0.47,0x1c)` with pair (−0.5,−0.4) returns 0.005.
  - After a focus frame, `tframe(7,1,0,LOOK_A0,0x0c,1,&p) == 0.01f` and `camera_mouse_to_stick() == 0` (no overlap, no double rotation).
  - Expiry: focus frame, sleep 130 ms (same `nanosleep`/`Sleep` pattern as `test_blacksight`), `camera_mouse_to_stick() == 0`.
  - Blacksight table: row `{0, 1, -0.2f, 0x1c, ...}` now expects hand-off 1 with `blacksight_frames` unchanged (split the row's expectation: stick 1, blacksight 0).
- [ ] **Step 2: Run** `bash tests/run_input_regressions.sh` (or the `runtime-camera-test` line). Expected: FAIL on "focus hand-off" checks (hand-off 0 today).
- [ ] **Step 3: Implement** `guest_focus_zoom` beside `guest_blacksight`; in `camera_hook` compute `const int focus = !allowed && !blacksight && guest_focus_zoom(state, input);`, store `stick_until_us` when `blacksight || focus`, count `stats.focus_frames`, set trace flag bit 7 (`(uint32_t)focus << 7`); comment cites CP-109/CP-110, Sessions A/B1/C2 and E-A7.
- [ ] **Step 4: Add mutants** `focus-band-widened` (`-0.202f` → `-0.25f`), `focus-weapon-flags` (accept 0x2c), `focus-partial-blend` (drop the exact blend check); each must make `runtime-camera-test` fail.
- [ ] **Step 4b (CP-111 safeguards):** additional assertions in `test_focus_zoom_handoff`: both axes take nothing (yaw and pitch 0) on focus frames; entry and exit blends between look and focus (measured Session A curves, a0 lerped to −0.20, flags 0x0c) apply nothing and hand nothing off; after RMB release the first settled look applies 1x and ends the hand-off; weapon ADS (0x2c, −0.07) applies the ADS scale on the update after a focus frame; the existing Blacksight cases keep their expectations.
- [ ] **Step 5: Run** `bash tests/run_input_regressions.sh`. Expected: all PASS, every mutant killed.
- [ ] **Step 6: Commit** `fix(native mouse): hand the focus/zoom camera to the stick`.

### Task 2: Native-camera-idle stick fallback (BUG-01)

**Files:**
- Modify: `src/runtime_camera.c` (`last_update_us`, `camera_native_idle`, ownership flag and take discard)
- Modify: `src/runtime_camera.h` (declare `camera_native_idle`, `camera_note_stick_owned`)
- Modify: `src/runtime_pad.c:330-343` (merge condition, ownership edge)
- Modify: `gpu/shim/ps4_mouse.h` (`Input::DiscardMotion`), `gpu/shim/ps4gpu.cpp` and `gpu/ps4gpu.h` (`ps4gpu_mouse_discard_motion`)
- Modify: `tests/test_runtime_camera.c`, `tests/test_pad.c`, `tests/test_mouse_look.cpp`, and the `camera_mouse_to_stick` stubs (`tests/test_guest_abi.c`, `tests/test_pad_map.c`, any other)

**Ownership rule (CP-111 safeguard, mutual exclusion per mouse sample).** At every guest pad sample in
Native mode the right stick owns the mouse iff `camera_mouse_to_stick() || camera_native_idle()`; otherwise
the native adapter owns it. (1) Stick → native: whenever a pad sample merges the mouse under Native, the pad
calls `camera_note_stick_owned()`; the next `CAMERA_AXIS_YAW` update atomically clears that note and takes
with `allowed = 0`, so counts that arrived while the stick owned the mouse are discarded, never applied
natively (independent of the 0.25 s staleness rule). (2) Native → stick: on the first sample of a stick
ownership period the pad calls `ps4gpu_mouse_discard_motion()`, which clears the shaped sample's history
and axes (not the buttons) under the input mutex, so motion the adapter may already have applied is not
replayed through the stick. Buttons, capture, F1 (neutral pad before any merge), menus (sample forced
neutral by `ps4gpu_mouse_sample`) and focus loss (capture clears the sample and disarms the accumulator)
stay as today. Aim Assist keeps `camera_mouse_to_stick()` for its scope and controller claims are computed
from the physical gamepad before the merge, so the fallback is never classified as controller input.
No existing guest signal narrows "idle" to the Turning Point without a new hook; in non-interactive idle
contexts (loading, non-interactive cinematics, checkpoint transitions) the fallback gives exactly the
original stick semantics a controller or Legacy mouse already gives. Switching happens only at the idle
threshold crossing and at the next camera update, so it cannot oscillate at any frame rate above 4 fps.

**Interfaces:**
- Consumes: `camera_mouse_to_stick()` (Task 1).
- Produces: `int camera_native_idle(void)` (1 when no yaw update within `CAMERA_IDLE_US` = 250 000 µs, including before the first; reset by `camera_reset_for_tests`); `void camera_note_stick_owned(void)`; `void ps4gpu_mouse_discard_motion(void)`; `void Ps4Mouse::Input::DiscardMotion()`. Pad rule: `const int stick = !native || camera_mouse_to_stick() || camera_native_idle();`.

- [ ] **Step 1: Failing camera tests** `test_native_idle`: idle before the first update; not idle after admitted, gated, focus or `state == 0` yaw updates; updates every 100 ms (10 fps) stay non-idle; idle after a 260 ms stall; the next update ends idle. `test_stick_ownership`: after `camera_note_stick_owned()` the next update applies 0 on both axes and takes once; the following update applies 1x; the note is cleared only by a yaw update.
- [ ] **Step 2: Failing pad tests** (`native_idle` stub, `discard_calls` counter stub): native and not idle → `right_x==128`, no note, no discard; native and idle → `right_x==200`, note set, one discard on the first sample only, none on the next idle sample, a new discard after ownership returns to native and back; F1 capture with idle → neutral, no note; physical stick −32768 with idle → `right_x==0`; L2/R2 unchanged; `last_claim_deflection == 0` with mouse-only fallback; Legacy (`native_mouse=0`) never notes or discards.
- [ ] **Step 3: Failing core test** in `tests/test_mouse_look.cpp`: captured input with motion and RMB held → `DiscardMotion()` → sample axes (128,128), RMB still set, next motion produces a new deflection.
- [ ] **Step 4: Run** the input regression script. Expected: compile/link or assertion FAIL for the missing symbols and behavior; keep the raw RED log.
- [ ] **Step 5: Implement** the interfaces above; pad comment cites Sessions B1/B2/C1 and CP-111.
- [ ] **Step 6: Run** the input regression script (camera, mutants, Aim Assist, pad, mouse-look). Expected: PASS; keep the raw GREEN log.
- [ ] **Step 7: Commit** `fix(native mouse): feed the stick when the native camera has no consumer`.

### Task 3 (gated): LOOK look-intent (BUG-02)

Not authorized by this plan. The consumer that completes LOOK is unidentified (Session A: no direct reader of `owner+0x948`, `owner+0x964` or the request flags at completion; profile bits, `owner+0x90` 0x400 and the gameplay-map action were not watched). The stick-activity-flag hook (option A: post-call hook at `0xae83ea`, OR bits 0x2/0x4 into `owner+0x948` from the shaped mouse sample, floats untouched) is sufficient only if the consumer reads the flags or what `FUN_00ae83c0` derives from them. Decide after the identification step in NM6_R3.md (Session A3) or an owner decision to ship A as an experiment with physical acceptance.

### Task 4: Qualification evidence and documentation

**Files:** `docs/research/native-mouse/NM6_R3.md`, `OMP_RESUME.md`, `HANDOFF.md`, `AGENT_RESUME.md`, `PHASE2_STATUS.md`, `NM6_QUALIFICATION.md`, `docs/verification/V0277_RELEASE_QUALIFICATION.md`.

- [ ] **Step 1:** Run `bash tests/run_input_regressions.sh` once (Linux ELF) with `RTK_DISABLED=1`, keep the raw log in `$E/nm6r3/`.
- [ ] **Step 2:** Build an owner kit from the new commit (existing NM-6 kit procedure) and run the owner gate: Turning Point mouse-only (indicator H/V, glyph, completion); Ever Watchful EXAMINE and post-focus zoom H/V and recovery; ADS covered/uncovered with rotation, grenade, Blacksight, Aim Assist Off/Auto/On, menus, F1, Alt-Tab, controller and Legacy unchanged; LOOK recorded as known open (BUG-02).
- [ ] **Step 3:** Record results and commit `docs(native mouse): NM-6-R3-B results`.
