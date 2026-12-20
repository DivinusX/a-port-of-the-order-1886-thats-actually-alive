# NM-5 handoff (as of NM-CP-001)

**Project:** Native Mouse — specialized camera & input compatibility (Issue #109 follow-on).
**Supervisor:** ChatGPT. **Owner:** gameplay observations, manual reproduction, final authorization.
**Mode discipline:** Superpowers systematic-debugging (root cause before fixes) + Ponytail
smallest-change scope control + RTK evidence policy (raw output for diagnostics; this file set
records no RTK-condensed evidence). Verification-before-completion: every "confirmed" claim below
names its source lines in baseline `e5b64a42`.

## State
- NM-5A **static audit complete**: see `NM5_ARCHITECTURE_AUDIT.md`,
  `NM5_CAMERA_CONTEXT_MATRIX.md`, `NM5_HYPOTHESIS_REGISTER.md`, proposed
  `NM5_REPRODUCTION_PLAN.md`.
- **No game was launched, no runtime change, no production code touched, nothing pushed.**
- Central static finding: while the verified player-camera call sites keep firing with a profile no
  gate admits, mouse motion is taken-and-discarded and the pad fallback is suppressed — a coherent
  mechanism for both reports, **still a hypothesis until traced** (audit §2).
- R01 (Tesla Essex M84 scope) and R02 (TS-28 Monocular) investigated independently: no shared-cause
  evidence yet; discriminating observables listed in the matrix.

## Workspace / identity
- Worktree `C:\Projects\order1886-nm5`, branch `research/nm5-specialized-input`,
  created at `e5b64a4280f06ff010081f9c14a2d037028fc5c6` (release/v0.2.80 line: AMM `27b10c15`
  and SMOOTH `1a0bc79d` ancestors verified; GitHub latest stable remains **v0.2.79** — v0.2.80
  not tagged at audit time; re-verify and reconcile before production integration).
- Remote `github` = DivinusX/a-port-of-the-order-1886-thats-actually-alive; `origin` points at the
  AMM transfer bundle (pre-existing; do not push to it).
- Raw evidence: `C:\Projects\order1886-nm5-evidence\` (outside Git).

## Non-negotiable protections (brief §9; project CLAUDE.md)
Existing Native Mouse 1:1 feel; ADS sensitivity + Aim Assist (Off/Auto/On, device ownership);
Legacy mouse and physical controller; F1 menu all tabs + Insert/R3+L2 + persistence; F9 overlay and
F7/F8/F10; launcher↔runtime settings sync (runtime.ini single authority); camera behavior;
audio/subtitles/cinematics/QTEs; saves/checkpoints; PROJECT AMM staging retention; PROJECT SMOOTH
replay/glyphs; DLSS/FSR/Vulkan paths; experimental multiplayer isolation (never enabled here).
Technical direct-runtime launches are **not** F1-through-launcher proof. Never write the player's
own `user/order1886`; copies only. Do not disturb `order1886-v0280-rel`, `amm-*`,
`order1886-clarity` worktrees or their campaigns.

## Next authorized action
**None beyond documentation.** NM-5B (runtime diagnosis, incl. Phase-0 owner questions) requires
explicit supervisor authorization; NM-5C a separate one. Do not expand similar-context work
(§4 of the audit) without supervisor decision. No push/merge/tag/PR ever without owner
authorization.

## Known limitations
- Original Linux raw evidence `$E` (~/Projects/order1886-native-mouse-evidence) not present on
  this host; historical conclusions rely on the committed analyses.
- `OMP_RESUME.md` (NM-6 era) is stale where it says v0.2.77 STRICT NO-GO — superseded by the
  published v0.2.77/v0.2.78/v0.2.79 line; do not re-reopen that gate from it.
- Trace instrument cannot yet see the scope third weight b[2] (planned diagnostic-only extension).
- No C/C++ LSP on this host; symbol tracing was textual with targeted reads (line refs recorded).
