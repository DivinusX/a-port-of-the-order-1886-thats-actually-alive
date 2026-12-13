# Native PC mouse — experiments

Evidence root: `~/Projects/order1886-native-mouse-evidence` (outside Git; private game dumps live
in `private/`, mode 700, and are never committed or distributed).

## Baseline identities (v0.2.76)

| Item | SHA-256 |
| --- | --- |
| `order1886-linux-x86_64-v0.2.76.tar.gz` (matches GitHub release digest) | `598b526e31dde538ad9c4ce80ff3be62f32ba4c49c2347438962da5bf61a5b24` |
| `bin/order1886-runtime` (wrapper, = `runtime-build.json` `runtime_sha256`) | `7d368b75930fa8b1241c87dc5631da01704380f7aeb00a9b807f4d9fa4d857c2` |
| `bin/order1886-runtime.bin` (ELF, = `runtime_elf_sha256`) | `688b09ebd51c6bbc55b3f68cc331c4792eaf5041d5e93dd9acd6918c598102c3` |
| `bin/gpu/libps4gpu.so` | `073232dac9bf0045df4de1f8b66245973a7448abd4b99d9d0a0c49896ddcd0e1` |
| `runtime-build.json`: `source_revision` `7732115…`, `source_dirty: false` | |
| Game: CUSA00785 APP_VER 01.02, `eboot.bin` | `88feb1604e2ca60160b492da7ad23c1f6fa20f6be0aec59b23c708de7c50e112` |

## E-H1 — host transfer function of the shipped mouse path (synthetic, deterministic)

Tool: `evidence/scripts/nm1_host_transfer.cpp`, compiled against the production
`gpu/shim/ps4_mouse.h` (no re-implementation). Output: `evidence/measurements/nm1_host_transfer_v0276.csv`.
Layer measured: **synthetic host input → guest-visible right-stick byte**. It says nothing about
camera angles (see E-D1).

| Mouse speed (counts/s), sens 100 | Stick deflection |
| ---: | ---: |
| 0.5 | 0.181 (dead-zone jump) |
| 50 | 0.307 |
| 200 | 0.528 |
| 500 | 0.850 |
| ≥ 800 | 1.000 (saturated) |

- Saturation speed: 6570 / 1314 / 657 / 328 / 219 / 131 counts/s at sensitivity 10 / 50 / 100 /
  200 / 300 / 500. A 1600 DPI mouse moved at 10 cm/s produces ~6300 counts/s.
- Update rate 30–500 Hz: stick 192–196 at 200 counts/s (frame-rate independent at this layer).
- Mouse polling 125–8000 Hz: 195–197 (polling independent at this layer).
- Flick of N counts in 10 ms: stick integral 0.0055 (N=1), 0.0161 (N=10), then **0.0167 for every
  N from 20 to 2000**. Displacement beyond ~20 counts is discarded before the game sees it.

## E-D1 — guest camera driver discovery (dynamic, unmodified release runtime)

Setup: headless gamescope 1920×1080@60, `tools/order1886_graphics_probe.py`, copied saves,
Continue route, `ORDER1886_PAD_FILE` right-stick steps (rx 255/192/160/144/0, ry 255/0).
Runtime: release ELF and `libps4gpu.so` byte-identical; only a copied wrapper execs gdb with
`evidence/scripts/nm_gdb_sampler.py` (hardware breakpoints on the driver init `0x6a1050` and the
guest pad poll `0x90ce80`; raw object samples once per poll).

Results (run `runs/d1`, 2026-12-11):

- Guest image base is `0x800000000` on every run so far (the runtime maps it there).
- The scene reached is the rooftop "Identify the United India House" with the game's own LOOK
  tutorial ("Use R to look around"); screenshots g0→g2 show the view turned by the injected stick.
- `FUN_006a1050` ran for 11 objects (10 through the generic component init at `0x2a0c52`, one from
  `FUN_006e5910`). **All 11 were byte-for-byte static for 90 s of gameplay while the camera turned.**
  Conclusion: these driver objects do not hold the live per-frame look state; the turning state is
  elsewhere. This rules out "sample the driver object" as the observation method and rules out
  writing into those objects as an integration method.
- Run artefacts: `runs/d1-work/driver.log` (timeline), `runs/d1-work/shots/`, `runs/d1-gdb/`.

## E-D2 — event-bus listeners (failed run, kept for the record)

`runs/d2`: the tracer read the listener table one pointer level too shallow (the pad code reads
`*(*(img+0x1710928) + dev*8)`), dumped garbage and set software breakpoints at invalid addresses;
the runtime died ~20 s after the chapter load. Fixed in `nm_gdb_listeners.py` (extra dereference,
breakpoints only on callbacks inside the code segment `[img, img+0x15b9fe8)`, implausible counts
skipped) and re-run as E-D2b.

## E-D2b — event-bus listeners (run `runs/d2b`)

Live listener lists during the chapter (armed 140 s after boot):

| Device list | Listeners | Callback | What it does (decompile `ghidra/out-forwarders.c`) |
| --- | ---: | --- | --- |
| 0 pad | 1 | `0x907d70` | finds the pad slot (8 × 0xd0) in the device table `*(img+0x16b5ea0)` and stores the axis value at `slot+0x2c+axis*4` |
| 1 mouse | 1 | `0x9081e0` | same table, mouse block at `+0x850` (8 × 0x60): stores the axis value |
| 2, 3 | 0 | — | — |

- The per-pad axis cache `img+0x1714b04+axis*4` is read only by the poll itself (`0x90d497`, 9202 reads).
- Right-stick event axes: 8 = x, 9 = y, 10 = angle (0..2π), 11 = magnitude, 12–15 = ± half-axes.
  Full right deflection arrived as x = +1.0000, magnitude 1.0000.
- **The engine forwards mouse events exactly like pad events into the same device-state table.**
  Mouse data is therefore available to any binding that reads the mouse block; whether the camera
  binding does is measured in E-D3.

## E-D3 — device-table readers (failed run, kept for the record)

`runs/d3`: four read watchpoints plus the hardware poll breakpoint exceeded the four x86 debug
registers; gdb ("Could not insert hardware watchpoint") stopped in batch mode and ended the
runtime 30 ms after arming. Fixed: the poll trigger is a software breakpoint and at most three
watches are set (pad 0 right-stick X, mouse 0 dx, mouse 0 dy). Re-run as E-D3b.

## E-D3b — device-table readers (run `runs/d3b`)

- Pad 0 right-stick X in the device table is read only by `FUN_00907e80` (the pad device's
  `GetAxis(axis)` virtual, slot 8 of vtable `0x1643320`): 106 947 reads in 76 s, always called from
  the action evaluator `FUN_0090bc10` (return `0x90bc9d`), itself reached from `0xa11f32`
  (`FUN_00a11b30`) → `0xa61b06` → `0x2e0f34` → `0x44f230`/`0x44e444` (per-frame game update).
- **Mouse 0 dx and dy were never read** during gameplay (0 reads with both watches armed).

## E-D4 — live input maps (run `runs/d4`)

Action evaluator `FUN_0090bc10(map, action, dt, out)`: for each binding `{axis, device}` it calls
the device's `GetAxis` and keeps the binding with the largest |value|. It stores the action value at
`action+0x64`, the flags at `+0x60` and timers at `+0x40..+0x58` (hold and repeat).

| Map | Actions | Devices in map | Bindings by device |
| --- | ---: | --- | --- |
| `0x1002196860` (gameplay) | 211 | pad `0x1643320`, mouse `0x1643550`, two others (`0x1643390`, `0x1643470`) | **all 267 bindings on device 0 (pad)** |
| `0x10021b9908`, `0x10021b85e8` (menu/UI) | 9 each | same four | pad |

In the gameplay map, right-stick X (axis 8) and Y (axis 9) are each bound by 21 actions (one per
context: explore, aim, scope, hint-look, and so on). Left stick 0/1 is also bound by 21 actions each.

**Consequence for Approach C (engine mouse channel):** the engine *does* read the PS4 mouse and stores
its axes in the same device table, and the gameplay map *contains* the mouse device, but no gameplay
action is bound to it. Enabling `sceMouseRead` alone therefore changes nothing in gameplay. Adding
mouse bindings would feed the same action-value path as the stick, a level that the camera code
multiplies by spin speed, so it would not give displacement semantics either (to be confirmed by E-D5).

## E-D5 — readers of the live right-stick action value (run `runs/d5`)

During rx = 255, actions 6, 14 and 22 of the gameplay map (all bound to pad axis 8) evaluated to
+1.0000. Read watchpoints on their value field (`action+0x64`) saw only the evaluator's own
threshold compare (`0x90bd24`), about 667 reads each in 13 s. Gameplay code never read them.
`FUN_00a11b30` (caller, return `0xa11f32`) is the input-map component update: it evaluates every
action of its map (`this+0x100`) once per frame with `dt = *(*(img+0x16b1fd8)+0x60)`. The three watched
actions belong to contexts that are not active. The rotating variant E-D6 watches all 21 axis-8
actions in turn.

## E-D6 — rotating watch over all right-stick actions (run `runs/d6`)

The gameplay map holds 22 actions bound to pad axis 8: 6, 14, 22, 33, 37, 41, 45, 51, 62, 67, 76,
84, 98, 109, 121, 129, 142, 158, 174, 190, 206 and 210. During one 12 s rx = 255 hold, read
watchpoints rotated across them three at a time, 1.4 s each.

- **Only action 62 is consumed**, once per frame (56 reads in 1.4 s at 40 fps under gdb), by the
  accessor `FUN_00a14040(component, owner, key, 0)` at `0xa14184`. The other 21 actions are read only
  by the evaluator.
- `FUN_00a14040` is a *query by owner and key*: it binary-searches a binding table (`+0xc0`, count
  `+0xe8`, 0x18-byte records `{owner, key, action}`), then the sorted action list (`+0x150`, count
  `+0x178`). It returns the action value `+0x64`, subject to the range flag `+0x60 & 0x20` and the
  hold flag `& 8`.
- Caller: **`FUN_005a3f50`**, return `0x5a413e`, reached from `0x299cf2` ← `0x29a4db` ← `0xa61b06`. It
  is a generic *input → blackboard* component. It reads several actions of its owner and writes each
  into a blackboard variable with `FUN_00a194e0` (bool) or `FUN_00a19ac0` (float) on
  `owner->+0xf8->+0xc0/+0x1c0`, keyed by handles at `this+0x1d0..0x230`.
- So the action value still does not reach the camera directly: it lands in a **blackboard float**.
  E-D7 follows that variable to its reader.

## E-D7 / D7b / D7c — the blackboard variable written from action 62

- D7 matched Ghidra's *call* addresses instead of return addresses and saw nothing. D7b died on a
  script `NameError`; both are kept as failed runs. D7c is the valid run.
- `FUN_005a3f50` writes the right-stick pair into blackboard floats whose symbol records name them
  **`IntuitionHorizontal`** (hash `0x61c29feabfe119aa`, write return `0x5a4172`) and
  **`IntuitionVertical`** (`0x0c26b16a6386c79e`, return `0x5a41c1`). They sit next to
  `IntuitionInputHold` in the symbol table.
- Read watchpoints on both entries' value fields during 6 s of rx and 4 s of ry saw **no reader**
  except the writer. The Intuition feature receives the stick but is inactive in this scene. It is
  not the camera path.

## E-D8 — every caller of pad `GetAxis(8|9)` and of the action-value accessor (run `runs/d8`)

| Function | Caller (return) | Calls in 72 s |
| --- | --- | ---: |
| pad `GetAxis` axis 8 | `0x90bc9d` (action evaluator) | 100 828 |
| pad `GetAxis` axis 9 | `0x90bc9d` (action evaluator) | 100 828 |
| `FUN_00a14040` action value | `0x5a413e`, `0x5a418d` (Intuition component) | 4 336 each |
| `FUN_00a14040` | `0x4baeb8`, `0x4baed9`, `0x56ad67`, `0x56ad81`, `0x654918`, `0x654931` | 1 each, at 155 s (level-load scripts) |

The right stick enters the engine only through the action evaluator. Nothing reads the device table
or the pad directly.

## E-D9 — the small stick maps (run `runs/d9`)

Live maps seen by the evaluator after 140 s:

| Map | Capacity | Evaluated from |
| --- | --- | --- |
| `0x1002196860` | 0x700 (gameplay, 211 actions) | `FUN_00a11b30` |
| `0x10021b9908`, `0x10021b85e8` | 0x80 (8 actions: left 0–3, right 8–11) | `FUN_00adb7a0` |
| `0x10016d2820` | 0x80 | `FUN_00475970` |
| `0x10016c3638` | 0x100 | `FUN_00af5490` |

`FUN_00adb7a0` is a **stick component**: it evaluates its own map, reads X/Y (or southpaw, or
angle/magnitude with a radial dead-zone rescale) by key, applies the X/Y invert flags of a linked
settings object, and publishes a 2D vector at `this+0xf0` / `this+0xf4`. In D9 the right-stick
actions 3 and 4 of `0x10021b9908` and action 3 of `0x10021b85e8` were read only by the evaluator,
so those components were inactive here too. E-D10 covers every remaining map.

## E-D10 — every non-gameplay map (run `runs/d10`)

The rotation armed at t = 140 s. Axis 10 (stick angle) is non-zero at rest, so the "hold" trigger
fired before the real hold. The finding still stands: in the live 8-action stick map, the stick
component `FUN_00adb7a0` reads **action 2 (axis 10, angle) at `0xadbb6f` and action 7 (axis 11,
magnitude) at `0xadbb3f`**. That is its polar branch, reached through
`FUN_00d160c0` ← `0x2e93f2` ← `0xa8733c` ← `0x44f263`.

## E-D11 / D11b — readers of the stick component output (runs `runs/d11`, `runs/d11b`)

- Two polar stick components are live (radial dead zone 0.15, keys `[3, 4, 7, 2, 5, 6, 1, 0]` =
  x, y, magnitude, angle, ...):
  - `0x…9900`, updated by `FUN_00d160c0` (component at owner+0x160). Its output `+0xf0/+0xf4` was
    never read (D11, 72 s).
  - `0x…85e0`, updated by **`FUN_00ae83c0`**, component embedded at **owner+0x860**. Its output was
    read 3 449 times per axis in 57 s, only by `FUN_00ae83c0` itself.
- Disassembly (`private/image.bin`, `0xae83c0`): `rbx = rdi = owner`.
  `vmovss 0x950(%rbx) → 0x964(%rbx)` and `0x954(%rbx) → 0x968(%rbx)`. The component output is
  copied into the **controller input snapshot fields owner+0x964 (x) and owner+0x968 (y)**. Ghidra's
  struct offsets for this function are wrong (it mis-typed the parameter); the disassembly is
  authoritative.
- `FUN_00ae83c0` is called from `FUN_00ae8eb0` / `FUN_00ae9130` (per-frame) and also from
  `FUN_006a3d20` (aim driver range), `FUN_00472050`, `FUN_002e7b00`, `FUN_00476a60` and `FUN_006abb20`.

## E-D12 — first attempt at the snapshot readers (run `runs/d12`, failed)

Used Ghidra's parameter guess (`rdx`) and decompiled offsets (`+0x96c`). The values were not
pointers, so no data was collected. Corrected in D12b (`rdi`, `+0x964` / `+0x968`).

## E-D12b — readers of the controller input snapshot (run `runs/d12b`, script `nm_gdb_snapshot.py`)

Owner `0x10021b7dc0` (one instance, through `0xae9259`). Read watches on owner+0x964/+0x968,
57 s with rx/ry holds. Readers (hits per axis):

| Reader | Function | Role |
|---|---|---|
| `0xae043d`/`0xae0443` (input+0xc as a vector) | `FUN_00adfc70` (from `FUN_00ae8eb0` → `0xae8f30`) | **camera controller**: the integration (below) |
| `0xae21b6`/`0xae21bc` | `FUN_00adfc70` | same function: activity test `|x+y| > ε` → `FUN_00adcb60`/`FUN_00add560` |
| `0xae0f3e` | `FUN_00adfc70` | same function: sign/threshold branch |
| `0xae2bbe`/`0xae2bd5` | `FUN_00ae2b00` (from `FUN_00ae8fb0`) | second controller pass (other call chain, `0x944fc5`) |
| `0x6a54e3`/`0x6a5506` | `FUN_006a53f0` | only "is look input active?" (returns 1 if |x| or |y| > threshold) |
| `0x6ab413`/`0x6ab432` | `FUN_006ab0d0` (vtable slot 0x498 of the aim/driver classes `0x1636380`, `0x1634d80`, `0x1636ee0`) | same threshold test, gates state |

`FUN_00adfc70(ctl /rdi/, settings /rsi/, input /rdx/)`: `input = owner+0x958`, so input+0xc =
owner+0x964 is the stick vector. The routine shapes it (`FUN_00ef38d0` / `ef3910` / `ef38e0`
response curve, settings +0x158..+0x168), then blends into the per-frame turn.

## E-D13 — camera controller state (run `runs/d13`, `nm_gdb_camctl.py`, `nm_analyze_camctl.py`)

One controller `ctl = 0x10021b7ec8` (4 245 calls, 60 Hz, dt ≈ 16.7 ms). Per-call change of each
float vs the stick in the same call:

| Field | Follows | Meaning |
|---|---|---|
| `ctl+0xd0` (copies `+0x120`, `+0x124`) | stick x, corr +0.33 | **yaw** (rad) |
| `ctl+0xcc` (copies `+0x130`, `+0x134`) | stick y, corr +0.49 | **pitch** (rad) |

Rates under a constant full stick (rad/s; call n after the step):

| Step | n=2 | n=5 | n=10 | n=20 | n=40 | end |
|---|---|---|---|---|---|---|
| x = -1 | -0.16 | -0.87 | -2.50 | -2.09 | -0.06 (clamp) | 0 |
| x = +1 | +0.21 | +0.91 | +2.61 | +3.69 | +0.81 (clamp) | 0 |
| y = +1 | +0.11 | +0.45 | +1.17 | +5.1* | +0.35 (clamp) | 0 |
| y = -1 | -0.17 | -0.64 | -1.40 | -1.72 | -1.66 | 0 |

(* one 8.4 ms frame.) Findings:

1. **Acceleration ramp**: the guest ramps the turn rate over about 20 frames (≈ 0.33 s) after
   the stick moves. A mouse delta mapped onto the stick is smeared by this ramp, which is why
   flicks lose displacement (E-H1) at the host level and again here.
2. **Clamps in this scene**: yaw stopped at 0.703 and 2.448 rad (a 100° arc on the rooftop
   ledge); pitch stopped at -0.361 and +0.861. The settings block holds -1.1344 / +1.3091 rad
   (-65° / +75°) and ±2π, so the scene narrows the general limits. The x = -0.123 step showed no
   yaw change because yaw was already at the lower clamp, **not** because of a dead zone.
3. The rate depends on frame time only through dt-scaled integration inside the controller;
   measuring 30 Hz / uncapped is pending.

## E-D14 / D14b — causal test: writing the camera state (runs `runs/d14`, `runs/d14b`)

Diagnostic copy under gdb, headless gamescope, no stick input. From t = 175 s, every 6 s the
script set yaw alternately to 1.1 / 1.9 rad (inside the D13 clamp), then logged 8 calls.
Screenshots every ≈1.6 s (game client area, headless; kept outside Git).

| Run | Written | Value next frames | Rendered view |
|---|---|---|---|
| D14 | `ctl+0xd0` only | back to 1.5752 within the same call | **unchanged** (consecutive shot diff 1.3–2.2) |
| D14b | `ctl+0x120`, `+0x124`, `+0xd0` | **persists** (1.1000 / 1.9000) | **turns by ≈46°** at every write (diff ≈25.7 at s01, s04, s08, s12, s16; ≈1.5 otherwise) |

Disassembly of the commit (`0xae189c`..`0xae1930`, `FUN_00adfc70`):

```
+0x120 = wrap_pi(base + delta)        ; base/delta in stack slots -0x98 / -0x90
+0x124 = wrap_pi(base' + delta')      ; same with -0x80
+0xd0  = wrap_pi(+0x120 + ctl+0x140 + ctl+0x14c)   ; output yaw = accumulator + offsets
```

So **`ctl+0x120`/`+0x124` are the authoritative yaw accumulator** and `+0xd0` is the derived output.
Pitch mirrors it: `+0x130`/`+0x134` → `+0xcc` (stores at `0xae1b52`..`0xae218d`). The aim-assist
term at `ctl+0x790` (settings `+0x308`/`+0x30c`, `0xae1834`..`0xae1863`) is added before the
commit.

This is the first observation in the investigation where a guest field is **proved** to drive the
rendered camera, not merely to correlate with the stick.

## E-D14c — causal test for pitch (run `runs/d14c`, `nm_gdb_camwrite3.py`)

Same procedure, writing `ctl+0xcc`, `+0x130`, `+0x134` alternately to −0.25 / +0.45 rad. (The log
label still reads "yaw", copied from D14b; the `after` lines show pitch `+0xcc` holding the
written value.) The value persists, and consecutive screenshots differ by ≈44 at every write
(s01, s04, s08, s12, s16) vs 1.0–2.1 otherwise. **Pitch accumulator confirmed.**

# NM-4 (2026-12-11/12, baseline 3bddfdc)

All runs headless (gamescope `--backend headless`), CUSA00785 01.02, fresh state per run, evidence
under `~/Projects/order1886-native-mouse-evidence/runs/` (outside Git). Phases are touch files
written by the driver; the phase list is the D15 script (3 cinematic/loading, 4 normal look with
rx/ry holds, 5 walk, 6 L2 "Examine" zoom, 7 pause menu + rx, 8 F1 overlay + rx, 9 cover, 10 sprint,
11 rest).

## E-D15 — controller census (`nm_gdb_census.py`)

One camera controller instance in gameplay, called once per frame from `0xae8f35` in every phase
(another instance during boot). Controller flags `ctl+0x8`: 0x16 in cinematic/loading, 0x26 in
gameplay. Pause and F1 open; the controller keeps running in both. **Caution:** the hardware
breakpoints on the entries of `FUN_00adcb60` and `FUN_006a16d0` reported zero hits although D16
proves the call runs every frame: treat D15's per-function entry counts as invalid; call-site
breakpoints (D16/D17) are authoritative.

## E-D16 / D17 — call sites (`nm_gdb_sites.py`)

| site | meaning | hits |
|---|---|---|
| `0xae11e7` | call yaw integrator `FUN_00adcb60` (xmm0 = `ctl+0xd4` velocity × dt) | every frame, all phases |
| `0xae1c83` | call pitch integrator `FUN_00add560` | every frame |
| `0xae0eec` | other yaw integrator call | never |
| `0xae136c` | SmoothCD commit | ~half the frames |
| `0xae189c` | final commit to `+0xd0` | every frame |
| `0xae8672` | player controller "allowed" snapshot path | every frame, **including pause and cinematic** |
| `0xae86c2` | denied path (snapshot zeroed) | once |
| `0xae85a0` | scripted override path | never |
| `0x6a1dc6` | second caller of the controller | **never** |

The snapshot permission branch is therefore not a pause/cinematic gate.

## E-D18 / D20 / D21 / D22 / D23 / D24 — where the pause menu blocks look input

| run | sampled | result |
|---|---|---|
| D18 `nm_gdb_gate.py` | owner+0x840..0x9c0, stick cfg, ctl head, owner+0xc60..0xc80 per controller call | stick component output `owner+0x950` and snapshot are 0 in pause while rx is held; no field in these ranges separates pause from gameplay (re-analysed with the correct 0x200-byte record; the first pass used a wrong record size) |
| D19 `nm_gdb_dt.py` | `*(controller arg rsi)` | it is a **camera blend weight**: 1.0 in normal, pause, F1, cover; 0.0 during L2 Examine (another camera blends in) |
| D20 `nm_gdb_gate20.py` | the 8 actions of the stick map: flags, value, bound device | look actions read 0 in pause; device masks and map mask unchanged |
| D21 `nm_gdb_snapdiff.py` | whole writable segment `0x15bc000` (1.7 MB) at 3 gameplay and 2 pause points | candidate `0x16abbb8` non-null only in pause → it is the head of a time-budgeted **deferred job queue** (`0x1fe5b0`), not a pause flag; rejected |
| D22 / D23 `nm_gdb_devwatch*.py` | write watchpoints on the pad device axis fields | written by the pad change callback `0x907d70` (dispatcher `0x90d4f0`); the watched fields belong to the left stick; device `+0x10` "active" only checks the pad index |
| D24 `nm_gdb_clock.py` | input block and the input clock object `*(0x16b1fd8)` | the clock keeps running in pause; nothing freezes |

Static: the camera stick component (`FUN_00adb7a0`, `owner+0x860`, cfg bit 0 set) is **polar**:
magnitude from action key `owner+0x878`, direction from key `owner+0x880`; output
`owner+0x950/+0x954`. In pause those action values are already 0.

**Conclusion as first drawn (superseded by E-P1):** the pause restriction was read as applied
upstream of the injection point, with the controller still running during pause. That reading is
**wrong**: D16 carried no phase markers (its "every frame, all phases" was inferred from total hit
rates), and D18/D20 sample only when the controller runs, so their "pause" records were taken in
the moments around the menu, not while it was open. E-P1 measures it directly.

## E-M1 — legacy vs native transfer measurements (`measure/`, `nm_analyze_measure.py`)

Injection: `ORDER1886_NATIVE_MOUSE_INJECT` feeds `measure/inject_v1.txt` through the SDL motion
entry points (identical input for both paths). Guest state: `ORDER1886_NATIVE_MOUSE_TRACE` records
the committed yaw `ctl+0xd0` / pitch `ctl+0xcc` per controller update. Legacy runs use
`ORDER1886_NATIVE_MOUSE=trace` (stubs installed, nothing applied). Results: see VALIDATION.md.

## E-P1 — pause menu, direct measurement (`measure/pauseU-*`, `measure/pauseL-*`, `run_pause_v1.sh`)

Runtime cdf4992 (adapter with motion applied on the blend-weight gate only, then named
`measure-ungated`) and the same runtime in `trace` mode. At gameplay: OPTIONS opens the pause menu
(screenshots p0/p1 show it), 200 counts right are injected through the SDL motion path while the
menu is open (script consumed at +5 s), OPTIONS closes it.

| | ungated native | legacy |
|---|---|---|
| yaw integrator calls (`0xae11e7`) while the menu is open | none: a 14.48 s gap in the per-call trace, the menu's open time | same |
| yaw / pitch before → after the pause | 1.57522 / −0.01148 → identical | identical |
| angle added in the 30 updates after resume | 0 (the take after a > 0.25 s gap is stale and discarded) | 0 |

The same per-call trace has no integrator calls during title and loading (gaps of 116 s and
23.7 s before gameplay). **The integrator injection point only runs while the game itself updates
the gameplay camera**; the pause menu does not execute it, so it cannot be bypassed from there,
and motion made during the pause is not replayed. Mode check: with the build where `=1` withheld
motion (`measure/mode1-*`), the log says so and the injection reached the legacy path only.

## NM-4.1 ADS investigation (2026-12-12, headless, runtime 70e57cb)

- E-A1 owner save (dining-room stealth): L2 gives no weapon aim; unsuitable. Runs adsdisc1/2, adssites1/2.
- E-A2 Chapter I "Take Cover" (chapter select) = real ADS. Run takecover1.
- E-A3 site census in ADS (native): only 0xae11e7 hit; 0xae0eec, 0xae1b48, 0xae21fb 0 hits. Run adssites3.
- E-A4 native trace in ADS: gate `allowed` 0 for the whole ADS window, all motion discarded. Run adssites3.
- E-A5 legacy gdb in ADS: normal camera blend weight 1→0 over ≈0.5 s on L2, 0→1 on release;
  the interpretation as a hidden controller was premature. Run adsgate1 (`nm_gdb_adsgate.py`).
- E-A6 `adscallers1-20261212T073243Z`: legacy (no native adapter), 60 Hz, Take Cover, all four
  hardware breakpoints armed. `0xae8f30`, `0xadfc70`, `0xae11e7` cumulative counts identical:
  3924 normal → 4111 L2 → 4286 L2+rx=230 → 4467 released → 4637 exit. `0x6a1dc6` zero throughout.
  Driver touched `5-end` 4 ms before quit; phase polling is throttled to 200 ms, so use the
  exit totals. Only the yaw site has the expected r15/r14 register roles. Sample 4400:
  stick −0.769, step −0.01967, yaw current/target 1.3195/1.2112 vs 3.4953/3.4953 at 4200.
  Normal RX at 4000 gave −0.03631. Shots a0/a1 move from brick wall to alley; neither alone proves
  targeting. Unlike E-A5's short legacy mouse burst this is a held pad level. D19 `dt.bin` also
  reaches (0,1) during rooftop Examine. Need an independent aim discriminator and causal test.
- E-A7 `adsproof1-20261212T073812Z` (70e57cb legacy, `nm_gdb_adsproof.py`): first Take Cover
  L2 zoom, **before equipping**. RX=230 for 350 ms: summed yaw steps −0.3571, committed yaw
  1.54505→1.18792. RY=190 for 320 ms: pitch 0.09236→0.15727. D21 segment snapshots: no static
  float tracking either committed angle across all six samples (1e−4 rad tolerance). D14-style
  interventions at the yaw call with neutral stick: pitch +0.20 persists and turns down; yaw +0.34
  briefly moves current to 1.51184 then settles back to 1.18695. The yaw target was copied to a
  local at `0xae11a7…0xae11b0` **before** the breakpoint. No reticle or visible shot. Circle
  triggers a 5.32 s controller gap then a D-pad Left equip prompt (`end.png`); phase 10 not sampled.
- E-A8 `examineproof1-20261212T074220Z`: same controls on Chapter I's rooftop. The objective and
  Examine prompt are visible. L2 response weights (0,1,0), yaw/pitch rates (2.2689,1.2217)
  and summed RX steps match E-A7; scene clamps yaw near 0.702. `ctl+8` 0x26 vs 0x06, `input+314`
  0x1c/1f vs 0x0c/0f. These are restriction flags, not proof that an unrestricted camera is ADS.
  Both probes exited 0. Next: equipped control at controller entry, before either target is copied.
- E-A9 `equipproof1-20261212T074319Z`, `nm_gdb_equipped.py`, at `0xadfc70` **entry**:
  Circle → wait 10 s → Left equips but the tutorial requires one R2 shot before L2 raises
  the reticle. Then a neutral-stick +0.15 yaw / +0.10 pitch intervention on current/target
  pairs persists, moving the scene under the central reticle (`stand`, `sleft`, `slower`).
  6273 entries and calls per axis, zero second caller. No static angle matches in D21 samples.
- E-A10 `equipstick1-20261212T074816Z` (70e57cb, headless legacy), same scene, first R2 then
  L2. All 4434 entries reached both sites. RX=230: summed yaw −0.1392474, committed
  1.5383→1.3990. RY=190: summed pitch +0.0576401, committed 0.0315→0.0891. Independent
  interventions +0.08/+0.06 persist at 1.478281/0.149090. `tilt` → `shot`: ground impact
  near reticle, ammo 8→7. Recoil offsets `+140/+144` peak −0.0112/−0.0168, then return to
  zero without moving targets. `free` still shows cover. `input+314` 0x8c in armed cover,
  0xac (0xaf with stick) in full aim. The latter is not sufficient alone: present in blind
  fire with normal weights too. E-A7/8 negative controls lack these paired flags and weights.

## NM-4.1 headless validation (2026-12-12, runtime 4bccae8)

`$E/measure/` run IDs below. Use `ops.txt`, `run-work/driver.log` and `run-work/shots/`
together; phase markers are polled and include adjacent transitions. `trace.bin` is sampled
at yaw **before** integration; compare settled `ctl+0xd0/+0xcc`, not a single row’s angle.
GDB `proof.bin` is at controller entry. No interventions in these runs.

- E-A11 `nm41ads60-20261212T075542Z`, Take Cover. 6041 calls on each hooked axis, zero
  `0x6a1dc6`. Last count at exit: 6042 controller entries (not evidence for a missing axis).
  Normal `(120,−80)` at base 100: added yaw −0.138230; settled change (−0.138230,−0.092153)
  rad. Unarmed zoom discarded the same input. Three equipped aim periods: normal guard
  closed, separate ADS guard active after 17 transition rows, inactive for 29 on release.
  First diagonal settled at (−0.082938,−0.055292), inverse restored the original pose.
  Four single counts vs one reverse batch on each axis: ±0.002765 rad. Flicks +200 X and
  +160 Y vs batched inverses: −0.138230 and +0.110584; sweep residual <2e−9 rad. Use
  ~0.18 s windows, not 0.52 s, for the ~0.25 s spaced sweep. `nm41_stream` (270,90)
  produced (−0.186611,+0.062204), no stick steps. `target` → `shot` → `impact`: dust by
  central reticle, ammunition 8→7, committed excursion spans 0.014196/0.021549 then
  returns exactly. Visual correspondence, not a hitbox precision measurement. RX then
  mouse: −0.19984 then +0.082938 yaw. Back to normal scale after release; subsequent
  ADS diagonals restored 0.6×. 11 consumed input files. Probe exit 0.
- E-A12 `nm41safety-20261212T075633Z` (`$E/scripts/nm41_focus.py`): rooftop **Look**
  tutorial; the image named `examine` is not Examine. F1/Insert and F6 suppressed injected
  input. F7/F8/F10 emitted artifact/clean/manual manifests; F9 HUD visible. Camera trace
  gap 4.48 s over Options, unchanged angles on return; only the next injection rotated.
  `xmessage` did not demonstrate focus loss; input still applied. Probe exit 0.
- E-A13 `nm41atrium-20261212T075722Z`: locked smoke grenade tutorial, no reticle. Restart
  From Checkpoint disabled; Down×3 selected Quit to Title, then Cross resumed the scene
  with a new controller. Same normal diagonal before/after despite 0.8 ADS setting.
  Not an armed or direct checkpoint restart test. Probe exit 0.
- E-A14 `nm41examine-20261212T080040Z`: correct rooftop route includes
  `pad ly=0,rx=200 3 wait 1` to progress Look → Examine. Visible Examine prompt and zoom,
  (0,1,0) with 0x1c, 281 consecutive gated frames including blends. No native additions,
  zero yaw/pitch span and no replay. Next input after release produced (+0.138230,+0.092153).
  Two consumed files, one applied event. Probe exit 0.
- E-A15 `nm41blends-20261212T080209Z`, `$E/scripts/nm41_blends.py`, Take Cover 30 Hz.
  0.8× override: diagonal (−0.110584,−0.073723), inverse restored both. Mouse and pad in
  the same frame: +0.110584 mouse, −0.019659 stick yaw. From that frame through settle,
  total stick −0.078648, committed +0.031936. Deliberate motions 130/140 ms into L2
  press/release discarded (8 files, 6 applications). Normal diagonal after release
  (−0.138230,−0.092153). X11 focus stayed 4194350 at every read: gamescope did not allow
  the attempted sustained defocus, so this is **not** physical Alt-Tab evidence. Exit 0.
- E-A16 `nm41goodtimes-20261212T080140Z` (Chapter III), `nm41underground-20261212T080239Z`
  (Chapter IV). No visible central reticle or ammo in the sampled shoulder views. Zoom
  flags 0x0c/0x0f and **0x2c/0x2f** respectively. Both block mouse but not stick.
  The second case is a reason not to infer armed input from 0x20 alone. Options skipped
  the disabled restart item in each case. Both exited 0.
- E-A17 `nm41next-20261212T080738Z`: second Take Cover sequence with five shots (8→3),
  Circle and movement. `free` remains crouched at the barricade. Re-entry again measured
  (−0.082938,−0.055292) then independent RX, shot 3→2. Options → Quit to Title → resume
  replaced the controller; new unarmed zoom blocked input rather than retaining old ADS.
  6866 entry and paired axis calls. No proof of standing aim from this scene. Exit 0.
- E-A18 `nm41leftbehind-20261212T080738Z` (IV → Left Behind). After a cinematic, a
  short scripted sequence with reticle, 9→8 and recoil. Weights (0,1,0), input 0x1c like
  Examine, but stable `ctl+8` = 0x16 vs Examine 0x26. No native response. Cinematic resumes.
  Exit 0. Do not assume an intentional lock or override the gate: compare real stick under
  the same conditions (`nm41scripted`, legacy) first.
- E-A19 `nm41scripted-20261212T081206Z`, same sequence legacy. RX=230 accepted on both
  0x1c/0x1f profile and the same integrator pair (437 entries and calls per axis). Yaw
  1.612791→1.263213, about −0.35 rad before the clamp. `ctl+8` 0x16→0x26; blocking 0x26
  would prevent turning back. Stable `state+94/+98` floats (−0.5,−0.4) on all 429 sampled
  rows and all 430 in E-A18. Examine differs on both (−0.3,−0.47). `nm41tunnel-20261212T081559Z`
  negative: Underground 0x2c, no shot/reticle/ammo or recoil even with R2; not admitted.

## NM-4.1 final paired controls (2026-12-12, runtime ee5404f, 60 Hz headless)

- E-A20 `nm41ex23-20261212T082050Z`: repeated E-A14 against the new profile check. 2448
  paired controller and integrator calls. Examine held for the injection, zero angle
  span, 281 blocked frames including blends, no replay, one application after release.
- E-A21 `nm41cover23-20261212T082050Z`: repeated E-A11. 6056 entries and calls per axis,
  zero alternate caller. ADS (120,−80) → (−0.082938,−0.055292) rad, diagonals and
  tiny/flick sweep each returned to the exact original pose. Stream (−0.186611,+0.062204).
  Impact dust at the reticle, ammo 8→7, transient span 0.014306/0.019485, net (0,0).
  Normal yaw addition −0.138230, re-aim still 0.6×. Unarmed zoom still blocked.
- E-A22 `nm41iv23-20261212T082049Z`: Left Behind. 438 entries and calls per axis.
  `aim` → `diag` same full two-axis transfer as E-A21. `shot` 9→8, recoil returns to
  the new pose, cinematic takes over. Two deliberately oversized single-frame yaw steps
  (−0.622035 rad each) commit only −0.062204 each. The guest still limits motion.
  Despite the screenshot name `clamped`, these two pulses did not reach E-A19’s endpoint.
  All three probes exited 0. Trace files flush in blocks; use the GDB log for exit counts.
- E-A23 `nm41clamp23-20261212T082433Z`: sustained `nm41_wall` (120×18 counts),
  Left Behind. Native requested −1.492885 rad, game committed only −0.348063 to
  1.264727 vs E-A19 stick minimum 1.263213 (difference 0.001514 rad; different stimuli).
  Reverse −120 counts immediately returned +0.082938, no pitch change. 437 entries and
  paired calls; exit 0. The adapter neither bypasses the limit nor accumulates excess.

## NM-4.2 (2026-12-12, Claude Code): owner carbine ADS

- E-B1 `nm42gate1-20261212T083631Z` (ee5404f, Take Cover, gdb `nm_gdb_gate42.py`): cover pistol aim 0xac
  admitted; ly/lx did not leave cover, so no open-ground aim here.
- E-B2 `nm42owner1-20261212T084320Z` (owner NM-4.1 save snapshot `saves-nm41-20261212T0832`, rebel
  ambush, carbine): L2 settles at blend (0,1,0), `input+0x314` 0x6c, `state+94/98` (0,0.4): rejected by
  NM-4.1 → root cause of the physical ADS FAIL. Hit/down camera: (0,1,0), 0x2c, (−0.5,−0.54).
- E-B3 controller semantics (static): 0x20 aim (`ae1385`, `ae1e04`), 0x10 restricted (`adffb2`, `ae0f1f`),
  0x400 pitch source (`ae1b80`).
- E-B4 fix 122ae14 verified: `nm42rifle4-20261212T090525Z` 34 ADS frames applied, −0.1908 rad, reticle
  view turned (shots 3a/3b); rifle1–3 = timing lessons (ambush breaks aim after ~0.3–0.5 s; stream
  must outlast the 0.5 s blend). Regressions `nm42ex-*`, `nm42cover-*` = E-A20/E-A21.
- E-B5 final ELF 3193254 `nm42final1-20261212T092516Z`: 45/45 carbine ADS frames applied.

## NM-4.3 (2026-12-12, Claude Code): uncovered ADS

- E-C0 owner NM-4.2 physical trace `owner-test-nm42/sessions/20261212T093456Z-native` (202 s, native active):
  settled aim 0x6c 782 frames (610 applied), 0x2c 169 frames all blocked in four owner-started aims (each
  entered from normal look with the 0.5 s blend). Discarded motion is not recorded in production mode.
- E-C1 `nm43open1-20261212T094043Z`: ambush kills the headless player after leaving cover.
- E-C2 `nm43tc1-20261212T094607Z`: Take Cover before equipping: unarmed zoom 0x0c (−0.3,−0.47); Circle = cover.
- E-C3 `nm43open2-20261212T095035Z` (gdb `nm_gdb_gate43.py`, full aim dumps): L2 held → carbine cover aim
  0xac (−0.2,−0.54) → cover broken → open aim **0x2c (−0.5,−0.54)** 1.8 s (shot 7b, standing, carbine raised).
  The NM-4.2 "hit camera" label for (−0.5,−0.54) was wrong; 0x40/0x80 are cover bits.
- E-C4 dump diff (4 armed vs 5 non-armed groups): state+0xa0 = −0.07f (0xbd8f5c29) in every weapon aim,
  −0.2f unarmed zoom (3 scenes) and Examine, −0.47f constrained. ctl+0x12c 0.001/0.1 also separates.
- E-C5 a90f38f `nm43native1-20261212T095921Z` (owner save): open 0x2c 108/108 settled frames applied at
  0.005529/frame = 0.6 × 0.009215 normal; yaw 4.3947→4.1479, pitch −0.2887→−0.4121 (0.73 s); second window
  yaw −0.347. Legacy matched `nm43legacy1-20261212T100428Z` (L2 + RX 200): game rotates the 0x2c camera
  (yaw 3.343→2.750). `nm42ex-20261212T100935Z` Examine 212 blocked; `nm42cover-20261212T101247Z` identical
  applied totals to NM-4.2 (net −0.241906, |sum| 1.297984); `nm43underground-20261212T101649Z` unarmed 0x2c 830 blocked.

## NM-4.4 (2026-12-12): aim entry/release transitions

Harness: `$E/measure/nm44_ops.sh` (owner ambush save, carbine; continuous synthetic mouse stream
`nm44_osc10s.txt` alternating ±1 count/poll; six L2 hold/release pairs per phase incl. 0.25 s releases
and 0.15 s taps; in cover, then after leaving cover). Analysis `$E/nm44/lockout.py`, `spikes.py`.

- E-T0 owner session `owner-test-nm43/sessions/20261212T144330Z-native` (NM-4.3, 439 s): 15/15 releases =
  30-frame look/aim blend, 29 frames allow=0, committed yaw frozen; 15 entries 17-18 frames blocked.
- E-T1 legacy (trace mode, mouse->stick), `nm44legacy60-20261212T145118Z`, `nm44leg60-20261212T151827Z`,
  `nm44leg30-20261212T152733Z`: stick step and yaw move on every blend frame (0-2 frames without a step);
  the step is the weight lerp of look and aim step (50/50 frame 0.02829 vs 0.02825 predicted). No game lock.
- E-T2 NM-4.3 baseline `nm44old60-20261212T151354Z`: every blend locked; worst unanswered 519 ms (release),
  re-entry during release 27 frames (450 ms).
- E-T3 linearity: blended `state+0xa0` = w_look*a0_look + w_aim*a0_aim; extrapolated aim endpoint -0.070 in
  13/16 owner entries (others: drifting look parameter, converges late -> rejected by design).
- E-T4 a9b2405 `nm44fix60-20261212T150922Z`, `nm44fix30-20261212T152300Z`: releases applied on every frame;
  one cover entry stayed locked because the aim flag trailed the blend by one frame (0x0c, then 0x6c) ->
  809a7a5 (entry waits through plain look flags without applying).
- E-T5 809a7a5 final `nm44final60a-20261212T154425Z`, `nm44final60b-20261212T154858Z`,
  `nm44final30-20261212T155331Z`: every entry, release, re-entry and aborted entry admitted; longest run
  without applied motion inside the stream = 1 frame (60 fps 17 ms, the designed first frame of a plain
  0x2c entry; 30 fps 33 ms). Rate normalised by frame time and expected scale identical in look, blend,
  aim (median 0.555 rad/s, max 0.626-0.628): no spikes, no stale burst; hitch frames carry their own time.
- E-T6 protections on 809a7a5: Examine `nm42ex-20261212T155804Z` 281 non-look frames, 0 admitted/applied;
  Take Cover `nm42cover-20261212T160115Z` net -0.241903 |sum| 1.297980 = NM-4.2 and NM-4.3 replays;
  unarmed zoom `nm44finalunder-20261212T160517Z` 1035 frames, 0 admitted/applied (endpoint a0 -0.2).

## NM-4.5 (2026-12-12): cheats switched during play

Probe `$E/scripts/nm_gdb_health45.py`: hardware breakpoint (no memory write) at 0x9f9256, the
continuation of the damage routine after both the original subtraction and the health cave; logs
player hits (listener not AI, max >= 250) with the live byte at 0x9f924a (0xe9 cheat, 0xc5 original).
v2 `nm_gdb_cheats45.py` adds the one-hit store (0xa105a5); v3 `nm_gdb_ammo45.py` the magazine
decrement 0x70c038. Ops `$E/measure/nm45_ops*.sh`: owner ambush save, real F1 keys through XTest
(F1, E, Return, F1), 5 toggles, leave cover each phase. Summary `$E/nm45/health_summary.py`.

- E-H0 owner sessions: F1 toggles succeeded in both (ammo off in 174620Z, on in 174920Z); a success printed nothing.
- E-H1 `nm45E-20261212T181305Z` NM-4.4 mouse on: off 450->0; on 23 hits 0 dmg; off 450->0; on 46/0; on 11/0.
- E-H2 `nm45E4-20261212T182202Z` health+ammo+one-hit: player 99 hits 0 dmg with cheat bytes; enemy hits store 0.00 with one-hit on, about -30 per hit off.
- E-H3 `nm45E5-20261212T183052Z` ammo: magazines fall 33/43 and 18/24 off, 0/52 and 0/42 on.
- E-H4 `nm45D2-20261212T190125Z` NM-4.4 mouse off: orig 8/8 and 3/3 damaging, cheat 34/0 and 14/0.
- E-H5 `nm45C2-20261212T190951Z` NM-4 (6b33d4bd): orig 4/4, 4/4; cheat 60/0, 9/0.
- E-H6 `nm45B-20261212T185230Z` v0.2.76 tag build (688b09eb): orig 3/3 dmg, cheat 11/0 (earlier on phases unexposed).
- E-H7 `nm45A3-20261212T191856Z` owner production bin b3acad17 (bc8dfb18, /usr/lib first; the
  bundled libva lacks vaMapBuffer2 for the system FFmpeg 9): orig 5/5, 4/4, 2/2; cheat 31/0, 16/0, 15/0.
- E-H8 `nm45V1-20261212T192745Z` NM-4.5 runtime: 5 "switched ... during play" lines; cheat 7/0.
  `nm45V2-20261212T193611Z` restart from V1 graphics.ini: applied at start, 34/0; switched off in play, 5/5 damaging; saved `cheats=`.
- E-H9 mouse on NM-4.5 runtime: `nm45mouse60-20261212T194215Z`, `nm45mouse30-20261212T194648Z` lockout <= 1 frame;
  `nm42ex-20261212T195121Z` 0 applied; `nm45under-20261212T195834Z` 0 applied; `nm42cover-20261212T195432Z` net -0.241903 = NM-4.2..4.4.
Inconclusive runs (player not exposed in on phases): nm45E-20261212T175648Z, nm45E-20261212T180455Z, nm45D-/nm45C-/nm45B-2026121218*.

## NM-5A/5B (2026-12-12): F1 Controls tab, live persistent mouse settings

Runtime `$E/nm5ab-runtime-70dc5ba` (ELF 784a992a, libps4gpu 1e51fd44). Harness
`$E/measure/run_script_v3.sh` (v2 + `SEED=<state dir>` copies runtime.ini/graphics.ini/settings.json
before launch). Ops `$E/measure/nm5_*_ops*.sh`, analyzers `$E/nm5ab/bursts.py` (per input burst:
native angle per count, legacy stick sum, committed pitch) and `$E/nm5ab/ads_ratio.py` (settled aim
vs settled look per applied update). Inject: `polls dx dy`, measured ~140-150 window polls/s.

- E-N1 `nm5sens60-20261212T211126Z`, `nm5sens30-20261212T211744Z`: live 100/200/50% exact; invert
  sign flip; live native->legacy->native; nothing while F1 open; defaults restored.
- E-N2 `nm5ads60-/30-2026121221*` invalid (480-poll stream ~3 s, no aim in it). `nm5ads60b-20261212T222223Z`
  ratios 0.611/1.000/0.601; `nm5ads30b-20261212T222743Z` invalid (5200 polls ~35 s across phases).
  `nm5ads60c-/30c-20261212T22*` prologue (load flake). `nm5ads30d-20261212T225910Z` (1200 polls,
  1.5 s holds, wait 200): 0.623/1.007/0.604; 0.30x phase no aim (player under fire).
- E-N3 `nm5p1-20261212T213444Z` legacy start: Native -> Restart; saved native_mouse=1, 150, 80, invert 1.
  `nm5p2-20261212T213917Z` seeded: native from saved, ADS 0.80 kept; sensitivity/invert reset by the
  probe harness (it rewrites runtime.ini without the launcher's F1 import); Mods/Controls
  alternation saved correctly; player never exposed (camera turned ~79 deg before exposure).
  `nm5p2b-20261212T223305Z` inconclusive (new game started, prologue). `nm5p2c-20261212T225103Z`
  (out-and-back bursts): health ON 40 hits dmg 0; OFF 450->0, death, reload; adapter and values
  intact after the reload; graphics.ini/runtime.ini correct.
- E-N4 NM-4.4 criteria `nm5r44osc60a/60b/30-20261212T21*`, `nm42ex-20261212T215950Z`,
  `nm42cover-20261212T220301Z`, `nm5r44under-20261212T220703Z`: identical to baseline.
- E-N5 kit `owner-test-nm5ab/verification-20261212T221128Z`: play legacy -> F1 Native + 110% -> play
  native 110% -> native -> legacy (saved choice kept).
- E-N6 MinGW-w64 static PE under Wine: camera, core pass; settings test failed only on its own LF
  line matcher (runtime writes CRLF in text mode) -> e4ae57e; passes Wine + Linux.

## NM-5AB-R1 (2026-12-12/13): Blacksight

Journal `$E/nm5r1/JOURNAL.md`; tools `$E/nm5r1/timeline.py` (trace segments by input word and camera
state) and `$E/nm5r1/phases.py` (before/during/after Blacksight: settled weapon aims with 0x100 and
applied, hand-off frames). Ops `$E/measure/r1_bs*_ops.sh`, batches `r1_batch1..8.sh`. Unlimited health
seeded (`$E/nm5r1/seed-health`) where gdb slowed the run (the player died before Blacksight).

- E-R1 owner session `owner-test-nm5ab/sessions/20261212T231558Z-saved`: Blacksight at 76.8 s (0x1c a0
  -1.70 -> 0x11c -> termination blend -> 0x10c look applied); from 86.8 s to the end (261 s) every
  aim is 0x12c a0 -0.07 blend (0,1,0), gate closed, 0 applied (635 frames after the first episode);
  second Blacksight at 105.1 s (a0 -0.97), same afterwards. Timeline `$E/nm5r1/owner-231558Z-timeline.txt`.
- E-R2 `r1bsN60-20261212T232528Z`: Blacksight engages ~37 s after load (tutorial "Press L1 to toggle
  Blacksight when meter is available"); without shots no 0x100. `r1bs2N60-20261212T233614Z` and
  `r1bs2L60-20261212T234301Z` (shots in the ability): 0x11c, then 0x10c/0x12c persists in native AND
  legacy (0x10f): game state, not the hook. Legacy stick in Blacksight turns the view (+0.102/-0.093
  rad for rx 200/60) with integrator step 0.
- E-R3 gdb `r1fw60-20261212T235011Z` (write-watch on input+0x314: aim-bit writer 0xae8560/0xae857b;
  Blacksight not reached under gdb), `r1fs60-20261212T235640Z` (player died), `r1fs60h-20261213T000331Z`
  (setter breakpoints, health on): 0xaea2d0 esi=0 from 0x55067f at entry, esi=1 from 0x55064e during,
  esi=0 from 0x551b2f then esi=1 from 0x55064e 1 ms later at the end; afterwards 0x12c aims gate closed.
- E-R4 matched `r1v_*` (r1_bs3_ops, health on): after-Blacksight settled weapon aim with 0x100 applied:
  candidate 2717a38 60 fps 233/871, protected NM-5AB 0/804, NM-4.4 809a7a5 0/819, legacy trace 0/792
  (trace applies nothing); candidate 30 fps 129/436 (marker not left set in that run). Guest stick
  activity (input bits 0/1) during Blacksight: candidate 15 (60 fps) / 8 (30 fps), legacy 15 (same
  frames), NM-5AB 0, NM-4.4 0.
- E-R5 `r1in_cand60-/r1in_legacy60-20261213T004*` (motion inside the ability): stick seen 43/44 frames
  at the same times; yaw confounded by different facing (native and legacy pre-phases turn the player
  differently). `r1early_cand60-20261213T005420Z`: second L1 ends Blacksight early; afterwards weapon
  aim 181/735 applied, look 185 applied. `r1in2_cand60/_nm5ab60-20261213T01*` (left first): stick seen
  55 vs 0.
- E-R6 NM-4.4 lockout on the candidate `r1r44osc60a/60b/30-20261213T0*`: every blend longest-unmoved
  <= 1 frame, longest unanswered motion window 1 frame (= NM-4.4 final). nm42ex/nm42cover/r1r44under of
  batch6 landed in a cutscene (load flake): invalid, rerun (E-R7).
- E-R7 replays: `nm42ex-/nm42cover-20261213T0136*/0140*` and r1r44under2's first copies were invalid
  (chapter-select taps landed with F1 open: the F1 Graphics tab showed 120 FPS). Control
  `r1_regress3.sh`: protected NM-5AB `nm42ex-20261213T020433Z` / `nm42cover-20261213T020744Z` and the
  candidate `nm42ex-20261213T021146Z` / `nm42cover-20261213T021457Z` all equal the NM-4.2 baseline
  (Examine: 2432 records, 1 applied, net +0.138230; Take Cover: net -0.241903, ADS -0.103673).
  Underground `r1r44under2-20261213T014411Z`: unarmed zoom 0x2c a0 -0.20 closed, 0 applied (= baseline).
- E-R8 same facing at Blacksight (`r1_bs6_ops.sh`, no input before L1): legacy
  `r1same_legacy60-20261213T015356Z` 350 Blacksight frames, guest stick seen 43, yaw +0.005; NM-5AB
  `r1same_nm5ab60-20261213T015914Z` stick seen 0, yaw -0.010. The guest registers mouse-stick input in
  Blacksight for only ~0.6 s of a 4.8 s stream in legacy mode too, and the ability moves the camera
  little from it in this scene: game behaviour, unchanged by the hand-off.

## NM-5AB-R2 (2026-12-13): grenade aim

Journal `$E/nm5r2/JOURNAL.md`. Ops `$E/measure/r2_gr2_ops.sh`, `r2_gr3_ops.sh` (native|legacy).
- E-S1 owner session `owner-test-nm5abr1/sessions/20261213T024358Z-saved`: 3 uncovered throws, 0x0c
  blend (0,1,0) a0 -0.80, gate closed, 0 of 233 applied. No covered throw camera in any owner session.
- E-S2 `r2gr_*-20261213T0256*/0301*`: R1 is alternate fire, no throw camera (invalid).
  `r2g_amb_*`, `r2g_own_*-20261213T03*`: D-pad down = weapon wheel (MK IV grenade), L2 = throw aim
  0x0c a0 -0.80 gate closed on the R1 runtime.
- E-S3 focused `r2f_cand60-20261213T032740Z`, `r2f_r1base60-20261213T033225Z`,
  `r2f_legacy60-20261213T033711Z`, `r2f_cand30-20261213T034156Z`: candidate throw aim gate open, X
  applied -1.935 rad (= dyaw mod 2 pi) at 60 and 30 fps, entry blends admitted, rifle ADS and look
  after unchanged; R1 baseline 0 applied; legacy stick drives the integrator in throw aim. Circle did
  not enter cover (covered throw not measured).

## NM-5AB-R4 (2026-12-13): moving weapon entry and retail Aim Assist

Evidence private under `$E` (`measure/<run>`, `nm5r4`, CP-045–048). No new camera architecture
discovery campaign. The 504-byte private probe (`nm5r4/runtime_camera_capture.c`, ELF `fb4bc5e4`)
records requested/applied motion, unquantized weights, camera parameters, endpoint estimates,
controller identity, and original angular correction counters. `nm5r4/analyze_capture.py`
discards an incomplete terminal record after process stop. The tested kit uses the ordinary
bounded 32-byte transition trace, not this diagnostic ELF.

- R3 authenticated owner trace: 30 blocked updates / 280.7 ms at 520.490 s, 33 / 275.2 ms
  at 629.621 s. Two older headless entries (`r3candidate120-20261213T040324Z`) stayed
  pending all 35 updates. At 253.154 s the first observed `a0` values were +0.3923,
  +0.3837, +0.3695 under rising quantized aim weights .010, .025, .045, from settled look +0.3993.
  The estimated aim endpoint diverged from -0.070. The official trace does not capture
  dropped raw deltas or target acquisition.
- Stock setting: Pause → Settings → Game → Aim Assist; changing only that setting
  produced a distinct `Profile/SYSTEM.DAT`. Use the game-written file, not byte patches.
  `r4legacy-20261213T044241Z/run-work/shots/assist-candidate-off.png` records the toggle;
  fresh `r4faston-20261213T044903Z` and `r4fastoff-20261213T045333Z` confirmed On and Off
  in the menu with identical remaining saves and the same motion recipe at unlocked/120 cap.
  Two 35-update open entries each, 2 pending (16.3–16.8 ms), no angular-counter change,
  `input+0x30c=1`, negligible endpoint error. Fast native On requested 2.924–2.944 rad
  absolute yaw and .162–.164 pitch per entry (added 2.117–2.136/.118–.119 after the
  pending frames and existing sensitivity interpolation); Off requested 2.944/.164 (added
  2.133/.118). No long pending reproduced in this pair; no target acquisition field.
- Moderate `r4ambush-20261213T043739Z` native and `r4legacy-20261213T044241Z` legacy
  shared save, rifle and motion recipe. Native: 4 entries / 121 updates, 1–2 pending
  (13.3–20.0 ms), both axes requested throughout. On one entry the original camera
  applied .00241/.00101 rad absolute correction while the estimate remained in band.
  Legacy: 4 entries / 131 updates, original stick yaw .612–.770 rad per entry even when
  the diagnostic native gate was pending. One entry's correction was .00153/.00059 rad.
  This is stick-path evidence, not a physical controller test.
- Directed `r4driftoff-20261213T045900Z`: 16 entries / 554 updates, 1–2 pending;
  .00020/.00010 rad correction on one entry despite retail Off. The generic correction
  is not safe to repurpose. Closed-gate estimates fit the last look anchor in these probes;
  only the archived R3 entries show the large estimation error.
- Independent weapon signature matched 946/946 updates across 28 qualifying entries
  above. Archived partial and settled `0x2c` unarmed zoom: 0/350 and 0/1511 matches.
  No verified enemy-free fixture, target region/acquisition state, or matched physical
  controller capture. Enemy presence is an owner observation; target attraction or camera
  ownership changes as the upstream cause remain unconfirmed. No assist bypass tested.
- Candidate `r4candidate-20261213T050756Z`: same unlocked sweep recipe, stock Off, exit 0.
  At 253.140 s the last settled `a0` was +0.3611; the next two updates with the aim flag
  had `a0` +0.3598/+0.3529 with quantized aim weights .025/.045. The old anchor predicts
  approximately +0.309/+0.179, not −0.070; both updates applied under the independent
  proof. The only blocked update precedes the aim flag (8.5 ms). The second entry at
  255.140 s applied 35/35 updates, yaw +.07657 and pitch −.00425 rad in the first.
  Grenade release stayed 43/43; fast grenade re-entry again waited for settled aim,
  as in R3 under this replay (not a regression or a remeasurement of the owner pass).

## NM-5AB-R4A: stock Aim Assist setting and identified live readers

CP-050 protects accepted R4; CP-051/052 delimit the read-only investigation. The isolated
`nm5r4a/retail-diff-20261213T054331Z.cJQTUm` run showed the stock Game menu On → Off → On
→ Off without a restart, but quitting while the row was open left the disk profile On.
This menu display is not proof of a gameplay update. Four memory snapshots of the small
private mappings did not cover the shared guest heap. Use the prepared file's real virtual
method relocations to follow magic `0x547d43c8` through the profile serialization.

For CUSA00785 01.02 the `0x04` bit in the player input settings dword `+0xfc` is the
inverted retail mode. `a882b0`/`a884d0` read/write it at profile offset 32; the unrelated
dword at file offset 8 is not the Aim Assist selector. The Game menu reads the bit at
`78a0b8` and registers callback `788cf0`; the store at `788d68` clears bit 2 for On and
sets it for Off. The callback expects a real retail menu context and entity generation
check; do not call it with fabricated context or overwrite the saved retail choice.

Two runtime sites check the same bit: `ae8713` copies or zeroes the conventional
slowdown/angle terms (`owner+0xc58/+0xc5c`, i.e. `input+0x300/+0x304` because the
camera input starts at `owner+0x958`); `6adf13` guards an assisted targeting branch
inside a combat update. The generic corrections R4 measured at `input+0x308/+0x30c`
are separate and can remain nonzero with retail Off; do not override them.

Archived unlocked R4 captures retained both pairs. Moderate retail On: 14 native
entry updates had nonzero `+0x300`, and the legacy stick path showed 59 updates with
the slowdown/angle terms active (48 settled rifle updates, maximum absolute angle
term 0.07709). Fast On and Off clips both missed the active assist terms. Directed
Off had zero stock terms across 4,436 captured updates even while generic correction
still occurred. These are observations across different facing/target conditions,
not controlled On/Off proof. Protected mode and effective device ownership still
have to be verified before altering either reader.

### R4A backend probes that did not prove anything (kept for the record)

`retail-active-20261213T055852Z.Fos9X2` and `retail-watch-20261213T060534Z.4MBFyC` replayed the
ambush with stock On → Off → On, but the menu cursor no longer matched the CP-053 script after an
extra pause/close: the first menu shot is black, the second stops on Aim and Fire, and bit 0x04
never changed. The watch armed on the boot-time profile copy (`0x10016d27e0`), whose only writes
came from the Controls page entry and the profile writer (bits 0x80/0x40). Under three per-frame
hardware breakpoints the actor terms also stayed zero in bg_24. Neither run is On/Off evidence.

### R4A implementation (`ffaf147`, fixes `36f189e`, `87a595d`, `58963b7`, `5d76baf`)

The reader `ae8713` is patched through a flag-only stub (ARCHITECTURE §16); `6adf13` is excluded
(never reached in about ten minutes of conventional rifle ADS across bg_24/bg_25; separate
`+0x101 & 0x08` combat gate). Headless gameplay (gamescope `--backend headless`, ambush, rifle,
scripted pad L2 sweeps plus mouse rotation, F1 changed with `key F1/q/Down/Left/Right`, one
process, no reload), runtime package `nm5r4a-runtime-58963b7` unless noted:

| Run | Result |
| --- | --- |
| `r4a-legacy-20261213T064930Z.cl9tsH` (`87a595d`) | Auto, game On, controller: 55 in-scope updates with nonzero actor terms, all copied. F1 Off: 18, all zeroed. On/Auto windows had no target near the reticle. `aim_assist=1` saved. One owner change (controller, first scripted press). |
| `r4a-legacy-gdb-20261213T065944Z.kGo3WT` (`87a595d`) | Game side at `ae8750`: 7 Auto updates actor `1,0` → snapshot `1,0`. No Off update had terms. gdb exit 1 at SIGTERM detach, after 298 s of play. |
| `r4a-native-20261213T065429Z.clbz9h` (`87a595d`) | **Defect:** with the camera adapter installed first, the override refused (`code range does not match a verified build`): the adapter patches its call sites inside `adfc70`, which the override hashes. F1 showed Unavailable with the reason; nothing was patched. Fixed in `58963b7` (Aim Assist installs first; reader outside every camera range, tested). |
| `r4a-legacy-gdb-20261213T070536Z.EzovCf` | Seeded `aim_assist=0`: startup line `F1 mode Off`. Game side: 23 updates actor `1,0` → snapshot `0,0`; after F1 On, 24 updates `1,0` → `1,0`. Retail bit stayed 0 (game On) throughout. `aim_assist=0` saved. |
| `r4a-native-20261213T071137Z.OHolX5` (`58963b7`) | Both hooks installed. In scope, native live: Auto 11 updates off, Off 4 off, On 4 on. Drift (`rx=150 ry=110`, 3 s) claimed nothing. 46 owner changes, each a scripted L2 press (controller evidence) followed within 10 ms by still-running mouse rotation (native); no change without one of them. F1 text showed "no … native mouse detected" because F1 releases the mouse (fixed in `5d76baf`). No enemy near the reticle, so no term updates. |
| `r4a-native-20261213T071849Z.mxaCPC` (`5d76baf`, kit binaries) | F1: "While aiming now: off … Input in control: native mouse" in Auto and Off, on in On. In scope: Auto 11 off, Off 4 off, On 3 on, all with the native mouse live. |
| Kit smoke `owner-test-nm5abr4a/verification-20261213T072422Z.U39JQ3` | Kit launcher, saved mode, copied owner state: six identities OK, NATIVE ACTIVE + AIM ASSIST LIVE, old runtime.ini without `aim_assist` → Auto, saved mouse keys unchanged, watchdog exit 124 as intended. |

## NM-5C (2026-12-13): original game menus — architecture discovery (static only)

No code change and no game launch in this step (CP-061). The menus are RAD Iggy (Flash SWF);
Iggy's AS3 runtime in the image registers the full `MouseEvent` set (`mouseDown/Move/Up/Wheel`,
`rightMouseDown/Up`, `rollOver/Out`), `hitTestPoint`, `useHandCursor` and `mouseEnabled`, and its
tick computes mouse-over (`iggy_set_mouseover`). The engine opens the PS4 mouse at boot
(`0x9099eb`, handle `0x15c83e4`); its device `0x90df80` keeps a cursor clamped to the display
(`0x1715290/94`, bounds `0x1749ba0/a4` from `0x89e17f`) and publishes it on the engine's
`CursorX`/`CursorY` input channels. The runtime's `sceMouseRead` reports "never connected".
`-dbgmenumouse` ("mouse enabled for the debug menu") is registered at `0x449eac`; its consumer
is still unknown. Open: whether the menu SWFs carry mouse handlers and whether the engine forwards
the cursor or mouse events into Iggy.

### NM-5C guarded pointer calibration (CP-066)

`6847ab89dc` added the testable mirror; `99bf34c365` wires the wrapper observers, system cursor,
viewport and pad path. Static check: the CUSA00785 01.02 range from `0x771930` (8,912 bytes) and all
six entry prologues match the installer. Synthetic execution preserves the wrapper's behavior and
refuses modified ranges/prologues and undersized stub space without writing. No retail guest code
or automated gameplay was launched to obtain these results. Desktop trace must establish whether
`OpenMenu` precedes row population and whether every relevant page uses the observed wrappers.
