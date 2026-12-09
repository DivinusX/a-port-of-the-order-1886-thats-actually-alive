# v0.2.75 Release Recovery & Candidate Status (`PHASE2_STATUS.md`)

- **Branch / Worktree:** `release/v0.2.75` at `C:\Projects\order1886-v75-rc`
- **Previous Published Stable:** `v0.2.74` (`ba61e28`, `origin/release/v0.2.74` `cbf8f7e`)
- **Base Candidate Anchor:** `6432a55` (`pkg1-int-w2-final`, integrating `b2afe21` `pkg1-int-final` + W1 `2fe4582` + W2 `6432a55`)
- **Rejected Redesign Preserved Separately:** `feat/royal-archives-launcher` (`ac48d36` at `C:\Projects\order1886-royal-archives`)
- **Excluded Experimental Branches Preserved Separately:** `validation/p3e-v2-windows` (`61a61bd`), `perf/parallel-draw-recording` (`f348fa2`), `fix/runtime-boot-fault` (`a978be7`), experimental multiplayer (absent)

## Recovery & Release Milestones

| Milestone | Status | Notes |
|---|---|---|
| 1. Recovery and candidate identification | **DONE** | Worktree created from `6432a55`, submodules initialized, no active builds, prior worktrees preserved |
| 2. Complete implementation inventory and traceability matrix | **DONE** | Created `docs/verification/RELEASE_IMPLEMENTATION_MATRIX.md` (25 items audited) |
| 3. Resolution of verified integration discrepancies & release prep | **DONE** | Integrated `36f6a46` (`order1886_zip.py`), `703209b` (`--windows-only` support), `wails.json` `0.2.75`, and accurate release docs; original frontend 0 diff vs `v0.2.74`; tagged `v0.2.75-rc-prebuild` |
| 4. Clean rebuild and source-to-binary verification | **DONE** | `66/66` native PASS (`db835ea0...`), `spirv-val` `3/3` PASS, clean package `20261209T175942Z` (`68ad82b3...`, `source_dirty: false`), 10/10 original frontend files embedded verbatim |
| 5. Regression testing, runtime and package verification | **DONE** | Go suites PASS, Python `756` (0 new fails) + `92/92` targeted PASS, packaged original UI PASS, `v0.2.74->v0.2.75` updater gate PASS; live smoke hit host `error 1455` (`ERROR_COMMITMENT_LIMIT`), W1/W2 RTX 5050 evidence identical (`source_files_sha256`) |
| 6. Final release candidate report | **DONE** | Updated `RELEASE_IMPLEMENTATION_MATRIX.md`, created `V0275_LINUX_VALIDATION_HANDOFF.md` & `RELEASE_INTEGRITY_FINAL_REPORT.md`, tagged `v0.2.75-rc-final`, verified Linux transfer bundle; awaiting CachyOS validation & owner authorization |
