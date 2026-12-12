# Native PC mouse — progress (Issue #109, v0.2.76.0)

| Phase | Status | Evidence |
|---|---|---|
| NM-0 recovery / inventory | done | ARCHITECTURE §1–3, AGENT_RESUME, CP-001…CP-002 |
| NM-1 baseline, host side | done | EXPERIMENTS E-H1 (deflection jump 0.181, saturation ≈657 counts/s at sens 100, flick integral capped at 0.0167) |
| NM-1 baseline, guest side | partial | E-D13 at 60 Hz (ramp ≈20 frames, peak ≈3.7 rad/s, scene clamps); 30 Hz / uncapped pending |
| NM-2 camera investigation | done | E-D1…E-D14c; authoritative state proved causally (yaw `ctl+0x120/+0x124`, pitch `ctl+0x130/+0x134`, controller `FUN_00adfc70`) |
| CI (Linux + Windows shared suite) | prepared locally, not pushed | VALIDATION.md, commit 11c3a49 |
| Architecture gate | **reached** — waiting for owner approval | ARCHITECTURE §4–7 |
| NM-4 prototype | not started (gated) | plan in ARCHITECTURE §5 |
