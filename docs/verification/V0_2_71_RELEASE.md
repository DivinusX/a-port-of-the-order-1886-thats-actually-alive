# v0.2.71 — Runtime Stability & Diagnostics Update

## Production integration

Owner authorized stable/latest publication. Baseline is the verified public v0.2.70 tag,
peeled source `69bc506684d8ac8464ffc9d9ba31ca761fd6b769`, not divergent main.
Dedicated branch/worktree: `release/v0.2.71`, `~/Projects/order1886-release-v0.2.71`.
Clean integration merge `07b506234ff2c35ae86bf953b53f0110d55c7b8b` preserves accepted
Issue #40 checkpoint `257f9b6e6848b69f6a1720328e435aabae439804` and its original branch.
No AGENTS.md is tracked in this production tree; HANDOFF.md and release runbook read.

Included: TH_PRIO ordering correction, pointer-safe MsgDialog diagnostic caption,
exact empty-error output aggregation, bounded opt-in file/callsite evidence and regression
coverage. Issue #40 is not resolved: affected reporter checkpoint/failing operation unknown.
Accepted native/runtime/F1 evidence remains in ISSUE_40_INFINITE_CHAPTER_LOADING.md;
no repeated shadow, Vulkan or shader investigation was conducted.

Issue #77 (`0f762ec`) is excluded. Its verification record still has an unfinished gameplay
section, no actual separate update directory on this machine and no native Windows package
validation. Issue #77, Policy B (`04e7347`), recovery and multiplayer (`e05eead`) histories
and developer files remain untouched. No public RC, preview or PR.

## Integration-specific corrections

- Windows script-data staging explicitly includes the new order1886_guest_log module;
  otherwise the frozen backend would fail at import before gameplay.
- ORDER1886_DIAG_SAVE joins the explicit diagnostic allowlist so the actual packaged
  worker can forward reporter opt-in, without admitting arbitrary inherited runtime knobs.
  A real-child process regression verifies off/unset/on and filtering.
- Official Windows/Linux CI runs focused Issue #40, logging, precompile, worker, content,
  save-restore, receipt and RecompLauncher regressions before publication.
- Native Windows updater publication gate downloads and checksum-verifies v0.2.70,
  runs its real packaged helper against the candidate, verifies applied player bytes and
  rollback, and runs the existing mandatory native updater contracts. Legacy archive
  stays without recomplauncher.json; versioned archives retain it.

## Release gates

Official tag workflow builds both platforms, runs package smokes, finalizes Linux FSR4
content, generates genuine source-matched release-verification.json and SHA256 sidecars,
creates a draft, downloads and verifies all uploaded asset bytes, then publishes stable/latest.
No native Windows gameplay or NVIDIA gameplay validation is claimed. Enhanced replay
remains experimental/off by default. Full F1, shadows, host-copy handoffs, cache compatibility,
Shader Precompilation, content validation, RecompLauncher and player state remain protected.
Raw CI/package evidence: `~/Projects/order1886-release-v0.2.71-evidence/`.

README/CHANGES updates are prepared on the independent public-documentation lineage and
will land only after the release is available, without merging that lineage into production.
Reporter instructions are included in docs/releases/v0.2.71.md: use copied state, explicit
bounded diagnostic opt-in, normal close after a confirmed stall, and small useful excerpts.
Publication results and comment URLs are recorded below once the gates complete.

## Focused local integration proof

91 selected Python tests: zero failures/errors, one existing environment skip.
Includes four Issue #40 tests (production C fixtures and real-child opt-in propagation),
12 log-stream tests, packaging coverage, precompile (16), worker (21), worker protocol (8),
content validation (20, one skip), save restore, receipts and RecompLauncher.
Version JSON and all three release workflow YAML files parse successfully.
Native Windows fixture commands link the same compat_win.c/onecore/bcrypt dependencies
as production. MinGW builds and Wine runs passed for event flags, actual-NID MsgDialog
diagnostics off/on, output/error preservation and save creation/read-only reload.
These are not native Windows gameplay claims; CI performs actual native Windows checks.

The accepted Issue #40 runtime executable/F1 evidence is reused, not reinvestigated:
the merge changes none of that verified C code. Production-specific changes are Python
diagnostic propagation, Windows module staging, test linkage, CI gates, version and docs.

## First official CI attempt (publication correctly blocked)

Run [47270944678](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/47270944678),
source `cf3e2676d2e7f8ec09bec607e34247c0442f087a`: Linux packaging passed;
Windows built its package and passed the native C fixtures, but the new diagnostic
environment fixture received no child JSON. The publication job was skipped and
no GitHub v0.2.71 release was created.

The environment fixture also uses `sys._base_executable`, matching the existing
Windows direct-child lifecycle fixtures. That alignment alone does not establish
the first failure's cause. It still requires actual child output and checks every
propagated/filtered value; missing output includes the captured log in the assertion.
All official gates must pass on the corrected source; no gate is waived.

The failed, unpublished tag object is retained locally under
`recovery/v0.2.71-ci-attempt-1`; any correction of the release tag is restricted to
that exact old remote object with a push lease, after checking no release exists.

## Confirmed final-output drain race

Run 47273131260 (`a2d14046f3`) was cancelled before publication after finding a
production race: a nonblocking read may see no data while the child is alive;
the child then writes/exits before the second poll. The previous loop broke
without checking the now-readable pipe. The worker now makes an additional
post-exit observation before accepting an empty pipe. It adds no reader thread,
arbitrary delay, guest change or wait for inherited-pipe EOF.

A loopback socket coordinates a real child: it cannot emit its final error and
exit 23 until the first empty-read observation is deliberately held/released.
The test then requires the final error in the actual worker log. The negative
control uses the original production function, not an independent mirror.
Local proof after the correction: 22 focused tests pass (13 log-stream/process,
one environment fixture, five direct backend consumers and three probe tests).
The same controlled race fails against the original `a2d14046f3` function because
the final error is absent; it passes with the corrected production function.
Private logs: `exit-race-negative-control.log`, `exit-race-corrected.log`,
`exit-race-callers.log`. Native CI must repeat the focused gates before publication.
The cancelled attempt's tag is preserved locally as `recovery/v0.2.71-ci-attempt-2`.

The first CI Linux candidate (`cf3e2676d2`) also passed an actual Go direct-play
entry/frozen-worker/runtime smoke using copied state: F1 Graphics and Mods,
close/input restoration, F9, exit with F1 open, restart and persisted FPS On.
Both exits were zero; copied checkpoint hashes remained unchanged. Screenshots
and identities are private in `order1886-release-v0.2.71-evidence/packaged-*`.
This candidate smoke is not yet evidence for the final uploaded package.

## Windows fixture cleanup gate

[47273962123](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/47273962123)
(`620acb6649`) passed Linux packaging, Windows native C checks, diagnostic
environment propagation and the new final-output regression. Publication was
still correctly blocked: the inherited-pipe test's assertions passed, but its
descendant retained the temporary working directory during cleanup (WinError 32).

That fixture now launches its pipe-holding descendant outside the temporary
directory and uses a socket release/EOF handshake instead of file polling.
All original tail, exit-code and nonblocking-lifetime assertions remain.
No production behavior is changed by this fixture-only correction.
Linux: 13/13 guest-log tests. Windows Python 3.13.5 (supplemental, under Wine):
88/88 focused tests, including this fixture. Native Windows repeats it in CI.

## Published: official CI run 47276848253

[47276848253](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/47276848253)
(`47270cab44`) succeeded on all three jobs: `linux / package`, `windows / build`
(native runtime and CPU checks, MSVC DLSS bridge, Go package smoke, all ten
focused regression suites, and the v0.2.70 packaged-helper plus native updater
contract gate) and `publish`. v0.2.71 is stable, not a draft and not a
pre-release, with the seven expected assets.

`release-verification.json` was re-downloaded and re-checked against the
uploaded bytes: both archive digests and sizes match the shipped files and the
`.sha256` assets, `source_revision` is `47270cab44fa6d408ec1c6b702e2009f4d4263db`
in the receipt, the Windows runtime build and the Linux package manifest,
`source_dirty` is false, `update_abi` is `order1886-update-2` (the value
`launcher-go/internal/updates/transaction.go` requires), and
`linux.workflow_run` is this run. The versioned Windows zip carries
`recomplauncher.json`; the updater archive does not.
Private: `final-upload/`, `final-run4.json`.

## Final uploaded package: copied-state direct play

The uploaded Linux tarball was extracted and driven exactly as a user's
installation, on copied state only, with `ORDER1886_DIAG_SAVE=1` and
`ORDER1886_REPLAY_SRT_FALLBACK=0` in the environment of `Play The Order 1886`:

| Session | Exit | `build.source_revision` | Runtime SHA-256 | Result |
| --- | ---: | --- | --- | --- |
| first | 0 | `47270cab44` | `7d368b75…57c2` | Chapter loaded, F1 Graphics and Mods surfaces, pause, F9 FPS overlay on, exit with F1 open |
| restart | 0 | `47270cab44` | `7d368b75…57c2` | FPS On persisted (`show_fps: true` in `settings.json` and in the launched command line) |

`last-run.json` records `ORDER1886_DIAG_SAVE=1` in `runtime_environment` for
both sessions, so the opt-in reaches the runtime through the packaged worker.
The seeded checkpoint hashes were byte-identical before and after
(`checkpoint_preserved: true`); the original savedata was never opened.
Private evidence: `final-first/*.png`, `final-restart/persisted-fps.png`,
`final-smoke-result.json`, `final-package-smoke.log`.
This is Linux/RX 9070 XT evidence for the uploaded package; it is not Windows
gameplay or NVIDIA target-hardware evidence.

## Release-notes command correction

The staged notes told users to run
`./bin/order1886-worker/order1886-worker --run-backend --game-dir … --frame-rate …`.
The shipped worker is a JSON-lines adapter that accepts only `--state-dir` and
`--installation-root` (verified with `--help` on the uploaded package), so that
command could not work. The instructions now use the verified direct-play entry
`./Play The Order 1886 --state-dir <copied state>` (and its `.exe` equivalent),
with settings taken from the copied state. The tag stays on `47270cab44`:
package bytes are unchanged, so the correction lands on `release/v0.2.71` and
in the release body text only.
