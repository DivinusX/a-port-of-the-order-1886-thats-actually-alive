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
