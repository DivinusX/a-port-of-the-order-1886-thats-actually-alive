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

Sections 4–6 (dynamic proof, candidate integration points, recommendation) are filled from the
experiments in `EXPERIMENTS.md`.
