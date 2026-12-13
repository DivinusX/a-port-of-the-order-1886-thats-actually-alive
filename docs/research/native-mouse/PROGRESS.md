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
| NM-4.1 ADS | CP-024: **GO for owner physical test only**, runtime `ee5404f`; both verified aim profiles, Examine, shared suite, Wine, kit restart PASS | EXPERIMENTS E-A6 onward, VALIDATION, OMP_RESUME.md |
| NM-4.1 limits | CUSA00785 01.02 only; other profiles, QTEs, cinematics, traversal and physical feel require owner coverage | ARCHITECTURE §7.3 |
| NM-5 pause-menu cursor (#109) | recorded, not started: NM-4 does not change it. Host capture (relative mode) is not tied to the game's pause menu; Esc/F6 release it (`window.cpp` UpdateMouseCapture). In the pause menu the game runs no camera update (E-P1), so a released cursor there is safe for the camera; the open question is menu navigation by mouse | — |


## NM-4.2 (2026-12-12)

NM-4.1 physical ADS FAIL traced to the owner's carbine aim profile (input 0x6c) being rejected; fixed in
122ae14 (weapon aim by the controller's aim bit + weapon bit), trace profile word in 3193254. Owner kit
`~/Games/order1886-nm42-owner-test`; waiting for the focused physical ADS test. Resume: `docs/research/native-mouse/OMP_RESUME.md` §0.


## NM-5 requirements (owner-approved 2026-12-12, scheduled after NM-4.3)

NM-5A F1 Controls tab ("Controles"), NM-5B settings persistence, NM-5C original game menu pointer, NM-5D launcher
integration. Full text: `docs/research/native-mouse/ROADMAP.md`. Do not start before uncovered ADS passes physically.


## NM-4.3 (2026-12-12)

Owner NM-4.2: covered ADS PASS, uncovered FAIL. Uncovered aim reports plain 0x2c (0x40/0x80 are cover bits);
fixed in a90f38f by admitting 0x2c only with the weapon-aim camera parameter state+0xa0 = -0.07. Kit
`~/Games/order1886-nm43-owner-test` (runtime 4bf195a) awaits the physical test. Resume: OMP_RESUME.md §00.

## NM-4.4 (2026-12-12): seamless ADS transitions, at the owner physical gate

Owner NM-4.3: 9/10 PASS; FAIL repeated aim/release (camera stuck after releasing aim). Measured on
the owner trace: every release blend (500 ms, 29 frames) and entry blend (300 ms) discarded the mouse
because neither endpoint gate admits partial blends; the game itself keeps the stick live. Fix
a9b2405 + 809a7a5: transition ownership with proven endpoints and the guest's weight lerp. Lockout
now <= 1 frame (was 29). Kit `~/Games/order1886-nm44-owner-test`, runtime ELF a6df6ae1. Details:
docs/research/native-mouse/OMP_RESUME.md §000, VALIDATION.md "NM-4.4". NM-5 still deferred.

## NM-4.5 (2026-12-12): hot cheat activation, at the owner physical gate

NM-4 mouse accepted 10/10 (NM-4.4 = protected reference CP-031). Reported: cheats need a restart.
Headless, measured on player health/ammo/enemy health with real F1 key presses: hot on/off works in
every configuration (production b3acad17, v0.2.76, NM-4, NM-4.4 mouse off/on); not reproduced.
7a8a56c logs each F1 cheat switch for the next owner session. Kit ~/Games/order1886-nm45-owner-test.
NM-5A/5B wait for this gate. Details: docs/research/native-mouse/OMP_RESUME.md §000.

## NM-5A/5B (2026-12-12): F1 Controls tab, live and saved mouse settings (owner 20/20)

NM-4.4 and NM-4.5 owner-accepted 10/10 (observations; CP-033 protected reference, a6df6ae1 /
61daa78a). New F1 tab "Controls": mouse input mode (Active / Restart / Unavailable status),
sensitivity, ADS multiplier, invert vertical axis, restore control defaults. One store
(runtime.ini), applied live, saved on F1 close; launch options decide one launch only. Measured
headless: sensitivity exact at 60/30 fps, ADS ratio 0.60/1.00 as set, invert sign, live mode
switch, no motion while F1 is open, persistence across restart, cheats unaffected; NM-4.4
lockout and NM-4.2 regressions identical. Kit ~/Games/order1886-nm5ab-owner-test (ELF 784a992a,
libps4gpu 1e51fd44). Details: OMP_RESUME.md §00, VALIDATION.md "NM-5A/5B".

## NM-5AB-R1 (2026-12-13): Blacksight (owner 10/10)

NM-5AB owner-accepted 20/20 (observation; protected reference CP-036, ELF 784a992a / libps4gpu
1e51fd44). Reported: after Blacksight, ADS stops working. Cause, from the owner trace, headless
reproductions and the guest code: Blacksight leaves its target-marker bit 0x100 set in the camera
input word, the game ignores it outside restricted cameras, and the native ADS gate (since NM-4.4)
matched the word exactly. 2717a38 ignores the bit only while the restricted bit is clear, and lets
the mouse drive the right stick during the Blacksight aim camera (the game turns that camera only
from the stick). Measured headless: ADS after Blacksight applied (233/871 frames at 60 fps; NM-5AB and
NM-4.4 0), 30 fps and early termination OK, guest stick input during Blacksight as in legacy mode;
NM-4.4 lockout, Examine, Take Cover and unarmed zoom identical to baseline. Kit
~/Games/order1886-nm5abr1-owner-test (ELF 16d527e0, libps4gpu 1e51fd44). Details:
docs/research/native-mouse/OMP_RESUME.md §000 (R1), VALIDATION.md "NM-5AB-R1". NM-5C/5D not authorized.

## NM-5AB-R2 (2026-12-13): grenade aim outside cover, owner 5/6

NM-5AB-R1 Blacksight owner-accepted 10/10 (observation; protected reference
protected-nm5abr1-accepted-a9b9703, ELF 16d527e0). Reported: grenade aim outside cover ignores the
mouse. Cause: throw aim settles at camera input 0x0c with parameter -0.80, which the native ADS gate
did not admit. b62b5b3 admits that exact profile (and its entry blend); measured headless: mouse X
applied 1:1 at 60/30 fps in throw aim (R1: 0), rifle ADS and look unchanged. Covered throw not
re-tested headless. Kit ~/Games/order1886-nm5abr2-owner-test (ELF 29ff87b6, libps4gpu 1e51fd44),
owner confirmed grenade aim inside and outside cover, but reported a pause on release (CP-042).

## NM-5AB-R3: high-refresh ADS entry correction, owner 6/7

`91190f4243` keeps open weapon ADS pending below a 2% aim weight instead of closing the chain.
The original endpoint proof is still required. Linux camera harness passes; release applied on
all 43 blend updates in the focused replay. The reported grenade release pause was not reproduced;
the replay still shows a separate limit when the moving look parameter defeats endpoint proof.
The owner confirmed grenade entry, cancellation and throw recovery, stationary rifle entry,
rotating rifle release and Blacksight/subsequent ADS. Only rotating rifle entry with enemies
present failed. CP-045 protects the reference; R4 investigates that remaining case.
NM-5C/5D require separate authorization after physical acceptance.

## NM-5AB-R4 (2026-12-13): narrowed weapon entry proof; physical gate

The R3 rifle problem is adapter eligibility, not evidence of game-side mouse suppression.
In two 35-update R3 replays, the previous settled `a0` did not predict the moving blend,
so `transition_accepts` stayed pending. `9a8075be56` uses an independent weapon-profile
check on advancing open entry and keeps the old proof as a fallback. Same GPU, no gameplay
or config changes to Aim Assist, F1, persistence or cheats. R4 candidate awaits owner tests.
Mandatory R4A is at backend approval: stock On/Off works as a setting, not proof of a safe
conventional-only runtime hook or mouse/controller ownership. See OMP_RESUME §00000.

## NM-5AB-R4 accepted; NM-5AB-R4A authorized (CP-050)

Owner 10/10 on `9a8075be56` (ELF `44b4853d`, GPU `1e51fd44`). Authenticated session and
exact kit protected separately. Preserve R4; R4A requires hot F1 conventional Aim Assist
with proven device ownership. Evidence and acceptance are separate in VALIDATION.

## NM-5AB-R4A implemented; owner gate (CP-054)

`5d76baf185`: F1 > Controls > Aim Assist Off/Auto/On (default Auto, runtime.ini `aim_assist`).
The game's own reader `ae8713` decides through a flag-only stub; the retail setting is never
written. Headless: game-side zeroing with Off and copying with On in one process; Auto off with
the native mouse live; drift never claims. A native run found and fixed an install-order
conflict with the camera adapter. Kit `~/Games/order1886-nm5abr4a-owner-test`.
