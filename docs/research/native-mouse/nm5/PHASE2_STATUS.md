# NM-5 phase status

| Phase | Status | Gate |
|---|---|---|
| NM-5A static architecture audit | **done (NM-CP-001)** — full input lifecycle, context matrix, hypothesis register, reproduction plan drafted | delivered to supervisor |
| NM-5B focused runtime diagnosis | NOT STARTED — awaiting supervisor authorization | after root-cause evidence per scenario |
| NM-5C targeted correction | NOT STARTED — needs separate authorization; preference order per brief §7 (native support > local adapter > owner-approved Legacy fallback; never silent stick emulation) | RED/GREEN TDD + mutants in `tests/run_input_regressions.sh` before any kit |
| NM-5D regression qualification | NOT STARTED — Windows first, Linux after | full matrix below, owner-verified |

## NM-5D required checks (record results honestly, intervals not points)
Per scenario + regression (brief §8/§9): Tesla rifle tutorial completion; scope movement and
magnification; monocular horizontal/vertical; normal third-person camera 1:1 feel; conventional ADS
(covered/open/carbine profiles); mouse sensitivity; ADS sensitivity (settled + blend lerp); Aim
Assist Off/Auto/On incl. device ownership; Native↔Legacy live switch and restart semantics;
controller switching/drift; menu navigation (hover/click/scroll/right-click); F1 all tabs,
persistence and launcher sync (through the **launcher**, not direct runtime); QTE + cinematic
transitions; save/checkpoint progression; Alt-Tab capture restore; normal shutdown. AMM/SMOOTH
spot checks only if a change could touch them (expected: none — input-only scope).

## Phase log
- 2026-12-20 02:34-03:05Z — environment verified (OMP 19.4.11; Superpowers 7.1.0 and Ponytail 5.4.0
  skills read; RTK 1.4.0 CLI+extension confirmed; recovery/evidence skills read from
  `C:\Projects\antigravity-onboarding\.agents\skills` — accessible but not auto-discovered in
  OMP). Baseline/ancestry verified; worktree + evidence dir created (`NM-CP-000`).
- Two read-only subagents failed on provider usage limits; the audit was completed inline
  (no results consumed from them).
- 2026-12-20 — audit documents written; branch docs commit + `NM-CP-001` bundle sealed
  (see CHECKPOINTS.md).
