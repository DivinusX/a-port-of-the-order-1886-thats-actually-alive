# NM-5 hypothesis register

Statuses: OPEN (needs runtime), LOW PRIOR. No hypothesis is a cause yet. Shared shape under test:
both defects = "controller works, Native Mouse does not" in specialized views (audit §2:
take-and-discard with no reachable fallback).

## H1 — Unadmitted profile on the verified controller ⇒ gate rejects + motion drains (both scenarios)
- Claim: during the scoped view / monocular, `FUN_00adfc70`'s patched yaw/pitch call sites keep
  firing (so `camera_native_idle` stays false) but no gate admits the state (flags/a0/weights
  unknown), so every mouse sample is taken and discarded (`camera_hook:686,700-701`) while
  `runtime_pad.c:343` suppresses the mouse→stick merge. Mouse dead; stick alive.
- Supports: exact precedent for Blacksight (ARCHITECTURE §12) and focus/zoom (NM-6-R3 CP-109/110);
  the blocked-`scope`-weight unit rows (test_runtime_camera.c:201-247).
- Distinguish: trace shows per-update records during the view, allowed bit 1 clear,
  no hand-off bits; H1 REFUTED if the trace is silent.
- If true, candidate fix class: hand-off (like Blacksight) or native admission for the measured
  profile — NM-5C decision, not here.

## H2 — Third blend weight (scope channel) engages the chain-breaker specifically (R01 subcase)
- Claim: the telescopic sight blends `state+0x08` (b[2], the field the tests call `scope`) so
  `transition_accepts:512` and every settled gate close, even when look/aim weights otherwise fit.
- Status: OPEN; the current trace records only b[0]/b[1] (`trace_profile:560-571`) — positive
  identification needs the diagnostic-only b[2] extension.
- Distinguish: diagnostic trace extension (one field), or correlate: H1 trace activity + admitted
  look only right after scope-out.

## H3 — Monocular uses a different camera consumer; idle hand-off fires but the view ignores the stick (R02)
- Claim: the monocular camera never calls the patched sites (second caller `0x6a1dc6` /
  `FUN_00ae2b00`, or its own driver path, ARCHITECTURE §3/§5); `camera_native_idle` ⇒ mouse drives
  the virtual stick (CP-110 path), but the monocular view is not steered by the right stick, so
  even Legacy mouse emulation cannot move it.
- Distinguish: Phase-2B trace silence during the monocular **and** Phase-3 Legacy run also failing
  the mouse while the physical stick works ⇒ H3-strict (needs native-side work for its own
  integrator or a dedicated action feed; hand-off alone insufficient).
- Sub-variant H3b: idle hand-off active and working, defect predates/misses it — a Legacy or
  in-scene Native recheck should already move the view; downgrade to owner-recheck.

## H4 — Specialized interface consumes the engine's stubbed mouse device
- Device `0x90df80` / `sceMouseRead` stubbed "never connected" (runtime_services.c:626;
  ARCHITECTURE §2). Evidence against: D4 found no gameplay bindings; only `-dbgmenumouse`.
  LOW PRIOR; a gdb listener census during the monocular (look-style observation, separate auth)
  settles it cheaply.

## H5 — Tutorial/script gate: the view may move but the objective waits on a specific action (R01)
- Precedent: Chapter I LOOK tutorial required feeding gameplay action `0xd2` from native yaw
  (`camera_look_action_hook:713-721`), gated to the ≥200-action main gameplay mapper
  (`runtime_camera.h:20-23`). A scoped tutorial may hold a different action, evaluate in another
  mapper (the hook refuses by design), or require aim/fire rather than look.
- Distinguish: Phase-0 owner disambiguation (view vs completion); then a mapper/action census
  during 2A (observation protocol look4-look7; needs its own authorization).

## H6 — Transition ownership leak around specialized views
- Claim: entering/leaving the view strands the chain (`transition.chain`, aim-verified state) or
  accumulator arming, causing dead or double motion **after** the view, or jumps at the boundary.
- Tests pin focus/Blacksight exits (test_runtime_camera.c:644-650); nothing analogous exists for
  scope/monocular profiles.
- Distinguish: probe step (c) scope-out and 2B post-return steps: double-applied motion, an
  extra dead frame, or `discarded_gate` continuing where settled look should be admitted again.

## H7 — Adapter not installed/effective in the owner's session at all
- Zero-cost check: F1 badge, launcher `last-run.json` effective mode, startup "Native mouse:" line.
  Normal Native look reportedly works in the same sessions, so LOW PRIOR; keep for completeness.

## H8 — Host-side capture loss during the sequences (menu pointer / text / focus)
- The NM-5C menu-pointer page logic arms absolute cursor per engine page (window.cpp:146-202); a
  scripted tutorial that opens an engine menu page mid-sequence could disarm the accumulator and
  discard motion host-side. `ORDER1886_MENU_TRACE` lines during 2A/2B settle it.

## Root-cause gate for NM-5C
Minimum evidence per scenario: (i) trace/hand-off classification among H1/H2/H3 families; (ii) the
exact profile of the specialized view (flags, weights incl. b[2], a0, ctl identity); (iii) whether
the view follows the physical right stick (H3 vs H1); (iv) for R01, whether the defect is
view-motion or objective-completion (H5). No production patch before all four.
