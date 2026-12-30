# v0.2.87 Final Release-Readiness Checklist & CI Plan

## Current checklist (2026-12-30)

- [x] Linux CI (`52684993361`) and RX 9070 XT qualification accepted.
- [x] Windows PGO profile retrained on the final source, 0.001% discarded.
- [x] Windows rc3 built, tested and compared with RC2 ([report](V0287_RELEASE_QUALIFICATION.md)).
- [x] Owner played rc3 and accepted it (2026-12-30).
- [x] Owner allowed the push to `ci/v0.2.87-linux-check`.
- [x] Release notes written as "v0.2.87 — PROJECT FORGE" and checked against the reports.
- [x] CI passes on both platforms: Linux `52712433434`, Windows `52744883655` (details at the top of [HANDOFF.md](../../HANDOFF.md)).
- [ ] Owner allows the merge and the `v0.2.87` tag.
- [ ] Owner approves the `release` environment after checking the draft.

The rest of this file is the plan of 2026-12-29, before Linux was tested.

**Date:** 2026-12-29  
**Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer`  
**Runtime Source:** `97ed8dfa` (qualified Windows RC2, untouched)  
**Package Source:** `b7d3c519` (default-enabled FORGE launcher, untouched)  
**Pre-Prep Branch HEAD:** `9baffad4`  
**Status:** **WINDOWS RC2 COMPLETE & OWNER-CONFIRMED — STOPPED AT OWNER GATE (NO PUSH / TAG / RELEASE)**

---

## 1. Preserved Windows RC2 Artifacts (Verified Unchanged)

| Artifact | Path | SHA-256 |
|---|---|---|
| **RC2 Portable Package** | `C:\Projects\order1886-forge-evidence\release-v0287\rc\order1886-win-x86_64-v0.2.87-rc2.zip` | `df44e196bf198e50ac8128e3fb3a17e77db1504657b4f21d6f221cf89f9f05ec` |
| **RC2 Runtime Binary** | `...\rc\kit\The Order 1886\bin\order1886-runtime.exe` | `fd10fefcef79d5d5d94ab16a1a8dec225835563600dd5245fafee600be499f7f` |
| **Windows PGO Profile** | `gpu/profiles/windows/order1886-clang-23.1.6.proftext` | `50c569916d8c1b0e47fe598fbce4f8c3fa2f0b64537f75a95b3e0efb3692d7ee` |

Owner gameplay report: **confirmed improved smoothness and reduced stuttering** on Windows RC2.

---

## 2. Default Configuration & CI Contract Audit

| Check | Status | Details |
|---|---|---|
| **FORGE Renderer default** | **PASS** | ON by default via launcher (`forge_renderer` -> `ORDER1886_FORGE_RENDERER=1`); rollback via *System > Advanced* or `--forge-renderer 0`. Verified by `tests.test_order1886_graphics_wiring` (8/8 PASS). |
| **Lock-free constant copies** | **PASS** | ON by default in runtime; live rollback bit 60 (`ORDER1886_TOGGLE_FILE`). |
| **Experimental switches OFF** | **PASS** | `PREP_WORKERS`, `COMPUTE_PIPE`, `NATIVE_FRAME_PACING`, `WAKE`, `BACKGROUND_WARMUP`, `PARALLEL_WARMUP`, `DEFERRED_READBACK` all default to `'0'`. |
| **Existing features preserved** | **PASS** | F1 (5 tabs), F7–F10, TSR/DLSS/FSR 3.1/FSR 4, Native Mouse, audio, framing, CLARITY fixes, P1-5 immutable SRT walker fix, clean exit path (`97ed8dfa`). |
| **Linux PGO release gate** | **PASS** | `.github/workflows/order1886-go-linux-package.yml:118-122` fails any **tag** build without `gpu/profiles/linux/*.proftext`; non-tag branches build LTO-only with a warning. |
| **LTO/PGO verification script** | **PASS** | `packaging/linux/order1886-verify-lto.sh` checks `ORDER1886_LTO=ON`, `ORDER1886_PGO={off,use}`, `ar`/`ranlib`, `-flto` and `-fprofile-use=` on every `ps4gpu` object, and rejects `LTO unavailable`. |
| **Windows PGO & CI contract** | **PASS** | `order1886-go-package.yml` pins Clang `23.1.6`, runs `ORDER1886_LTO=ON ORDER1886_PGO=use build.sh --test`, verifies `runtime-build.json`, builds DLSS bridge, runs `order1886-go-build.ps1`, and runs the v0.2.70 updater gate. |
| **Workflow YAML syntax** | **PASS** | All 6 `.github/workflows/*.yml` files parse cleanly via `yaml.safe_load`. |
| **Contract unit tests** | **PASS** | `test_order1886_graphics_wiring`, `test_runtime_build_identity`, `test_order1886_packaging_coverage` — **22/22 PASS**. |
| **Minor note** | INFO | `order1886-go-package.yml` manual `workflow_dispatch` defaults `package_version` to `v0.2.18`; `order1886-release.yml` overrides it with `${{ github.ref_name }}` on tag builds. |

---

## 3. Release Content & Privacy Audit

- **RC2 Zip (`order1886-win-x86_64-v0.2.87-rc2.zip`, 750 entries):** **CLEAN** — 0 savedata, 0 `.ini`/`.env`, 0 `.profraw`/`.profdata`, 0 credentials/keys/tokens, 0 logs/dumps. (The 2 `trophy` substring matches are legitimate launcher scripts `order1886_trophy_history.py` and `order1886_trophy_text.py`.)
- **Git tracked files:** **CLEAN** — 0 `.profraw`, 0 saves, 0 `.ini`, 0 keys/tokens/bundles. (`gpu/profiles/windows/order1886-clang-23.1.6.proftext` is the intentional versioned Windows PGO text profile.)
- **Private handoff materials:** `oth-save-master.tar.gz` and `owner-B-user.sha256` remain strictly outside Git in `C:\Projects\order1886-forge-evidence\release-v0287\`.

---

## 4. Native Linux Volunteer PGO & Qualification Kit

Prepared locally outside Git (zero saves, game data, or credentials):
- **Directory:** `C:\Projects\order1886-forge-evidence\release-v0287\linux-volunteer-kit\`
- **Contents:**
  - `VOLUNTEER_GUIDE.md` — Ubuntu 24.04 container build (matching CI Clang 18), host multi-chapter PGO training (`ch0`/`ch1`/`ch3`, strictly excluding OTH & street), `llvm-profdata merge --text` normalization, AMD/Mesa RADV functional checklist, `VAL=1`, 8-thread `taskset -c 0-7`, 30-min OTH soak, and `BENCH-CH06-S01-OTH` benchmark procedure.
  - `collect_linux_report.sh` — read-only hardware/Mesa/kernel/build-receipt/`dmesg` collector.
  - `oth_linux.py` — standalone Linux OTH benchmark runner.
  - `SHA256SUMS.txt` — integrity checksums for the kit.

---

## 5. Proposed GitHub Actions Linux CI Branch & Commands (DO NOT RUN WITHOUT OWNER APPROVAL)

To exercise `.github/workflows/order1886-go-linux-package.yml` on GitHub Actions (LTO-only Linux build + CPU tests + Go launcher + PyInstaller worker + portable tarball smoke; **does NOT trigger a release or tag**):

- **Proposed CI branch name:** `ci/v0.2.87-linux-check` (branching from the docs-final commit on `research/forge2-renderer`)
- **Commands (for owner approval only):**
  ```powershell
  Set-Location C:\Projects\order1886-forge2
  git push origin HEAD:refs/heads/ci/v0.2.87-linux-check
  ```
- **What this triggers:** `The Order 1886 Go Linux package` workflow on `ubuntu-24.04` (builds `libps4gpu.so` + `order1886-runtime` with `ORDER1886_LTO=ON`, `ORDER1886_PGO=off` warning because no Linux profile exists yet, runs native CPU tests, builds Wails launcher + PyInstaller worker, and uploads `order1886-go-linux-package` artifact).
- **Files that will become public upon pushing `ci/v0.2.87-linux-check`:** The diff between `origin/main` (or `v0.2.86`) and HEAD — **142+ source, test, workflow, PGO profile (`gpu/profiles/windows/*.proftext`), and documentation files** (see `git diff --name-only v0.2.86..HEAD`). **Zero** private saves, game files, credentials, or `.profraw` files are included.

---

## 6. Final Release-Readiness Checklist

- [x] Windows RC2 package (`df44e196...`) & runtime (`fd10fefc...`) preserved and hash-verified.
- [x] Owner confirmed improved smoothness and reduced stuttering on Windows RC2.
- [x] FORGE renderer ON by default on Windows and Linux with rollback switch; `PREP_WORKERS` / experimental switches OFF.
- [x] Mandatory Linux PGO release gate verified in `order1886-go-linux-package.yml`.
- [x] Windows/Linux CI build, LTO/PGO verification, and packaging contracts verified (22/22 unit tests + YAML parse PASS).
- [x] Native Linux volunteer PGO training & testing kit prepared outside Git.
- [x] `README.md`, `CHANGES.md`, `docs/releases/v0.2.87.md`, and handoffs updated accurately (no Linux/AMD claims).
- [x] Release contents and tracked Git tree audited clean of private files, saves, credentials, and test dumps.
- [x] Verified recovery seal created (`C:\Projects\FORGE-V0287-FINAL-PREP-RECOVERY-20261229`).
- [ ] **Owner approval to push `ci/v0.2.87-linux-check`** for GitHub Actions Linux build/smoke verification.
- [ ] **External volunteer (or native Linux host) PGO profile** committed to `gpu/profiles/linux/` + real AMD gameplay/stability/OTH qualification.
- [ ] **Owner approval to merge & tag `v0.2.87`** (triggers draft release in `order1886-release.yml`; requires `release` environment approval).
