# NM-5B reproduction plan (proposed — requires supervisor authorization before execution)

Windows-first per brief §8. Diagnostic captures only, short by design; no benchmarking campaign.
All runtime work happens **through the normal launcher** with an isolated `user/` state copy
(never the player's own `user/order1886`, CLAUDE.md:32-33). Raw evidence outside Git under
`C:\Projects\order1886-nm5-evidence\<session-id>\`, sealed read-only with `SHA256SUMS.txt` per
`amm-recovery-checkpoint` rules.

## Phase 0 — zero-cost pre-checks (no launch)
Duration: ~10 min. Expected result: rules out trivial causes before owner time.
- Confirm the owner's working install shows Native badge (launcher Controls + F1 → Controls
  "Running now: Native"; `last-run.json` `mouse_startup.effective = Native`).
- Ask the owner (no instrumentation) two disambiguations per scenario:
  R01: in the scoped tutorial — does the *view* not move at all, or does it move but the tutorial
  prompt never completes? Does the **controller stick** turn the scoped view? Does **Legacy mouse**
  (launcher switch, restart) turn it?
  R02: same three questions for the monocular.
- Stop condition: answers arrive; if Native was never actually effective there (H7), reclassify.

## Phase 1 — staged diagnostic kit (authorized after Phase 0)
Duration: ~40-60 min agent time.
- Build from this worktree `bash build.sh --test` (native checks must pass; record raw logs).
- Stage a kit copy under `C:\Games\order1886-nm5-diag\` with its own `user/` copy (save COPY +
  fresh shader cache dir), sealed manifest; identity gate: exe DLL SHA-256 list recorded.
- Diagnostic env is passed via the kit's launcher-side config (the launcher strips inherited
  `ORDER1886_*`, CLAUDE.md:62-63); set `ORDER1886_NATIVE_MOUSE_TRACE` (file under the session dir)
  and `ORDER1886_MENU_TRACE` on; **no production binaries change** (trace switches already exist).
- If Phase-0 answers point at the scope third weight, request authorization for one
  diagnostic-only trace extension (record `b[2]` in the trace pad word); never shipped (H2).

## Phase 2A — NM5-R01 Tesla rifle tutorial (human-assisted, owner drives)
Budget: 25-35 min owner time, hard stop 40 min.
1. Owner launches the kit, selects Chapter II *Amongst Equals* → Scene 2 *A Great Mind*.
2. Owner explores the laboratory and progresses the prerequisites **including the TS-27
   inverter/rectifier demonstration** until the rifle aiming interface appears. The agent must not
   restart the scene or discard the reached state; the only agent action during play is starting
   and stopping trace captures.
3. Owner explicit confirmation: "at the sniper tutorial" → capture window begins.
4. Scripted probe sequence (≈ 90 s, each step F9-separated ≥ 2 s per project convention):
   a. mouse-only look, unscoped (5 s) — control;
   b. aim down the telescopic sight, hold, mouse horizontal then vertical (10 s);
   c. scope out/in, repeat once;
   d. physical stick turns the scoped view (10 s) — if available;
   e. F1 open/close once during the scoped state (badge + capture handoff evidence).
5. Stop conditions: tutorial state lost (skip forward only with owner consent — do not classify
   unreproducible for inaccessibility); runtime crash (kill + dump path recorded, session sealed);
   trace file hits the 500 000-record cap (bounded by design, note truncation).
6. Seal session dir + `SHA256SUMS.txt`; agent analysis: does the trace show per-update records with
   unadmitted flags/a0 during (b)? (⇒ H1/H2) silence with idle hand-off (⇒ H3) or admission with no
   view motion (⇒ wrong target / H5).

## Phase 2B — NM5-R02 TS-28 Monocular
Budget: 15-25 min owner time (Chapter III *Inequalities* → Scene 6 *The Eyes in the Sky* via
chapter select, which lands deterministically, CLAUDE.md:67-69), same capture discipline.
Probe: a-c same around the monocular state; add: during monocular, briefly return the view to
normal (if the sequence allows) to test H6 restore. Independent of 2A findings until compared.

## Phase 3 — A/B leg (only if 2A/2B showed the defect)
- One Legacy-mode run per scenario (launcher Native OFF, restart): expected — mouse drives the
  stick; records which views the stick actually steers. Discriminates H1 vs H3/H3-strict.
- One trace-only (`ORDER1886_NATIVE_MOUSE=trace`) run per scenario if a re-look at the *would-be*
  native additions is needed without consuming owner gameplay time again.

## Deliverables / decision points
- `session-*-analysis.md` per capture + updated hypothesis register; stop at the root-cause gate:
  no production patch (NM-5C) until a cause is evidenced and supervisor authorizes it.

## Owner interaction required (total ~50-75 min across 1-2 sittings)
Drive to the tutorial (2A step 2), explicit confirmations, scripted mouse/stick steps, Legacy
switching in the launcher, and the Phase-0 verbal disambiguations. Everything else is agent-side.

## Resource guards
Single game session at a time; no overlap with the independent v0.2.80 qualification campaign or
CLARITY runs; kit paths exclusive to `order1886-nm5*`; original saves/shader caches untouched
(copies only); every interrupted/invalid run recorded, not deleted (owner rule).
