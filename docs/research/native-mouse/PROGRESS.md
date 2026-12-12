# Native PC mouse — progress (Issue #109, v0.2.76.0)

| Phase | Status | Evidence |
|---|---|---|
| NM-0 recovery / inventory | done | ARCHITECTURE §1–3, AGENT_RESUME, CP-001…CP-002 |
| NM-1 baseline, host side | done | EXPERIMENTS E-H1 (deflection jump 0.181, saturation ≈657 counts/s at sens 100, flick integral capped at 0.0167) |
| NM-1 baseline, guest side | done | E-D13; E-M1 legacy at 30 / 60 / 120 Hz (path ratio 0.75 / 0.71 / 0.67, net drift 0.5–0.67 rad) |
| NM-2 camera investigation | done | E-D1…E-D14c; authoritative state proved causally (yaw `ctl+0x120/+0x124`, pitch `ctl+0x130/+0x134`, controller `FUN_00adfc70`) |
| CI (Linux + Windows shared suite) | prepared locally, not pushed | VALIDATION.md, commit 11c3a49 |
| Architecture gate | approved (CONDITIONAL GO) | ARCHITECTURE §4–7 |
| NM-4 prototype | **owner physical test: movement 8/8 PASS, ADS FAIL (2026-12-12)** |
| NM-4.1 ADS | **in progress: gate closes in ADS (proven); ADS camera integration point not yet found; see OMP_RESUME.md** | ARCHITECTURE §7, EXPERIMENTS E-D15…E-P1, VALIDATION NM-4; commits a43e125…(HEAD) |
| NM-4 open | cover, aiming (ADS scale), QTEs, in-game cinematics, traversal not characterised; other editions unsupported (signature table has CUSA00785 01.02 only) | ARCHITECTURE §7.3 |
| NM-5 pause-menu cursor (#109) | recorded, not started: NM-4 does not change it. Host capture (relative mode) is not tied to the game's pause menu; Esc/F6 release it (`window.cpp` UpdateMouseCapture). In the pause menu the game runs no camera update (E-P1), so a released cursor there is safe for the camera; the open question is menu navigation by mouse | — |
