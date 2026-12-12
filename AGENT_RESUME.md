# AGENT_RESUME — Native PC mouse research (Issue #109, v0.2.76.0)

Read this first when resuming. Phase status: `PHASE2_STATUS.md`; details: `docs/research/native-mouse/`.

- Branch `research/native-pc-mouse`, worktree `~/Projects/order1886-native-mouse`, based on
  `v0.2.76` = `7732115`. Never merge/push/tag/PR; never touch main, release, PKG-2, Renderer 2.0,
  PlayGo #40, runtime-stability or multiplayer worktrees.
- Evidence (outside Git): `~/Projects/order1886-native-mouse-evidence`
  - `checkpoints/CP-*.md` — timestamped recovery checkpoints (newest = current state)
  - `scripts/` — boot_imports.py, vtable_relocs.py, dump_image.py, nm_gdb_sampler.py,
    nm_analyze_samples.py, nm1_host_transfer.cpp, drive_nm.py
  - `ghidra/` — COPY of the existing Ghidra project (`nm.gpr`), headless scripts, decompiles
  - `private/` (mode 700) — guest image dump and disassembly: never commit, never distribute
  - `diag-runtime/bin` — release bin copy; wrapper execs gdb when `ORDER1886_NM_GDB` is passed
    with `--env`; ELF/libps4gpu byte-identical to the release
  - `runs/` — headless runs (`<name>`, `<name>-work`, `<name>-gdb`, `<name>-state`)
- Headless run command: see `docs/research/native-mouse/EXPERIMENTS.md` (gamescope
  `--backend headless`, never the owner's desktop).
- Gate: stop after NM-2 with the architecture report; NM-4 needs owner approval.

## State at CP-008 (2026-12-11)

- NM-0…NM-2 complete; the architecture gate has been reached. Report: ARCHITECTURE §4–6.
- Camera controller `FUN_00adfc70(ctl, settings, input)`, called at `0xae8f30` from `FUN_00ae8eb0`;
  yaw accumulator `ctl+0x120/+0x124` → `+0xd0`; pitch `ctl+0x130/+0x134` → `+0xcc`. Causal proof:
  E-D14b/c (`scripts/nm_gdb_camwrite2.py`, `nm_gdb_camwrite3.py`).
- Do not start NM-4 without owner approval.
