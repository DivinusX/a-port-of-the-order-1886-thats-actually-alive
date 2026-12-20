# NM-5 handoff (as of NM-CP-001)

**Project:** Native Mouse — specialized camera & input compatibility (Issue #109 follow-on).
**Supervisor:** ChatGPT. **Owner:** gameplay observations, manual reproduction, final authorization.
**Mode discipline:** Superpowers systematic-debugging (root cause before fixes) + Ponytail
smallest-change scope control + RTK evidence policy (raw output for diagnostics; this file set
records no RTK-condensed evidence). Verification-before-completion: every "confirmed" claim below
names its source lines in baseline `e5b64a42`.

## State
- NM-5A static audit **done**; NM-5B runtime diagnosis **done** (supervisor-approved, single
  session): `NM5_RUNTIME_DIAGNOSIS.md` — **H1 confirmed for BOTH scenarios**: in the scoped-rifle
  tutorial and the TS-28 monocular the player camera keeps calling the verified integrators with
  **all response weights zero** (`input+0x314` 0x00/0x10, a0=0), so every gate rejects, the
  accumulator is taken-and-discarded per frame, and the pad fallback stays suppressed — while the
  dedicated views are demonstrably **right-stick steered** (arrow steps and 1.37 rad committed yaw
  inside the rejected windows). Shared mechanism, distinct signatures.
- **No production code touched; nothing pushed; the game was launched once (plus one recorded
  invalid faulted launch) through the verified v0.2.80 package with existing tracing only.**
- Rejected: H3 as primary (hooks fire throughout), H4, H7, H8; H5 unnecessary for the reports;
  H6 not observed at scope exit. Residual: b[2] never recorded (immaterial to the gates).
- NM-5C **implemented** (`fd37a00dd3`, authorized direct implementation without census):
  `guest_scripted_muted_camera()` (weights 0, a0=0, profile {0x00,0x10}) asserts the existing
  `camera_mouse_to_stick()` hand-off with 0.1 s expiry + CP-111; owner explicitly accepted
  context-specific mouse→stick for these views; normal gameplay keeps true Native. RED-first tests
  + 4 mutants; suite exit 0 (62/62 killed); `build.sh --test` exit 0 (74 native checks).
- Experimental Windows kit staged: `C:\Games\order1886-nm5c-experimental\The Order 1886\`
  (stable package copy + rebuilt runtime `a410d834…`; launcher/F1/worker untouched; copied saves;
  no updater, no publish). Owner validation per `OWNER-VALIDATION-CHECKLIST.md` (15 items,
  Windows-first). Cinematic/QTE same-signature risk flagged (items 7-9).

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

## Next authorized action (v0.2.81 hotfix release)
Owner + supervisor authorized publication (2026-12-20T04:10Z): finalize NM-CP-004 (done), integrate
`fd37a00dd3` + tests + NM-5 docs onto `release/v0.2.81` from published v0.2.80 (`b14fedc3`), bump
version, docs (README/CHANGES/ROADMAP/release notes, Issue #121), full automated gates both
platforms via established CI, receipt + updater checks, tag + draft under the protected release
environment, owner approves publication in the GitHub UI (agents never approve), post-publish
verification, close #121. Linux physical validation stays waived; no new gameplay tests, campaigns
or unrelated fixes; CLARITY untouched.

## Known limitations
- Original Linux raw evidence `$E` (~/Projects/order1886-native-mouse-evidence) not present on
  this host; historical conclusions rely on the committed analyses.
- `OMP_RESUME.md` (NM-6 era) is stale where it says v0.2.77 STRICT NO-GO — superseded by the
  published v0.2.77/v0.2.78/v0.2.79 line; do not re-reopen that gate from it.
- Trace instrument cannot yet see the scope third weight b[2] (planned diagnostic-only extension).
- No C/C++ LSP on this host; symbol tracing was textual with targeted reads (line refs recorded).
