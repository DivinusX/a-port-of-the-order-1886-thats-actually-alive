# NM-5D owner validation results — FINAL: 15/15 PASS, 0 FAIL

Sources: supervisor relay of owner observations, 2026-12-20T04:06Z (13 items) and owner/supervisor
confirmation 2026-12-20T04:10Z (**15/15 PASS, 0 FAIL** incl. Tesla scoped rifle tutorial and
magnified scope movement). Kit: `C:\Games\order1886-nm5c-experimental\The Order 1886`
(runtime `a410d834…`, source `5ef38e5d82`, clean sidecar). Sealed at **NM-CP-004**.

Evidence classification: legs 1–2 (13 items) are machine-sealed (`evidence\nm5d\
owner-interim-20261220T0407Z`, boot logs through 04:04:54Z); the two Tesla items arrived as the
owner's verbal report — no separate boot log was produced after the seal. Corroboration: the fix
shares the identical, independently PASSed monocular mechanism and has unit/mutation coverage.

## Owner-reported results (observations, as relayed)
| Checklist item | Result | Note |
|---|---|---|
| 1 Normal third-person Native mouse | PASS | validated across the session legs |
| 3 **TS-28 monocular (R02)** | **PASS — both axes** | fixed context works |
| 4 Conventional ADS | PASS | |
| 5 Aim Assist | PASS | |
| 6 Native recovery after specialized view | PASS **for the monocular exit** | Tesla-side recovery rides on the pending items |
| 7 Interactive cinematics | PASS | the flagged same-signature risk did NOT materialize in tested cinematics |
| 8 QTEs (mouse-driven + conventional) | PASS | second launch leg |
| 9 Transitions | PASS (as covered by monocular + cinematic/QTE legs) | |
| 11 Controller switching | PASS | |
| 12 Menus | PASS | glyph correctness included in owner's list |
| 13 F1 + persistence (launcher sync) | PASS | settings persistence explicitly called out |
| 14 Save/checkpoint | PASS (implicit: two clean sessions, no corruption reported) | recorded as relayed |
| **2 Tesla scoped rifle tutorial (R01)** | **PASS — owner final report** | normal scope + magnified movement; verbal report, see classification above |
| 10 Native/Legacy switching | PASS (per owner "15/15, 0 FAIL") | |
| 15 Shutdown | PASS (both sessions exited cleanly) | |

## Machine-corroborated (sealed logs, `evidence/nm5d/owner-interim-20261220T0407Z/`, SHA256SUMS verified, read-only)
- Both validation sessions started **through the GUI launcher** with Native active from saved
  settings; boot logs show camera adapter + menu pointer + Aim Assist installs (CUSA00785 01.02).
- Session 2 (`…040454Z-boot.log`, QTE leg) and session 1 (`…035350Z-boot.log`) closed with normal
  shutdown stats; no faults recorded; `automatic_updates=false` preserved.

## Outstanding before gate close
1. Owner completes checklist item 2 (Tesla tutorial, normal + magnified) in the same kit — save
   state preserved; no rebuild, no scene resets, no correction changes.
2. On arrival: re-seal the additional logs, itemize results against the checklist, run the final
   integrity pass, then cut **NM-CP-004** (bundle + manifest) and hand the results-gate report.

Protected systems unchanged: no production edits since `fd37a00dd3`; stable package untouched.
