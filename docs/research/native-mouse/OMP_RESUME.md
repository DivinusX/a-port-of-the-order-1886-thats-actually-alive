# OMP resume: NM-4.1 (native mouse ADS), state at 2026-12-12 ~07:40 UTC

Standalone hand-off for a different coding agent. Issue #109, branch `research/native-pc-mouse`,
worktree `~/Projects/order1886-native-mouse` (Linux). Evidence lives OUTSIDE git in
`~/Projects/order1886-native-mouse-evidence/` (call it `$E`). Never push, merge, tag, publish or open a PR.
Never delete evidence or run dirs: make a new uniquely named dir per run (owner rule). Automated
gameplay runs are headless gamescope only; never open the game on the owner's desktop unless the
owner explicitly asks.

## 1. Where things stand

| Item | State |
|---|---|
| NM-4 reference baseline | commit `4948990` (code identical to `70e57cb`), local branch `research/native-pc-mouse-nm4-baseline`; checkpoint `$E/checkpoints/CP-015.md` |
| Owner physical test (owner-confirmed, not measured) | normal mouse movement **8/8 PASS** ("feels like a native PC shooter"); cover, controller/mouse switching, F1/Insert/F7–F10, Alt-Tab, cinematics/QTEs, checkpoint reload, shutdown PASS; **ADS FAIL** (no rotation while aiming); pause-menu mouse not functional (NM-5). `$E/owner-test/OWNER-RESULTS-NM4.md` |
| Independently recorded | session `$E/owner-test/sessions/20261212T064042Z-native/` (activation line, hashes, settings) |
| Code changes for NM-4.1 | **none yet**. Do not retune normal mouse behaviour (owner instruction). |
| Owner test kit (NM-4) | `~/Games/order1886-nm4-owner-test` (keep unchanged; build a NEW kit for NM-4.1) |

## 2. NM-4 adapter recap (source)

`src/runtime_camera.c` / `.h`: verifies 4 SHA-256 code ranges of CUSA00785 01.02, then redirects two
`call` sites inside the camera controller `FUN_00adfc70` through stubs into `camera_hook()`:

| Axis | Call sites of the integrators inside FUN_00adfc70 | Hooked by NM-4 |
|---|---|---|
| Yaw (`FUN_00adcb60`) | `0xae0eec`, **`0xae11e7`**, `0xae21fb` | only `0xae11e7` |
| Pitch (`FUN_00add560`) | `0xae1b48`, **`0xae1c83`**, `0xae2218` | only `0xae1c83` |

Static reading (`$E/private/fun_adfc70.s`, objdump of the guest image; not committed):
- `0xae0eec`: follows a smoothing/spring block on `ctl+0x100/+0x104/+0x108`, passes `&local` (yaw
  value) and writes the result to `ctl+0x124`: a state-maintenance/blend path.
- `0xae21fb` + `0xae2218`: under `test $0x10,%r12b` and `!(ctl+8 & 0x20)`; call yaw then pitch with
  `ctl+0xd0`/computed pitch, and on success set flag `0x20` and copy `+0x120→+0x124`,
  `+0x130→+0x134`: a one-shot snap/re-sync (clamp to a target), not per-frame integration.
- `0xae11e7` / `0xae1c83`: the per-frame stick integration (proven NM-4, D14).
Measured: in normal look, cover, stealth crouch and ADS (Take Cover) only `0xae11e7` is hit;
`0xae0eec`, `0xae1b48`, `0xae21fb` had **0 hits** (runs adssites2, adssites3).

`camera_hook` gate `guest_accepts()`: blend weight = first float of the camera-state block (`rsi`,
2nd integrator arg) must be 1.0, else motion is discarded (added in NM-4 for L2 Examine, E-D19).

## 3. NM-4.1 findings (all headless, gamescope, runtime `$E/nm4-runtime-70e57cb`)

1. **Owner save is unsuitable for ADS**: it resumes in a dining-room stealth crouch; L2 there gives a
   shoulder view with no crosshair (no weapon aim). Runs `adsdisc1/2`, `adssites1/2`. There L2+mouse
   rotates normally through `0xae11e7` (weight 1). Early test inputs had net-zero motion; use
   `$E/measure/inject_right1200.txt` (`60 20 0` = 1200 counts right, ≈79° native).
2. **Real ADS reproduction: Chapter I "Always a Knight" → scene "Take Cover"** via chapter select.
   Navigation ops in `$E/measure/nav_takecover.txt`. ~70 s after selecting, the player stands in a
   Mayfair alley under fire; L2 = over-the-shoulder ADS zoom (screenshot t4 in `takecover1-*`).
3. **Native mode in ADS (run `adssites3-20261212T072314Z`)**: the hooked yaw call still runs ~60/s
   with the same `ctl`, but trace `trace.bin` shows `allowed` (flag bit 1) drop to 0 for the whole ADS
   window, so every mouse delta is discarded by the gate. Normal look before ADS: 1200 counts turned
   committed yaw 1.545 → 0.163 rad (≈1.38 rad, exact). → proximate cause of the owner's ADS FAIL.
4. **Legacy mode in ADS (run `adsgate1-20261212T072810Z`, gdb `nm_gdb_adsgate.py`)**: on L2 the
   normal camera's blend weight ramps 1→0 in ≈0.5 s; it stays 0 during ADS and ramps back 0→1 on
   release. Same ctl `…f1f508`, state `…f20448` (addresses vary per run). During ADS that ctl gets
   only a brief stick step and its yaw changes little. So **the normal camera is not the shown camera
   during ADS**; the gate is correct to block it. ADS view comes from another camera/controller.
   Simply removing/relaxing the gate would turn a hidden camera (and possibly desync aim) — rejected.
5. **Candidate (NOT proven)**: a second direct caller of `FUN_00adfc70` at `0x6a1dc6`
   (`$E/private/dis_680000.txt` line 33116), inside the aim-driver code range (`FUN_006a1050` init,
   `R7AimInputDriver` / `R7MonocularAimInputDriver`; vtable `0x1636380`; add-angle candidates
   `FUN_006a28d0/2b70/2e10` add a float to `this+0x448/+0x44c/+0x450`). ARCHITECTURE §6 already
   listed it as unmeasured. Open contradiction: if the ADS camera were another `FUN_00adfc70`
   instance reaching `0xae11e7`, the gdb log would have shown a second ctl; it did not. So either the
   aim path returns early / takes a branch with no integrator call, or ADS uses a different integrator.

Rejected hypotheses so far: separate yaw integrator call sites (`0xae0eec`/`0xae21fb` never hit);
accumulator disarmed in ADS (arming in `gpu/shim/window.cpp:UpdateNativeMouse` is ADS-independent);
injection not delivered (consumed files `inject.txt.consumed-2` exist, normal phase applied).

## 4. Active diagnostic process at hand-off

Run `$E/measure/adscallers1-20261212T073243Z` (legacy mode `off`, gdb `nm_gdb_sites.py`, hw
breakpoints `0xae8f30` (normal caller), `0x6a1dc6` (candidate), `0xadfc70` (entry), `0xae11e7`).
Phases: 1-normal (stick), 2-ads (L2), 3-adsstick (L2 + rx=230), 4-after, 5-end. Started 07:32:43 UTC
under headless gamescope; PIDs at hand-off: gdb 435908, runtime 436047 (it quits itself, timeout 900 s).
Collect safely (it exits on its own; do NOT kill other runtimes):

    grep -E "PHASE|exited" ~/Projects/order1886-native-mouse-evidence/measure/adscallers1-*/gdb/sites.log

Interpretation: hits on `0x6a1dc6` that start only in phases 2–3 → aim driver calls the controller
during ADS (then trace its `rdi` ctl and why it does not reach `0xae11e7`); zero hits → ADS camera is
elsewhere (next: watch which floats change while rx is held in ADS, `nm_gdb_snapdiff.py`/
`nm_gdb_camwrite*.py`, or break on `FUN_006a28d0/2b70/2e10`).
Owner's visible game (PID 419176) had already ended by hand-off.

## 5. How to run experiments

Runner (new dir per run, never reused): `$E/measure/run_script_v2.sh <label> <trace|1|off> <runtime-dir> "<ops>" [fps]`
- ops from `$E/scripts/drive_nm.py` (`wait`, `tap cross|down|right`, `gshot NAME`, `copy SRC DST`,
  `touch PATH`, `quit`); `$O` = run dir, `$W` = run-work dir; pad file `$W/pad.txt`
  (tokens like `l2`, `rx=230`; empty file releases); mouse injection file `$O/inject.txt`.
- Extra env: `export EXTRA='--env ORDER1886_NM_GDB=$O/gdb --env ORDER1886_NM_GDB_SCRIPT=<script> ...'`
  (must be exported; gdb only runs with the diag wrapper of `$E/nm4-runtime-70e57cb`).
- Outputs: `trace.bin` (32-byte records `<d f f f f I I>`: t, step_in, added, committed yaw `ctl+0xd0`,
  pitch `ctl+0xcc`, flags bit0 applied, bit1 gate allowed, bit2 seen (trace mode)), `run/native.log`,
  `run-work/shots/*.png`, `gdb/*.log`.
Example (ADS census, as run):

    M=~/Projects/order1886-native-mouse-evidence/measure; RT=~/Projects/order1886-native-mouse-evidence/nm4-runtime-70e57cb
    export EXTRA='--env ORDER1886_NM_GDB=$O/gdb --env ORDER1886_NM_GDB_SCRIPT=nm_gdb_sites.py --env ORDER1886_NM_SITES=0xae11e7,0xae0eec,0xae1b48,0xae21fb'
    $M/run_script_v2.sh adssitesN 1 $RT "$(cat $M/nav_takecover.txt)"' touch $O/gdb/phase/1-normal copy '"$M"'/inject_right1200.txt $O/inject.txt wait 4 copy '"$M"'/pad_l2.txt $W/pad.txt wait 2 touch $O/gdb/phase/2-ads copy '"$M"'/inject_right1200.txt $O/inject.txt wait 4 touch $O/gdb/phase/3-adsend copy '"$M"'/pad_none.txt $W/pad.txt wait 3 quit'

Build (Ubuntu 24.04 root): `$E/scripts/enter-nm.sh`, then `CC=clang CXX=clang++ bash build.sh --test`
(identity step fails in the chroot; write identity on host). Unit tests: `tests/test_runtime_camera.c`.

## 6. Next steps (in order)

1. Collect `adscallers1` (section 4).
2. Identify the authoritative ADS camera state and its integration point (where stick input becomes
   ADS yaw/pitch; relation to crosshair, weapon direction, recoil, projectile).
3. Only after that is proven: extend the verified site table / hook to the ADS integration point
   (same stub + SHA gate + consume-once), add `ads_sensitivity` multiplier in the shared core
   (`gpu/shim/ps4_native_mouse.h` Settings), keep the normal path and gate unchanged.
   No joystick emulation in ADS presented as native; a temporary legacy ADS fallback must be
   documented as such.
4. Regression set (task brief): ADS h/v, before/after, repeated transitions, small/fast, crosshair
   correspondence, recoil, cover aim, pad/mouse switching, cinematics/QTEs, F1/hotkeys, focus,
   checkpoint reload, shutdown. New owner kit, then owner physical gate.
5. NM-5 (pause-menu pointer): architectural discovery only (Iggy/Flash UI, `-dbgmenumouse`, engine
   mouse device `0x90df80`, `sceMouseRead` stub `src/runtime_services.c`); no implementation.
