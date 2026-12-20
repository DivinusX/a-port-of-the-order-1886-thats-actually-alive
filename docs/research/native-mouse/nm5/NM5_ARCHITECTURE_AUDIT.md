# NM-5A — Native Mouse static architecture audit

Owner brief: PROJECT NATIVE MOUSE §5 (NM-5A). Baseline: `research/nm5-specialized-input` @
`e5b64a4280f06ff010081f9c14a2d037028fc5c6` (verified integrated AMM + SMOOTH, intended v0.2.80;
AMM `27b10c15` and SMOOTH migration `1a0bc79d` confirmed ancestors,
`../../../order1886-nm5-evidence/baseline-history.txt`). Static only — no runtime executed, no
production change. Historical line references were re-read in this worktree and hold.

## 1. Full Native Mouse lifecycle (confirmed, with sources)

1. **Host mouse delta acquisition** — `gpu/shim/window.cpp`
   - `PollEvents` → `SDL_EVENT_MOUSE_MOTION` → `Ps4NativeMouse::accumulator.Motion(xrel, yrel)`
     (window.cpp:301). The accumulator (gpu/shim/ps4_native_mouse.h:63-68) ignores motion while
     disarmed and drops non-finite or >20 000-count jumps; take-once semantics via two atomic
     16.16 exchanges.
   - Arming: `UpdateMouseCapture`/`UpdateNativeMouse` (window.cpp:127-213). Armed only while
     captured && (`adapter_live` || `observe`) && F1 not capturing (202-204). Any menu-page change
     or focus/F1/Esc release disarms and **discards pending motion** (174, 199-202). Capture itself
     requires `mouse_look && !released && !(text||F1||menu) && focus` via `Ps4Mouse::WantsCapture`.
   - Legacy path separately: `Ps4Mouse::input` speed-window sample (`ps4_mouse.h`, window.cpp:233
     region) → published to `ps4gpu_mouse_sample` for stick emulation.
2. **Native vs Legacy selection** — startup: env `ORDER1886_NATIVE_MOUSE` (1/trace) else
   `native_mouse` in runtime.ini (`runtime_camera.c:734-755`; mirrored in
   `ps4_mouse_settings.h:83-88`). Hooks are installed **only at startup** and only when every
   verified code range hashes and both call sites match (`camera_verify` 93-116,
   `camera_install_build` 209-240: all stubs emitted before any patch — no partial install).
   F1 can switch `adapter_live` live **only if installed at startup** (`ps4_overlay.cpp:1377-1388`);
   a legacy-started launch shows Restart. Failure reason surfaces via
   `ps4gpu_native_mouse_unavailable` → F1 badge and launcher status (`runtime_camera_setup:762-766`).
3. **Guest interception** — two call sites inside the player camera controller `FUN_00adfc70`
   (yaw 0xae11e7 → `FUN_00adcb60`, pitch 0xae1c83 → `FUN_00add560`) and the action-evaluator value
   store 0x90bd1f in `FUN_0090bc10` (`runtime_camera.c:58-73`). Stubs save caller-saved GPRs +
   xmm0-15, call the SysV hook, then tail-jump to the original integrator (`runtime_camera.h:49-59`).
4. **Camera context detection (the gates)** — `camera_hook` (596-709) per yaw update:
   - `guest_accepts_look` (390-395): settled look = state float 0 ≈ 1.
   - `guest_accepts_ads` (416-449): settled blend (0,1,0) **and** a measured input profile:
     cover `0x2c`+cover bits; open weapon `0x2c` + `state+0xa0 ≈ −0.07`; throw `0x0c` + `−0.80`;
     constrained `0x1c` + settings pair (−0.5, −0.4) at `state+0x94/+0x98`.
   - `transition_accepts` (505-555): entry/release blends only with same-controller unbroken chain
     and endpoint proof; **any non-zero third weight `b[2]` is an explicit chain breaker** (512).
   - `guest_blacksight` (458-468): `0x1c/0x11c`, a0 ∈ (−1.8, −0.9) → hand mouse to the stick.
   - `guest_focus_zoom` (475-483) + focus-blend logic (619-651): settled `0x0c/0x1c`, a0 ≈ −0.20,
     and its entry/release blends → hand off to the stick (0.1 s window).
   - `camera_native_idle` (495-497): no yaw update for 0.25 s → hand off (Prologue Turning Point
     precedent, BUG-01/CP-110).
5. **Camera orientation update** — admitted native motion is added to the game's own integrator
   argument (`*xmm0 += yaw/pitch`, guest sign flip 285, pitch paired per update 704-708); clamps,
   wrapping, smoothing, aim assist terms all stay the game's (`runtime_camera.h:3-8`).
6. **ADS sensitivity** — settled ADS scales by the live F1 multiplier (`live_ads` 365-368,
   `ps4gpu_native_mouse_ads_scale`); blend frames lerp `w_look + w_aim·ads` (654-655).
7. **Controller fallback** — `src/runtime_pad.c:334-352`: while native is active, mouse axes are
   **withheld from the right stick** unless `camera_mouse_to_stick()` or `camera_native_idle()`;
   CP-111 mutual exclusion (one discard per stick-ownership period; `camera_note_stick_owned`).
   LMB/RMB → R2/L2 mapping is unconditional (356-359). Physical stick, keyboard and pad buttons are
   untouched. Pinned by `tests/test_pad.c:206-235`.
8. **Menu / cinematic gating** — pause/title/loading: the game does not call the integrators;
   pending motion goes stale and is discarded (E-P1, ARCHITECTURE §7.3). F1/text: host disarms.
   Original menus (NM-5C): `Ps4MenuPointer` + absolute cursor only when `adapter_live`
   (window.cpp:146). QTEs/cinematics/traversal were listed **not verified** at NM-4 (§7.3 row 5)
   and rely on the same stale-discard behaviour.

## 2. The take-and-discard interaction (key static finding)

`camera_hook` **consumes the accumulator on every yaw update regardless of the gate result**
(`ps4gpu_native_mouse_take(allowed && !stick_owned, …)`, 686; rejection → `discarded_gate`, 700-701).
Each such update also refreshes `last_update_us` (599), which keeps `camera_native_idle()` false.
While native is live, the pad suppresses the mouse→stick merge (runtime_pad.c:343).

Consequence: **for any camera context that keeps calling the verified integrators with a profile no
gate admits, mouse motion is drained and thrown away every frame, and no fallback is reachable** —
the mouse is dead in that context while the physical stick still works (the game reads the stick
directly). This is exactly the owner-reported shape for both NM5-R01 and NM5-R02, and it contradicts
the one historical note that "unknown modes fall back to stick emulation"
(`ARCHITECTURE.md:124`): that fallback holds only when the patched controller *stops* updating.
The already-fixed Blacksight and focus/zoom cases are precedents of this same mechanism being hit
and solved by an explicit hand-off (`ARCHITECTURE.md` §12, NM-6-R3 §CP-109/110).

## 3. Scenario-relevant specifics

### NM5-R01 — Tesla's scoped rifle tutorial (Essex M84, telescopic sight)
- The engine component `R7MonocularAimInputDriver` is annotated **(scope)** in the static map
  (`ARCHITECTURE.md:53`), with separate `scope camera sensitivity/spin` tunables; driver init
  `FUN_006a1050` resolves `AimInput/InvertedAimInput/SpinInput` actions and add-angle candidates
  `FUN_006a28d0/b70/e10` (§3). D1 excluded these as camera drivers **for normal look only** — it
  does not prove the scoped view bypasses the player controller.
- The existing unit matrix names state float 2 **`scope`**: every scope-engaged blend (`b[2] ≠ 0`)
  is deliberately blocked: `open_aim` negatives `{…,0,1,1…}`, `blocked[]` `{0,0,1,…}`, `{0,1,1,…}`
  (`tests/test_runtime_camera.c:201-247`). Settled look requires `b[0] ≈ 1`, so a scoped blend
  cannot pass either settled gate or the transition chain (512).
  → If the telescopic view reports (look, aim, **scope**) weights or any other unknown a0/flag
  profile on the verified controller, the gates reject and §2 kills the mouse. **Hypothesis, not
  cause yet**: no recorded trace exists for this scene (see §5).
- Tutorial-completion gating is a separate axis: the Chapter I LOOK tutorial required feeding
  gameplay action `0xd2` through the look-site stub (`bdce55ed`, `runtime_camera.c:711-721`) because
  native motion never reached that script action. A sniper tutorial that holds a *different*
  action, or evaluates it in another mapper (`CAMERA_LOOK_ACTION_MIN_ACTIONS = 200` gates to the
  main gameplay map, `runtime_camera.h:20-23`), would be unaffected by that hook. Owner wording
  ("does not control the aiming view") points at the view first; disambiguate in NM-5B.

### NM5-R02 — TS-28 Monocular (Chapter III scene 6)
- Zero recorded measurements for any monocular context (grep over all NM docs: only the
  `R7MonocularAimInputDriver` component name). Independent investigation found **no evidence it
  shares R01's mechanism**: the monocular is most likely a separate observation camera (candidate:
  second caller `0x6a1dc6` / `FUN_00ae2b00`, `ARCHITECTURE.md:124`), whereas the scope is an aim
  mode of the player camera. Whether it is steered by the right stick (hand-off would fix it) or by
  its own integrators (new verified site needed) is unknown statically.
- If its camera does not call the patched sites at all, `camera_native_idle` should hand the mouse
  to the stick — the fact that the owner sees nothing means either the player controller keeps
  updating behind the monocular (§2 case) or the monocular does not consume the right stick
  (then even Legacy mouse emulation could not drive it — check Legacy in NM-5B, cheap discriminator).
- Engine-side mouse device `0x90df80` is never read (stubbed `sceMouseRead`,
  `ARCHITECTURE.md:44-46`; D4: no gameplay action bindings). If a specialized interface used it,
  neither stick nor our paths reach it; no static sign of that, registered as low-prior H4.

## 4. Similar specialized contexts elsewhere (enumeration only — no scope expansion)
Same gate/drain exposure wherever the integrators keep running with an unadmitted profile:
in-game cinematics and QTE camera blends, traversal cameras, turrets (title has none observed),
the deferred NM-6-R2 weapon-cycling wheel (`ROADMAP.md:179-183`), and the L2 Examine camera beyond
the already-handed settled focus state. §7.3 already marks cover/QTE/cinematics/traversal as
never positively measured in native mode. Do not add handling for any of them without evidence.

## 5. Instrumentation already present, and gaps
- **Camera trace**: `ORDER1886_NATIVE_MOUSE=1|trace` + `ORDER1886_NATIVE_MOUSE_TRACE=<file>` writes
  one 32-byte record per controller update: time, game step-in, added native delta, committed
  yaw/pitch, flag bits (allowed 1, focus-blend 2, ADS 3, blend 4, pending-entry 5, Blacksight 6,
  focus 7, estimate 8-15) and `state+0xa0 ×10000` (bits 16-31), plus `pad` = `input+0x314` and
  weights b0/b1 ×200 (`runtime_camera.c:560-594`). Works during real native runs too, not only
  trace mode. Launcher strips inherited `ORDER1886_*` vars (`CLAUDE.md:62-63`), so diagnostics must
  be passed via `tools/order1886_graphics_probe.py --env` or a staged kit, never a plain shell.
- **Gaps**: the trace does **not** record the third weight `b[2]` (the scope channel) nor the
  controller pointer, so "gate rejects because b2≠0" is invisible today; pad-level state
  (`native`, `stick`, hand-off windows) and `CameraStats` counters are test-only, not dumped.
  A specialized camera outside the patched sites is invisible by construction.
- Other hooks: `ORDER1886_MENU_TRACE` (capture/armed state per change, window.cpp:191-196),
  `ORDER1886_AIM_ASSIST_TRACE`, `ORDER1886_PAD_FILE` replay, launcher `last-run.json`
  requested/effective mode (`scripts/order1886_mouse_controls.py:124-162`), F1 Controls badge.

## 6. Test and regression surface relevant to NM-5
`tests/run_input_regressions.sh` (shared Linux+Windows, CI workflow
`order1886-input-regressions.yml`): pad map/service incl. ownership merge, host mouse look,
deterministic native vectors, guest ABI, stub codegen, camera gates + 47 mutants
(`tests/mutate_runtime_camera.sh`), aim assist, menu pointer/hooks. A new camera-context branch
must land with vectors + mutants here (project convention since NM-4). Release gate: build with
`bash build.sh --test` (CLAUDE.md:47); Python suite `python -m unittest discover -s tests`.

## 7. Confirmed facts vs hypotheses
**Confirmed (static, this baseline):** §1 lifecycle; the gate table; take-and-discard §2;
b2≠0 blocked by construction (§3 R01, tests); LOOK hook is action-0xd2/gameplay-map-scoped;
no recorded monocular or Tesla-scope evidence anywhere in the research set; issue #109 closed on
v0.2.77 with owner 8/8 Windows qualification.
**Hypotheses (need runtime):** whether R01/R02 profiles keep calling the patched sites (H1/H2),
whether the monocular reads the right stick (H3), an action/script gate for the tutorial (H5);
see `NM5_HYPOTHESIS_REGISTER.md`.
**Evidence limitation:** original raw traces (`$E = ~/Projects/order1886-native-mouse-evidence`,
Linux) are not on this host; this audit stands on the committed analyses, source and tests.
