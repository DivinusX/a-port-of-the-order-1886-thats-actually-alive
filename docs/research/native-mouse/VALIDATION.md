# Native PC mouse — validation record

## Shared input regression suite (commit 11c3a49, local only)

| Check | Result |
|---|---|
| `tests/test_native_mouse_vectors.cpp`, Linux clang++ / g++ | PASS, 785 samples, digest `c98bd888939e04ae` (both) |
| same, MinGW-w64 PE under Wine | same digest, PASS |
| `tests/test_guest_abi.c`, Linux (SysV), with `ABI_TEST_PAD` + SDL3 | PASS (isa_emulate BLSR + pad_read_state; callee-saved GPRs, stack, MXCSR, x87 CW; negative control detected) |
| same, MinGW PE under Wine (MS x64) without pad | PASS; the pad case needs MinGW SDL3 → CI only |
| `isa-stub-test`, MinGW PE under Wine | ok |
| `tests/run_input_regressions.sh`, Linux | all six steps pass |
| `tests/test_order1886_input.py`, Linux | OK (6 tests, 2 skipped) |
| workflow YAML parse; every path filter matches a file except the reserved `src/runtime_camera*` | OK |
| actionlint 1.7.12 + shellcheck | clean |

The workflow was not pushed and no remote run was triggered.

## Diagnostic runs

All gameplay runs used headless gamescope (`--backend headless`, `WAYLAND_DISPLAY` unset) with a
fresh state directory per run; no run touched `user/order1886` or the owner's desktop. The
diagnostic runtime is a byte-identical copy of the release ELF and libps4gpu under gdb.
Screenshots are game-client frames from `gamescopectl`, kept outside Git.

## NM-4 (2026-12-12, commits a43e125 … cdf4992, local only)

### Deterministic checks

| Check | Result |
|---|---|
| `tests/test_native_mouse_core.cpp` (zero/sign, batching, 30/60/120 Hz equality, consume-once, disabled discard, disarm, stale/clock-back, sensitivity/invert/X-Y scale, linearity, sub-count carry, junk, 200k-event threaded exactly-once), clang++ and g++ | PASS |
| `tests/test_runtime_camera.c`: production stub executed as guest code (callee-saved GPRs, argument registers, xmm1/6/15, stack balance, tail-jump rsp), exactly-once call of the original, pitch stash, duplicate pitch, orphan drop, gate discard, null state, refusal writes nothing, flipped byte / retargeted call rejected, activation modes | PASS (Linux cc; MinGW-w64 static PE under Wine) |
| `tests/mutate_runtime_camera.sh`: wrong-signature-accepted, call-site-unchecked, xmm-not-restored, gpr-not-restored, double-consumption, pitch-replayed, gate-ignored, yaw-sign-dropped, mode1-enables-motion | 9/9 killed |
| `tests/test_pad.c` native-mouse ownership (mouse axes not merged while native is active; buttons unchanged) | PASS |
| `bash build.sh --test` in the Ubuntu 24.04 build root (clang 18) | every check PASS; only the build-identity step fails inside the chroot (no git worktree metadata) and passes on the host |
| actionlint / shellcheck | not run this session (not installed) |

### Real executable (headless gamescope, CUSA00785 01.02, fresh state per run)

Every run logged the adapter install (`trace-only` or `EXPERIMENTAL … (2 call sites)`) after the
four SHA-256 range checks and both call-site checks passed.

E-M1 transfer, identical injected sequence `measure/inject_v1.txt` (16 events, 2700 counts total
path, 0.066°/count at sensitivity 100, i.e. 3.110 rad path). Guest value = committed yaw `ctl+0xd0`
(rendered camera), not host input.

| run (commit) | controller rate | guest path / injected | net residual (ideal 0) | first response |
|---|---|---|---|---|
| native 30 (3db1a41) | 30 Hz | 0.999 | +0.0022 rad | 1 update (33 ms) |
| native 60 (3db1a41) | 60 Hz | 1.000 | +0.0014 rad | 1 update (17 ms) |
| native uncapped (3db1a41) | 120 Hz | 1.000 | +0.0009 rad | 1 update (9 ms) |
| legacy 30 (4f69ab3) | 30 Hz | 0.750 | −0.668 rad | lag peak ≈100 ms |
| legacy 60 (4f69ab3) | 60 Hz | 0.706 | −0.496 rad | lag peak ≈100 ms |
| legacy uncapped (3db1a41) | 120 Hz | 0.668 | −0.534 rad | lag peak ≈100 ms |

Per-event ratio (guest / expected), native 30 / 60 / 120 Hz: small ±10 counts 1.000; medium,
fast and flick ±200 counts 1.000; large ±500 counts 0.996–0.999 / 1.000 (the −500 leg ends at yaw
≈1.000, the soft scene limit on this ledge where legacy also stops at 0.990); pitch ±200 1.000;
batching (120×1, 12×−10, 1×120, 1×−120 counts) 1.000 each. Legacy, same events: small 0.0–0.99,
medium 2.3–2.7 (stick saturates and overshoots after release), fast 0.11–0.38, flick 0.002–0.13,
large 0.31–0.38, batching single-poll 120 counts ≈0 (spike lost). Flick settle (native, 90 % and
99 % of the final angle): 33 ms at 30 and 60 Hz, 9 ms uncapped. Rest drift with no input (last
8 s): 0 for every run, both paths. Tables: `measure/E-M1-summary.txt`, `measure/E-M1-events.txt`.

Bug found by E-M1 and fixed in 3db1a41: native yaw turned the wrong way (a positive guest yaw step
turns left; legacy maps mouse right to a negative step). Native runs before 3db1a41
(`native60-*`, `native30-*`) show ratio −1 for yaw under the guest convention.

Limits: no claim of 360° rotation: this scene clamps yaw (soft limit near 0.99 rad on the
measured ledge). Crosshair correspondence: the measured value is the committed camera yaw that
drives the rendered view (E-D14b); screenshots g0/g1/g2 of each run are the visual check.

Pause menu (E-P1, cdf4992): with motion applied ungated, 200 counts injected while the menu is open
change nothing (no integrator call for the 14.48 s the menu is open; yaw/pitch identical before
and after; nothing added after resume). Legacy identical. `ORDER1886_NATIVE_MOUSE=1` as built in
cdf4992 withheld motion and logged it (`measure/mode1-*`); that withholding was based on the
superseded E-D18 reading and is reverted in the next commit (see EXPERIMENTS E-P1).

## NM-4 owner physical-test kit (2026-12-12, no code change; runtime of 70e57cb)

| Identity | Value |
|---|---|
| source | `70e57cb1f005236f51c087123fb0657537b09056`, clean (`source_files_sha256` 14aaaed7…) |
| runtime ELF `bin/order1886-runtime.bin` | `6b33d4bd5f1bfeeab734d6cad0f7054836629a33bca8b62c6ebc5b0216084079` (as measured in CP-012) |
| GPU library `bin/gpu/libps4gpu.so` | `b41bcf72703f6cf306cb0cb9e1dd9dd75fb6ef7138c9efceaf7df576cef8d121` |
| entry `bin/order1886-runtime` | `7d368b75…` = the unmodified v0.2.76 Linux package wrapper |
| build | Ubuntu 24.04 build root, Ubuntu clang 18.1.3, `CC=clang CXX=clang++ bash build.sh --test` |
| supported executable | CUSA00785 01.02 (four SHA-256 ranges + two call sites, `src/runtime_camera.c`) |

Launch path verified headless (gamescope), through the kit launcher the shortcuts use:

| mode | runtime env (last-run.json) | boot log | verdict |
|---|---|---|---|
| native | `ORDER1886_NATIVE_MOUSE=1` | `Native mouse: EXPERIMENTAL camera adapter installed for CUSA00785 01.02 …`; `Overlay: menu ready (Insert or R3+L2)` | NATIVE ACTIVE |
| legacy | variable absent | `The Order profile: original executable, no game-specific injection hooks`; overlay ready | LEGACY ACTIVE |

The production launcher drops `ORDER1886_NATIVE_MOUSE` (allowlist `DIAGNOSTIC_ENVIRONMENT`), so the
kit launcher extends that allowlist in its own process only, then runs the same
`Worker.settings()` → `backend_command()` → `order1886.main()` path as Play. The rejection
verdict (`Native mouse: not installed (<status>)`) is covered by the deterministic refusal tests;
no other edition is available to show it on real hardware. Production state verified unchanged
(12,298 files, SHA-256 before/after). Kit and evidence paths: AGENT_RESUME.md.

## NM-4 owner physical test (owner-confirmed, 2026-12-12)

Normal movement 8/8 PASS; ADS FAIL; pause-menu pointer not functional. Owner statements, recorded
separately from measured evidence. NM-4.1 root-cause evidence (gate closes in ADS) in EXPERIMENTS E-A1..E-A6.

## NM-4.1 CP-020 — 2026-12-12, private build only

Source `4bccae8ad60f51b65fa1219272f50bfb95fddbd9`, Ubuntu clang 18.1.3 (runtime compile
section of build.sh, host identity bound to actual wrapper, ELF and GPU). Both diagnostic
and owner entry points use the same binaries. SHA-256:

- ELF `7ae6e65a22cd217a15b9455083f844c8bbf9454dfb12c5a89f4b1fc766e0c0df`
- GPU `b41bcf72703f6cf306cb0cb9e1dd9dd75fb6ef7138c9efceaf7df576cef8d121`
- Owner entry `7d368b75930fa8b1241c87dc5631da01704380f7aeb00a9b807f4d9fa4d857c2`
- Diagnostic entry `5be8b59a775bc77875464986955e0a7befb0f4231c2da86b43bcd0e674b802c8`

`$E/owner-test-nm41/` contains `build-4bccae8.log`, `inputs-final.log`, `wine-final.log`.
`bash tests/run_input_regressions.sh` passed: pad, overlay, mouse core, all 785 frozen
vectors, ABI, ISA and runtime camera (11/11 mutants killed). Host clang required the test
to actually check the unused `adapter_set` flag: refused setup must not publish the adapter.
MinGW x64 static `tests/test_runtime_camera.c` + `src/runtime_camera.c` under Wine passed.
Not Windows hardware or a full release suite. No change to the NM-4 reference kit.

### Initial private owner kit validation (`4bccae8`, superseded)

`~/Games/order1886-nm41-owner-test/`, `$E/owner-test-nm41/{nm41_owner_launch.py,check_kit.py,KIT-MANIFEST.sha256}`.
Headless gamescope, copied kit states only. First menu probe `verification-20261212T075543Z`
selected On when already On. In `verification-20261212T075754Z` the actual `native` wrapper
activated the verified adapter. F1 → Down twice → Left → Insert changed `vsync=1` to `0`,
also visible on reopen. Another worker via `native --ads-sensitivity 0.8` received the override,
read `vsync=0`, and showed Off via Insert; F1 closed it. `legacy` reported native not requested
and had its own unchanged V-Sync On. All three exited 0 after harness SIGTERM, not a manual
in-game exit test. See `*/<UTC>-*/session.json`, runtime INIs and `*-work/shots/`.

## NM-4.1 CP-023 — constrained aim, 2026-12-12

Runtime and kit source `ee5404fe6fbf7dbe8b15b34bacf5a73b76e15123`. After E-A19 the only
additional runtime change is in the settled ADS profile check. Initial kit preserved at
`$E/owner-test-nm41/staging-4bccae8/`. New ELF SHA-256
`88bbd95b110a9f51c91271845d23129fefbb8336cc4a75dfb2c3b62b1836b4f1`. Same GPU and
entry points. No updates to the production allowlist, package or NM-4 baseline.

- Ubuntu 24.04 clang 18.1.3: compile section of `build.sh` through line 165 with the
  existing `out/libatrac9.a`, then `scripts/runtime_build_identity.py` on the host.
- `bash tests/run_input_regressions.sh` PASS (785 vectors unchanged, 12/12 mutants
  killed). Includes both stick activity bits, partial signature mismatches, restricted
  profile, partial blends and scope negatives. Windows x64 static camera harness compiled
  with `x86_64-w64-mingw32-gcc` and passed under Wine. Logs:
  `$E/owner-test-nm41/{build,inputs,wine}-CP023.log`.
- Final headless `check_kit.py`: `verification-20261212T082113Z`. All three sessions
  report `ee5404f`, verified native twice, explicit legacy once, exits 0. Screenshots and
  INIs show F1 → V-Sync Off persisted after restart via Insert; legacy remained On. Only
  restart received the 0.8 override (`last-run.json`). `sha256sum -c` passed on the
  refreshed kit manifest and each session manifest.
- E-A20…23 PASS on final ELF: Take Cover and Left Behind each committed
  (−0.082938,−0.055292) rad for (120,−80), with normal tuning intact. Reticle and impact
  compared visually, recoil recovered. The game limited sustained input and accepted
  reversal. Examine remained stationary, with no replay. E-A12/15/17 (hotkeys, 30 Hz
  mixed input and title/resume) used the first build, before the constrained-profile addition.

**GO for private physical testing only.** No physical NM-4.1 observations yet. Keep the
NM-4 baseline and rollback path. Headless checks do not qualify other weapons/stances,
desktop focus switching, physical devices, direct pause-menu checkpoint restart, QTEs,
user-initiated shutdown or other editions. The pause-menu pointer remains out of scope.

## NM-4.2 (2026-12-12)

Owner NM-4.1 physical: normal PASS, ADS FAIL (owner-confirmed). Authenticated session
`owner-test-nm41/sessions/20261212T083105Z-native` (ee5404f, ELF 88bbd95b, native active, 80.3 s).
Root cause and fix: EXPERIMENTS E-B1…B5. Runtime 3193254: ELF `56526e63a2c744ce2d12b117e4cb3305965dd5d6c30bdc48f7c464b872609c3a`,
libps4gpu `b41bcf72…` (unchanged), entry v0.2.76 wrapper `7d368b75…`, Ubuntu clang 18.1.3.
Checks: build.sh --test, input regressions (-Werror, mutants), MinGW/Wine camera harness, headless
Examine negative and Take Cover replay, owner-save carbine ADS. Kit verified native/legacy. Physical ADS: pending.

## NM-4.3 validation matrix (2026-12-12, runtime 4bf195a; fix a90f38f)

| Scenario | Result | Evidence |
|---|---|---|
| Normal camera | PASS headless; owner PASS (NM-4.2) | nm43native1 normal 0.009215/frame, unchanged |
| Pistol ADS from cover | PASS headless (unchanged) | nm42cover-20261212T101247Z = NM-4.2 totals |
| Pistol ADS outside cover | NOT TESTED (not reached headless: tutorial keeps the player in cover) | unit case only |
| Carbine ADS from cover | PASS headless; owner PASS (NM-4.2) | nm43native1 0x6c applied |
| Carbine ADS outside cover | PASS headless; owner test pending | nm43native1 0x2c 108/108, 0.6× |
| Covered → uncovered → covered | PASS headless within one L2 hold and across aims | nm43open2/nm43native1 sequences |
| Aim/release transitions | PASS headless (blends gated, nothing replayed) | traces fl 0x0 during blends |
| Examine | BLOCKED as required | nm42ex-20261212T100935Z |
| Unarmed zoom (0x2c and 0x0c) | BLOCKED as required | nm43underground, nm43tc1 |
| Hit/knockdown reactions | No separate settled-aim camera found; earlier label was wrong | E-C3 |
| Scripted constrained aim | unchanged exact exception (unit + mutants) | E-A18/19 |
| Controller switching | NOT TESTED in NM-4.3 (no change to pad path) | |
| Checkpoint reload | PASS headless (aims after death/reload admitted, nm43open2 phase 10) | |
| Cinematics and QTEs | NOT TESTED | |
| F1 and diagnostic tools | NOT TESTED in NM-4.3 (no overlay/settings change) | |
| Linux/Windows ABI | Unit + mutants Linux; MinGW static harness under Wine | wine-4bf195a.log |
| Other weapons (revolver, rifles, special) | NOT TESTED | trace will record state+0xa0 if blocked |

## NM-4.4 validation matrix (2026-12-12, runtime 809a7a5, ELF a6df6ae1)

Lockout = longest run of consecutive frames with requested mouse motion and no applied motion.

| Scenario | NM-4.3 | NM-4.4 | Evidence |
|---|---|---|---|
| Release ADS -> look, 60 fps | 29 frames, 483-519 ms (owner 15/15, headless) | 0-1 frame | owner trace; nm44old60; nm44final60a/b |
| Normal look -> ADS, 60 fps | 17-18 frames, 283-300 ms | 0 (cover), 1 frame 17 ms (uncovered, designed) | same |
| Re-entry during release | 27 frames, 450 ms | 0 | nm44old60; nm44final30 (19/19) |
| Release before entry completes | locked | 0-1 frame | nm44final60a/b, nm44final30 |
| 30 fps (blends 8/14 frames, same ms) | locked | 0-1 frame (33 ms) | nm44fix30, nm44final30 |
| Uncapped engine rate | NOT TESTED (runner offers 30/60 engine rates; fps cap is presentation only) | | |
| Legacy right stick, same transitions | no lock (reference) | no lock | nm44leg60, nm44leg30 |
| Sensitivity through blends | n/a | weight lerp 1 -> 0.6, continuous; normalised rate equal in all states | spikes.py |
| Stale bursts / double application | none | none (unit, mutants, normalised rate) | |
| Normal look, covered and uncovered ADS (settled) | owner PASS | unchanged gates; Take Cover totals identical | nm42cover-20261212T160115Z |
| Examine | blocked | blocked through blends | nm42ex-20261212T155804Z |
| Unarmed zoom | blocked | blocked through blends | nm44finalunder |
| Scripted constrained aim | unchanged | unchanged (blend frames need 0x2c/0x6c/0xac entry profile) | unit |
| Zero-motion transitions | | nothing applied or queued (unit) | |
| Focus loss / regain mid-transition | | unit (adapter): nothing applied, no burst; accumulator disarm path unchanged | |
| Controller switch / checkpoint reload | | unit: new controller closes the chain until a settled endpoint; headless reload NOT re-run in NM-4.4 | |
| Pistol ADS outside cover, other weapons | NOT TESTED | NOT TESTED | |
| Cinematics, QTEs, F1 | NOT TESTED | NOT TESTED (no overlay or settings change) | |
| Unit + mutation | 20 mutants | 14 transition scenarios, 30 mutants all killed; build-root suites pass; MinGW/Wine camera test pass | nm44/build-809a7a5.log, wine-809a7a5.log, input-regressions-809a7a5.log |
| Kit verification | | native ACTIVE, legacy ACTIVE, identities ok | owner-test-nm44/verification-20261212T160949Z |

## NM-4.5 validation matrix (2026-12-12; runtime ELF a6df6ae1 + libps4gpu 61daa78a, 7a8a56c)

Effect = measured in the game (player health at 0x9f9256, magazine at 0x70c038, enemy health store), not UI.

| Item | Result | Evidence |
|---|---|---|
| NM-4.4 physical acceptance | owner 10/10 PASS (observation) | owner-test-nm44 sessions 174620Z, 174920Z |
| Infinite health on during play | PASS in A, B, C, D, E, NM-4.5 | E-H1, H4-H8 |
| Infinite health off during play | PASS (damage resumes on next hit) | same |
| Repeated on/off cycles | PASS (5 toggles per run) | same |
| Infinite ammunition on/off during play | PASS | E-H3 |
| Enemy one-hit kill on/off during play | PASS | E-H2 |
| Infinite throwables | NOT TESTED in play (same mechanism; F1 state follows bytes) | |
| Persistence after normal exit / restart | PASS (applied at start; off saved) | E-H8 V2 |
| After checkpoint reload (death) | PASS (cheat stays on across reload) | E-H1 |
| F1 open/close, keyboard navigation | PASS headless (XTest F1/E/Return) | all runs, screenshots |
| Insert, F7-F10, physical controller | NOT TESTED (code unchanged) | |
| Native mouse normal/ADS/transitions | unchanged: lockout <= 1 frame, Examine/unarmed 0, Take Cover identical | E-H9 |
| Native and legacy modes, kit identity | PASS | owner-test-nm45/verification-20261212T200315Z |
| Unit tests | cheats, perf-overlay, native mouse core, runtime_camera pass | nm45/build-toggle-log.log |
| Physical reproduction of the owner report | NOT REPRODUCED headless; owner gate pending | |

## NM-5A/5B validation matrix (2026-12-12; runtime ELF 784a992a + libps4gpu 1e51fd44, 70dc5ba + e4ae57e)

Headless gamescope, owner ambush save, every setting changed through the real F1 keys (XTest);
angles measured from the camera trace (base 0.066 deg per count at 100%). Run dirs under
`$E/measure/`, journal `$E/nm5ab/JOURNAL.md`.

| Item | Result | Evidence |
|---|---|---|
| NM-4.4 / NM-4.5 physical acceptance | owner 10/10 each (observation); NM-4.5 session has no F1 cheat switch recorded (cheats on from start) | CP-033 |
| Controls tab (rows, badge, slider, note, restore) | PASS, screenshot | nm5sens60-20261212T211126Z shots ctl-* |
| Live sensitivity 100/200/50% | 100.0 / 200.0 / 50.0% of base, 60 and 30 fps, first burst after F1 close | nm5sens60/-30 (bursts.py) |
| Live invert (look) | pitch +0.27646 rad off, -0.27646 on (240 counts exact) | nm5sens60 |
| Live ADS multiplier | aim/look ratio 60 fps 0.611 / 1.000 / 0.601, 30 fps 0.623 / 1.007 / 0.604 for 0.60x / 1.00x / 0.60x at 150% (150% look = 1.50x); 0.30x phase reached no settled aim (player under fire), unit-tested only | nm5ads60b-20261212T222223Z, nm5ads30d-20261212T225910Z |
| Live native->legacy->native (adapter installed) | native 0 + legacy stick takes over; back to 100.0% | nm5sens60/-30 |
| Legacy start, choose native | Restart badge, "until the next start", legacy kept; next start native from saved | nm5p1-20261212T213444Z; verification step 1-2 |
| Launch option over saved choice | native/legacy decide the launch, saved value not overwritten | verification steps 3-4; unit |
| Unsupported executable | Unavailable reason reported, legacy stays (unit) | test_runtime_camera activation modes |
| Mouse leakage with F1 open | none (1200 counts injected while open: no camera motion) | nm5sens60/-30 |
| Restore control defaults | sens 100, ADS 0.60, invert off; mode unchanged | nm5sens60 log |
| Persistence across restart | mode + ADS (runtime-owned) and sensitivity (launcher import) restored | nm5p2-20261212T213917Z, verification step 2 |
| Persistence across checkpoint reload | PASS: after death + reload the native adapter still applies at the value set before (100.0%); values are process atomics | nm5p2c-20261212T225103Z |
| graphics.ini vs runtime.ini | Controls saves leave cheats; cheat switches leave mouse keys (headless + unit) | nm5p2, test_mouse_settings |
| Mods/Controls alternation, one session | 3 cheat switches + 4 sensitivity changes, all logged and saved correctly | nm5p2 |
| Hot cheat effect (measured), Mods/Controls alternating | health ON: 40 player hits dmg 0 (site 0xe9); OFF: 450->300->150->0 (0xc5), death, reload; ON again logged. Ammo/one-hit/throwables not re-run (code path unchanged, E-H2/H3) | nm5p2c-20261212T225103Z |
| Invalid / NaN / out-of-range / CRLF values | defaults or clamps (unit) | test_mouse_settings, order1886 normalisers |
| Concurrency (UI vs camera threads) | atomics; concurrent writer/reader test | test_mouse_settings |
| NM-4.4 lockout | <= 1 frame at 60/60/30 fps | nm5r44osc60a/60b/30 |
| NM-4.2 Examine, Take Cover; underground | identical to NM-4.4/4.5 baseline | nm42ex-20261212T215950Z, nm42cover-20261212T220301Z, nm5r44under-20261212T220703Z |
| Kit (play/native/legacy, identities) | PASS 4 steps | owner-test-nm5ab/verification-20261212T221128Z |
| Unit/build | build.sh --test suites; mouse-settings, cheats, perf-overlay, mouse-look; MinGW PE under Wine: camera, core, settings | nm5ab/build*.log, wine-70dc5ba*.log |
| Insert, R3+L2, controller, F7-F10, focus loss | NOT TESTED headless (code paths unchanged); owner checklist | |
| Spanish "Controles" | NOT DONE: F1 has no localization layer (limitation) | |
| Native Windows | NOT TESTED (Wine is not native Windows) | |

## NM-5AB-R1 validation matrix (2026-12-13; runtime ELF 16d527e0 + libps4gpu 1e51fd44, 2717a38)

| Check | Result | Evidence |
| --- | --- | --- |
| NM-5AB physical acceptance | owner 20/20 (observation): Controls tab, Native selection and after restart, live sensitivity/ADS/invert, defaults, live mode switch, persistence, F1 capture/recovery, ADS transitions, health/ammo/one-hit/throwables, control/cheat independence, Insert and R3+L2, F7-F10, Alt-Tab, controller | owner report; sessions 20261212T231045Z/231558Z authenticated (identities, manifest, exit 0) |
| Owner issue reproduced from owner trace | after Blacksight every 0x12c weapon aim gate closed, 0 applied, until session end | owner-231558Z-timeline.txt (E-R1) |
| Headless reproduction | NM-5AB 0/804, NM-4.4 0/819 settled aims applied after Blacksight (stale 0x100) | r1v_nm5ab60, r1v_nm4460 (E-R4) |
| Root cause in guest code | setter 0xaea2d0 from Blacksight update; camera reads 0x100 only with 0x10 | r1fs60h gdb + disassembly (E-R3) |
| ADS after Blacksight (candidate) | 60 fps 233/871 applied (all with stale 0x100); 30 fps 129/436; early termination 181/735; after look applied | r1v_cand60/30, r1early_cand60 |
| ADS after Blacksight while moving in it | 201/557 applied | r1in_cand60 |
| Mouse during Blacksight | hand-off 338 frames per episode; guest stick input frames = legacy (15/15, 43/44, 43-44/43); NM-5AB/NM-4.4 0. Camera motion from that stick is small in this scene in legacy too: feel needs physical check | E-R4, E-R5, E-R8 |
| No burst/stale motion on hand-off | legacy sampler is a 6 ms speed window; accumulator discarded during Blacksight; 130 ms expiry unit test | test_runtime_camera test_blacksight |
| Restricted cameras unchanged | 0x11c/0x13c/0x112c/0x50c/0x31c/0x32c closed (unit); Examine 1 applied net +0.138230, Take Cover net -0.241903 ADS -0.103673, unarmed zoom 0 applied (= baseline, NM-5AB control identical) | E-R7 |
| NM-4.4 lockout | longest unmoved <= 1 frame, unanswered window 1 frame (60/60/30 fps) | r1r44osc60a/60b/30 |
| Unit/mutants/build | host + chroot build.sh --test all pass (identity step fails in chroot, known); MinGW camera test under Wine pass; 4/4 mutants killed | nm5r1/build-r1.log, wine-2717a38.log |
| Kit verification | PASS 4 steps (saved native -> F1 Legacy + 110% saved; saved legacy; launch options), identities ok; step 2 activation.txt kept the previous launch's line (boot log correct; launcher reporting quirk) | owner-test-nm5abr1/verification-20261213T023004Z |
| Covered ADS after Blacksight, repeated Blacksight in one run, settings change / live switch after Blacksight, F1 persistence with candidate, Insert/R3+L2/controller | NOT TESTED headless (meter allows one Blacksight per run; code paths unchanged); owner checklist | |
| Native Windows | NOT TESTED | |

## NM-5AB-R2 validation matrix (2026-12-13; runtime ELF 29ff87b6 + libps4gpu 1e51fd44, b62b5b3)

| Check | Result | Evidence |
| --- | --- | --- |
| NM-5AB-R1 physical acceptance | owner 10/10 (observation); session authenticated | owner-test-nm5abr1/sessions/20261213T024358Z-saved |
| Uncovered throw aim, R1 runtime | gate closed, 0 applied (owner + headless) | E-S1, r2f_r1base60 |
| Uncovered throw aim, candidate | gate open; X 1:1 at 60/30 fps; Y applied; entry blends admitted | r2f_cand60, r2f_cand30 |
| Game permits aiming there | legacy stick drives the integrator (step = dyaw) | r2f_legacy60 |
| Rifle ADS and look after a throw | applied as before | r2f_cand60 |
| Closed profiles (restricted, cover w/o aim bit, other bits/parameters, post-Blacksight release) | closed (unit) | test_throw_aim |
| Unit / build / Windows compile | host + chroot build.sh --test pass; MinGW/Wine camera test pass; 5/5 mutants | nm5r2/build-r2.log, wine-b62b5b3.log |
| Covered throw, cover<->open while throw-aiming, smoke grenade | NOT TESTED headless (owner checklist) | |
| NM-4.4 lockout, NM-4.2 replays, underground, Blacksight on R2 runtime | NOT RE-RUN (change limited to exact 0x0c/-0.80; R1 evidence applies) | |
| Kit verify.sh | NOT RUN (accelerated handoff); identities and manifest checked | owner-test-nm5abr2/KIT-MANIFEST.sha256 |
| Owner physical test | 5/6 (owner observation); release pause reported, settled grenade aim 353/353 eligible, 292 applied | authenticated session 20261213T034659Z-saved |

## NM-5AB-R3 targeted validation (CP-043/044; ELF fbe8ecff, libps4gpu 1e51fd44)

| Check | Result | Evidence |
| --- | --- | --- |
| Conventional weapon entry on R2 | 15 of 16 complete open-weapon entries after 78 s shut entirely; those 15 began below 2% aim weight | same authenticated owner trace, `$E/nm5r3_transitions.py` |
| High-refresh floor regression | PASS: weapon and stale-marker entries wait, then apply both axes at the existing blend scale; negative profiles stay closed. Same suite against R2 code fails four new assertions | Linux `runtime-camera-test`, `out/nm5abr3.SV3100/r2-regression.log` |
| Grenade release, owner R2 | Both releases eligible throughout (39/39, 59/59); second starts with 17 eligible but unapplied updates; cannot localize reported pause | trace 81.436 s, 84.544 s |
| Grenade release, R3 replay | 43/43 blend updates applied under continuous motion, first-update committed yaw +0.01738 and pitch -0.00348 rad | `measure/r3candidate120-20261213T040324Z`, 245.242 s |
| Entry after sustained high-refresh rotation | NOT resolved across all entries: two rifle entries stayed pending (0/35 applied per blend); original extrapolation rejects moving `a0`, not a closed chain. Grenade re-entry in the same run also waited for settled aim | same replay, 253.154 s and 255.154 s (rifle), 244.351 s (grenade) |
| Protected behavior | Camera unit guards (cover, unarmed zoom, Examine, restrictions, Blacksight, throw aim, live ADS) pass. GPU, F1, persistence and cheat paths unchanged; prior campaigns not repeated | runtime-camera-test; identical GPU hash |
| Owner kit | PASS: receipt, kit/session manifests, headless saved-mode native activation and saved settings/cheats at boot. Timed smoke exit 124; not physical gameplay | `owner-test-nm5abr3/verification-20261213T040404Z.k9lx01` |
| R3 physical gate | Owner 6/7 (observations): stationary rifle entry, rotating rifle release, rotating grenade entry, grenade cancel, grenade throw/recovery, Blacksight/subsequent ADS PASS. Rotating rifle entry in combat FAIL; no lockout reported without enemies. | authenticated `owner-test-nm5abr3/sessions/20261213T042132Z-saved` (exit 0, 720.1 s, 22,784 records); CP-045 |

## NM-5AB-R4 targeted validation (source 9a8075be56, ELF 44b4853d, libps4gpu 1e51fd44)

| Check | Result | Evidence |
| --- | --- | --- |
| Immediate R3 adapter failure | Open-weapon chain pending until the last settled look `a0` can predict the aim endpoint. In the failing case the estimate stays outside the band. Two 35-update headless entries fully pending. Owner trace separately shows up to 33 consecutive pending updates (~275 ms). | `r3candidate120-20261213T040324Z`; R3 owner archive CP-045 |
| Moving rifle entry | Linux camera harness passes both-axis admission using a fixture combining R3's drifting `a0` with independently measured weapon blend fields. R3 fails nine new moving-entry assertions. Restore/release checks use the same suite. | `out/nm5abr4.oPP35H/runtime-camera-test`, `r3-regression.log` |
| Restricted and unrelated profiles | Camera tests pass Examine, unarmed zoom, cover, restricted flags, grenade and Blacksight cases. Alternate signature matches all 946 updates across 28 open entries, 0/350 partial and 0/1511 settled archived unarmed zoom. | `runtime-camera-test`; EXPERIMENTS, `nm5r4/CAPTURE-MANIFEST.sha256` |
| Retail Aim Assist On/Off | Setting persists across fresh launches. Matched ambush replays: two 35-update transitions per setting, 2 pending (~16–17 ms), no verified acquired target or long lockout. Small original angular correction occurs with Off in the directed replay. | `r4faston-20261213T044903Z`, `r4fastoff-20261213T045333Z`, `r4driftoff-20261213T045900Z` |
| Legacy/stick comparison | Guest still turns from stick while the diagnostic native gate is pending; no physical pad validation. | `r4legacy-20261213T044241Z` |
| Enemy condition and assist cause | Unresolved upstream. No controlled enemy-free fixture or verified off-target/near-target or acquisition-state comparison. Owner observation remains the physical hypothesis, not proof of assist. | authenticated R3 session, EXPERIMENTS |
| Protected controls | No changes to F1, settings, pad, cheat or GPU code. R3 accepted paths not subjected to a new full campaign. | `9a8075be56`, matching GPU hash |
| R4 focused fast sweep (retail Off) | 34/35 and 35/35 rifle blend updates applied; one (8.5 ms) and zero initial blocked updates. First entry still fails the old frozen-anchor estimate after the aim flag appeared. Second first-update commit yaw +0.07657 rad, pitch −0.00425 rad. Grenade release 43/43; artificial fast grenade re-entry still blocked through blend as on R3. Exit 0. | `r4candidate-20261213T050756Z/transitions.txt` |
| Isolated R4 `./play` smoke | Kit and session manifests, receipt, five identities, confirmed native activation, same saved 125%/1.00x/invert off before and after, three saved cheats reported applied at boot. 20 s watchdog exit 124 as expected. | `owner-test-nm5abr4/verification-20261213T051223Z.yd6cMl` |
| R4 physical telemetry | Authenticated session exit 0; 4,096 records over 124.8 s, 687 base rifle ADS frames with 493 applied, eight entry blends 217/217 admitted. Trace does not tag retail toggle/target state or independently identify the grenade and Blacksight passes. | `owner-test-nm5abr4/sessions/20261213T053443Z-saved`, CP-050 |
| R4 owner acceptance | 10/10 PASS: rotating rifle ADS without enemies; with enemies outside aiming region; near enemies with retail On; near enemies with retail Off; horizontal and vertical ADS; rapid release/re-entry; grenade aim/cancel/throw; Blacksight/subsequent ADS; F1 Controls/live sensitivity; F1 hot cheats. | Owner report, separate from trace, CP-050 |

## NM-5AB-R4A validation gate (authorized, backend proof first)

Retail On/Off persistence is not proof of conventional-only camera behavior. Verify the
real setting setter and consumer, live application without restart or checkpoint reload,
and effective device ownership first. Do not ship an inert control or generic camera
suppression. After backend proof, require
actual native mouse and physical-controller behavior with Off/Auto/On, legacy mouse, device
switching without oscillation, near-target ADS in every supported mode, grenade/Blacksight/
restricted cameras, F1 capture, runtime.ini restart persistence, older configs and Restore
Defaults. Default Auto for Aim Assist, public mouse mode remains Legacy. Off may not mask
an ADS entry defect. This gate precedes NM-5C; NM-5D shares the runtime.ini preference.

| Backend check | Current result | Evidence |
| --- | --- | --- |
| Stock hot propagation | PASS for the original settings menu: Off and On reached the same player input settings object in resumed gameplay in one process; no reload. Both stock camera terms were zero before filtering in that run, so no causal target-strength comparison. | `nm5r4a/retail-live-20261213T055305Z.d5JpE0`, CP-053 |
| Conventional terms distinct from generic corrections | Stock `input+0x300/+0x304` observed nonzero in prior On rifle captures, zero in directed Off. Different facing/target conditions: not a controlled On/Off replay. | EXPERIMENTS, `$E/nm5r4a/STOCK-ASSIST-EVIDENCE.md` |
| Live F1 application (game side) | PASS headless: with `aim_assist=0` loaded at start, 23 rifle updates had actor terms `1,0` and snapshot `0,0`; after F1 On in the same process 24 updates `1,0` → `1,0`. Retail bit unchanged (game On). | `nm5r4a/r4a-legacy-gdb-20261213T070536Z.EzovCf` |
| Live F1 application (decisions) | PASS headless legacy: Auto with controller, game On: 55 term updates copied; F1 Off: 18 zeroed, one process. Native: Auto 11 in-scope updates off, Off off, On on, live. | `r4a-legacy-20261213T064930Z.cl9tsH`, `r4a-native-20261213T071137Z.OHolX5` |
| Ownership | Headless: stick drift (`rx=150 ry=110`, 3 s) claimed nothing; every owner change paired with a scripted L2 press (controller) or applied mouse motion (native); F1, legacy mode and the Blacksight hand-off never claim (unit tests with real pad samples and the camera hook). Physical 8BitDo switching not yet exercised. | same, `tests/test_runtime_aim_assist.c`, `tests/test_pad.c` |
| Coexistence with the native adapter | First native run refused the override (camera patches inside the hashed controller); fixed by install order, invariant tested; native run then installed both. | `r4a-native-20261213T065429Z.clbz9h`, `58963b7` |
| Persistence and old configs | runtime.ini `aim_assist` saved on F1 close and loaded at start (`F1 mode Off`); missing/invalid → Auto; carried by Play (`RUNTIME_OWNED_SETTINGS`). | `tests/test_mouse_settings.cpp`, `tests/test_order1886_f1_persistence.py`, gdb run above |
| Unit / build | Aim Assist stub ABI (aligned and offset stack), synthetic reader patched and executed, refusals write nothing, policy/scope/ownership; pad evidence; camera native evidence; settings; launcher. Ubuntu 24.04 clang 18 build root and host clang/gcc; MinGW compile of the new sources. Three camera mutants whose sed no longer applies are stale at HEAD (pre-existing). | `5d76baf` |
| Physical owner gate — telemetry | Final session `owner-test-nm5abr4a/sessions/20261213T084549Z-saved` (`42ee88f`): 145.9 s, exit 0, manifest `d3e1cd56` verified, 6/6 identities, NATIVE ACTIVE + AIM ASSIST LIVE, Aim Assist Off throughout with 783/783 in-scope terms zeroed, native owner from 66.7 s; F1 Mods health, one-hit kill and throwables switched live; saved mouse settings unchanged. Earlier: `20261213T074113Z-saved` Off, 7,749/7,749 zeroed. | CP-060 |
| Physical owner gate — owner report | Owner: latest session worked correctly, including grenades; "works so good" earlier; accepts the R4A candidate for continued development (not a full stepwise checklist). Steps 14/15 passed. | CP-055/057/060 |
| Not individually executed → NM-6 matrix | Native Auto/On; controller on, switching and drift; Legacy Mouse; game setting Off with F1 Auto/On; Restore Defaults → Auto; restart persistence of a changed choice; F1 sliders live; Blacksight → ADS and grenade aim/cancel stepwise. Required before release; not marked verified. | CP-060 |
| Accepted candidate | `42ee88f279`, ELF `b8aeb763`, GPU `07b8e466`, wrapper `7d368b75`, KIT-MANIFEST `6d1c60a3`; protected `protected-nm5abr4a-accepted-42ee88f` (IDENTITY digest `4cbed702`). | CP-060 |
| Infinite throwables (found during the gate) | FIXED `42ee88f`: the throw function `0x6e7ae0` emptied the hand at `0x6e7b82` with an empty reserve; exact 11-byte nop added. Owner-run gdb sessions: cheat on, 15 aimed throws all kept in hand 1 (owner: "works now as expected"); cheat off, a throw empties the hand normally (1 → 0). | `owner-test-nm5abr4a/diag-20261213T083146Z-fix42ee88f`, `diag-20261213T083838Z-pickup`, CP-057/058 |
| Frag pickup (internal note) | Once seen with all mods off (count stayed 1; no game write). Not reproduced in the latest owner test; root cause unconfirmed; investigation deferred. Not a public known issue. | `diag-20261213T084152Z-pickup2`, CP-058/060 |

## NM-5C original menu desktop calibration (CP-066)

| Check | Result |
| --- | --- |
| Guarded wrapper install | Synthetic wrappers execute and preserve the guest call; bad hash/prologue/space refused without writes. Retail range hash and six prologues match statically. |
| Host pointer and pad | Focused menu, viewport, stub, pad mapping/ABI, camera and Aim Assist tests pass. Covered: bars and band transforms, click position, dropped edges on page/focus/viewport changes and pad evidence isolation. |
| Build and kit | Ubuntu 24.04 runtime and GPU binaries built; chroot could not resolve linked-worktree Git metadata, so the receipt was created on the host. Calibration kit manifest and packaged `--runtime-info` passed. |
| Physical original menus, `99bf34c365` | Owner PASS: cursor main/pause and hides on resume, hover, wheel, right click, Settings, Chapter Select, F1, keyboard/controller, Alt-Tab. Fullscreen appearance FAIL; gameplay camera recovery NOT TESTED. Session `20261213T100739Z-native`, 661.6 s, exit 0, six identities, manifest `ebef3a47`; trace reports 24 left clicks with no emitted action and no native camera motion applied. |
| Wayland display, `90ceec35b9` (CP-067) | Production frontend, no guest, KDE 125%: Borderless and Fullscreen both use 2560×1440 drawable and Vulkan extent, logical 2048×1152. Former SDL window/mode flags used the logical-sized drawable. No change to hit-tests, menu actions or camera capture policy. |
| Physical display follow-up, `90ceec35b9` (CP-068) | Owner PASS: fullscreen visuals, wheel/back, F1 and Alt-Tab. Hover FAIL. Cursor hiding, actual native look and ADS after resume NOT TESTED. Session `20261213T102722Z-native`, 762.0 s, exit 0, seven identities, manifest `2703c49d`. Preserved alongside the working CP-066 hover run. |
| Hover correction, `a3919a361c` (CP-069) | The first `OpenMenu(2)` dropped six rows already supplied by Text/Add. Offline replay at unchanged stage coordinates: 0/66 old hits, 65/66 fixed hits, one outside. Linked pointer+menu regression selects the target row at 100/125/150/200% with real title build order; letterbox/crop, resize, mode changes, outside bounds, wrapper close behavior, pad, camera and F1 settings checks pass. |
| Physical title retest, `a3919a361c` (CP-070) | Owner PASS: first-open/accurate title hover, fullscreen, wheel/back, native look on both axes, ADS after menus, F1 and Alt-Tab. Pause hover and cursor hiding after resume FAIL. Session `20261213T105711Z-native`, 110.1 s, exit 0, seven identities, manifest `aa75c160`. |
| Pause and cursor correction, `474dbc1e8b` (CP-071) | Both pauses registered rows and reached the hit-test. Correct movie placement gives 17/23 hits vs 7/23 on the same stage points. Repeated transition, pointer, hook, native/legacy mouse, pad, camera, Aim Assist and F1 persistence checks passed. Virtual KWin frontend with test-supplied focus confirmed SDL relative/cursor flags and neutral resume, not desktop visuals. |
| Physical pause/cursor gate, `474dbc1e8b` (CP-072) | Owner 12/12 PASS and authorized native left-click. Session `20261213T152404Z-native`, 343.1 s, exit 0, seven identities, manifest `dcc17242`. Twelve pause open/close pairs and 569 applied ADS samples; no synthesized accepts. Protected non-click source, binaries and session retained. |
| Click candidate, `b6a0b0df5e` (CP-074) | Nine hook sites verified in a copy of the retail image. CP-071 mirror replay agrees on 660 stage points and highlights. Focused menu activation/disabled/hidden/fade/chapter/scroll tests, viewport mapping, SDL ownership, key/pad, Aim Assist, native camera, and F1 persistence passed. A no-guest Wayland test with focus supplied confirmed one click, no held/double-click fire on Resume, no confirmation click-through and overlay isolation. |
| Physical left-click gate (CP-075) | Owner **16/16 PASS** including Continue/chapters, settings categories, confirmations, held/double-click Resume, off-row clicks, look/ADS and input compatibility. Source `b6a0b0df5e`; authenticated `20261213T155209Z-native`, 189.3 s, exit 0, seven identities, session manifest `a3f74bcc`. Telemetry shows title/pause/settings accepts, chapter/confirmation page opens (not their own accept pulses in this trace), five off-row refusals and 818 applied native look samples (103 ADS). Preserved kit, source and session: `$E/nm5c/protected-click-b6a0b0d` (manifest `3cfe01fa`). |

## NM-5C-S original special controls (CP-078)

| Check | Result |
| --- | --- |
| Retail inventory | Audio volume 0–10, Controls sensitivity 1–10, separate Display Gamma 0–10. Verified boolean/choice fields use stock Left/Right, with no separate drawn row arrows. Language footer has authored action hitboxes. The initial Gamma and chapter-arrow dispatch inference was wrong (see R1). No standalone Brightness or general control-remapping dialog established. |
| Focused coverage | Menu mirror, hook ABI, selected/disabled/hidden widgets, range and acknowledgement pacing, rapid drag and release, chapter endpoints/locked checkpoints, and pointer reset across viewport, generation and focus. SDL mapping at 100/125/150/200%, title and repeated pause, pad ABI/key maps, capture/click-through, native camera and Aim Assist, and 15 F1 persistence cases passed. `nm5c/check-special.pTchAn.log`. |
| Retail identity/refusal | 11 verified wrappers, including signed/unsigned value and chapter registration; invalid range hash leaves all entries unchanged. Retail image copied into host memory for inspection, no guest execution. `nm5c/retail-special.7qX1Yo.log`. |
| Build and isolated kit | Source `32d7714e06`, ELF `1be04147`, GPU `e0bd4ea5`, wrapper `7d368b75`, manifest `1900b60e`. Ubuntu 24.04 binaries built; host generated the clean-source receipt after the chroot could not resolve Git metadata. All 783 kit files, `./play --help` and `--runtime-info` verified. `nm5c/build-special.UCHMlb.log`, `nm5c/kit-special.K40uuv.log`. |
| Owner desktop gate (CP-079) | **14/16 PASS**. Gamma click/drag and previous/next chapter arrows failed. Owner passed volume, sensitivity, bounds, supported arrows/toggles, Language, persistence, normal navigation, pause/Resume, look/ADS, controls and fullscreen/focus. `20261213T162752Z-native`, exit 0, 325.0 s, seven identities, session manifest `f8a20c69`. Trace records 147 applied look samples but no ADS frames; ADS pass is the owner report. Protected `nm5c/protected-special-32d7714e/` (manifest `aaee7eb7`). |

## NM-5C-S-R1 focused Gamma and chapter-arrow gate (CP-080)

| Check | Result |
| --- | --- |
| Failure isolation | Gamma published initial value 5; five accepted mouse adjustment requests produced no update. All seven traced next-arrow clicks immediately changed the checkpoint highlight; independent chapter navigation did produce chapter IDs. Verified inputs for both corrected paths are Left/Right, not Up/Down. `nm5c/r1-owner-trace.3fWmeO.log`; `nm5c/r1-stock.O2weM7.log`. |
| Gamma application | R1 follows the authored track and 10×10 thumb. An isolated probe executing the verified retail input/setting path with synthetic input (not gameplay) proved the live value and renderer field change for clicks, drags and both endpoints. The stock Cancel branch restored the starting setting and Confirm retained it. Serializer reads the same live value; desktop preview and save/reopen still require owner verification. `nm5c/r1-gamma-probe.o9TDq8.log`; `nm5c/r1-gamma-consumers.LXXr1d.log`. |
| Regressions | Menu mirror/hook, chapter direction/endpoints/locked checkpoint and no held activation, volume/sensitivity, hover/standard click, viewport/transitions, pad, ownership and native camera tests passed. No ownership, renderer, fullscreen or stock confirmation changes. `nm5c/r1-check.8aHcmL.log`. |
| Build and focused owner gate | Source `1031653746`, ELF `42e78722`, unchanged GPU `e0bd4ea5` and wrapper `7d368b75`, manifest `0cbce385`. Compiled in the Ubuntu build root, receipt bound on host; 783 files, `./play --help` and `--runtime-info` verified. `nm5c/r1-build.4c18fX.log`, `nm5c/r1-kit.xYRxpu.log`. |
| Owner acceptance (CP-081) | **12/12 PASS**; Gamma click/drag, visible change, endpoints, Cancel/Confirm, both chapter arrows without activation, volume/sensitivity, ordinary navigation, look/ADS. Authenticated `20261213T164543Z-native`, 302.0 s, exit 0, seven identities, session manifest `de5981a5`. Trace records fourteen Gamma updates (3–10 observed), two next and one previous arrow with chapter IDs 0→1→2→1, no chapter accepts. Visible effects, exact minimum, cancel/save-reopen and look/ADS are owner reports where not independently captured; camera trace empty. Protected at `$E/nm5c/protected-r1-1031653746/` (`510bb923`). NM-5C closed; NM-5D authorized. |

## NM-5D launcher integration (CP-083)

| Check | Result |
| --- | --- |
| Configuration | Fresh, legacy launcher-only keys (migrated), invalid values (defaults/clamps) and unknown keys (kept) covered by `tests/test_order1886_launcher_controls.py`, F1 persistence, menu-import and plumbing tests (80 Python tests OK) and `tests/test_mouse_settings.cpp`. `nm5d/check.HnQfZ0.log`, `nm5d/f1-runtime.wkozoH.log`. |
| Launcher build | Go tests including Python session-lock interop PASS (`nm5d/go-tests.XDK0hf.log`); Linux package from clean `1bf761a61b`, portable smoke PASS (`nm5d/package-build.yPUX7L/package.log`). Runtime ELF unchanged `42e78722`. |
| No-game UI probe | Shipped frontend + packaged frozen worker, throwaway state: Native/150/80/On saved to runtime.ini, reload shows effective ADS 120%, Restore Control Defaults → 100/60/off/Auto with mode unchanged; packaged launcher `--worker-smoke` PASS. `nm5d/ui-probe-20261213T183039Z`. |
| Physical owner gate — owner report (CP-084) | **8/8 PASS**: launcher interface, all Controls configurable, Play through the launcher, F1 reflects launcher values, live F1 changes, launcher reflects F1 after shutdown, relaunch persistence and effect, Restore Control Defaults preserves unrelated settings. |
| Physical owner gate — telemetry (CP-084) | Kit `598393e9`: one launcher-started boot `20261213T183747.500735Z`, 31.3 s, exit 0, normal close; Native requested = effective; start values 125%/1.00x/invert off/Aim Assist Off; live F1 ADS 2.00x saved to runtime.ini (13:38:17) and not overwritten by the still-open launcher. No second boot or launcher reopen was recorded, so launcher-configured-values-in-F1, reopen/relaunch persistence and desktop Restore Defaults rest on the owner report plus the automated UI probe. Protected `nm5d/protected-nm5d-1bf761a/` (IDENTITY `72802d35`). |

## NM-6 final Linux qualification (CP-086)

[Consolidated matrix](NM6_QUALIFICATION.md): requirement-level automated and owner evidence,
revision/identity boundaries, outstanding R4A tests, and packaging/version decisions.
Clean Ubuntu 24.04 package and focused input/launcher/receipt checks passed. Source
`ff5d22daf5`, kit manifest `326fc875`; archived broad-host Python run not green.
Owner later reported **17/18 PASS** with launcher/F1 round trip NOT TESTED and a separate
repeated chapter click defect; general menu navigation is partial (CP-087).
No NM-7, Windows validation, or publication authorized.

## NM-6-R1 repeated chapter navigation (CP-088–090)

| Check | Result |
| --- | --- |
| Authenticated owner session | CP-087: `20261213T204348.090161Z`, 120.45 s and exit 0. Native effective, Aim Assist/camera/menu hooks installed; owner pass list stands separately from the boot logs. No detailed assist, ownership, camera or chapter events recorded. No NM-6 launcher/F1 round trip. |
| Stock chapter path | Byte-identical copied saves versus CP-081; the earlier stock directional actions were acknowledged 0→1→2→1. The engine applies progression and its own checkpoint reset. No new physical keyboard/pad navigation test. |
| Reproduced loss | No-game CP-086 packaged SDL frontend: first Right reaches the mirror; fresh clicks tagged 2 and 3 at the same arrow dropped in the window. Independent alternating edges work. Specific original owner click timing is unknowable from boot logs. `nm6/r1.HS9ZAM/repro.rL3k5y/frontend.log`. |
| Focused correction | `ca31bdfe7b`: carry grouped fresh left presses to the original enabled chapter arrows only; neither selectors nor confirmation use them. Keep the neutral sample after chapter value acknowledgement and retain all generation, focus and held-input guards. |
| Automated and package results | Menu/mirror/hook, SDL pointer/capture, pad, camera and Aim Assist plus 27 Python checks pass. Rebuilt Noble package portable smoke passes; frontend replay 10/10, including repeated both ways, bounds and no checkpoint accept. Python archive classification in the matrix. |
| Physical gate (CP-091) | Owner **9/9 PASS**. `20261213T212206Z-saved`, exit 0; 10 Next/9 Previous, 18 grouped, only horizontal actions from arrows, two left boundary refusals and a separate on-row accept. Camera: 502 normal/381 ADS applications. Launcher opened after diagnostic exit; no independent round-trip or Gamma confirmation. Aim Assist records Off only and none→Native once, not device handoffs or Auto/On. Exact tested candidate protected; see [matrix](NM6_QUALIFICATION.md). |

## NM-6-R2 pre-implementation audit (CP-092, deferred CP-093)

Read-only checks matched retail slot order, API registrations and resolved action blocks
in the accepted prepared image. No weapon-wheel implementation or R2 regression runs.
The unproven player equip acknowledgement and protected-state/lifetime boundary remain
future research. Owner deferred the feature; no R2A and no release dependency.

## v0.2.77 candidate

The [Linux matrix](NM6_QUALIFICATION.md) separates package checks and prior owner evidence
from live telemetry. [NM-7](NM7_WINDOWS.md) is a separate physical gate; neither a Linux
binary nor a Windows workflow run on the v0.2.76 baseline stands in for that gate.
