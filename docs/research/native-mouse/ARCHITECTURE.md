# Native PC mouse — input architecture (Issue #109, research v0.2.76.0)

Branch `research/native-pc-mouse`, based on the `v0.2.76` release commit `7732115`.
Evidence outside Git: `~/Projects/order1886-native-mouse-evidence` (see `EXPERIMENTS.md`).
Guest addresses are image-relative (RVA) in the CUSA00785 APP_VER 01.02 executable that the
launcher prepares; no game bytes are reproduced here.

## 1. Host input flow (v0.2.76, verified in source)

```
SDL3 event queue (window thread, WindowSDL::PollEvents, gpu/shim/window.cpp:138)
 ├─ UpdateMouseCapture()  window.cpp:122   relative mode on/off: mouse_look && !released && !F1/text && focus
 ├─ Esc (captured) / F6   window.cpp:157   release / toggle capture  (Esc never reaches the game)
 ├─ SDL_EVENT_MOUSE_MOTION window.cpp:195  Ps4Mouse::Input::Motion(xrel, yrel)  — signed float accumulate
 ├─ mouse buttons          window.cpp:199  LMB bit0, RMB bit1
 └─ Input::Update(now, sensitivity, invert) window.cpp:233, once per PollEvents
        ps4_mouse.h:109  push (interval, dx, dy) into history, keep last window_ms (6 ms) of REAL time
                         v = sum(d)/span  → mouse SPEED in counts/s
                         Shape(): m = |v|·gain/127, gain = 0.08·sens/100·2.5
                                  shaped = 0.18 + 0.82·min(m,1)^(1/1.4)   (radial)
                         → published Sample {x,y bytes, buttons}
guest scePadReadState (any guest thread) → runtime_pad.c pad_read_state → sample() → sample_host()
        runtime_pad.c:283  F1/overlay open → neutral pad
        runtime_pad.c:319  ps4gpu_mouse_sample(): copy published sample (no consume)
        runtime_pad.c:322  right stick = whichever of {mouse, gamepad/arrows} deflects more, per axis
        runtime_pad.c:324  LMB → R2 (255), RMB → L2 (255)
```

Consequences, measured with the production header (`EXPERIMENTS.md` E-H1):

- Mouse **displacement is not transmitted**, only a smoothed speed mapped to a stick angle.
  Any motion jumps to 18 % deflection; the stick saturates at 657 counts/s at sensitivity 100
  (131 counts/s at 500). A 20-count flick and a 2000-count flick give the same stick integral.
- The sample is a level, not a delta, so guest polling frequency does not amplify or consume
  motion (good, and it must stay so for legacy mode).
- No camera information exists on the host side: the game converts stick angle into a turn
  rate with its own acceleration and ceiling (section 3).

## 2. Guest input layer (CUSA00785 01.02, static analysis)

| RVA | What | Evidence |
| --- | --- | --- |
| `0x90ce80` | per-pad poll: the only `scePadReadState` call (`0x90cf8c`). Normalises sticks to [-1,1], scaled radial dead zone (global `0x1715138`), splits each axis into ± half-axes, publishes change events | decompile `ghidra/out-pad-mouse.c` |
| `0x90df80` | engine mouse device: the only `sceMouseRead` call (`0x90dfc1`), up to 8 records, accumulates dx/dy/wheel, keeps a clamped cursor, publishes change events to the same listener table | same |
| runtime | `sceMouseRead` is stubbed "never connected" (`src/runtime_services.c:626`) | source |
| strings | `-dbgmenumouse`: "Start the game with the mouse enabled for use with the debug menu"; Iggy (Flash UI) mouse events | image strings |

So the engine has a mouse channel, but its only documented consumer is the debug menu / UI
cursor. Whether a gameplay camera binding reads it is an open question for NM-2 (section 4).

## 3. Guest camera input drivers (static analysis, names from the engine's symbol records)

- Components `R7AimInputDriver`, `R7MonocularAimInputDriver` (scope), `R7HintLookInputDriver`.
- Tunables `look|aim|scope camera sensitivity`, `…camera spin speed`, `…camera spin acceleration`
  (copied together by `FUN_00304100`): the stick drives an angular velocity with acceleration
  and a ceiling — the "turn-speed ceiling" the v0.2.29 notes describe.
- Actions resolved by symbol hash in the driver init `FUN_006a1050`: `AimInput`,
  `InvertedAimInput`, `SpinInput`, `SouthpawSpinInput` (+ more), stored at `this+0x340…0x360`.
- Script node `R7DisableCameraInputNode`: the game itself can disable camera input; a native
  path must honour it.
- Driver vtable (derived class seen first) at `0x1636380` (base-relative relocations).
  `FUN_006a28d0`, `FUN_006a2b70`, `FUN_006a2e10` add a float argument to `this+0x448`,
  `+0x44c`, `+0x450` respectively, gated by flag bits of a linked object: a game-native
  "add angle" entry point candidate.

## 4. Proven camera data flow (CUSA00785 01.02, dynamic evidence, EXPERIMENTS D1–D14c)

```
pad poll FUN_0090ce80 ─ listener 0x907d70 ─► device table (*(img+0x16b5ea0)) pad slot +0x2c+axis*4
   └─ GetAxis FUN_00907e80 (only caller: evaluator)                                   [D3b, D8]
action evaluator FUN_0090bc10 ─► 8-action stick map (axes 10 angle / 11 magnitude)     [D9, D10]
stick component FUN_00adb7a0 (polar, radial dead zone 0.15) at owner+0x860 ─► +0xf0/+0xf4 [D11b]
player controller FUN_00ae83c0(owner) ─► input snapshot owner+0x964/+0x968 (= input+0xc) [D11b]
FUN_00ae8eb0 ─ call 0xae8f30 ─► camera controller FUN_00adfc70(ctl, settings, input=owner+0x958)
   response curve + ramp (≈20 frames) + aim-assist term ctl+0x790 + scene clamps        [D12b, D13]
   ─► yaw accumulator ctl+0x120/+0x124 ─► output yaw   ctl+0xd0 = acc + ctl+0x140 + ctl+0x14c
   ─► pitch accumulator ctl+0x130/+0x134 ─► output pitch ctl+0xcc                       [D14b/c]
```

Not the camera (each excluded by evidence): the 11 `FUN_006a1050` aim-driver objects (static
while turning, D1); the mouse device (never read, no bindings in any gameplay map, D3b/D4); the
22 axis-8 actions except action 62 → Intuition blackboard, which nothing reads (D5–D7c); the
`FUN_00d160c0` stick instance (output never read, D11); `FUN_006a53f0` / `FUN_006ab0d0` (only
"is look active?" threshold tests, D12b).

**Causal proof**: writing `ctl+0x120/+0x124` (yaw) or `ctl+0x130/+0x134` (pitch) with no stick
input persists and turns the rendered view (≈46° per 0.8 rad write; screenshot diff ≈25–44 vs
≈1.5 baseline). Writing only the output field `+0xd0` is overwritten in the same call and the view
does not move (D14). So the accumulators, not the outputs, the stick, the action values, the
device table or the matrix, are the authoritative integration point.

Guest-side limitations measured (60 Hz): turn rate ramps from 0 to ≈2.5 rad/s over 10 frames and
≈3.7 rad/s by 20 frames; a mouse delta fed as stick deflection is smeared over that ramp. Clamps
on the rooftop ledge: yaw 0.703…2.448 rad, pitch −0.361…+0.861 (settings: −65°/+75°, ±2π).

## 5. Integration candidates and recommendation

| Approach | Integration point | Verdict |
|---|---|---|
| A. Direct camera-state injection | add the mouse delta (rad) to `ctl+0x120/+0x124` and `+0x130/+0x134` **before** `FUN_00adfc70` runs each frame, so the guest still applies clamps, aim assist, offsets and `R7DisableCameraInputNode` gating downstream | **Recommended** (proven by D14b/c) |
| B. Better stick emulation (current path, tuned) | `ps4_mouse.h` → right stick | Keep as the legacy fallback; cannot remove the guest ramp/ceiling (E-H1, D13) |
| C. Native guest mouse device | sceMouse → mouse device table | Rejected: the game binds no mouse actions in any gameplay map (D4); would need new action bindings plus a camera rate path, i.e. still the ramp |
| D. Matrix / render-side camera | rendered view matrix | Rejected: downstream of the game state; aim, collision and gameplay would disagree with the picture |

Recommended prototype (NM-4, behind a setting that defaults to off):

1. **Host**: SDL3 relative motion → a header-only accumulator beside `ps4_mouse.h`
   (counts × sensitivity → radians, invert, optional smoothing off by default). One atomic
   exchange per guest frame hands `{dyaw, dpitch}` to the adapter; no cached guest pointers.
2. **Guest adapter** (`src/runtime_camera.c`, the CI path filter already reserves it): rewrite the
   5-byte call at `0xae8f30` (`e8 3b 6d ff ff`, preceded by `48 8d 93 58 09 00 00`) to a stub that
   saves all GPRs and XMM0–15, calls `ABI camera_mouse_pre(ctl=rdi)`, restores, and tail-calls
   the original `FUN_00adfc70`. The adapter adds the deltas to both yaw and both pitch
   accumulators, wraps yaw to ±π like the guest, and lets the guest clamp.
3. While mouse look is active, the mouse contribution to the virtual right stick is zeroed (no
   double turning); the controller stick path is untouched, so pad/mouse switching is per-frame.
4. **Gate**: activate only when the call-site bytes, the `FUN_00adfc70` prologue and the commit
   bytes at `0xae189c`/`0xae1900` match; otherwise log once and keep the legacy path.

## 6. Risks and open items (to be closed in NM-4 before any default-on decision)

| Risk | Status / mitigation |
|---|---|
| Other camera modes (ADS/scope `R7MonocularAimInputDriver`, cover, turrets, horses/vehicles, QTE, cinematics) may use another controller or the second caller `0x6a1dc6` / `FUN_00ae2b00` pass | Not yet measured; NM-4 step 1 is a mode-coverage trace. Unknown modes fall back to stick emulation |
| Frame-rate dependence (30 / uncapped) | Only 60 Hz measured; direct injection is frame-rate independent by construction (delta per frame), to be verified |
| Editions: only CUSA00785 01.02 byte-verified; the "six title IDs share 01.02" claim is unverified | Byte gate; unverified builds keep the legacy path |
| Script-disabled camera input | Applying before `FUN_00adfc70` lets the guest's own gating run; verify with a cinematic in NM-4 |
| Aim assist, recoil (`ctl+0x790`, `+0x140`, `+0x14c`) | Left to the guest; mouse adds only to the accumulator |
| ABI / threading | Stub saves GPRs + XMM0–15 (MS x64 callee-saved XMM6–15 on Windows); the guest-ABI test in CI covers SysV and MS x64 register preservation |
| #109 pause-menu cursor (`window.cpp:157–162`, Esc/F6) | Unchanged by this design; relative mode stays tied to focus/overlay state |

## 7. Cross-platform design constraints (owner requirement, brief §16)

Linux is the main environment for research, implementation, instrumentation and gameplay campaigns.
Windows has to be compatible by design. Windows qualification means CI compilation, the shared
automated tests and one short physical smoke test. Full Linux gameplay campaigns are not repeated on
Windows unless evidence shows a platform-specific risk.

**One implementation.** Each layer below has a single implementation, shared by both platforms:

| Layer | Where | Platform dependence |
| --- | --- | --- |
| Host capture: relative mode, focus, release, cursor | `gpu/shim/window.cpp`, SDL3 only | SDL3 abstracts it. No Win32/X11/Wayland calls in shared logic. Any OS-specific fix goes behind one small adapter. |
| Mouse delta accumulator (lossless counts → angle) | header-only, beside `gpu/shim/ps4_mouse.h` | none. Pure arithmetic with fixed-width integer and float types, deterministic, no clocks or OS calls. |
| Guest camera adapter (identity check + application) | runtime C, beside the existing ISA stubs | Guest code is the same PS4 x86-64 bytes on both hosts. The adapter sees only guest addresses and the guest SysV ABI, which the runtime already bridges on both hosts. |
| Edition and build gate (byte fingerprints) | data recipe shared with `scripts/order1886_editions.py` policy | none |
| Settings, F1 and launcher | existing `ps4_settings`, overlay, launcher | already cross-platform |

**Portability audit items for any guest hook** (to be closed before NM-4 code lands):

- Guest ABI: guest code is SysV x86-64 on both hosts. Host-side C called from a guest stub must
  not assume the host calling convention. On Windows the host is MS x64, so a stub must use the
  same thunk discipline as the existing ISA rewrites (`src/isa_rewrite.h`) and save XMM6–15
  where the host ABI needs it.
- Pointer lifetimes: never cache guest object pointers across frames or levels. D1 showed
  that driver objects are re-created per scene, so resolve them per call or through validated
  handles.
- Structure alignment: read guest fields through explicit offsets with `memcpy` into
  fixed-width types. No host struct overlays whose packing could differ between MSVC-style and
  SysV layouts.
- Threading: deltas are produced on the SDL event thread and consumed on the guest update thread.
  Use one atomic exchange per frame. No platform locks in shared code.
- Executable signatures: the hook activates only after verifying the bytes at each patched site
  (as `Ps4Cheats` does). An unknown or ambiguous build keeps the legacy stick path and logs once.
- GPU vendor: nothing in the input path touches graphics, so there is no AMD/NVIDIA dependency.

**Shared test vectors.** The accumulator and the gate get deterministic vectors (input count
sequences → expected angle deltas; byte windows → accept/refuse) in one C/C++ test file. It is
compiled the same way as `tests/test_pad*.c` in `.github/workflows/order1886-input-regressions.yml`
(Windows MSYS2 clang64 job) and by the Linux build. That workflow currently has only a Windows job
and does not list `ps4_mouse.h` or `tests/test_mouse_look.cpp` in its path filter. NM-4 would add
both, plus a Linux job. That is a workflow change that needs owner authorisation, and it is not run
remotely without it.

**Windows acceptance session (final, short):** native mouse look and aim, switching between mouse
and controller, F1 open/close and setting persistence, focus loss and regain (Alt-Tab), Esc and pause
behaviour, normal shutdown.

## 7. NM-4 prototype (experimental, off by default)

### 7.1 Camera semantics (CUSA00785 01.02, static + E-D13..D16)

| field | meaning |
|---|---|
| `ctl+0x124` / `+0x120` | yaw target / current (critically damped smoother, ω = 2 / smooth time `+0x12c`, velocity `+0x128`) |
| `ctl+0x134` / `+0x130` | pitch target / current (`+0x138` velocity, `+0x13c` smooth time) |
| `ctl+0xd0` / `+0xcc` | committed yaw / pitch = wrap(current + offsets `+0x140`, `+0x14c`); what renders |
| `ctl+0x790` | aim-assist term added to current and target before the commit |
| `ctl+0x8` bits 0x10/0x20 | cancel: copy current → target, zero velocity |
| `*(rsi)` of the controller | camera blend weight (1 = this camera shown; 0 while L2 Examine blends) |

Write order per frame: integrators add the frame step to the **targets** (yaw `0xae11e7`, pitch
`0xae1c83`) and clamp to the scene arc (settings `+0x30..+0x40`) or wrap; SmoothCD moves current
toward target; aim assist; commit to `+0xd0/+0xcc`. Writing targets alone is what the game itself
does, so the adapter never writes either field: it only changes the step the game integrates.

### 7.2 Design

```
SDL relative motion (window thread)
  -> Ps4NativeMouse::Accumulator (lock-free, 16.16, consume-once; disarmed = discard)
  -> ps4gpu_native_mouse_take(allowed, now)      [libps4gpu bridge]
  -> camera_hook (guest thread, from the stub at the yaw call)
       yaw step  += mouse yaw   (xmm0)        -> original FUN_00adcb60 (clamp/wrap)
       pitch step += mouse pitch (same update) -> original FUN_00add560
```

- Stubs: save rax, rcx, rdx, rsi, rdi, r8–r11, xmm0–15 in an aligned frame; call the SysV hook;
  restore; tail-jump (`jmp [rip]`) to the original integrator so its return goes straight back to
  the game. Callee-saved registers are never touched; on an MS x64 host the hook is `sysv_abi`, so
  no shadow space is involved and XMM6–15 are preserved by the save area.
- Install: after relocations, before the ISA rewrite and page protection. Every verified range
  (controller, both integrators, per-frame caller) must hash to its SHA-256 and both call sites
  must hold `e8 rel32` to the expected targets; all stubs are emitted before any call site is
  patched (no partial install). Any mismatch: nothing written, legacy path kept.
- Ownership: while the adapter is live and the mouse is captured, `runtime_pad.c` stops merging
  mouse axes into the right stick; buttons (LMB R2, RMB L2) and the physical stick are unchanged.
- Activation: `ORDER1886_NATIVE_MOUSE=1` only (developer). `=trace` installs the stubs for
  measurement without applying motion. No launcher or F1 UI.

### 7.3 Permission gate

| state | how native motion is kept out | evidence |
|---|---|---|
| pause menu, title, loading | the game does not call the integrators; motion made meanwhile is stale on resume and discarded | E-P1 |
| F1 overlay, cursor released (Esc/F6), unfocused window | host disarms the accumulator; every disarm discards pending motion | core tests, `window.cpp` |
| L2 Examine (another camera blends in) | blend weight `*(rsi)` is 0, take refused | E-D19 |
| scene limits (ledge arc) | the game's own integrator clamps after the addition | E-M1 (yaw stops at ≈1.0 rad, legacy at 0.990) |
| cover, aiming (ADS sensitivity), QTEs, in-game cinematics, traversal | **not verified**: the integrators may run there while the stick is ignored upstream | — |

An earlier reading (E-D18..D24) that the pause menu blocks input only upstream and would be
bypassed was disproved by E-P1. Activation stays developer-only (`ORDER1886_NATIVE_MOUSE=1`), and
the install line names the unverified states.

## 8. NM-4.1 update (ADS)

E-A6…10 supersede the hidden-controller interpretation. The first three settings floats
weight **input response curves** within `FUN_00adfc70` (`0xadfcef…0xadfda5`, `0xae0665…0xae0798`).
Normal weight zero does not imply an inactive integrator. Both axes still use `0xae11e7` /
`0xae1c83` with the same live controller. `0x6a1dc6` had zero hits, including equipped aim.

The two verified calls pass controller, settings and input in rdi/rsi/rdx. Leave these intact
for the SysV hook; rcx points at saved xmm0 and r8d carries the axis. The original registers
are restored before the tail jump on both hosts. No new call sites, hashes, or GPU interface.

- Normal look: unchanged NM-4 gate and tuning.
- ADS: require the settled (0,1,0) endpoint **and** a measured profile, ignoring only the
  two stick-activity bits at `input+0x314`. Take Cover: `0xac`. Left Behind: `0x1c`
  **and** the exact settings pair `(-0.5,-0.4)` at `state+0x94/+0x98` (E-A18/19).
  Examine also has `0x1c` but `(-0.3,-0.47)`. Controller flags at `ctl+8` change at the
  yaw limit, so they cannot identify the mode. No exception for scope or unknown profiles.
  This is an observed profile, not a universal weapon enumeration.
- One take at yaw even on rejection. Scale both mouse components only, stash pitch for the
  same controller/update. `ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY` is a multiplier (0.05…20,
  default 0.6). The guest retains all pad steps, clamps, recoil and aim corrections. No matrix
  or angle-field writes. Trace bit 3 denotes ADS; bits 0…2 and record size unchanged.

## 9. NM-4.3 and NM-4.4 updates (uncovered ADS, transition ownership)

- NM-4.3: input bits `0x40/0x80` are cover bits, not weapon bits. Uncovered weapon aim is plain
  `0x2c` (shared with unarmed zoom) and is admitted only with the active camera parameter
  `state+0xa0` in the weapon-aim band (-0.07; unarmed zoom and Examine -0.2, constrained -0.47).
- NM-4.4: aim entry and release are a two-way blend of `state` floats 0 (look) and 1 (aim), float 2
  zero, about 300 ms in and 500 ms out at 60 fps. The endpoint gates admit neither side of it, so
  NM-4.3 discarded the mouse for the whole blend, while the game keeps its own stick live and lerps
  the stick step by the weights (measured, nm44legacy60). The blended block is linear:
  `a0 = w_look * a0_look + w_aim * a0_aim` (owner trace, 13 of 16 entries exact to quantization).
- Ownership rule (one adapter, one take per update, no second path): a blend frame is admitted only
  when both endpoints are proven and the chain is unbroken on the same controller.
  - Look endpoint: always (the look gate admits any settled look).
  - Aim endpoint, release or re-entry: an admitted settled aim earlier in the same chain. Flags may
    only carry `0x0c` plus aim/cover bits (no `0x10`, `0x400` or unknown bits).
  - Aim endpoint, entry: the settled-aim flag profile, then cover bits (NM-4.2 rule), or for plain
    `0x2c` the endpoint parameter extrapolated as `(a0 - w_look * a0_look) / w_aim`, with `a0_look`
    from the last admitted settled look; it must land in the weapon band on two consecutive frames
    within 0.001. The first entry frame is therefore discarded (one frame, about 17 ms).
  - Chain breakers: a frame no rule admits, a third weight, a parked blend (look weight unchanged),
    a different controller. After a break only a settled endpoint reopens.
- Scale on a blend frame: `w_look + w_aim * ads_multiplier`, the same lerp as the guest's stick, so
  sensitivity moves continuously from 1 to the ADS multiplier and back; settled endpoints unchanged.
- Trace (diagnostic): flags bit 4 admitted blend frame, bit 5 entry frame awaiting its second
  estimate, bits 8-15 the entry estimate x1000. Record size unchanged.

## 10. Cheats and the native mouse (NM-4.5)

Cheats are byte swaps in the loaded image (`gpu/shim/ps4_cheats.cpp`): every site's expected bytes
are checked before the first write, caves go in before their jumps and come out after them, and
`runtime_guest_patch` (`src/probe.c`) restores the segment's protection after each write. F1 > Mods
calls `SetEnabled` on the press (live), then saves `cheats=` in graphics.ini; `ApplySaved` re-applies
it at start. The native mouse adapter shares nothing with this path: its stubs sit in their own page
after the image and hook 0xae11e7/0xae1c83; the nearest cheat site (0xa1059b) is 0xd0c4c bytes
away, and no
NM file touches ps4_cheats, ps4_overlay or ps4_settings. NM-4.5 adds one log line per successful
switch (7a8a56c).

## 11. NM-5A/5B: F1 Controls tab and the mouse settings model

**One store.** `runtime.ini` (the state folder, `ORDER1886_CONFIG`) holds every mouse control:

| Key | Values | Default | Owner | Applies |
|---|---|---|---|---|
| `mouse_sensitivity` | 10..500 % | 100 | launcher setting, imported back from F1 (`MENU_SETTING_MAP`) | live, native and legacy |
| `mouse_invert_y` | 0/1 | 0 | launcher setting, imported back from F1 | live, native and legacy |
| `native_mouse` | 0/1 | 0 (legacy, the public default) | runtime-owned (`RUNTIME_OWNED_SETTINGS`, carried by Play) | next start, or live (below) |
| `mouse_ads_sensitivity` | 10..200 % of normal while aiming | 60 | runtime-owned, carried by Play | live, native camera |
| `aim_assist` | 0 Off, 1 Auto, 2 On | 1 (Auto) | runtime-owned, carried by Play | live, every input device (§16) |

Rules (`gpu/shim/ps4_mouse_settings.h`, mirrored by the launcher normalisers and by
`runtime_camera.c` for the mode): text that is not a whole number keeps the default, a number
outside the range is clamped, the last line wins. graphics.ini (cheats, quality) is a separate file
written only by `SaveQuality`; `Save` (F1 close) writes runtime.ini only, so a mouse change cannot
touch the cheat selection and a cheat switch cannot touch the mouse keys (tested).

**Precedence**, highest first:
1. A launch option for this launch only: `ORDER1886_NATIVE_MOUSE` (1/trace native, any other set
   value legacy) and `ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY` (0.05..20). Never written back:
   `native_mouse_saved` / `mouse_ads_saved` keep the file's values and `Save` writes those.
2. An F1 change: applies at once (atomics; the ADS multiplier is read by the adapter from libps4gpu
   on every yaw call through `ps4gpu_native_mouse_ads_scale`), replaces the launch option for the
   rest of the launch, and is saved when F1 closes (or the window closes with F1 open).
3. runtime.ini as the launcher wrote it (launcher settings + carried runtime-owned keys; the
   launcher imports `mouse_sensitivity` / `mouse_invert_y` from a newer runtime.ini first).
4. The defaults above.

**Mouse mode.** The decision to reserve the stub page and install the camera hooks is taken by the
runtime before libps4gpu loads its settings, so `runtime_camera_requested` reads the launch option
or `native_mouse` itself. Hooks are only ever installed at startup, after the executable check, and
never removed. `ps4gpu_native_mouse_set_adapter(1)` now marks the adapter *installed*;
`adapter_live` = installed and the session's mode is native. F1 switches `adapter_live` live, which
hands the mouse between the adapter and the legacy right-stick path (`runtime_pad.c` already keys
on `ps4gpu_native_mouse_active`); F1 is open during the switch, so capture is released and both
paths start empty. A launch that started legacy cannot get hooks: choosing native is saved and the
row says Restart. A refused executable reports its reason (`ps4gpu_native_mouse_unavailable`) and
the row says Unavailable; legacy stays in use. Measurement (`trace`) mode disables the row.

**F1.** Controls is appended as tab 3 (`menu_tab` numbering unchanged). Rows: Mouse input mode
(Choice; badge Active / Restart / Unavailable, note "Running now: ..."), Mouse sensitivity and ADS
sensitivity (new `Kind::Slider`: a Choice over the step values that stops at its ends, with a
track the mouse can click or drag; arrows/D-pad step it; drag changes log once on release), Invert
vertical axis (Toggle), Restore control defaults (action: sensitivity 100, ADS 0.60x, invert off;
mode, graphics, cheats untouched). Each change prints one `Controls:` line; startup prints the
requested mode, values and their sources. F1 text is English only (no overlay localization layer
exists); the Spanish name "Controles" waits for one.

## 12. NM-5AB-R1: Blacksight

**Input profile bit 0x100.** The camera input word `input+0x314` is the player controller's field
`+0xc6c` (input = ctl+0x958; the aim bits 0x20/0x40/0x80 are copied from player state +0x3b0 at
0xae8560/0xae857b). Bit 0x100 has its own setter, 0xaea2d0 (`flags = on ? flags|0x100 :
flags&~0x100`; vtable slot +0x260, reached only virtually). The Blacksight update calls it: 1 while
the ability holds a valid marked target (0x55064e), otherwise `!0x628` (0x55067f), and 0 from 0x551b2f
at termination. A last call with 1 follows that clear, so the bit stays set after the ability ends:
look 0x10c, weapon aim 0x12c, until the next Blacksight entry or a respawn recreates the controller.
The camera controller FUN_00adfc70 never tests 0x100. Its only camera reader is ae3a96/ae47c9
(`(f & 0x110) == 0x10` / `== 0x110`), which applies only with the restricted bit 0x10. The adapter's gates
compare the word exactly, so with the stale bit every weapon aim after Blacksight was discarded.
This was the case since NM-4.2/4.4, not introduced by NM-5AB. `input_profile()` now drops 0x100 only while 0x10 is
clear, for the settled ADS gate and the NM-4.4 transition chain. Restricted profiles keep it (0x11c is
never admitted, not even through the constrained-aim pair).

**Blacksight aim camera.** The ability takes the camera with 0x10 set: input 0x1c, or 0x11c once a target is
marked, at blend (0,1,0). Its state+0xa0 parameter is far below every other mode measured (-1.70,
-1.17, -0.97; the stick moves it between -1.17 and -0.97), against -0.47 constrained, -0.2 Examine and
unarmed zoom, -0.12..+0.475 look and -0.07 weapon aim. The guest turns this camera only from its stick
input: the yaw integrator step stays 0 even with the stick held, so an added native step would never
be the game's own motion. `guest_blacksight()` (those flags, settled blend, a0 in (-1.8, -0.9))
therefore hands the mouse to the right stick instead. It applies nothing natively, the accumulator is
still consumed (discarded), and `camera_mouse_to_stick()` stays 1 until 0.1 s after the last such
camera update. `runtime_pad.c` then lets the legacy mouse sample drive the stick, as in legacy mode.
That sample uses the same F1 sensitivity and invert, and holds only a ~6 ms speed window, so no
motion is stored across the hand-off. Trace flags bit 6 marks hand-off frames. Examine, unarmed zoom,
constrained aim and scripted cameras are untouched. The hand-off cannot bypass a guest restriction:
the stick is input the game governs, exactly as in legacy mode.

## 13. NM-5AB-R2: throw (grenade) aim

Hold D-pad down opens the weapon wheel and equips the grenade; L2 aims the throw, R2 throws. Outside
cover the throw-aim camera settles at input 0x0c (no aim bit, restricted bit clear), blend (0,1,0) and
state+0xa0 = -0.80 exactly; no other measured camera uses -0.80. The guest's stick drives the yaw
integrator there (legacy step 3.225 = dyaw), so the stub's native step is the game's own path.
`guest_accepts_ads` admits flags == 0x0c with a0 in (-0.802, -0.798) at the ADS multiplier. The
entry keeps flags 0x0c, and its parameter is not a linear lerp (NM-4.4 endpoint estimates scatter
+-0.005), so `transition_accepts` admits it after two consecutive estimates in (-0.81, -0.79); an
out-of-band estimate resets the pair, and only throw-band estimates are stored, so weapon entries
are unchanged. Release uses the existing aim-verified 0x0c rule. Throw aim in cover keeps the cover
camera (owner PASS before the change; not re-measured).

## 14. NM-5AB-R3: high-refresh open weapon ADS entry

The NM-4.4 estimate divides by the aim weight. For open weapon aim (`0x2c` after normalization),
an aim weight below 2% is too small to estimate, not evidence against aim. The old hard-close
discarded the chain, so all remaining updates were rejected until settled ADS. At high refresh
the owner trace shows the flag already present at 1–1.5% aim weight, even after a continuous sweep.
The same-controller chain now stays pending below 2% (no applied motion; estimate pair reset).
The existing two consecutive estimates still prove the endpoint before motion starts.
Cover, restricted profiles, settled endpoints and the aim-verified release rule are unchanged.

The two recorded R2 grenade releases stayed eligible throughout. Added motion reached committed
yaw and pitch on the first release's first update; the second initially applied nothing despite
an open gate. The trace cannot tell whether physical mouse deltas reached the accumulator during
that gap. Do not open another release profile or bypass guest camera smoothing on this evidence.

## 15. NM-5AB-R4: independent open weapon ADS proof

The old proof estimates `(a0 - w_look * last_settled_look_a0) / w_aim`. During moving
rifle entry the observed blend no longer fits that anchor, so the estimate can miss
the `-0.070` band throughout and the adapter discards motion rather than accumulating it.
This identifies the rejecting predicate, not the guest subsystem driving the look endpoint.

After the existing controller/chain, advancing two-way blend and normalized `0x2c` checks,
`weapon_aim_blend` can prove an open weapon entry independently of the frozen anchor:
`state+0xdc/+0xe0` are both zero, `+0x70 = -0.10*w_aim`, and
`+0x10c = .70*w_look + w_aim`. `a0 + .07*w_aim` must stay inside the measured look envelope
scaled by `w_look`, with 0.003 slack. The original estimator is still the fallback. Plain
`0x0c` before the aim bit, cover, release, settled ADS and restricted modes retain their
existing branches. Archived `0x2c` unarmed zoom has a nonzero pair although it shares the
other fields. This grant does not extend to parked or controller-changed partial blends.

Retail Aim Assist remains untouched. Guest angular correction after the native hooks is
real (the yaw/pitch counters advance; gain at `input+0x30c`), but it also occurs with the
retail setting Off. The merged PadData sample is not a per-device ownership signal.
Do not treat either as the conventional assist gate for R4A.

## 16. NM-5AB-R4A: live conventional Aim Assist

`src/runtime_aim_assist.c` patches one reader, independent of the mouse mode, on every launch of
the verified executable (one stub page after the image; hash of `ae86dc..ae8771` and the camera
controller `adfc70`, exact reader bytes, no partial install). It installs before the camera
adapter, which then patches its two call sites inside `adfc70`; the reader lies outside every
camera range (tested). The first native run with the opposite order refused the override. At `ae8713` the 7-byte
`testb $0x4,0xfc(%rcx)` becomes `call stub; 66 90`; the following `je ae8729` stays. The stub saves
every caller-saved GPR and xmm0-15, calls `aim_assist_hook(rcx = settings, rbx = input owner)`,
restores them all (the guest's `rax` is live at `ae875a`) and returns ZF = 1 to copy the actor
terms or ZF = 0 to zero them. The game's own branch writes `input+0x300/+0x304`; the saved bit,
profile and retail menu are never written, and the combat reader `6adf13` is not touched.

Decision per player-input update (`aim_assist_disabled`): out of scope keeps the game's bit; in
scope Off zeroes, On copies, Auto zeroes only while the native mouse owns the camera and otherwise
keeps the game's bit. In scope = the previous update's input profile (`owner+0xc6c` =
`input+0x314`) has the aim bit `0x20` and not the restricted bit `0x10`, and the Blacksight
mouse-to-stick hand-off is not active. Throw aim `0x0c`, Blacksight `0x1c/0x11c`, constrained aim,
Examine and scripted cameras are therefore out of scope.

Ownership (`aim_assist_note_*`) changes only on positive evidence: native = at least 0.012 rad of
motion the camera adapter actually applied within 0.3 s (`camera_hook`, never in trace mode or
when discarded); controller = a physical pad sample before the keyboard/mouse merge (or the
scripted pad file) with a stick held past half travel for 80 ms, a button press edge or a trigger
past half. Native counts only while `ps4gpu_native_mouse_active()` (adapter live and mouse
captured), so legacy mode, a released mouse and F1 fall back to the game's setting. Stick drift,
keyboard keys, the legacy mouse-to-stick path, F1 and Blacksight never claim.

F1 > Controls shows the requested mode, a badge and "While aiming now" with the game's own
setting and the input in control (`PS4GPU_AIM_*` bits from `ps4gpu_aim_assist_report`). The hook
decides on `NATIVE_LIVE` (owner and captured now); F1 shows the last device (`NATIVE_OWNS` with the
adapter running), because opening F1 itself releases the mouse. Restore
Defaults sets Auto. A refused install shows the reason and keeps the choice.
Developer trace: `ORDER1886_AIM_ASSIST_TRACE=<file>` (status/mode changes and every update with
nonzero actor terms).

## 17. NM-5C: original game menus (discovery, CP-061/062)

**UI stack.** The menus are the Flash movie `rad.apps.MenuApp` (stage 1920×800, the 2.4:1 band)
run by RAD Iggy, which is linked into the executable with the full Flash mouse model
(`MouseEvent`, rollOver/Out, `hitTestPoint`, `getObjectsUnderPoint`). The movie's ActionScript has
**no** mouse, keyboard or focus listeners; only `rad.apps.DebugApp` (developer debug menu,
`-dbgmenumouse`) handles mouse events.

**Ownership.** The engine owns menu state. The chapter page (r15 at `0x7628d0`) keeps its
selected index at `+0x168`, option count at `+0x170` and Flash menu id at `+0x130`. It
reads abstract actions from the frame's input records (`input+0x50`, count `+0x78`; action 2 up,
3 down; pressed bit `record+0x60 & 4`) and tells the movie through per-method wrappers
(`0x771a00..0x773c00`; `SetMenuOptionSelected` = `0x7720e0`). The movie only draws: highlight,
scroll window (`topvisible`/`highestselected`), scrollbar. Movie → engine calls go through
`ExternalInterface.call` (`HandleClosingOption`, `HandleAcceptInputDuringBuffer`).

**Geometry.** Option positions are computed in ActionScript per menu (`kOptionX -525.55`,
`kOptionYStart` -153.2 by default and menu-specific, `kOptionYOffset 41.3`, centring, detail rows,
scrolling); chapter selection, controls, audio, armory, gamma and photo mode differ.

**Mouse device.** The engine opens the PS4 mouse at boot and keeps a display-clamped cursor on
its `CursorX`/`CursorY` channels (`0x90df80`); the runtime's `sceMouseRead` reports no mouse.

**Consequence.** Feeding Iggy real mouse events alone selects nothing: the menu movie does not
listen. Genuine pointer selection needs a hit-test (which option is under the cursor) and a write
to the engine's own index on the game thread, with accept/back through the page's own paths.

**Calibration (CP-066).** Six hash- and prologue-guarded wrappers feed a mirror; the
host releases its system cursor in native mode and maps logical window coordinates through
the presenter's actual blit and centered source band. Mouse menu actions are separated from
Aim Assist controller evidence. Page changes, competing input and F1 cancel pending actions.
Hover, wheel and back use the existing controller-style actions for calibration, not a new
selection setter. CP-066 initially recorded but did not activate left-clicks.
CP-068/069: title Text/Add precede `OpenMenu`. Keep row contents across display transitions;
the movie's open routine initializes highlight at option 0 without necessarily issuing a separate
selection wrapper call. `OpenMenu(false)` closes (and can clear the menu stack), whereas `HideMenu`
changes visibility. A replay of the owner's failed trace restored 65/66 hits without changing the
recorded stage coordinates. SDL event coordinates and logical window size form a fraction once;
the presenter supplies the physical destination rectangle and source band. No extra density
multiplier, new render path or original asset change. Exact centered-label bounds remain unverified.

CP-070/071: pause uses the original left-aligned `AddMenuOption` path, which calls the
overridden `AddMenuOptionCenter` with `false`; it does not center the rows. Both pauses in the
owner trace already registered rows and delivered absolute coordinates. The SDL frontend now
owns the explicit show/hide state instead of assuming relative mode alone will hide the cursor.
It arms the original-menu pointer only outside relative mode and discards events older than the
capture/menu handoff. The F1 overlay still owns its input independently.

**CP-072/074 — native left-click.** One accepted edge adds stock Cross to a pad sample after
overlay and physical-input arbitration; it does not call a game callback directly or skip
confirmation. The active page must be visible and not fading, the row registered/actionable/
available, and the hit-test identical to the observed highlight. Both halves of Text/Add are
required for ordinary call rows. The verified chapter option and value wrappers provide the
current chapter's row availability and visible scroll window. The generic one-number movie
dispatcher inhibits accept only when the exact retail FadeOutMenu call is observed.

Page tokens and timestamps discard stale events, including a rebuild of the same menu ID.
Highlight or availability changes discard pending accepts. The window tracks held buttons and
menu-origin click series across handoff; pending motion is cleared and a held/double-click Resume
never becomes an R2/L2 press. The gameplay adapter, overlay hotkeys, renderer and cheats are unchanged.

**NM-5C-S (CP-078).** Track rectangles come from the retail movie: Controls sensitivity
(`OptionSlider10`, 1–10, 40 stage units per notch), Audio volume (`OptionSlider11`, 0–10,
36 per notch), and separate Gamma (0–10, 40 per notch). Mirror the stock setting value,
round and clamp the pointer target, and send one stock Left/Right step. Wait for the
expected value and a released sample before continuing. If the value
is stale, changes unexpectedly or is not acknowledged, stop. A coalesced press/motion
can arm a slider only at its original track position; it can never activate a call row.
Overlay, focus, viewport and menu rebuilds drop stale intent. The engine still owns all
settings writes, validation, Apply, Cancel and confirmation.

The selected value field of a verified toggle/cycler supports click to toggle/advance;
wheel over that field adjusts in either direction; wheel elsewhere still navigates rows.
No selector arrows were drawn in those retail templates. Chapter arrows use the order
of the stock chapter registrations to match endpoint visibility, and send Left/Right
(Up/Down moves between checkpoints). Locks and confirmation stay stock. Language uses
the authored Confirm/Cancel footer; option labels vary by localization and are hover-only.

**NM-5C-S-R1 (CP-080).** Gamma and the chapter arrows originally sent Up/Down. The owner
trace shows Gamma never received a new value and a chapter arrow advanced the checkpoint
highlight. The retail handlers share the horizontal decoders at `0x786fb0`/`0x7870c0`;
R1 uses those stock actions, with no change to gameplay ownership or engine setting writes.
Gamma also hit-tests the actual 10×10 thumb where it extends beyond the track. The stock
Gamma handler writes `0.2 × notch − 1` to the live value read by the renderer and the
settings serializer. An isolated probe confirmed the real live value, renderer field and
stock confirm/cancel branches. Desktop preview and saved-setting behavior still need testing.

**NM-6-R1 (CP-088–090).** Discrete presses grouped by SDL are still distinct physical edges.
Only Chapter Select admits a grouped left edge; its repeat flag permits the current enabled
arrow hitbox, not a checkpoint accept, slider or fallback action. The stock chapter value
refreshes the mirror and pointer generation without skipping the neutral pad sample. Held,
fading and stale events remain rejected, including across Resume and confirmation.

**Not implemented for mouse.** No independent Brightness control established; Photo Mode
has separate camera ownership and float/enum values. Armory has nested availability and
confirmation. No arbitrary key binding dialog was established in Controls. Photo Mode,
Armory, save lists and shoulder/touchpad and other unverified widgets retain the original
input methods. A further extension needs a scoped decision and authoritative stock actions.
Unit/static verification does not constitute physical acceptance.

## 18. NM-6-R2 stock weapon selection audit

The existing controls select directly: D-pad Left selects `SmallArm` (sidearm), Right
selects `LargeArm` (primary), and Down/Up address frag/smoke separately. No stock
Next/Previous action was established. The retail slot table (`0x1743d00`, initialized
at `0xc37ff5…0xc380d5`) orders SmallArm, LargeArm, Explosive, Explosive2, Explosive3,
BFG, Melee, Gadget, Communicator, OffHand and None. This is storage order, not a
list of selectable gameplay entries. No grenade or special-slot wheel behavior is verified.

`r7inventory_updateselectintents` (`0x5a8bf0`) resolves stock input actions and publishes
intent, not an equip acknowledgement. `HasWeaponInSlot` (`0xc38e70`) reads handle validity,
not permission. `EquippedItemSlot` (`0xc38f80`) exposes `inventory+0xe48`; that field also
changes for scripted/initial assignment or unequip and is not a settle notification.
The request resolver (`0x5b1800`), switch-disable count (`inventory+0x378`), and authored
Unequip/Settle/Break Out handlers offer observation points. They do not yet prove a
player-scoped ready/rejected/settled predicate across protected states or checkpoint changes.

A prospective wheel route belongs after F1 and original-menu routing, with a separate
normalized fractional accumulator and queue bound to the route and player lifetime.
Consume only through a verified stock player action, after confirming availability and
readiness; no raw global pad injection, forced equip, or delay guessed from animation
length. Until the player contract is verified, CP-092 is **NO-GO for implementation**.

CP-093: the owner deferred this feature. This section is a preserved research record, not
an implementation task, pending qualification item, or authorization to begin R2A.

## 19. NM-6-R3-B: mouse ownership outside the native camera's reach

Evidence and decisions: [NM6_R3.md](NM6_R3.md). The direct native camera path is unchanged. The mouse reaches
the virtual right stick in Native mode only where the adapter has no consumer for it:

| Owner of the mouse sample | When | Source |
|---|---|---|
| Native adapter (integrator step) | a yaw update within the last 0.25 s and no hand-off | `camera_hook` |
| Right stick, Blacksight | settled Blacksight camera, until 0.1 s after its last update | `guest_blacksight` (NM-5AB-R1) |
| Right stick, focus/zoom | settled (0,1,0), parameter −0.20, profile 0x0c/0x1c, until 0.1 s after its last update | `guest_focus_zoom` |
| Right stick, idle camera | no yaw update for more than 0.25 s (Prologue Turning Point, loading, title) | `camera_native_idle` |

Mutual exclusion per sample: every stick sample in Native calls `camera_note_stick_owned()`, and the next yaw
update takes the pending native motion with `allowed = 0`; each stick period begins with
`ps4gpu_mouse_discard_motion()` (`Ps4Mouse::Input::DiscardMotion`: history and axes cleared, buttons kept).
Aim Assist scope still follows `camera_mouse_to_stick()` only and controller claims come from the physical
pad, so the fallback is never controller evidence. Trace flag bit 7 marks focus/zoom hand-off frames.
