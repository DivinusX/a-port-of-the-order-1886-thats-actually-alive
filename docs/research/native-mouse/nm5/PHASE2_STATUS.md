# NM-5 phase status

| Phase | Status | Gate |
|---|---|---|
| NM-5A static architecture audit | **done (NM-CP-001)** — full input lifecycle, context matrix, hypothesis register, reproduction plan drafted | delivered to supervisor |
| NM-5B focused runtime diagnosis | **done** — one session, both scenarios captured; H1 confirmed for R01+R02 (`NM5_RUNTIME_DIAGNOSIS.md`); awaiting NM-CP-002 review | root cause evidenced; correction NOT implemented |
| NM-5C targeted correction | **implemented + automated-validated** — `guest_scripted_muted_camera()` hand-off (`fd37a00dd3`); experimental kit staged for owner validation | suite 62/62 mutants killed, build `--test` 74 checks; owner PASS gate pending |
| NM-5D regression qualification | **Windows: 15/15 PASS, 0 FAIL** (sealed NM-CP-004; Tesla items owner-verbal, see results classification). **Linux: WAIVED, not passed** (supervisor decision for hotfix) | v0.2.81 release procedure authorized |

## NM-5D required checks (record results honestly, intervals not points)
Per scenario + regression (brief §8/§9): Tesla rifle tutorial completion; scope movement and
magnification; monocular horizontal/vertical; normal third-person camera 1:1 feel; conventional ADS
(covered/open/carbine profiles); mouse sensitivity; ADS sensitivity (settled + blend lerp); Aim
Assist Off/Auto/On incl. device ownership; Native↔Legacy live switch and restart semantics;
controller switching/drift; menu navigation (hover/click/scroll/right-click); F1 all tabs,
persistence and launcher sync (through the **launcher**, not direct runtime); QTE + cinematic
transitions; save/checkpoint progression; Alt-Tab capture restore; normal shutdown. AMM/SMOOTH
spot checks only if a change could touch them (expected: none — input-only scope).

## NM-5B staging (2026-12-20T03:04Z, evidence `nm5b/stage-identity.txt`)
- Baseline reconciled: published **v0.2.80** tag `9f81c5b3` → commit `b14fedc35b0a43e30aea10b1d9f77670da164e8b`;
  diff vs audit base `e5b64a42` is one test file (`tests/test_mouse_settings.cpp`) — product identical,
  no rebasing of the research branch needed for diagnostics.
- Verified package (no rebuild): `C:\Projects\v0280-relq-owner\The Order 1886`, runtime
  `bin\order1886-runtime.exe` SHA-256 `d49b2a86…` == package-manifest `runtime_sha256`,
  sidecar `runtime-build.json` (ABI `order1886-native-1`, source `1a0bc79d`, clean).
- Game source: `C:\Users\jcipa\Downloads\Compressed\CUSA00785`.
- Isolated state: `C:\Games\order1886-nm5-diag\state\order1886` (211 MB copy incl. prepared image
  `6574cf5f…`, savedata copies, warm gpu cache seed). Originals never written.
- Campaign guard: no `order1886-runtime` / launcher / python processes at 03:02Z; single session rule.
- Run (one launch covers R01 then R02 via chapter select; native forced by launch option only):
  `python tools/order1886_graphics_probe.py --game-dir C:\Users\jcipa\Downloads\Compressed\CUSA00785
  --runtime "C:\Projects\v0280-relq-owner\The Order 1886\bin\order1886-runtime.exe"
  --state-dir C:\Games\order1886-nm5-diag\state\order1886 --output-dir <evidence>/session-<ts>
  --timeout 3600 --display-mode borderless --frame-rate 60 --aspect-ratio 16:9 --render-width 1920
  --presentation-filter fsr1 --show-fps --no-frame-trace --cache-seed <state>/gpu
  --env ORDER1886_NATIVE_MOUSE=1 --env ORDER1886_NATIVE_MOUSE_TRACE=<out>/trace-native.bin
  --env ORDER1886_MENU_TRACE=1`
- Existing instrumentation gap (documented before any change): trace omits blend `b[2]` (scope
  weight) and the controller pointer; verdicts will state which hypotheses remain partially
  distinguishable; a diagnostic-only extension requires supervisor sign-off after first-pass data.
- Analyzer: `tools/nm5_trace_analyze.py` (selftest OK; decodes flags/pad/a0 profiles + drain/hand-off
  classification).

## NM-5C implementation record (2026-12-20T03:25-03:50Z)
- TDD: RED first (`suite-RED.log`: 14 failures, all in the new hand-off assertions) → GREEN
  (`suite-GREEN2.log`: `runtime_camera: all checks passed`, suite exit 0, **62/62 mutants killed**
  incl. 4 new: muted-handoff-lost, muted-any-flags, muted-weights-ignored,
  muted-parameter-ignored). Commit `fd37a00dd3`.
- `build.sh --test` on Windows (MSYS2 clang64): exit 0, **74 native checks passed**; runtime
  `a410d8348544a741a6ee83d16ccde4afc9d177a1e9c100e5cc7e4f78b325e966`.
- Host deviations (not repo changes): local clang64 lacks the CI's `clock_gettime64` shim → test
  links use `-lwinpthread` wrapper; `cmp` missing → shim — both under
  `C:\Projects\order1886-nm5-evidence\nm5c\`, evidence-side only.
- Experimental kit: `C:\Games\order1886-nm5c-experimental\The Order 1886\` — stable v0.2.80 package
  copy (launcher/worker/DLLs byte-identical) with the rebuilt runtime + sidecar; own copied
  `user/` (saves from the relq session, warm cache). Installed stable package untouched
  (`bin\order1886-runtime.exe` still `d49b2a86…`). Owner runs it through its local launcher
  (Controls → Native); no updater/publish. Checklist: `OWNER-VALIDATION-CHECKLIST.md`.
- Residual cinematic/QTE risk: the predicate keys on weights-0 + a0=0 + flags {0x00,0x10}; an
  unprofiled cinematic/QTE state with the same signature would hand the mouse to the stick
  (Legacy-equivalent, game-gated). Owner items 7-9 decide; `shortcut:` note marks it.

## Phase log
- 2026-12-20 02:34-03:05Z — environment verified (OMP 19.4.11; Superpowers 7.1.0 and Ponytail 5.4.0
  skills read; RTK 1.4.0 CLI+extension confirmed; recovery/evidence skills read from
  `C:\Projects\antigravity-onboarding\.agents\skills` — accessible but not auto-discovered in
  OMP). Baseline/ancestry verified; worktree + evidence dir created (`NM-CP-000`).
- Two read-only subagents failed on provider usage limits; the audit was completed inline
  (no results consumed from them).
- 2026-12-20 — audit documents written; branch docs commit + `NM-CP-001` bundle sealed
  (see CHECKPOINTS.md).
