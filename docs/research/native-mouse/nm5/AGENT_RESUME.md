# NM-5 agent resume

Resume point: **NM-5D validation gate OPEN — 13/15 PASS, 0 FAIL; Tesla scoped-rifle tutorial
(items: normal + magnified) pending owner completion.** When results arrive: re-seal kit logs into
a new `evidence\nm5d\` dir, update `OWNER-VALIDATION-RESULTS.md`, final integrity pass
(stable package still `d49b2a86…`, saves consistent), then bundle **NM-CP-004**. Do not rebuild or
alter `fd37a00dd3` while the gate is open; any FAIL is documented before another correction.
Key artifacts: kit `C:\Games\order1886-nm5c-experimental`; interim seal
`evidence\nm5d\owner-interim-20261220T0407Z\`; session narrative in `evidence\nm5b\current-session.txt`.

## Identities
- Repo worktree `C:\Projects\order1886-nm5` · branch `research/nm5-specialized-input` ·
  HEAD = this docs commit (parent `e5b64a4280f06ff010081f9c14a2d037028fc5c6`, the verified
  integrated AMM+SMOOTH v0.2.80 release line). Working tree: clean at the gate.
- Evidence root (outside Git): `C:\Projects\order1886-nm5-evidence\`
  (`initial-identity.txt`, `baseline-history.txt`, NM-CP-001 bundle/manifest under
  `checkpoints/`).
- Recovery bundle: `C:\Projects\order1886-nm5-evidence\checkpoints\NM-CP-001\…` — verify per
  CHECKPOINTS.md commands before trusting any restore.

## Read first, in order
1. `HANDOFF.md`, `NM5_ARCHITECTURE_AUDIT.md`, `NM5_HYPOTHESIS_REGISTER.md`,
   `NM5_CAMERA_CONTEXT_MATRIX.md`, `NM5_REPRODUCTION_PLAN.md` (this dir).
2. Historical (do not redo): `../ARCHITECTURE.md`, `../NM6_R3.md`, `../OMP_RESUME.md` (stale
   NO-GO note in HANDOFF), `../../releases/v0.2.77.md`, root `CLAUDE.md`/`AGENTS.md`.
3. Code entry points: `src/runtime_camera.c` (gates 389-555, hook 596-709, look hook 713-721),
   `src/runtime_pad.c:334-359`, `gpu/shim/window.cpp:127-213`, `gpu/shim/ps4_native_mouse.h`,
   `scripts/order1886_mouse_controls.{def,py}`, `tests/test_runtime_camera.c`,
   `tests/test_pad.c:206-235`.

## Exact resume commands
```bash
git -C C:/Projects/order1886-nm5 rev-parse HEAD
git -C C:/Projects/order1886-nm5 status --short
bash tests/run_input_regressions.sh   # from the worktree root (MSYS2 clang64 env; Windows)
python -m unittest discover -s tests  # Windows Python, not MSYS2 (CLAUDE.md:49-50)
```

## Next actions if supervisor approves NM-5B
Phase 0 owner questions (REPRODUCTION_PLAN §Phase 0) → staged kit build/manifest → owner-assisted
traces R01 then R02 → session analyses → hypothesis update → stop at the root-cause gate (register
§Root-cause gate). Never overlap the running v0.2.80 qualification or CLARITY campaigns; one game
session at a time; isolated saves/caches only; seal every run incl. failures.

## Discipline reminders
Evidence before conclusions (RTK bypass for diagnostics); no speculative production patches;
no pushes; commit or message docs at each milestone; recovery checkpoint every 10-15 min of
active runtime work and around every build/session.
