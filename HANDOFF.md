# Handoff

## Permanent invariant: the F1 in-game menu

The F1 menu (`gpu/shim/ps4_overlay.cpp`, launcher switch `in_game_menu` /
`ORDER1886_SETTINGS_MENU`) is a protected feature. It was broken once by unrelated work and had
to be restored. No change may remove it, disable its activation (F1, Insert, R3+L2), drop any of
its settings, break its keyboard/controller routing or its persistence (`runtime-menu.ini`,
launcher import), or leave it out of a Windows or Linux package. A change that touches the
overlay, input routing, settings files or packaging must check: F1 opens and closes, repeatedly,
in gameplay; live settings apply; settings survive a restart, including closing with the menu
open; gameplay input resumes after closing.

## Issue #91: policy-A production preparation (`release/v0.2.68`)

**Local only; do not publish until authorized.** Based on the latest published stable checked,
v0.2.67 (`0324783`, release bookkeeping `1c553d3`). Integration `4c02a43`, product version/build
source `dc07172`, release gates `2f4b9d7`. SRT-fallback replay retains its public opt-in default:
unset / `=0` refuses fallback stages; `ORDER1886_REPLAY_SRT_FALLBACK=1` enables the optimization.
Breadcrumbs remain off by default. No ad-hoc traces, GPU idle waits or new global serialization.

Both draw-pipe handoff directions publish their local Ps4Copy batch before transferring
ownership (`Commit` before `published`, `Run` before `consumed`). The mirror case is reachable:
non-pipelined commands bind/copy on stage A, followed by a packet that can submit on stage B.
The original diagnostic's lack of overlap was not a guarantee. Development correction/review:
`2e2af5a`, `539650c`; mirror test fails 50/50 on the old header, both directions pass 200/200
after correction. Original regression evidence and all policy-B history remain intact.

Exact clean policy-A binary: source `dc071722ee99313c70c495194ae01c9a13b8417c`,
runtime SHA256 `66928af6…`, libps4gpu SHA256 `88f605d2…`; local GCC 16, LTO on, PGO off,
RX 9070 XT / RADV 26.3.1. Bounded Prologue: 10 default-off + 5 explicit-on + 2 explicit-off,
all exit 0, no device loss. Evidence: 2 runs each; default-off 338 translations, 325/631
pipelines, 425.8-426.5 ms maximum and 5 >100 ms frames; on 0 translations, 631/631,
32.3-34.3 ms maximum and 0 >100 ms frames. This is not Windows/RDNA2/NVIDIA/campaign-wide proof.
Arson gameplay with FSR 4 off and actually running also exits 0 without observed corruption.
F1 on this binary: complete Graphics/Mods, opening/closing, overlay/F9, input capture and
restoration; changing FPS counter to Off then exiting with F1 still open saved `show_fps=0`.
Developer-assisted launcher import persisted it and generated the same next-launch setting.
The direct restart reused the actual saved config and showed FPS counter Off in F1, exit 0.

Tests: ten relevant native targets pass; 73 relevant Python tests, four packaging tests and 12
focused updater tests pass. Windows updater tests cross-compile only. GCC 16 selective-readbacks
and the same seven Python baseline failures remain; no unrelated header/test was changed.
Stable metadata/notes are prepared, but matching Windows/Linux release archives, package smoke,
installed-updater staging, checksums and the genuine two-platform receipt are still required.
No PR, candidate, preview, tag or release was created. #77 is not released in the baseline and
was not merged; experimental co-op was not touched.

Policy B stays on `fix/issue-91-rendering-performance`, replay default-on, with raw measurements
preserved; `fix/issue-91-host-copy-only` retains its original recovery commits. Keep issue #91
open for persistent Triangle, exit 3, RX6600/Adrenalin performance, NVIDIA replay and campaign
stutter. Native Windows procedure: `docs/verification/ISSUE91_TARGET_HARDWARE.md`.
Report: `docs/verification/2026-12-02-issue91-rendering-performance.md`.
Raw evidence/provenance/scripts: `~/Projects/order1886-issue91-evidence/policy-a/`,
`series-policy-a.sh`, `f1-policy-a.sh`; reporter draft retained.

## Issue #76: overlay storage (released in stable v0.2.67)

Status: published 2 December 2026 as the stable, Latest release `v0.2.67` (tag on `0324783`,
branch `release/v0.2.67`; code = rc4 `fdbaa42`), on the owner's authorization. Overlays
(`user/order1886/mod-overlays-v2`) hold only replaced files; unchanged folders are folder links
(junctions on Windows), files beside a replacement are hard/symbolic links, copies only as a
checked fallback; identical configurations reuse the overlay. v0.2.66 mirrors are removed only
when every file is a hard link to, or a byte-identical copy of, the current game file or selected
mod. Verified: Linux (real game with mods and prompts, in-place update) and native Windows file
system + updater on a CI runner (branch-only `ci/issue-76-windows-validation`). Installed
launchers find and stage v0.2.67 on both channels. Not verified: the game on Windows, F1 by hand,
the RecompLauncher app. Evidence: `docs/verification/ISSUE_76_OVERLAY_STORAGE.md`.

## Issue #85: optional RecompLauncher support (released in stable v0.2.66)

Status: published 2 December 2026 as the stable, Latest release `v0.2.66` (tag on `4e53af8`,
branch `release/v0.2.66`; code identical to the pre-release `v0.2.66-go-preview.1` on `fcf014d`;
feature commits `66086c1`..`3dba218`). Published on the owner's authorization with the manual
gates open and listed in the release notes. `recomplauncher.json` (repo root) starts the existing
direct play (`Play The Order 1886 --game-dir={input:game}`), maps 19 existing `settings.json` keys,
and names saves/logs under `user/order1886`. The in-app updater is off under `RECOMPLAUNCHER=1`.
Direct play adopts F1 changes into `settings.json` when the game ends. The profile ships in the
Linux tarball and the versioned Windows zip only, never in `order1886-go-windows.zip` (released
updaters refuse unknown top-level files). The installed-launcher updater code finds and stages
v0.2.66 on both channels (Wine run). Still PENDING: the F1 checklist by hand on this build, an
install through the RecompLauncher application (GUI only), the game and an in-app update from
v0.2.65 on native Windows. Test kit: `~/Projects/order1886-v0.2.66-validation/`. #85 stays open
until the RecompLauncher check. #76 (overlay storage) is not in this release; its worktree
`~/Projects/order1886-issue76` (`fix/issue-76-overlay-storage`) has no changes yet. Evidence:
`docs/verification/2026-12-02-issue85-recomplauncher.md`,
`docs/verification/2026-12-02-v0.2.66-go-preview.1-release.md`,
`docs/verification/2026-12-02-v0.2.66-release.md`.

## Issue #83: crash after 9 minutes, exit 3 (branch `fix/issue-83-crash`)

Status: allocator identified, crash not reproduced, no fix. The main thread faults writing to null
at guest 0x95e2fa: the game's "Physics Heap" (Elephant memory manager, 350 MB committed at boot,
identified by reading the live process) returned null while a physics pair map grew its
0x1D0-byte record array. The runtime is not on that path, and the resolution recipe does not
touch that heap. The reporter's hospital lycan (IV "Left Behind") and bridge (VIII) were played
at their settings with FSR 1 and with DLSS: no fault; the maps peaked under 8% of capacity.
Change: the Windows fault report now prints r8..r15 and 32 stack words, so the next crash log
shows the requested size (exhaustion vs corruption). F1 checked: open/close, live settings,
persistence across a restart including closing with the menu open.
The analysed log is the bridge crash (the reporter confirmed). Next: a crash log from a build
with this report. The airship flicker
is a separate defect, not investigated. Evidence: `docs/verification/ISSUE_83_CRASH.md`.

## Issue #79: shader recompilation every session (branch `fix/issue-79-cache-replay`)

Status: diagnostics and an opt-in fix implemented, build- and runtime-verified on NVIDIA
(RTX 5050 Laptop, Windows 11). Pending: the newspaper prompt and the
reporter's AMD RX 6600.

- Root cause: the cache is saved correctly, but `LoadShaderMeta` refuses stages whose SRT
  flattening failed (`srt_offset_fallback`, v0.2.26). 45-65% of real stores never replay, so
  those shaders are translated and their pipelines built again in every session.
- Every refusal now has a counted reason in `Pipeline warm-up refusals: …`.
- `ORDER1886_REPLAY_SRT_FALLBACK=1` (passed through by the launcher) replays them. Measured on
  one executable and one cache: translations 299 -> 16, frames >100 ms 7 -> 3, max 469 -> 208 ms.
- Prompt glyphs with replay on: the Prologue QTE prompt and the Turning Point tutorial panel
  render correctly with the whole store replayed (0 translations); replayed SRT-fallback shaders
  draw on screen in that scene. Not proven that the glyph's own shader is a fallback variant, and
  the newspaper prompt (5379433) was not reached.
- Default still off. Making it default-on is the owner's call on this evidence; a newspaper
  prompt check and the reporter's RX 6600 logs would close the remaining gaps.
- Cutscene A/V drift was not reproduced at subtitle granularity at 30 FPS; no timing change.

Evidence: `docs/verification/2026-11-30-issue79-cache-replay.md`.
