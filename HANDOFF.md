# Handoff

## ACTUALLY ALIVE — COMMUNITY INTEGRATION SAFELY SUSPENDED (CONSOLIDATE INTO PROJECT FOUNDATION) (2026-12-30)

- **Decision:** The owner postponed the standalone `v0.2.88` Community Update release and will consolidate its improvements into the upcoming **PROJECT FOUNDATION** release. **Do NOT merge, tag, publish, or close PRs #148/#149/#150.** PROJECT FOUNDATION will use a separate workspace and master brief.
- **Preserved independently recoverable release candidate:**
  - Branch `integration/v0.2.88-community` (includes `cb8dc0fc` Windows test fix and all 4 **Xarishark / Zacharias Xenakis** commits: `ef71fec6`, `3d1b1adf`, `8eb05305`, `1cb4e2f3` — authorship preserved).
  - Separate README branch preserved intact: `origin/docs/recomplauncher-badge` at `8efccf524a0ec570d2140ac9622c3042f34b0407` (PR #150, 4-line dark/light badge).
  - Qualified Windows package (CI-CP-003): `C:\Projects\order1886-v0288-community\out\order1886-go-package\20261230T172951Z\order1886-win-x86_64-v0.2.88-community-winqual.zip` (`SHA-256: c298d483f587b2b64a015a207293d107a12a457c2e880f576252ea492ea173f9`, reused qualified `v0.2.87-rc3` runtime `f7fcec7f…`, `750` files, portable smoke PASS, startup/shutdown smoke PASS).
  - Isolated owner-test launcher: `C:\Projects\order1886-v0288-owner-test\PLAY-V0288-COMMUNITY.cmd` (isolated copies of saves `691`, trophies `1`, settings/runtime.ini).
  - Verified recovery seals: `C:\Projects\CI-CP-003-WINDOWS-RECOVERY-20261230` (pre-suspension) and `C:\Projects\CI-CP-003-SUSPENSION-RECOVERY-20261230` (final suspension checkpoint).
- **Pending items to carry into PROJECT FOUNDATION (before closing PRs / releasing):**
  - Owner interactive gameplay test via `PLAY-V0288-COMMUNITY.cmd` (F1 overlay persistence, Native Mouse/ADS/aim assist, F7–F10 hotkeys, live DLSS/FSR 3.1/FSR 4 switching).
  - Actual RecompLauncher desktop app GUI qualification (not installed on either qualification host; owner approval required before installing).
  - Existing GitHub Actions runs on `984e99c2` (NOT duplicated or interrupted — all three were `queued` as of `2026-12-30T17:32Z`): `52792960368` (Linux pkg), `52792960471` (Go launcher preview), `52794844459` (Windows pkg). CI must re-verify on the tip containing `cb8dc0fc` (Windows `test_order1886_input.py` fix).
- **Community PRs (keep OPEN until final integration in public branches is confirmed):**
  - **PR #148** (`8eb05305`, `1cb4e2f3`) — thank-you message preserved:
    > Thank you, **@Xarishark** (Zacharias Xenakis), for expanding RecompLauncher integration and fixing the mouse-settings overwrite bug! Your commits (`8eb05305`, `1cb4e2f3`) are integrated into `v0.2.88` with authorship preserved. We added atomic temp-file + `fsync` + `os.replace` writes for `runtime-seen.sha256` and `settings.json`, last-line-wins canonical digest hashing across both launchers, read-only `session_lock()` contention fallback in `Worker.settings()`, and documented the 1280px minimum render width. Closing as incorporated once final integration lands.
  - **PR #149** (`ef71fec6`, `3d1b1adf`) — thank-you message preserved:
    > Thank you, **@Xarishark** (Zacharias Xenakis), for catching the Bazzite `/home` symlink issue and stopping the input inventory check from creating stray `shadPS4` folders! Your commits (`ef71fec6`, `3d1b1adf`) are integrated into `v0.2.88` with authorship preserved. We hardened `realGameDir()` (`1aa75dda`) to rewrite only the Linux `/home -> /var/home` prefix (keeping leaf symlinks and Windows junctions rejected by `safe_path()`), extended the temp `ORDER1886_GPU_USER_DIR` cleanup to the official Linux launcher (`7bf04f0e`), and preserved explicit caller overrides before env filtering (`d0c959bc`). Closing as incorporated once final integration lands.
  - **PR #150** (`8efccf52` on `docs/recomplauncher-badge`) — thank-you message preserved:
    > Thank you, **@Xarishark** (Zacharias Xenakis), for the clean dark/light RecompLauncher badge! We staged your commit (`8efccf52`) on a separate docs branch so it merges cleanly onto the minimal `main` README independently of functional changes. Closing as incorporated once merged.

## ACTUALLY ALIVE — COMMUNITY INTEGRATION (`CI-CP-003`, Windows Qualification, `integration/v0.2.88-community`), STOP AT OWNER GATE (2026-12-30)

- **Worktree:** `C:\Projects\order1886-v0288-community` (branch `integration/v0.2.88-community`, based on `984e99c2`). Separate README branch `origin/docs/recomplauncher-badge` (`8efccf52`) verified intact (4-line dark/light badge). **No push, merge, tag, PR close, publish, renderer edit, or PGO retrain performed.**
- **Existing GitHub Actions runs (NOT duplicated):** all three remained `queued` as of `2026-12-30T17:32Z`:
  - `52792960368` — *The Order 1886 Go Linux package* (`queued`, `984e99c2`)
  - `52792960471` — *Go launcher preview checks* (`queued`, `984e99c2`)
  - `52794844459` — *The Order 1886 Go package* (`queued`, `984e99c2`)
- **Real Windows test fix:** `tests/test_order1886_input.py` (`test_the_inventory_leaves_no_folders_behind_for_either_launcher`) patched `order1886.sys.platform` to `'linux'` for the Linux-expecting assertions — on Windows it previously failed because `order1886.input_catalog()` intentionally skips the temp override for the Windows official launcher without `RECOMPLAUNCHER=1`.
- **Completed Windows checks:**
  - Focused Python suite (after initializing `gpu/third_party/fsr-vulkan`): **102/102 OK** (`skipped=3`).
  - Go launcher tests (`go1.25.14`, `C:\Projects\order1886-npo-evidence\cp027-pkg\toolchain\go\bin`): **PASS** across all packages, including `TestTransactionRejectsStageJunction`, `TestLockedWindowsLibraryAutomaticallyRestoresPreviousVersion`, `TestStageVerifiedPackageAtUnicodePath`, and `TestActualPythonBackendLockBlocksGoUntilRelease` (`TestGameDirIsTheFolderBehindALink` skipped due to Windows symlink privilege).
  - Real NTFS junction check (`mklink /J`): `scripts.order1886_mods.safe_path()` rejected both the junction and child path (`ValueError: Links and reparse points are not supported`); normal files accepted.
  - Windows worker JSON-RPC round-trip (`settings.set` + `state.get` across official launcher and `RECOMPLAUNCHER=1`): **PASS** (`hdr_peak=1400`, `vsync=False`, `presentation_filter` round-trip for `dlss`/`fsr3`/`fsr4`, `FORGE_RENDERER=1`, `PREP_WORKERS=0`, `NATIVE_FRAME_PACING=0`, `game_menu=True`, zero `shadPS4` leak into fake `APPDATA`/`LOCALAPPDATA`).
  - Windows package build (`packaging\windows\order1886-go-build.ps1`, reusing qualified `v0.2.87-rc3` runtime `f7fcec7f…`, `source_dirty: false`, `pgo_discarded_percent: 0.001%`, 285 FSR 4 v07 assets, DLSS bridge, FSR 3.1, Wails v2.17.0, PyInstaller 6.20.0): **PASS** (`750` files zipped, portable smoke passed).
    - Zip: `C:\Projects\order1886-v0288-community\out\order1886-go-package\20261230T172951Z\order1886-win-x86_64-v0.2.88-community-winqual.zip`
    - SHA-256: `c298d483f587b2b64a015a207293d107a12a457c2e880f576252ea492ea173f9`
  - Packaged launcher startup & graceful shutdown smoke (`The Order 1886.exe` on isolated copy): `alive_after_6s=True`, `worker_alive=True`, `CloseMainWindow` exited `0`, `worker_leftover=False`, `savedata` `691→691`, `trophies` `1→1`.
- **Owner-test launcher (no arguments, isolated copies of saves/trophies/settings):** `C:\Projects\order1886-v0288-owner-test\PLAY-V0288-COMMUNITY.cmd`
- **Remaining owner/release items:**
  - Interactive owner verification via `PLAY-V0288-COMMUNITY.cmd` (F1 overlay persistence, Native Mouse/ADS/aim assist in-game, F7–F10 hotkeys, live DLSS/FSR 3.1/FSR 4 switching).
  - RecompLauncher desktop app GUI verification (not installed on this Windows machine; permission required before installing).
  - Queued GitHub Actions runs (`52792960368`, `52792960471`, `52794844459`) — plus pushing the Windows test fix in `tests/test_order1886_input.py` once owner approves.
  - Owner gate approval for push, merge, tag, closing PRs #148/#149/#150 as incorporated, and publishing `v0.2.88`.

## ACTUALLY ALIVE — COMMUNITY INTEGRATION (`CI-CP-002`, `integration/v0.2.88-community`), STOP AT OWNER GATE (2026-12-30)

- **Baseline:** Official tag `v0.2.87` (`00a6b63`) preserved immutable. Isolated worktree: `order1886-v0.2.88-community` (branch `integration/v0.2.88-community`). **No merge, push, tag, publish, renderer edit, or PGO retrain performed.**
- **Changelog & Windows handoff:** [docs/releases/v0.2.88.md](docs/releases/v0.2.88.md) (credits **Xarishark / Zacharias Xenakis**); `oth-work/WINDOWS_CONTINUATION_HANDOFF_V0288.md`.
- **CI-CP-002 additions on top of CI-CP-001:**
  - `7bf04f0`: Extended temporary `ORDER1886_GPU_USER_DIR` in `input_catalog()` to the **official Linux launcher** (and kept Windows `RECOMPLAUNCHER=1`), never deleting existing `~/.local/share/shadPS4` or user data.
  - Initialized **only** `gpu/third_party/fsr-vulkan` (`c64f093`) in the worktree → `tests.test_order1886_packaging_coverage` now **PASS** (117/117 runnable Python tests, 2 Windows skips, 0 errors).
  - `d0c959b`: Fixed all 3 actionable P1 findings from the independent focused review:
    - Read explicit `ORDER1886_GPU_USER_DIR` *before* `runtime_process_environment()` strips `ORDER1886_*` keys (exact-path assertion added).
    - Added `flush()`/`os.fsync()`, single-handle read, close-before-unlink, and `contextlib.suppress(OSError)` in `mouse_controls.update_ini()` (plus `suppress(OSError)` in `save_settings()`).
    - Handled `session_lock()` contention cleanly in `Worker.settings()` so read-only RPCs (`state.get`) still succeed while an external direct-play session runs.
- **Real qualification (native Linux, isolated `HOME`, preserved `ci-linux-pkg-09f7b67` runtime):**
  - Official & RecompLauncher `order1886_worker.py` JSON-RPC round-trip: **PASS** (`rc=0`, `shadPS4_created=False`, `temp_leftovers=0`, `forge_renderer=True`, `game_menu=True`, `native_frame_pacing=False`, `keyboard_bindings_available=True`, cross-launcher F1 `hdr_peak=1400` + RecompLauncher `vsync=False` + `mouse_sensitivity=225`).
  - Pre-existing `~/.local/share/shadPS4` sentinel & explicit `ORDER1886_GPU_USER_DIR`: **both preserved**.
  - Real runtime boot with `ORDER1886_CONFIG`: **PASS** (`rc=0`, `shadPS4_in_HOME=False`, `Native mouse: EXPERIMENTAL camera adapter installed`, `sensitivity 185%`, `ADS 0.70x`, `invert Y on`, `aim assist Off`, `draw preparation workers: 0`).
  - **Honest gap:** The **actual RecompLauncher desktop application** is not installed on this Linux host, so end-to-end GUI testing inside RecompLauncher itself remains for Windows/owner validation.
- **Recovery seal:** `oth-work/ci-cp002-seal/` (verified git bundles for both `integration/v0.2.88-community` and `docs/recomplauncher-badge` + `SHA256SUMS.txt`). Earlier seals (`ci-cp001-seal/`, `final-seal*`) untouched.

## ACTUALLY ALIVE — COMMUNITY INTEGRATION (`CI-CP-001`, `integration/v0.2.88-community`), STOP AT OWNER GATE (2026-12-30)

- **Baseline:** Official tag `v0.2.87` (`00a6b63`) preserved immutable. Isolated worktree: `order1886-v0.2.88-community` (branch `integration/v0.2.88-community`). **No merge, push, tag, publish, renderer edit, or PGO retrain performed.**
- **Community PRs by Zacharias Xenakis (`Xarishark` — authorship preserved):**
  - **PR #149 — ACCEPTED WITH MODIFICATION (`ef71fec`, `3d1b1ad`, hardening `1aa75dd`):** Kept temp `ORDER1886_GPU_USER_DIR` cleanup under `RECOMPLAUNCHER=1` (preserving explicit caller `ORDER1886_GPU_USER_DIR`; tested on success & failure). Restricted `launcher-go/main.go` `realGameDir()` strictly to the Linux `/home -> /var/home` symlink prefix (via `realGameDirForHome`), never resolving leaf/outside symlinks or Windows junctions so `order1886_mods.py safe_path()` protections remain intact.
  - **PR #148 — ACCEPTED WITH MODIFICATION (`8eb0530`, `1cb4e2f`, hardening `3fc3ecc`):** Integrated `recomplauncher.json` (38 settings, 2 configs: `settings.json` + `runtime.ini`, Native Mouse/ADS/aim assist, trophies backup, exit codes 2/20/23, launcher logs action, FORGE ON by default, `native_frame_pacing` OFF, experimental `prep_workers` absent/`'0'`). Hardened sync: atomic `NamedTemporaryFile` + `fsync` + `os.replace` for both `runtime-seen.sha256` and `settings.json`, last-line-wins canonical JSON digest (prevents duplicate-key reorder collision), enabled across **both** official launcher and RecompLauncher under `state_lock()` (eliminates stale overwrite on launcher switching), and documented the `1280`-pixel minimum internal render width in `upscale_preset`.
  - **PR #150 — PREPARED SEPARATELY (`docs/recomplauncher-badge` off `origin/main`, commit `8efccf5`):** RecompLauncher dark/light badge targets `origin/main:README.md` (which differs completely from `v0.2.87:README.md`). Kept separate from functional changes.
- **Verification (native Linux host, CachyOS `7.4.0-6`):**
  - **Go (`golang:1.25-bookworm` container, `go test -count=1 ./...`):** **4/4 packages PASS** (incl. 10/10 `TestGameDirIsTheFolderBehindALink` subtests and Python↔Go session lock interop).
  - **Python focused tests:** **115/115 runnable PASS** (2 Windows-only skips; 1 expected error in `test_linux_libraries_come_from_the_package_database` due to uninitialized `fsr-vulkan` submodule in fresh worktree). `nm` tests: **4/4 PASS**. `recomplauncher` + `f1_persistence`: **28/28 PASS**.
  - **Real integration checks (against preserved `ci-linux-pkg-09f7b67` binary, isolated `HOME`):** `input_catalog(RECOMPLAUNCHER=1)` → `version=1, kb=246, pad=26, shadps4_dir_created=False, temp_leftovers=0`; `safe_path` rejected leaf/dangling/parent symlinks; cross-launcher persistence kept `hdr_peak=800, mouse_sensitivity=250, forge_renderer=True`; packaged launcher GUI smoke stayed alive until `SIGTERM` (`RC=124`).
  - **Real finding (not widened unasked):** Official launcher (without `RECOMPLAUNCHER=1`) still creates `~/.local/share/shadPS4` (20 subdirs) during startup input inventory on Linux because PR #149 scopes the temp GPU user dir to `RECOMPLAUNCHER=1`.
- **Remaining Windows qualification checklist (not runnable on Linux host):**
  1. Run `go test ./...` and Python regression suite (`test_order1886_recomplauncher`, `test_order1886_f1_persistence`, `test_order1886_input`, `test_order1886_mods`) on Windows CLANG64/PowerShell.
  2. Verify Windows paths and NTFS junctions are untouched by `realGameDir()` (`runtime.GOOS != "linux"`) and rejected by `safe_path()`.
  3. Test actual RecompLauncher desktop app + official Windows launcher round-trip: first launch, switching launchers, editing mouse + V-Sync/HDR simultaneously, interrupted write recovery, and trophy backup path.
  4. Verify interactive F1 menu live toggle + persistence, Native Mouse/ADS/aim assist in-game, F7–F10 hotkeys, and DLSS / FSR 3.1 / FSR 4 selection (confirming DLSS stays Windows official-launcher only).
  5. Re-run packaged Windows smoke & verify `FORGE` ON / `ORDER1886_PREP_WORKERS=0` defaults. (Only benchmark in `BENCH-CH06-S01-OTH` if a runtime change ever becomes necessary.)
- **Recovery seal:** `oth-work/ci-cp001-seal/` (verified git bundles for both `integration/v0.2.88-community` and `docs/recomplauncher-badge` + `SHA256SUMS.txt`).

## v0.2.87 PROJECT FORGE: FINAL CI AND RELEASE PREVIEW, STOP AT PUBLICATION GATE (2026-12-30)

- **Owner decisions (2026-12-30):** played Windows rc3, everything works, accepted. Approved the push to `ci/v0.2.87-linux-check` only.
  **Not approved:** merge into `main`, the tag, publication.
- **Release title:** "v0.2.87 — PROJECT FORGE", tagline "Native by Necessity. Performance by Design." The workflow takes the title from the
  first line of [docs/releases/v0.2.87.md](docs/releases/v0.2.87.md) and the page text from the rest.
- **Infographic** (owner's, unchanged): `docs/images/releases/project-forge-v0.2.87-performance.png`, SHA-256 `e9fd0d29…`. It replaces the gameplay
  screenshots. The notes link to it at the `v0.2.87` tag, so the picture shows only once that tag exists.
- **Write release notes with one line per paragraph:** GitHub release pages turn every line break into a new line.
- **Windows CI blocker, cause found:** run `52712854935` on `ac74756e` failed the 2.0% gate with 3.92% discarded (198 functions), although the same
  commit loses 0.001% locally. CI installed Boost 1.93.0; training and rc3 used 1.92.0. Swapping only the Boost headers locally gives 3.80% and 171
  of the 198 mismatches. The rest, 0.125%, comes from other newer packages. The owner approved pinning Boost 1.92.0-4 next to clang.
- **Correction:** the earlier failure (`52683576089`, 201 functions, 4.083%) was blamed on `ebdc3eb`. Its numbers fit Boost, which was never
  checked at the time. The new profile is still right: it is trained on the final source.
- **Linux CI `52712433434` on `ac74756e`: PASS.** 0.0% discarded, clean source. The runtime (`39cf0713…`) and the launcher (`3f55dd15…`) are byte for byte
  the accepted ones. Package without the FSR 4 files, which the release step adds: `82a05fdf…`. Later commits change no Linux input.
- **Windows CI `52744883655` on `92c09d70`: PASS,** all steps: 82/82, 0.125% discarded, clean source, DLSS bridge, package, focused tests, updater gate.
  Package `78759f34…` (782 files, 285 FSR 4 files as in rc3), runtime `56abe905…`, source digest `431735ad…`, the same as rc3.
- **The CI package is not rc3 byte for byte:** it brings newer FFmpeg, SDL3 and other libraries. It was played once through its launcher on an isolated copy
  (DLSS to FSR 3.1 live, F1, F7, F9, sound, exit code 0). No benchmark was run on it.
- **Two runs failed by chance** in `blob-index-test` line 192 (`52718767478`, `52742510375`): an old fault, see [known issues](docs/KNOWN_ISSUES.md). The
  release run can hit it too: use "Re-run failed jobs". Nothing is published by a failed run.
- **To publish, each step only with the owner's approval:**
  1. Tag the tip of this branch `v0.2.87` and push the tag. That starts `order1886-release.yml`, which builds both packages and stages a **draft**.
  2. Check the draft, then the owner approves the `release` environment on GitHub. An agent must not do that.
  3. `main`: v0.2.86 was tagged on its release branch and never merged, and the same works here. A merge conflicts only in `README.md`,
     `CHANGES.md` and `ROADMAP.md`. Keep the owner's new homepage and roadmap from `main`, and put the v0.2.86 and v0.2.87 sections
     on top of its `CHANGES.md`. After publication, change the homepage text from "release candidate" to released.
- **PROJECT FOUNDATION is not started.**

## v0.2.87 FINAL WINDOWS CANDIDATE (rc3) (2026-12-30)

- **State:** the Windows PGO profile was retrained on the final shared source, and the package built from it passes every local gate.
  Nothing was pushed, merged, tagged or published. Report: [V0287_RELEASE_QUALIFICATION.md](docs/forge2/V0287_RELEASE_QUALIFICATION.md).
- **Branch / worktree:** `release/v0.2.87-windows-final` in `C:\Projects\order1886-v0287-final`, from `264d48f1`. Profile commit `f6a018ea`;
  the commits after it are documentation only.
- **Profile** `9fdd1f2b…` (chapters 0, 1, 3; 13,642 frames; OTH and the street scene left out): **0.001%** discarded, 2 functions (`main`,
  `ps4gpu_init`). The old one had 4.083%. The 2.0% gate is unchanged.
- **Runtime** `f7fcec7f…` from `f6a018ea`, clean tree, clang 23.1.6-2, ThinLTO, PGO, 82/82 native tests.
- **Package** `order1886-win-x86_64-v0.2.87-rc3.zip`, `6398d2f0…`, in `C:\Projects\order1886-forge-evidence\final-v0287\rc\`.
- **OTH against RC2, 4 runs of 60 s each, alternating:** 61.3 against 61.5 FPS, frame time +0.35% ± 2.68: no measurable difference.
- **Vulkan validation:** 0 errors in 60 s of OTH, `09429` included. **MSAA:** edges match RC2 (`msaa.json`, `msaa-crops.png`).
- **Next action (needs the owner):** play rc3 (`final-v0287\PLAY-V0287-RC3.cmd`), then allow the push that starts Windows CI:
  1. `git -C C:\Projects\order1886-v0287-final push origin release/v0.2.87-windows-final:ci/v0.2.87-linux-check` (a fast-forward).
  2. GitHub > Actions > *The Order 1886 Go package* > Run workflow: branch `ci/v0.2.87-linux-check`, `package_version` `v0.2.87-ci`,
     `fsr4_bundle_url` `https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/download/v0.2.56/order1886-linux-x86_64-v0.2.56.tar.gz`.
     Set both: the defaults still name v0.2.17 and v0.2.18.
  3. The push also starts the Linux package workflow by itself, because the profile is under `gpu/`. No Linux input changed.
- **Trap for the next training:** a cold shader cache delays the title screen, and the scripted presses then choose Continue, which loads the
  held-out street save. The first chapter 0 recording was spoiled that way and thrown away. Look at `nav-pick.png` before merging.
- **Trap for new worktrees:** submodules do not inherit `core.autocrlf=false`. Set it in each and check them out again, or MSYS2 git
  sees them as changed and the receipt says `source_dirty: true`.
- **Seal:** `C:\Projects\FORGE-V0287-FINAL-WINDOWS-RECOVERY-20261230`.

## v0.2.87 FINAL RELEASE INTEGRATION — LINUX CI GREEN & PACKAGE QUALIFIED, WINDOWS PGO RE-TRAIN BLOCKER CAUGHT, STOP AT OWNER GATE (2026-12-30)

- **Branch / Pushed HEAD (ONLY `ci/v0.2.87-linux-check`, NO merge/tag/publish):** `09f7b676e197b704db0a4a34212090f77a6f94d9` (private-data audit clean on `aaac49fe..65898fa`; `09f7b67` pinned Clang 20 to `libstdc++ 13` via `/usr/lib/llvm-20/bin/clang++.cfg` after GitHub's `ubuntu-24.04` runner auto-selected `libstdc++ 14` in `52683576093`).
- **CI Runs:**
  - **Linux Package (`52684993361` on `09f7b67`):** **PASS** (10m09s). Clang `20.1.2` + `libstdc++ 13`, ThinLTO (`167/167`), `PGO=use` (`pgo_mismatched_functions: 1`, `pgo_discarded_percent: 0.0`, `source_dirty: false`, `source_files_sha256: 05e4f0a0…`), `2.0%` gate untouched, Go Wails launcher, PyInstaller worker, portable smoke all green.
  - **Go launcher preview checks (`52683576107` on `65898fa`):** **PASS** (Linux 29s, Windows 3m58s).
  - **Windows Package (`52683576089` on `65898fa`):** **FAIL — BLOCKER BEFORE TAG.** **82/82** Windows native checks PASSED and `runtime_build_identity.py --detailed-summary` worked on LLVM `23.1.6-2`, but the unchanged `2.0%` PGO staleness gate rejected `gpu/profiles/windows/order1886-clang-23.1.6.proftext`: **`201` functions changed, `4.083%` discarded** (`vk_rasterizer.cpp` `2.87B`, `buffer_cache.cpp` `2.05B`, `texture_cache.cpp` `380M`, `vk_pipeline_cache.cpp` `360M` — all include `vk_instance.h` modified in `ebdc3eb`, plus `461f630` predates `ebdc3eb`). **Must re-train Windows PGO profile on native Windows before tagging `v0.2.87`.**
- **Finalized Linux Package (`ci-linux-pkg-09f7b67`, 883 manifest entries / 884 files incl. 285 FSR 4 v07 assets from `v0.2.56` `FSR4_SOURCE`, 285/285 SHA-256 OK, `order1886-go-smoke.py` PASS):**
  - Finalized tarball: `order1886-linux-x86_64-v0.2.87-ci.tar.gz` (`4db02720590ef39cfc07a667a620a3f320f1920320749f1255788fe432c4edad`, raw CI pre-FSR4 tarball `d79677d2158e714e8103dc933d5509f7d6ed08256371ba0f6995afc3557e519b`), `sha256sum -c` OK.
  - Wrapper `runtime_sha256: 7d368b75…`, ELF `39cf0713…`, launcher `3f55dd15…` (10 s isolated-HOME GUI smoke stayed alive until timeout, `LAUNCHER_RC=124`). Host `ldd`: all resolved for runtime & launcher.
  - **CI package OTH (60 s, FORGE ON, upscaler OFF, VSync OFF, `FPS_LIMIT=240`):** **`96.09 FPS`** (`10.407 ms`, `p50 8.396 ms`, `p99 12.551 ms`, `0.0%` > 16.67 ms, `log_bad: []`).
  - **CI package FSR 4 auto-discovery (no `ORDER1886_FSR4_ASSETS`):** **`96.08 FPS`**, `14,400` frames reconstructed, `0.0%` > 16.67 ms, `log_bad: []`.
  - **CI package Vulkan validation (30 s, FORGE ON, default flags):** **0 `VUID-` errors**, `log_bad: []`.
- **MSAA visual correctness:** Verified active 1920×800 region + 2× nearest-neighbor truss/silhouette crops (`pre` vs `post` `ebdc3eb`) — identical smooth edge coverage, zero blur/stair-stepping (`luma_mean` `29.76` vs `30.00`/`30.15`, `edge_grad` `3.719` vs `3.662`/`3.770`).
- **Final seal:** `oth-work/final-seal-v3/` (updated report, bundle, CI `runtime-build.json`, Windows/Linux CI summaries, `oth_linux.py`, `SHA256SUMS.txt`). Earlier seals preserved untouched.

## v0.2.87 NATIVE LINUX & AMD QUALIFICATION COMPLETE — ALL BLOCKERS RESOLVED (Clang 20.1.2, 0 VUIDs, 0.0% PGO discard, Real FSR 4 Verified), STOP AT OWNER GATE (2026-12-29)

- **Host:** CachyOS Linux (`7.4.0-6-cachyos x86_64`), Ryzen 9 9900X (12C/24T), 30 GiB RAM, **AMD Radeon RX 9070 XT** (RADV GFX1201, Mesa `26.3.3-arch3.1`). Built in CI-matching rootless Podman `ubuntu:24.04` with **Ubuntu Clang `20.1.2`** (`noble-updates`), ThinLTO, Vulkan-Headers `1.4.357.0`, SDL `3.2.30`.
- **Commits (local only, NOT pushed):** base `aaac49fe`, `349970f` (`runtime_build_identity.py --detailed-summary`), `ebdc3eb` (`VUID-VkRenderingInfo-imageView-09429` fix in `vk_instance.h` + `vk_pipeline_cache.cpp`), `bb9d856` (Linux CI Clang 20 upgrade, removed `liverpool.cpp` hack), `be1a2b9` (clean Clang `20.1.2` PGO profile).
- **Linux PGO Profile:** `gpu/profiles/linux/order1886-clang-20.1.2.proftext` (`5227383d…`, 9,583 funcs, trained across `ch0`/`ch1`/`ch3`, strictly excluding OTH & street). `out/runtime-build.json`: **`source_dirty: false`**, **`pgo_mismatched_functions: 1`** (`ps4gpu_init`, 21 counts), **`pgo_discarded_percent: 0.0`**, strict `2.0%` gate untouched.
- **Verification on Final Clang 20.1.2 Candidate (`a91ff2ab…`):**
  - **Vulkan validation (`VK_LAYER_KHRONOS_validation`, 60 s OTH, FORGE ON, default flags):** **0 `VUID-` errors** (`688` frames, MSAA intact).
  - **OTH (`BENCH-CH06-S01-OTH`, 1080p, upscaler off, VSync off, `FPS_LIMIT=240`):** FORGE OFF `83.00 FPS` (`12.048 ms`) → FORGE ON **`95.22 FPS` mean** (`96.17`/`94.27`, `10.503 ms`, **−12.8% frame time / +14.7% FPS**).
  - **Real AMD FSR 4 v07 INT8/DOT4** (285 assets verified against `MANIFEST_linux_full.sha256`): **`14,400` frames reconstructed**, **94.52 FPS**, `log_bad: []`.
  - **8-thread fallback (`taskset -c 0-7`):** **98.28 FPS**, `native thread sync off`, `0.0%` > 16.67 ms.
  - **F1 overlay menu:** all 5 tabs rendered cleanly, `V-Sync: Off` persisted from `runtime.ini`.
  - **Independent review:** **PASS** on all 4 commits.
- **Windows Impact:** `ebdc3eb` (shared Vulkan renderer) and `349970f` (`runtime_build_identity.py`) touch shared code — confirm Windows CI green & rebuild/re-qualify Windows before publication. `bb9d856` and `be1a2b9` are Linux-only.
- **Report:** [2026-12-29-v0.2.87-linux.md](docs/verification/2026-12-29-v0.2.87-linux.md). **Final seal:** `oth-work/final-seal-v2/` (`order1886-linux-v0.2.87-c20.bundle`, `oth_linux.py` with `--timeout 0`, profile, report, `SHA256SUMS.txt`).

## v0.2.87 FINAL RELEASE PREPARATION: Owner confirmed Windows RC2 smoothness, CI & Linux volunteer kit ready, STOP AT OWNER GATE (2026-12-29)

- **State:** Owner played Windows RC2 (`df44e196…`, runtime `fd10fefc…` from `97ed8dfa`, package source `b7d3c519`) and **confirmed improved smoothness and reduced stuttering**. No native Linux machine is currently available; CI plan + external volunteer Linux PGO/test kit are ready.
- **Checks verified (no source edits, no repeated Windows benchmarks):** FORGE ON by default with rollback (`tests.test_order1886_graphics_wiring` PASS); experimental switches (`PREP_WORKERS`, `COMPUTE_PIPE`, `NFP`, `NTS`) OFF; mandatory Linux PGO release gate verified in `.github/workflows/order1886-go-linux-package.yml:118-122`; all 6 workflow YAMLs parse cleanly; 22/22 contract tests PASS; RC2 zip (750 entries) and tracked Git tree audited clean of private files/saves/credentials.
- **Volunteer Linux kit (outside Git, zero saves/secrets):** `C:\Projects\order1886-forge-evidence\release-v0287\linux-volunteer-kit\` (`VOLUNTEER_GUIDE.md`, `collect_linux_report.sh`, `oth_linux.py`, `SHA256SUMS.txt`).
- **Docs updated:** [V0287_RELEASE_READINESS.md](docs/forge2/V0287_RELEASE_READINESS.md), [v0.2.87.md](docs/releases/v0.2.87.md), `CHANGES.md`, `README.md`.
- **Proposed CI push (NOT executed, awaits owner approval):** `git push origin HEAD:refs/heads/ci/v0.2.87-linux-check` (runs Linux LTO-only CI build/smoke without tagging/releasing).
- **Seal:** `C:\Projects\FORGE-V0287-FINAL-PREP-RECOVERY-20261229`.

## v0.2.87 RELEASE CANDIDATE: Windows qualified, STOP AT OWNER GATE (2026-12-29)

- **State:** the Windows package passes every automated gate. **Not releasable yet:** Linux and AMD (RX 9070 XT) are mandatory and not started, and the owner has
  not played it. Report: [V0287_RELEASE_QUALIFICATION.md](docs/forge2/V0287_RELEASE_QUALIFICATION.md).
- **Runtime** `fd10fefc…` from `97ed8dfa` (LTO, new versioned PGO). **Package** `v0.2.87-rc2`, `df44e196…`, from `b7d3c519`.
- **Owner test:** `C:\Projects\order1886-forge-evidence\release-v0287\PLAY-V0287-RC.cmd`: isolated kit, copy of the owner's settings and saves, cheats off.
- **Mandatory owner requirement (2026-12-29):** accepted FORGE optimizations on by default on Windows **and** Linux, with a rollback switch; LTO + PGO
  qualified on each platform; preparation workers and other rejected or experimental work off; *Oh, The Humanity!* is the only performance
  benchmark; a meaningful Linux regression blocks the release; never claim equal FPS on different hardware.
- **OTH, matched:** candidate 61.6 FPS, FORGE off 56.9, FR-CP-006 60.3. FORGE −7.7% ± 3.4 frame time, PGO −8.0%, lock-free copies −3.15% ± 0.42.
  Candidate against FR-CP-006: −2.2% ± 2.5, not proven. v0.2.86 was not measured.
- **Next action:** Antigravity runs [LINUX_RX9070XT_VALIDATION.md](docs/LINUX_RX9070XT_VALIDATION.md) on the Linux PC. Any change under `src/` or `gpu/` there means the Windows
  build must be made and qualified again.
- **Corrections to older entries below:** `FPS_LIMIT=0` rounds frame times to 480 Hz ticks, so use 240. "Stage B is 95% busy" came from the cost of
  the `FRAME_STATS` timers; on PGO builds Stage A is the busier one. The `vkGetPipelineKeyKHR` crash is a bug inside NVIDIA driver 621.47, not a
  missing `LAYER_NV` extension.
- **Seal:** `C:\Projects\FORGE-V0287-RC-RECOVERY-20261229`.

## FORGE2-FR-CP008 Independent Audit Follow-Up COMPLETE — FR-CP-006 PGO Fastest Under Verified Upscaler OFF, PREP=1 Below 3% Bar, P1-5 Preserved, STOP AT OWNER GATE (2026-12-29)

- **Audit Correction (GPT-6.2 Sol follow-up):** Confirmed that prior `FR-CP-007` (`cp007-*`) and `FR-CP-008` (`cp008-pgo-train`, `cp008-oth`, `cp008-street`, `cp008-soak`) runs actually executed **DLAA (`DLSS 310.9.16 / preset K at 1920x800 native`)** with `VideoOut: vblank 480 Hz, frame limit 120 FPS` because the harness passed `ORDER1886_TSR_PROVIDER=off` instead of `ORDER1886_UPSCALER=off` and inherited `ORDER1886_SETTINGS_MENU=1` (whereas FR-CP-006 `ovn-1080p/off` and `ovn-soak` ran `Upscaler: off`). Original evidence preserved verbatim; labels corrected in [FR_CP007_IMPLEMENTATION_REPORT.md](docs/forge2/FR_CP007_IMPLEMENTATION_REPORT.md) and [FR_CP008_CONSOLIDATION_REPORT.md](docs/forge2/FR_CP008_CONSOLIDATION_REPORT.md).
- **Verified Upscaler-OFF Counterbalanced Comparison (`runs-cp008-audit`, `BENCH-CH06-S01-OTH`, warmed `76.1–76.7 °C`, `44.7–46.1 W`, 6 legs `A1-B1-C1-C2-B2-A2` × 60 s):**
  - Log-verified on all 6 legs: `Upscaler: off; presenting with FSR 1` (`0` DLSS dispatches), `Render size: live changes ready up to 1920`, `VideoOut: vblank 480 Hz, frame limit 0 FPS`, `VideoOut: native frame pacing off, native thread sync on`, `Swapchain: VSync off (Mailbox)`.
  - **A (`FR-CP-006 PGO`, `7598ad89`, `PREP=0`):** **`58.11 FPS`** (`58.04`/`58.17`), 1% low `47.01`, p50 **`16.814 ms`**, p99 `20.873 ms`, **`>16.67 ms: 62.3%`**, CPU `681.5 s` — **fastest and most consistent**.
  - **B (`FR-CP-008 PGO`, `32ef5f82`, `PREP=0`):** `57.41 FPS` (`56.91`/`57.90`, `-1.20%` vs A), 1% low `45.93`, p50 `16.902 ms`, p99 `20.998 ms`, `>16.67 ms: 66.3%`, CPU `683.0 s`.
  - **C (`FR-CP-008 PGO`, `32ef5f82`, `PREP=1`):** `57.92 FPS` (`58.86`/`56.98`, `-0.32%` vs A / `+0.89%` vs B — **below `≥3%` bar**), 1% low `47.25`, p50 `16.860 ms`, p99 `20.773 ms`, `>16.67 ms: 64.6%`, CPU **`757.5 s` (`+11.2%`)**.
- **Permanent Configuration-Verification Rule:** Every future benchmark leg MUST verify from `runtime-stdout.log` (never assume from env vars / `.ini`): `Upscaler:` + DLSS dispatch count (`ORDER1886_UPSCALER=off`), render/output dimensions, `VideoOut: vblank ... Hz, frame limit 0 FPS` (`ORDER1886_SETTINGS_MENU=0, ORDER1886_FPS_LIMIT=0, ORDER1886_VBLANK_HZ=480`), `native frame pacing off, native thread sync on` (`ORDER1886_NATIVE_FRAME_PACING=0, ORDER1886_WAKE=1`), `Swapchain: VSync off (Mailbox)`, and `GPU: draw preparation workers:`.
- **Recommendation & Preservation:** Keep **A (`FR-CP-006 PGO`, `7598ad89`)** as current best binary; **preserve P1-5 immutable SRT walker safety fix (`0829676c`)**; keep `ORDER1886_PREP_WORKERS=0` (OFF by default). Seal: `C:\Projects\FORGE2-FR-CP008-AUDIT-RECOVERY-20261229`.

## FORGE2-FR-CP008 Consolidation & Combined Qualification COMPLETE — ALL GATES PASS, STOP AT OWNER GATE (2026-12-29)

- **Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer` (code `0829676c`; local only; FR-CP-006 `use.exe` `7598ad89...`, `kit-fr-cp006-standalone\`, `preview.8`, and original saves untouched).
- **P1-5 Shared-JIT Hazard Resolved (`0829676c`):** Audited and eliminated cross-thread x86-64 JIT modification in `SrtWalkerSignalHandler` via disjoint, 64-byte-aligned, write-once `Shader::GetImmutableSrtWalker` arena for `DrawPreparation`, Look-Ahead L2, and `packet.verify` + atomic `g_srt_codegen_committed_size`. **Independent AI Technical Review (`f5ae4f97`): PASS (0 P0, 0 P1)**; 7/7 SRT unit tests PASS.
- **Fresh Multi-Chapter PGO (`ch0`+`ch1`+`ch3`, 9,305 frames, strictly excluding OTH & street, `FORGE=1, PREP=1`):**
  - Merged profile `pgo-fr-cp008\order1886.profdata` (`3,081,416 B`, SHA-256 `e6ae2387503d5da1fe993180ef2340e82d916f63db4274cc356ded70edc9e572`).
  - Final `LTO=ON, PGO=use` binary `bin-fr-cp008\use.exe` (`32ef5f82c715790289ec178be07f0f1d4341e3657f55a45af02520cc0c8e299c`), **`78/78` native tests PASS**.
- **Matched Comparisons (1080p, DLSS OFF, FPS unlocked, NTS ON, NFP OFF, AC mains):**
  - **`BENCH-CH06-S01-OTH` (2 alternating triads × 45 s):** `FR-CP-006 PGO` `55.85 FPS` (`p50 17.689 ms`, 1% low `44.72`, `p99 21.388 ms`) -> `FR-CP-008 PGO (PREP=0)` **`57.50 FPS`** (`+2.95%`) -> **`FR-CP-008 PGO (PREP=1)` `57.93 FPS`** (**`+3.72%` FPS / `-3.59%` mean ms / `-3.04%` p50 `17.151 ms` / `+6.40%` 1% low `47.58` / `-5.55%` p99 `20.201 ms`** vs FR-CP-006; `+0.75%` vs same-binary `PREP=0`).
  - **Street (`forge_run.py`, 45 s):** `FR-CP-006` `57.49` vs `FR-CP-008 PREP=0` `57.61` vs `FR-CP-008 PREP=1` `57.34 FPS` (flat within noise).
- **Validation & 30-Min Soak (`32ef5f82`, `PREP=1`):**
  - `VAL=1`: **0** `VUID-` / `Validation Error` / `UNSAFE_SHUTDOWN` / `Patched SRT`, `GRACEFUL`.
  - **30-min uninterrupted OTH soak:** **`96,646` frames** (`1,796.21 s`), `53.81 FPS` avg (`78.7 °C` sustained), `p99.9 23.32 ms`, flat `2,365.8 MiB` VRAM, `GRACEFUL`, **0** errors, **0** new Windows Event Log driver faults.
- **Standalone Owner-Test Package:** `C:\Projects\order1886-forge-evidence\kit-fr-cp008-standalone\` + `C:\Projects\order1886-forge-evidence\launch-fr-cp008-test.bat` (114 DLLs, 691 isolated saves, full F1 + DLSS/FSR presets + `FORGE_RENDERER=1, PREP_WORKERS=1`, smoke-tested outside MSYS2 to interactive menu + `GRACEFUL_EXIT=True`).
- **Report:** [FR_CP008_CONSOLIDATION_REPORT.md](docs/forge2/FR_CP008_CONSOLIDATION_REPORT.md). **Seal:** `C:\Projects\FORGE2-FR-CP008-RECOVERY-20261229`.
- **Next action (needs owner GO):** Manual gameplay test of `launch-fr-cp008-test.bat` and owner decision on release promotion / default policy for `ORDER1886_PREP_WORKERS`.

## FORGE2-FR-CP007 Implementation COMPLETE — Track A REJECTED, Track B ACCEPTED (OFF by default), STOP AT OWNER GATE (2026-12-29)

- **Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer` (code `eb027565`; local only; FR-CP-006 `use.exe` `7598ad89...`, standalone kit, `preview.8`, and original saves untouched).
- **Reviewed LTO-ON, PGO-OFF Binary:** `C:\Projects\order1886-forge-evidence\bin-fr-cp007\track-b-reviewed.exe` (`655e1be8bc2c2dbe7017396c263b545af7ff6695c61839de151eb4acd7030838`), **`78/78` native tests** + `test_draw_prep_hardening` PASS.
- **Independent AI Reviews:** Pre-implementation design review (`ae8b4fa9`) + post-implementation code review (`ae663983`, **4 P0 + 6 P1 fixed in `eb027565`** — write-once `Submission` rebase, RAII `ScopedFaultRecover`, POD-only `sigsetjmp` helpers + host `ParseFetchShaderFromHost` outside `programs_mutex`, `hs_en`/`gs_en`/`!IsVertexInputDynamicState` bailout, async-signal-safe `refuse_page_faults_quiet`, `runtime_memory_generation()` `vm_gen` validation).
- **Track A (`ORDER1886_FORGE_RO_BUF_MEMO=1`):** **REJECTED & REVERTED (`77327212`)** — regressed `-3.1%` FPS (`51.85` vs `53.54 FPS`, `+3.2%` p50) on `BENCH-CH06-S01-OTH`.
- **Track B (`ORDER1886_PREP_WORKERS=1`, default OFF):** **ACCEPTED** — exceeded the ≥3% frame-time bar on the final reviewed LTO-ON PGO-OFF binary:
  - **`BENCH-CH06-S01-OTH` (3 alternating pairs × 45 s, 1080p, DLSS OFF, FPS unlocked, NTS ON, NFP OFF):** `PREP=0` `53.79 FPS` (`p50 18.432 ms`, 1% low `43.41`, `p99 22.109 ms`) -> **`PREP=1` `56.52 FPS`** (**`+5.09%` FPS**, **`-4.90%`** mean frame time, **`-4.65%`** p50 `17.575 ms`, **`+5.28%`** 1% low `45.70`, **`-5.12%`** p99 `20.977 ms`, peak `56.95 FPS`, GPU `79.7%`). `PREP=2` achieved `56.07 FPS` (`+4.24%`); 1 worker is optimal (`99.99%` prepared-draw hit rate at `16.5%` of one core, `0` scanner rebases).
  - **Secondary street (`forge_run.py`):** `52.54` -> **`53.84 FPS`** (**`+2.47%`**, `p50 -2.52%`, `GRACEFUL`).
  - **8-thread affinity (`AFFINITY=0xFF`, `PREP=1` requested):** safely fell back to **`0 workers`** (`8 hardware threads`), `44.54 FPS`, `GRACEFUL`.
  - **Vulkan Validation (`VAL=1`, `PREP=1`):** **0** `VUID-` / `Validation Error` / `UNSAFE_SHUTDOWN`, `GRACEFUL`.
  - **Visual equivalence:** `MAE=4.19/255` (`base-3` vs `b1-3`), pixel-equivalent; **0** new Windows Event Log driver faults; `C:` free **`118.75 GiB`**.
- **Report:** [FR_CP007_IMPLEMENTATION_REPORT.md](docs/forge2/FR_CP007_IMPLEMENTATION_REPORT.md). **Seal:** `C:\Projects\FORGE2-FR-CP007-RECOVERY-20261229`.
- **Next action (needs owner GO):** Fresh multi-chapter PGO consolidation + 30-min soak combining FR-CP-004 (`ORDER1886_FORGE_RENDERER=1`) + FR-CP-007B (`ORDER1886_PREP_WORKERS=1`) (not started; PGO not retrained yet).

## FORGE2-FR-CP006 Overnight Qualification COMPLETE — ALL GATES PASS, STOP AT OWNER GATE (2026-12-29)

- **Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer` (`use.exe` `7598ad89e3a97138500034272d05e57e17a4391cc05d731c3549df145f4a826c`, `LTO=ON`, fresh PGO `b57e761c...`).
- **All gates PASS:**
  - Native tests on `PGO=use`: **`78/78` passed** (including `blob-index-test: OK`).
  - `ovn-1080p` OTH matrix (7 legs, all `GRACEFUL`): **`off` `60.04 FPS`** (`p50=16.487 ms`, GPU `89.4%`, `50.1 W`); `dlss-dlaa` `56.56`; `dlss-q`/`p`/`up` all resize to **`1280x720`** (`57.04`/`56.17`/`56.56 FPS`, GPU `65.3–66.5%`, `38.7–39.3 W`); `fsr3-q`/`up` both **`1280x720`** (`56.30`/`56.28 FPS`, GPU `64.3%`, `36.5 W`).
  - `ovn-4k` OTH DLSS scaling (3 legs, all `GRACEFUL`): `dlss-q-4k` (`2560`) `45.09 FPS` (`98.0%`, `76.5 W`) -> `dlss-p-4k` (`1920x1080`) **`53.78 FPS` (`+19.3%`)** -> `dlss-up-4k` (`1280x720`) **`56.43 FPS` (`+25.1%`, `84.2%`, `61.6 W`)**.
  - **TSR audit conclusion:** DLSS/FSR are working correctly; at 1080p `OrderTsrMath::RenderWidth` (`order_tsr_math.h:49`) clamps `Quality`/`Balanced`/`Performance`/`Ultra Performance` to `1280`, and Stage B is CPU-bound. No DLSS/FSR rewrite needed.
  - `aff8` (street, `AFFINITY=0xFF`): `46.69 FPS`, `GRACEFUL`.
  - `val-dlss` (DLSS Quality + `VAL=1`): **0** `VUID-` / `Validation Error` / `UNSAFE_SHUTDOWN`, `GRACEFUL`.
  - **30-min uninterrupted OTH soak (`ovn-soak`):** **`103,098` frames** (`1,795.58 s`), **`57.42 FPS`**, `1% low 47.91`, `max=26.96 ms`, `72.6 °C`, `2,265 MiB` VRAM, `GRACEFUL`.
  - Event log (last 3 h): **0** new `nvlddmkm` / `Display` / `Kernel-Power` faults; `C:` free **`119.38 GiB`**.
- **Reports:** [FR_CP006_OVERNIGHT_QUALIFICATION_REPORT.md](docs/forge2/FR_CP006_OVERNIGHT_QUALIFICATION_REPORT.md), [FR_CP007_PARALLEL_PREP_DESIGN.md](docs/forge2/FR_CP007_PARALLEL_PREP_DESIGN.md). **Seal:** `C:\Projects\FORGE2-FR-CP006-OVERNIGHT-RECOVERY-20261229`.
- **Next action (needs owner GO):** Manual play test of `launch-fr-cp006-test.bat` (F1/TSR presets) + GO on `FR-CP-007` (Track A: `ORDER1886_FORGE_RO_BUF_MEMO`; Track B: `DrawPreparation` `ORDER1886_PREP_WORKERS`).

## FORGE2-FR-CP006: Fresh multi-chapter PGO re-qualification COMPLETE — STOP AT OWNER GATE (2026-12-29)

- **Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer` (accepted Phase 1 code `d0268a3f` / `7e45644f`; local only; copy B untouched).
- **Binaries (`C:\Projects\order1886-forge-evidence\bin-fr-cp006\`):**
  - `off.exe` (`LTO=ON`, `PGO=off`): `682190704c2910265dc340358edb4c5581e6e865df1c083b9a724b13e721847f`
  - `generate.exe` (`LTO=ON`, `PGO=generate`): `bf69e206f376730796dcb9224e8ee93ac5967320683cc21e8bd6c7bd6cafdd5f`
  - `use.exe` (`LTO=ON`, `PGO=use`): `7598ad89e3a97138500034272d05e57e17a4391cc05d731c3549df145f4a826c`
  - Merged profile `pgo-fr-cp006\order1886.profdata` (`ch0` + `ch1` + `ch3`, **strictly excluding Chapter VI OTH and Chapter II street**): `b57e761c2fd2a2464acb503c5884209c99693307fa6606daef55ba96c0c3420a` (`3,082,080` B).
- **Matched A/B (`ORDER1886_FORGE_RENDERER=1`, DLSS OFF, NTS ON, NFP OFF, `FPS_LIMIT=0`, AC mains):**
  - **`BENCH-CH06-S01-OTH` (2 alternating pairs × 45 s, held out):** `off` `53.71 FPS` (`p50=18.497 ms`) -> **`use` `58.64 FPS`** (`59.02` peak, `p50=16.943 ms`, **`+9.2%` FPS / `-8.4%` p50**); cumulative vs `FORGE=0` (`46.51`): **`+26.1%` FPS / `-21.0%` p50**.
  - **Street scene (1 pair × 45 s, held out):** `off` `54.15 FPS` (`p50=18.359 ms`) -> **`use` `60.24 FPS`** (`p50=16.440 ms`, **`+11.2%` FPS / `-10.5%` p50**); cumulative vs `FORGE=0` (`51.13`): **`+17.8%` FPS**.
  - **Validation (`VAL=1`):** **0** `VUID-` / `Validation Error` / `UNSAFE_SHUTDOWN`, all legs `GRACEFUL`.
- **Owner-test launcher:** `C:\Projects\order1886-forge-evidence\launch-fr-cp006-test.bat` (standalone `kit-fr-cp006-standalone\`: 114 DLLs, `fsr4\`, isolated copy of `preview.8` `savedata` [691 files], `trophies`, `runtime.ini`, `graphics.ini`, `menu_emblem.png`, `window_icon.bmp`). Restored full `order1886.py:565-624` launcher env including **`ORDER1886_CONFIG=%USERDIR%\runtime.ini`** (restores DLSS/FSR quality presets, `LiveUpscaling()`, live SR/resolution, and settings persistence — without it `Ps4Settings::Load()` fell back to missing `order1886.ini` with `sr_mode=SrUnmanaged`), **`ORDER1886_USER_DIR`**, **`ORDER1886_GAME_PROFILE=order1886`**, **`ORDER1886_LANGUAGE=1`**, **`ORDER1886_READBACKS=1`**, **`ORDER1886_SETTINGS_MENU=1`** (F1 menu), `ORDER1886_MENU_EMBLEM`, `ORDER1886_WINDOW_ICON`, `ORDER1886_GPU_USER_DIR`, `ORDER1886_FORGE_RENDERER=1`, `ORDER1886_WAKE=1` (NTS ON), `ORDER1886_NATIVE_FRAME_PACING=0` (NFP OFF), `ORDER1886_PIPELINE_BINARIES=0`, `ORDER1886_FPS_LIMIT=0`, and stripped `PATH`. Accepted PGO binary SHA-256 unchanged (`7598ad89...`).
- **Report:** [FR_CP006_PGO_CONSOLIDATION.md](docs/forge2/FR_CP006_PGO_CONSOLIDATION.md). **Seal:** `C:\Projects\FORGE2-FR-CP006-RECOVERY-20261229`.
- **Next action (needs owner GO):** Owner play test of `launch-fr-cp006-test.bat` + `FR-CP-007` (parallel preparation of eligible graphics work / release profile provenance & CI).

## FORGE2-FR-CP005: Phase 1 confirmed & hardened; Stage B candidates rejected & reverted — STOP AT OWNER GATE (2026-12-29)

- **Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer` (game source cleanly reverted to accepted Phase 1 `d0268a3f`; local only; copy B untouched).
- **Phase 1 confirmed (`667b4c95ea62b521`, LTO ON, PGO off, `78/78` native tests):**
  - `BENCH-CH06-S01-OTH`: `FORGE=0` `46.51 FPS` (`p50=21.437 ms`) -> `FORGE=1` **`54.21 FPS`** (`p50=18.327 ms`, **`+16.6%` FPS / `-14.5%` p50**), 1% low `36.76` -> `44.82`, `exit=0 close=GRACEFUL`.
  - Secondary street (`forge_run.py`): `51.13` -> **`54.40 FPS`** (**`+6.4%` FPS / `-5.9%` p50**).
  - 8-thread affinity (`AFFINITY=0xFF`): `53.40 FPS` (`p50=18.622 ms`), GRACEFUL.
  - Vulkan validation (`VAL=1`): **0** `VUID-` / `Validation Error` / `UNSAFE_SHUTDOWN`, GRACEFUL.
- **FR-CP-005 candidates evaluated, independently AI-reviewed (`2583214b`, 2 P1 + 4 P2 fixed), benchmarked, and REJECTED (reverted):**
  - `FR-CP-005A` (`VkDescriptorUpdateTemplate`): **CRASH** in `nvoglv64.dll+0xeda73b` before window creation -> rejected.
  - `FR-CP-005B` (HTILE seqlock + `HtileEnabled()` guard): `52.92` vs `p1` `55.14 FPS` -> under 3% bar, rejected.
  - `FR-CP-005C` (inline `Runtime::Transit` read-only no-op): `53.44` vs `p1` `55.14 FPS` -> under 3% bar, rejected.
  - `B+C` combined: `53.15` vs `p1` `55.14 FPS`, `VAL=1` 0 errors -> under 3% bar, rejected.
- **Report:** [FR_CP005_STAGE_B_REPORT.md](docs/forge2/FR_CP005_STAGE_B_REPORT.md). **Seal:** `C:\Projects\FORGE2-FR-CP005-RECOVERY-20261229`.
- **Next action (needs owner GO):** `FR-CP-006` — evaluate fresh PGO (excluding `BENCH-CH06-S01-OTH`) on top of Phase 1 and/or profile `SynchronizeMemory`/`ForEachUploadRange` inside Stage B `buf` (`2.04 µs/draw`).

## FORGE2-FR-CP003 & FR-CP004: Shutdown safety, OTH baseline & Phase 1 prototype COMPLETE — STOP AT OWNER GATE (2026-12-28)

- **Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer` (local only; nothing pushed/merged/tagged; copy B untouched).
- **FR-CP-003 (Shutdown safety + OTH baseline):** Independent shutdown hardening (`9e5fd2d3` + review P0 fix) across window close, `atexit`, and GPU assert paths + FSR 4 timeline-semaphore slot pacing. `BENCH-CH06-S01-OTH` established (`4,381` draws/frame, 100% CPU-bound; DLSS OFF `45.74 FPS`, DLSS TSR `1280->1920` `46.41 FPS`, no TSR CPU regression). Seal: `C:\Projects\FORGE2-FR-CP003-RECOVERY-20261229`. Report: [FR_CP003_SAFETY_AND_OTH_BASELINE.md](docs/forge2/FR_CP003_SAFETY_AND_OTH_BASELINE.md).
- **FR-CP-004 (Phase 1 behind `ORDER1886_FORGE_RENDERER=1`, default OFF):** Implemented `ShaderBinaryCache` (`feb2223c`), `RegDirty` word-bitmask + conditional hashing (`c88f83df`), and safe `TextureSetMemo` revival (`b8dfeda4`), plus P0/P1 fixes from independent AI code review.
  - **Matched OFF vs ON on `BENCH-CH06-S01-OTH` (same binary `92af649d07e33c1f`, LTO ON, PGO off, AC mains, NTS ON):** **`44.96` -> `54.23 FPS` (`+20.6%` FPS / `-17.1%` p50 frame time, `-3.77 ms`)**, `1% low` `37.15` -> `44.60 FPS`, `TextureSetMemo` `95.4%` hit rate (`0` -> `108,927` hits), VVL **0 errors**, visually identical, `78/78` native + 3 new unit tests + `835` Python (0 new fails).
  - Report: [FR_CP004_PHASE1_REPORT.md](docs/forge2/FR_CP004_PHASE1_REPORT.md). Seal: `C:\Projects\FORGE2-FR-CP004-RECOVERY-20261229`.
- **Next action (needs owner GO):** `FR-CP-005` (Stage B focus: Vulkan 1.1 `VkDescriptorUpdateTemplate` + Stage B hot paths, since Stage A now waits 47.4% for Stage B in OTH; plus street & 8-thread checks).

## FORGE2-FR-CP001-002: Architecture audit & replacement design complete — STOP AT OWNER GATE (2026-12-28)

- **Workspace / Branch:** `C:\Projects\order1886-forge2` on `research/forge2-renderer` (game code unchanged from `bd8116e5` / preview.8).
- **Status:** `FR-CP-001` (renderer architecture audit) and `FR-CP-002` (replacement architecture design) **COMPLETE**, independently reviewed by an AI architecture reviewer (all 2 P0 and 4 P1 findings addressed). **STOPPED before any game launch, build, or renderer code.**
- **Verdict:** **CONDITIONAL GO** — Candidate E (targeted data-oriented Stage A/B modernization + optional post-capture batch prep behind `ORDER1886_FORGE_RENDERER=1` OFF by default; preserve `BufferCache`/`TextureCache`/`Runtime`/`VkRecorder`; reject full rewrite, secondary command buffers, and full-frame DAG). Expected cumulative frame-time reduction: **-10% to -15%** (Conservative -7% to -10%, Optimistic -17% to -22% with TSR HUD fix; 60 FPS not promised).
- **Deliverables:** `docs/forge2/FR_CP001_ARCHITECTURE_AUDIT.md`, `THREAD_DEPENDENCIES.md`, `RESOURCE_OWNERSHIP.md`, `BENCHMARK_OH_THE_HUMANITY.md` (`BENCH-CH06-S01-OTH`), `FR_CP002_RENDERER_DESIGN.md`, `PERFORMANCE_BUDGET.md`, `MIGRATION_AND_ROLLBACK.md`, `IMPLEMENTATION_ROADMAP.md`.
- **Next action (needs owner GO):** Phase 0 — run one 4-leg `BENCH-CH06-S01-OTH` diagnostic pair (DLSS OFF vs Ultra Performance) and implement the deterministic shutdown state machine (`FR-CP-003-SAFETY`), then Phase 1 prototype (`FR-CP-004`).
- **Recovery seal:** `C:\Projects\FORGE2-FR-CP001-002-RECOVERY-20261229` (preserves `FORGE2-AGY-MIGRATION-CP-001` and all prior seals).

## FORGE2-AGY-MIGRATION-CP-001: development moves to Google Antigravity (2026-12-28)

- **Read [AGY_MASTER_HANDOFF.md](AGY_MASTER_HANDOFF.md) first.** It is complete without any conversation.
- Workspace `C:\Projects\order1886-forge2`, branch `research/forge2-renderer`. Game code equals `bd8116e5` (owner copy B, preview.8).
- PROJECT FORGE II: audit and design authorized, **not started**. [Owner's brief](docs/forge2/OWNER_BRIEF_FORGE2.md).
- Seal: `C:\Projects\FORGE2-AGY-MIGRATION-CP-001`.

## TSR-CP-007: copy B is preview.8 with both fixes (2026-12-28)

- [Report](docs/tsr/TSR_CP007_TEST_COPY.md). Waiting for the owner's play test.
- Never start preview.7 or older, or close v0.2.86 with DLSS on, as a test: risk of a driver fault or a blue screen.
- v0.2.86 probably has the closing fault with DLSS on (source inspection). A correction release is the owner's decision.
- Seal: `C:\Projects\TSR-CP-007-RECOVERY-20261228`.

## TSR-CP-006: both owner-test faults fixed (2026-12-28)

- [Report](docs/tsr/TSR_CP006_OWNER_FAULTS_FIXED.md). Exit 23 at 1920 output, and the driver fault, which came from closing the game during DLSS work.
- Branch `research/tsr-cp006-owner-faults`, code `bd8116e5`, build in `C:\Projects\order1886-forge-evidence\bin7`. Packaged in TSR-CP-007.
- Do not repeat the old build's closing test: it probably caused a blue screen.
- Seal: `C:\Projects\TSR-CP-006-RECOVERY-20261228`.

## PROJECT FORGE: CLOSED by the owner, PGO is the accepted result (2026-12-28)

- [Closure, release blockers and optional work](docs/forge/FORGE_CLOSURE.md). Start nothing else.
- **Owner play test found two TSR faults**, both release blockers: startup exit 23 with 1920 output, and a GPU fault after live mode changes. [Diagnosis](docs/tsr/TSR_OWNER_TEST_FAULTS.md). Fixed in TSR-CP-006, below.
- Stage 3: the faster shader marker search gave -1.9% frame time, under the 3% rule; reverted. [Report](docs/forge/FORGE_CP004_MARKER_SEARCH.md). Stage 4 not started.
- Seal: `C:\Projects\FORGE-CP-004-RECOVERY-20261228`.
- Owner kit B is `v0.2.86-tsr-preview.7`: TSR with LTO and PGO, frame time -10.9% against preview.6 in the street. [Report](docs/forge/FORGE_CP003_TEST_COPY.md).
- Branch `research/forge-cp003-tsr-pgo`, worktree `C:\Projects\order1886-forge`. Local only. Previous B: `C:\Projects\order1886-tsr-evidence\kit-B-preview6`.
- The first run after a rest is several FPS faster on this laptop: discard it in comparisons.
- Seal: `C:\Projects\FORGE-CP-003-RECOVERY-20261228`.

## PROJECT FORGE: stages 1 and 2, PGO accepted (2026-12-28)

- Profile-guided Windows build: frame time -8.4% [-9.5, -7.3] in the street; full checks pass; **off by default**, not release-ready. [Report](docs/forge/FORGE_CP001_CP002_REPORT.md).
- Code: worktree `C:\Projects\order1886-forge`, branch `research/forge-cp002-pgo` from `v0.2.86`. Local only. Stages 3 and 4 not started.
- Owner kit B was built without LTO (`build.sh` reported it wrongly; fixed on the FORGE branch only). Replaced in CP-003.
- Test traps: chapter select moves the test copy's save; moving routes need `cheats=unlimited-health` or death screens look like black frames.

- Branch `research/forge-plan`, documents only, on TSR-CP-005 (`b28409b1`). Local only. [Plan](docs/forge/FORGE_PLAN.md).
- Order: function profile of stages A and B, then a profile-guided Windows build, then conditional work.

## PROJECT TSR: TSR-CP-005 compute pipe, waiting for the owner's play test (2026-12-28)

- Branch `research/tsr-cp005-compute-pipe`, on the sealed CP-004. Local only; no push, merge, tag or release. [Report](docs/tsr/TSR_CP005_COMPUTE_PIPE.md).
- Memory walk: never runs in the measured street, not changed. Compute pipe (`ORDER1886_COMPUTE_PIPE`, launcher setting `compute_pipe`):
  about 3% lower frame time, just under the agreed 3% bar. Experimental, **off by default, not recommended for release**.
- Owner kit B is `v0.2.86-tsr-preview.6` with Native Thread Sync on and the compute pipe off. The previous B is in
  `C:\Projects\order1886-tsr-evidence\kit-B-preview5`.
- PROJECT FORGE (broader CPU rendering backend modernization) is a separate future initiative. Not started.
- Seal: `C:\Projects\TSR-CP-005-RECOVERY-20261228`.

## PROJECT TSR: TSR-CP-004 bottleneck and upstream audit, waiting for the owner's choice (2026-12-28)

- Branch `research/tsr-cp004-bottleneck`, documents only, on the sealed CP-003. Local only.
- Owner play test: looks right, no faster. Cause: CPU limit of about 46-50 FPS in the test street; GPU work does fall. No regression. [report](docs/tsr/TSR_CP004_BOTTLENECK_AND_UPSTREAM.md).
- Next, if approved: count the DMA memory walk, then try TOport's compute pipe behind an OFF switch. Native Settings not started.
- Seal: `C:\Projects\TSR-CP-004-RECOVERY-20261228`.

## PROJECT TSR: TSR-CP-003 live switching, waiting for the owner's play test (2026-12-28)

- Branch `research/tsr-live-switching`, on the sealed CP-002, same worktree. Local only; no push, merge, tag or release.
- Upscaler, quality mode, render size, output size and sharpening change in F1 while playing and are kept.
  [How and limits](docs/tsr/TSR_CP003_LIVE_SWITCHING.md), [tests](docs/verification/2026-12-28-tsr-live-switching.md).
- Owner kit B is `v0.2.86-tsr-preview.5`, prepared at 3840. Seal: `C:\Projects\TSR-CP-003-RECOVERY-20261228`.

## PROJECT TSR: TSR-CP-002 implemented, waiting for the owner's play test (2026-12-28)

- Baseline `v0.2.86` (`4178fc9b`), branch `research/tsr-v0286`, worktree `C:\Projects\order1886-tsr-v0286`. Local only.
- Super resolution with DLSS and FSR 3.1: camera jitter, scene at a smaller size, tonemap, HUD and letterbox at the output size.
  **Off by default**, chosen in the launcher (`upscale_preset`), needs a relaunch.
- How it works, decisions, limits: [docs/tsr/TSR_CP002_IMPLEMENTATION.md](docs/tsr/TSR_CP002_IMPLEMENTATION.md).
  Measurements: [docs/verification/2026-12-28-tsr-super-resolution.md](docs/verification/2026-12-28-tsr-super-resolution.md).
- Owner kit: `C:\Projects\order1886-tsr-owner-test` (A official, B candidate). Evidence: `C:\Projects\order1886-tsr-evidence`.
- Open: owner play test; Linux and AMD; HDR; 16:9 mode; FSR 4; depth of field and motion blur at scene size.
- No push, merge, tag or release without the owner. Submodules here have CRLF files, so runtime receipts say `source_dirty`;
  build a release from an LF checkout.
- The v0.2.86 release and NPO handoff is on local branch `research/npo-cp027-native-integration`. Everything below is older.

## PROJECT CLARITY Phase I — `v0.2.82-rc` (`release/v0.2.82-rc`, pre-reboot `CLARITY-CP-113`)

**Publication on HOLD.** Both validated *Native by Necessity* fixes (`CLARITY-01A` `VS 0x1077f760` and `CLARITY-01B` `VS 0x5c48f680`) are integrated default-ON with independent `=0` rollback switches and isolated cache namespace `CUSA00785-vs1077pi-vs5c48pi` (`order1886-runtime.exe` SHA-256 `5d1e3e5f2b4682a03ba394af9129fd175a9d500966a605568b9a7a762fda80c9`, `74/74` native checks PASS, both `.spv` shaders verified `spirv-val rc=0`, `Broadcast=0`).

- **Controlled fault matrix (`CL-E83`..`CL-E85`, `CLARITY-CP-112`):** `5/5` runs reproduced the pre-existing guest fault (`read 0x000ffff7 @ 0xb5799a`, `#0 0x2d58fc`; `write 0x0 @ 0x95e2fa` Issue #83 in `CL-E83`) identically on `v0.2.82-rc` (NbN ON and OFF), published **`v0.2.81`**, and `v0.2.82-rc` with an earlier `12/19` save (`25FAC2EFDE3AE73E`). Zero regressions introduced by `v0.2.82-rc`; NbN fixes and save state exonerated.
- **Next step after Windows reboot (`CL-E86`):** create a completely isolated `v0.2.82-rc` test directory (fresh user dir, empty shader & pipeline binary caches, fresh production settings, copy only owner `savedata`, F1 enabled, zero diagnostic overrides, auto-updates disabled) and run one clean-environment Atrium + Chapter IV cinematic qualification (plus warm-cache run if clean passes).
- **Linux (`RX 9070 XT`):** not physically tested on this host.

## Native PC mouse research (Issue #109) — branch `research/native-pc-mouse`

**NM-6-R3-E (CP-134): v0.2.77 STRICT NO-GO; LOOK gate identified; at the implementation gate.** look7
session `20261215T073140Z-native-gdb-look7` (exit 0, MANIFEST `2cbbaf5f`, read-only). The gate is input
condition FUN_00b11950 (caller 0xb119e8): hold main-gameplay-map action **0xd2** (signed X) past ±0.4 for
≈ 0.5 s. The native mouse never moves it. The FUN_007225d0 node (key 0xd, blackboard key
0x94ab2a21fae34e45) is unresolved, so it is not the gate. Proposed: a Native-only mouse-direction value on
0xd2 only. Findings `$E/nm6r3/look7/findings-look7.md`; checkpoint CP-134.

**NM-6-R3-E (CP-133): v0.2.77 STRICT NO-GO; look7 kit sealed, STOPPED at the launch gate.** Read-only
look7 has breakpoints at 0xa13fde (action resolved by the direction accessor; caller [rbp+8]) and 0x722601
(script node key, blackboard key, result). Sampler TDD 17/17, 9/9 mutants, verified against sealed look6.
Kit `~/Games/order1886-nm6r3-h-look7/` (manifest `a5ee8b4e`, CP-118 binaries and saves); production code
untouched. Launch needs owner authorization. Checkpoint CP-133.

**NM-6-R3-E (CP-132): v0.2.77 STRICT NO-GO; look6 observed, sealed, at the implementation gate.**
Session `20261215T071500Z-native-gdb-look6` (exit 0, MANIFEST `a6142682`, read-only). The gameplay map is
consumed by name-keyed script pollers (reader stacks in `$E/nm6r3/look6/findings-look6.md`). The
direction accessor 0xa13eb0 / script node FUN_007225d0 (value beyond ±0.4 → blackboard boolean) loses one
poller exactly when LOOK completes; the owner needed right and left. Proposed: read-only look7 to name the
action, then a Native-only mouse-direction value on exactly that gameplay-map action. Checkpoint CP-132.

**NM-6-R3-E (CP-131): v0.2.77 STRICT NO-GO; look6 kit sealed, STOPPED at the launch gate.** Read-only
`look6` (gameplay mapper found by ID signature without arrow input; read watches on mapper+0x50 and on
the flags+value of actions 0x50 and 0x6). Sampler TDD 18/18, 7/7 mutants. Kit
`~/Games/order1886-nm6r3-g-look6/` (manifest `c8958c2f`, CP-118 binaries and saves); production code
untouched. Launch needs owner authorization. Checkpoint CP-131.

**NM-6-R3-E (CP-129–130): v0.2.77 STRICT NO-GO; look5 observed, sealed, at the implementation
gate.** Session `20261215T065559Z-native-gdb-look5` (exit 0, MANIFEST `ad955e09`, read-only; kit
`order1886-nm6r3-f-look5`, manifest `34be4a87`). Mouse-only: 0 gameplay-action edges in 32 s
(sufficient coverage). Arrows move 27 actions in 3 mappers (gameplay 212-action mapper: 22 at −1 + ID
0x50; camera mappers IDs 3/7 → FUN_00adb7a0 → controller). Gameplay-mapper consumer not identified. The
CP-128 snapshot-signal idea is withdrawn (camera code reads the snapshot). Proposed: read-only look6,
then a gameplay-map-only directional contribution. Findings `$E/nm6r3/look5/findings-look5.md`;
checkpoints CP-129, CP-130.

**NM-6-R3-E (CP-127–128): v0.2.77 STRICT NO-GO; look4 observed, sealed, at the implementation
gate.** Owner-authorized session `20261215T064023Z-native-gdb-look4` (exit 0, MANIFEST `4621afff`,
read-only). FUN_006a53f0 site A: 0/4,101 ones for mouse vs 354/470 for arrows; site B never called;
the owner saw LOOK complete only during the arrows. Correlation strong, causation not established: the
observed consumer zeroes already-zero fields, and the arrows also feed the action map (0x90bd1f),
which look4 cannot separate. A narrow snapshot signal is feasible and rotation-neutral but premature.
Proposed: read-only `look5`. Audio anomaly under gdb is recorded only. Findings
`$E/nm6r3/look4/findings-look4.md`; checkpoints CP-127, CP-128.

**NM-6-R3-E (CP-125–126): v0.2.77 STRICT NO-GO; read-only observation kit sealed, NOT launched.**
Owner decisions at the CP-124 gate applied: the BUG-02 look-activity experiment is **reverted**
(`10f6293`; src/tests/gpu byte-identical to CP-118 `2f92131b21`; suite exit 0, 47/47 mutants, 72
Python OK), and one read-only observation is prepared: probe `look4` records the 0/1 result of the
snapshot look test FUN_006a53f0 (|owner+0x964/0x968| > 0.01, which the native mouse never produces by
design) at both call sites. Sampler TDD against real gdb + fake inferior (9/9, 3/3 mutants killed).
Kit `~/Games/order1886-nm6r3-e-observe/` (manifest `2dbd1216`, identity `a56fd517`, CP-118 binaries
byte-identical, CP-118 kit untouched). **Launching needs a separate explicit owner authorization.**
Checkpoints `$E/checkpoints/CP-125.md`, `CP-126.md`; report NM6_R3.md §NM-6-R3-D.

**NM-6-R3-D (CP-120–124): v0.2.77 STRICT NO-GO; experiment analyzed and CLOSED at the gate.**
R3-E result (CP-124, `$E/nm6r3/bug02/findings-r3e.md`): the look-activity hook **executed and
delivered** (4,020 frames with profile bits during native application, neutral stick step, consumers
downstream of the stub) but **LOOK still never completed** → the activity-flag path is not the
tutorial gate; option A refuted; no duplicated rotation; post-LOOK slow = focus/zoom analog rate +
227 s unfocused stretch (not device ownership; speed identical after refocus). Pending owner
decisions: revert `ba05d2b15a`+`2aa7dc63fa` (recommended, restores CP-118 code line) and optionally
authorize one READ-ONLY gdb action-evaluator observation (FUN_0090bc10 axis-8/9 + snapshot floats)
before any further BUG-02 code. CP-118 acceptance 21/21 PASS remains the baseline; both kits sealed;
sessions authenticated and read-only; no live processes. Full prior record follows.

**NM-6-R3-D (CP-120–122): v0.2.77 STRICT NO-GO, sealed EXPERIMENTAL kit at the launch gate (NOT
launched — owner brief stop).** CP-118 acceptance completed **21/21 PASS**: BUG-01, BUG-03 and the
BUG-04 focus/zoom transition corrections physically accepted; telemetry cross-verified and the
session `20261215T045149Z-native` sealed read-only (CP-120): real weapon ADS occurred and applied
(`0x2c`/−0.07 x3,030 + cover `0x6c`, 2,053 applied, release→applied 0.01–0.04 s), zero genuine
unowned zoom-family blend frames (48 flagged = 24 designed sub-floor + 24 Blacksight-entry
exclusions), Blacksight/idle unchanged; owner-only feel judgments and the missing pad record marked
as such. The post-analog "controller-like sensitivity" report has no host routing signature —
folded into the D-checklist §2 probe. BUG-02 experiment (CP-106 option A, reversible): `ba05d2b15a`
third verified hook on the stick-component call (`0xae83ea -> FUN_00adb7a0`, window `0xae83e3+32`
hashed; bytes/site/hash re-verified against the prepared image BEFORE implementing; production
camera_verify PASS 5 ranges/3 sites); POST-injection (original recomputes component+0xe8 =
owner+0x948 first), hook ORs bits 0x2/0x4 per axis from the accepted native mouse's shaped stick
sample past the guest radial dead zone 0.15; output floats never written → structurally no double
rotation; inert legacy/trace-only/capture-loss; rollback = CP-118 kit. R3DReview confirmed guest
semantics/timing/gating and found one P0 blocker (hook received the original's clobbered rdi),
fixed RED-first in `2aa7dc63fa` (slot reload; asm fake clobbering volatiles + rax sentinel; new
mutant): 55/55 mutants killed, full input suite exit 0, 72 focused Python OK, mouse-settings exit 0.
Kit `~/Games/order1886-nm6r3-d-owner-test/` (manifest `1fa203b3…` 550/550, ELF `82abd391…`,
receipt `870eb3ed…`, source `2aa7dc63fa` clean Noble build; wrapper/GPU/FSR/launcher/worker
byte-identical to the accepted CP-118 kit; untouched state). CP-118 identities preserved: source
`2f92131b21`, docs HEAD `4dac8ee38b`, manifest `ba30c618382c01aa`. Report:
[NM6_R3.md](docs/research/native-mouse/NM6_R3.md) §NM-6-R3-D. The CP-095/CP-104 packages
are historical references only, not final candidates.

NM-5AB-R4 accepted 10/10, source `9a8075be56`, ELF `44b4853d`, GPU `1e51fd44`.
CP-050 protects the exact runtime, wrapper, manifests and authenticated session. Owner
accepted rifle ADS during rotation with no enemies and near enemies in both retail modes,
plus accepted transitions, grenade/Blacksight, F1 sensitivity and hot cheats.
NM-5AB-R4A accepted by the owner for continued development (CP-060): candidate `42ee88f279`
(F1 > Controls > Aim Assist Off/Auto/On over the game's reader `ae8713`, live; Infinite throwables
fix), protected at `$E/protected-nm5abr4a-accepted-42ee88f`. Unexecuted desktop checks go to the
NM-6 final regression matrix. CP-071 pause/cursor 12/12 and CP-074 left-click 16/16 accepted.
CP-075 preserves the exact CP-074 source/runtime/kit/session at `$E/nm5c/protected-click-b6a0b0d/`.
NM-5C-S initial 14/16 is protected in CP-079. R1 (`1031653746`) accepted 12/12 and closed in
CP-081; exact source/kit/session at `$E/nm5c/protected-r1-1031653746/`.
NM-5D accepted 8/8 (`1bf761a61b`, CP-084), protected at `$E/nm5d/protected-nm5d-1bf761a/`.
NM-6 CP-086 owner reported 17/18 PASS, launcher/F1 round trip NOT TESTED, and repeated
chapter navigation failure (general menu navigation partial); protected in CP-087.
NM-6-R1 `ca31bdfe7b` accepted 9/9 in CP-091; CP-090 retains the exact tested kit.
See [the evidence matrix](docs/research/native-mouse/NM6_QUALIFICATION.md) for what
the diagnostic and launcher records do and do not confirm. NM-6 is closed for this scope.
NM-6-R2 is deferred, not implemented and not a v0.2.77 blocker; preserve CP-092, no R2A.
`53efcee2af` is the private same-source candidate based directly on public v0.2.76.
[NM-7-CI](docs/research/native-mouse/NM7_WINE.md#nm-7-ci-cp-100101) replaces complete
Linux cross-build work. Authorized artifact run `49208945089` uses `53efcee2af`.
Four corrected test fixtures passed under Linux and Wine; CP-099 remains historical.
Verify the actual package, update and receipt before the owner Wine gate. No publication.

NM-4 owner result: movement 8/8 PASS, ADS FAIL. NM-4.1 (`ee5404f`) extends the adapter at the
game's own yaw/pitch integrator calls (CUSA00785 01.02 only, SHA-256 verified, no partial install),
lock-free consume-once mouse core, legacy stick path kept when the adapter is not live. Native
transfer 0.999–1.000 at 30 / 60 / 120 Hz vs legacy 0.67–0.75. Off by default; developer switch
`ORDER1886_NATIVE_MOUSE=1`. See `docs/research/native-mouse/OMP_RESUME.md` for gate and scope.
Evidence outside Git: `~/Projects/order1886-native-mouse-evidence`. Private kit:
`~/Games/order1886-nm41-owner-test/{native,legacy}`. Existing desktop shortcuts still launch
the old NM-4 reference kit. Nothing pushed; the CI workflow change is local only.


## v0.2.75 Linux final validation (CachyOS, worktree `/home/pixel/Projects/order1886-v75-rc-linux`)

Continued on 2026-12-09 on the Linux host from the verified transfer bundle. Full record:
`docs/verification/V0275_LINUX_FINAL_VALIDATION.md`; evidence (outside Git) under
`/home/pixel/Projects/order1886-v75-linux-evidence/`.

- Code change: `619cfd2` — the Linux packager bundles by soname when `ldd` prints a path as the
  library name (CachyOS ld.so line); CI on Ubuntu unaffected. No native/launcher change.
- Local packaging needs a Python whose prefix holds `LICENSE.txt` (uv's standalone CPython keeps it
  in `lib/python3.13`); the evidence `pyenv` uses a private copy with the notice at its root.
- Runtime runs go through headless gamescope with `WAYLAND_DISPLAY` unset (never the desktop);
  `gamescopectl screenshot` for shots. R4 needs a KDE window for KWin resizes.
- The game folder beside a test install must be a real directory (v0.2.74+ refuse symlinks); a
  btrfs `cp --reflink=always` costs no space.
- Known minor issue for a follow-up: while a session runs, `state.get` is refused ("already
  running") after an F1 change, because `menu_settings_import` writes `settings.json` under the
  session lock. Pre-existing when `settings.json` exists; Pkg-1B extends it to fresh installs.
  The launcher only polls during a session on the Achievements page.
- An unrelated Wine/vkd3d workload on the host caused one amdgpu ring timeout + MODE1 reset during
  an R4 attempt (runtime "innocent"); that attempt is excluded and was re-run clean.

## v0.2.75 Release Recovery & Integrity Audit (branch `release/v0.2.75`, worktree `C:\Projects\order1886-v75-rc`)

Taken over on 2026-12-09 after the prior Claude session stopped at `feat/royal-archives-launcher`
(`ac48d36`, package `20261209T171842Z`) due to usage limits, and after the project owner explicitly
rejected the Royal Archives launcher interface redesign.

- **Milestone 1 (Recovery & candidate identification):**
  - Confirmed zero active build processes (`preview_server.py` PID 34540 only).
  - Identified last published stable release: `v0.2.74` (`ba61e28`, `origin/release/v0.2.74`
    tip `cbf8f7e`).
  - Preserved all existing branches and worktrees untouched (`C:\Projects\order1886-royal-archives`
    at `ac48d36`, `C:\Projects\order1886-int-v0.2.75` at `6432a55` / `pkg1-int-w2-final`,
    `C:\Projects\order1886-perf-p0` at `61a61bd` / `perf-p3e-v2-win-final`).
  - Branched `release/v0.2.75` in clean LF worktree `C:\Projects\order1886-v75-rc` from `6432a55`
    (`pkg1-int-w2-final`), which integrates `pkg1-int-final` (`b2afe21`: Pkg-1A/B/C/V1) + W1
    (`2fe4582`) + W2 (`6432a55`) while keeping the original launcher interface intact.
  - Submodules initialized locally (`6/6` pinned commits match `v0.2.74`); experimental
    multiplayer verified absent.
  - Recovery checkpoint tag: `v0.2.75-rc-recovery-start`. Next: Milestone 2 traceability matrix.
- **Milestone 2 (Implementation inventory & traceability matrix):**
  - Created `docs/verification/RELEASE_IMPLEMENTATION_MATRIX.md` auditing all 25 items from
    `v0.2.69..v0.2.74` baselines, PKG-1A/B/C/V1, D1 supersession, P3-E / Issue #27 Atrium /
    boot-fault / parallel-recording / Royal Archives / experimental multiplayer exclusions, and
    identifying 3 missing non-UI items on `feat/royal-archives-launcher` queued for Milestone 3
    (`36f6a46` POSIX ZIP packaging, `703209b` optional `--windows-only` receipt/workflow, and
    `0.2.75` version metadata + accurate original-launcher release docs).
- **Milestone 3 (Integration discrepancy resolution & release prep):**
  - Cherry-picked `36f6a46` (Windows PS 5.1 POSIX ZIP packaging `order1886_zip.py` + test) and
    `703209b` (optional `--windows-only` release workflow/receipt support; dual-platform CI
    unchanged when `.platforms` is absent).
  - Updated `launcher-go/wails.json` `productVersion` to `0.2.75` (no BOM).
  - Authored accurate `docs/releases/v0.2.75.md`, `CHANGES.md`, and `README.md` entries with zero
    Royal Archives or unverified feature claims; verified `launcher-go/order1886-frontend/` and
    `launcher/` have zero diff vs `6432a55` / `cbf8f7e`.
  - Pre-build recovery tag: `v0.2.75-rc-prebuild`. Next: Milestone 4 clean build & source-to-binary.
- **Milestone 4 (Clean rebuild & source-to-binary verification):**
  - Clean native build (`bash build.sh --test`): **66/66 native checks PASS**; `order1886-runtime.exe`
    SHA-256 `db835ea0a4d0d722b8f8c30dd8df2b533d936920c3f07670cd9692ad1b9985ca`,
    `source_revision: b20b84b2e7899779504f79b86f5a42de65f950d0`, `source_dirty: false`,
    `source_files_sha256: 5bb888f20a68148e5600220d780df58a188ada0dc156ce40f8fb9e116cda3123` (identical
    native source hash to W1/W2 `f3f3922`). `spirv-val --target-env vulkan1.3` **3/3 PASS**.
  - Clean Go/Wails package (`20261209T175942Z`): `The Order 1886.exe` (`2e387270...`, `ProductVersion`
    `0.2.75`), `order1886-worker.exe` (`c4ecf291...`, CFG cleared), `order1886_fsr3.dll`
    (`c505358e...`), `order1886_fsr4.dll` (`88afead9...`), portable smoke PASS.
  - Verified verbatim embedding of all 10 original frontend files (`launcher-go/order1886-frontend/`)
    in `The Order 1886.exe` (0 `royal/` assets), `order1886-win-x86_64.zip` (`68ad82b3...`,
    149,061,191 bytes, 339 members, 0 backslashes, `recomplauncher.json` absent for updater).
  - Next: Milestone 5 regression suites, packaged original UI & live verification, updater gate.
- **Milestone 5 (Regression, UI, updater & runtime verification):**
  - Go: `go vet ./...` PASS, `go test ./...` PASS (`launcher-go`, `internal/pkgpath`,
    `internal/updatehost`, `internal/updates`), `go test -tags noui .` PASS.
  - Python: `756` tests run (`2` fail, `3` error — exact 5 W1 baseline IDs, `0` new); targeted
    suites `71/71` + `test_game_update.py` `5/5` + `test_order1886_trophies.py` `11/11` +
    `test_order1886_trophy_history.py` `5/5` (under `order1886-pyenv`) PASS.
  - Packaged original UI: cold `656.23 ms`, warm `435.48 ms`, `WM_CLOSE` `exit 0`, screenshot
    `ui-check/baseline-wails-home.png` confirms restored original launcher UI.
  - Windows updater gate (`validate_windows_update.py`, `v0.2.74` `20261209T143042Z` →
    `v0.2.75` `68ad82b3...` against `b20b84b`): `TestPackagedHelperBinaryApplies` + `14/14`
    contract tests PASS (`0` skips), byte-exact rollback restored `v0.2.74`.
  - Cross-platform workflow audit: `docs/releases/v0.2.75.platforms` absent so `order1886-release.yml`
    builds BOTH Windows & Linux from tag; Linux updater intentionally off (`update.go`), Linux
    upgrades via `order1886-linux-x86_64-v0.2.75.tar.gz` / `recomplauncher.json`.
  - Post-rebuild live smoke (`db835ea0...` + `c4ecf291...`): prepared boot image, preserved 5
    runtime-owned keys, imported v18 seed, initialized Vulkan/FSR3/overlay/modules, stopped at
    host OS `error 1455` (`ERROR_COMMITMENT_LIMIT`, `7.78 GB` free OS virtual commit); W1/W2
    physical RTX 5050 evidence (`8bfd3110...`) applies directly (`source_files_sha256` identical).
  - Next: Milestone 6 parity matrix update, Linux handoff doc, final report, and Linux bundle.
- **Milestone 6 (Final integrity report & CachyOS Linux handoff):**
  - Updated `docs/verification/RELEASE_IMPLEMENTATION_MATRIX.md` with explicit Windows and
    Linux verification columns and cross-platform parity audit (`19` verified/included items, `0`
    missing/regressed, `6` intentionally excluded).
  - Created `docs/verification/V0275_LINUX_VALIDATION_HANDOFF.md` and
    `docs/verification/RELEASE_INTEGRITY_FINAL_REPORT.md`.
  - Overall Verdict: **NO-GO for immediate public release** (mandatory CachyOS RX 9070 XT /
    RADV build, packaging, and runtime validation PENDING); **GO for CachyOS Linux transfer** via
    verified bundle `C:\Projects\order1886-perf-evidence\v0.2.75-rc\bundle\order1886-v0.2.75-rc-linux.bundle`.
  - Final recovery tag: `v0.2.75-rc-final`. Stopped awaiting owner review and CachyOS validation.

## PKG-1-W1 Windows Integration Validation (branch `validation/v0.2.75-pkg1-windows`, from `b2afe21`)

Started Windows/NVIDIA validation of v0.2.75 integrated candidate (`pkg1-int-final` `b2afe21`,
base `cbf8f7e` v0.2.74) in isolated worktree `C:\Projects\order1886-int-v0.2.75` (`pkg1-int-win-start`
at `b2afe21`; P3-E worktree `C:\Projects\order1886-perf-p0` preserved at `perf-p3e-v2-win-final`
`61a61bd`). Record: `docs/verification/2026-12-09-pkg1-w1-windows-validation.md`.
- Commit 1 (bundle import & baseline): verified SHA-256 `b71e44b2...`, fetched prerequisite
  `origin/release/v0.2.74` (`cbf8f7e`), verified bundle (`is okay`), imported all 8 refs cleanly,
  initialized all 6 submodules, verified RTX 5050 Laptop / driver `621.47` / Vulkan SDK `1.4.363.1`
  (`VK_LAYER_KHRONOS_validation`, `maxSubgroupSize=32`, `VK_AMD_buffer_marker`/`VK_EXT_device_fault`/
  `VK_NV_device_diagnostic_checkpoints`). 0/4 game launches used; proceeding to build & test suites.
- Commit 2 (build & automated tests): built v0.2.75 (`8bfd3110...`, `source_dirty: false`, `66/66`
  native checks pass incl. `vk-device-loss`, `spirv-stage-builtins`, `vk-subgroup-size`,
  `shader-cache-version` 18/50, `blob-index-test`) and v0.2.74 baseline (`2feb7651...`, `62/62`
  native pass); `spirv-val --target-env vulkan1.3` passed 3/3 dumped stage modules; Python suite
  `753` run (`2` fail, `3` error) matches v0.2.74 (`728` run, exact same 5 pre-existing IDs/sigs,
  `0` new); targeted F1/subgroup/RecompLauncher/menu/layout/cache/updater suites all green (`69/69`,
  6 Linux-only ABI tests skipped; no Go toolchain). 0/4 game launches used; preparing harness.
- Commit 3 (pre-runtime checkpoint, tag `pkg1-int-win-pre-runtime`): harness `pkg1_w1_run.py`
  passed 9/9 dry-run checks (both binary SHA-256/receipts, `VK_LAYER_KHRONOS_validation`,
  `spirv-val.exe`, v17 seed 871 `(11, 17)` metas, `launcher.order1886_worker.Worker`, `SetWindowPos`
  resize stress, `PrintWindow` capture, real `WM_CLOSE` exit 0). 0/4 launches used; starting L1..L4.
- Commit 4 (runtime validation evidence, 4/4 launches used):
  - L1 (v0.2.74, Core+Sync Val ON, v17 seed, 20 resizes): PASS (rc 0, 1391 ms); reproduced
    `VUID-StandaloneSpirv-Flat-06202` x20 (`58/871` `spirv-val` failures); 7.17 FPS under Val.
  - L2 (v0.2.75, Core+Sync Val ON, v17 seed, 20 resizes): PASS (rc 0, 1390 ms); **`Flat-06202`
    dropped 20 -> 0**, 0 subgroup/threading VUIDs, refused `binary version 811`, migrated 853
    metas to `(11, 18)` (`0/853` v18 `spirv-val` failures), 7.34 FPS, visual parity verified.
  - L3 (v0.2.75 via `launcher.order1886_worker.Worker`): hit pre-existing Windows `exit-3`
    (`lock.c`) boot fault at 11 s; confirmed 5 pre-seeded runtime-owned keys preserved in `runtime.ini`.
  - L4 (v0.2.75 via `Worker`, `launcher-state` + L2 v18 cache): PASS (rc 0, 1203 ms); reused
    `415/854` v18 pipelines, wrote all 3 `F7`/`F8`/`F10` capture packages (`artifact`, `clean`,
    `manual`), saved F1 `vsync=0` + `presentation_filter=linear` + all 5 runtime-owned keys on
    `WM_CLOSE` with F1 open; fresh restarted `Worker` imported both F1 edits into `settings.json`
    and preserved all keys into next-Play `runtime.ini`. Finalizing report & `pkg1-int-win-final`.
- Commit 5 (FINAL, tag `pkg1-int-win-final`): **VERDICT: GO** for v0.2.75 candidate progression.
  Remaining limitations explicitly recorded: no Windows live GPU fault injection (unit-tested in
  `vk-device-loss-test`, Linux runtime-verified); 2nd live launcher Play restart verified via fresh
  `Worker` import/round-trip without exceeding 4-launch cap after L3 hit pre-existing `exit-3`
  (`lock.c`) boot fault; no Go toolchain on host; `draw-pipe-copies-test` & 6 Linux ABI Python
  tests Linux-only; `ShaderBinaryVersion` 50 unit-tested; facial black-dot/glyph defects not
  declared resolved. No pushes, production merges, releases, or issue closures. Stopped awaiting owner.

## Pkg-1 integration (branch `integration/v0.2.75-pkg1`, from v0.2.74 `cbf8f7e`)

Integrated Pkg-1A (`f2793fd`), Pkg-1B (`d042192`), and Pkg-1C/V1 (`3f383a3`) at `8bd60af` (conflicts in
`HANDOFF.md` and `build.sh` resolved by keeping all package records and test targets). Record:
`docs/verification/2026-12-09-pkg-1-integration.md`. Tags: `pkg1-int-start` (`cbf8f7e`),
`pkg1-int-pre-runtime` (`8bd60af`), `pkg1-int-final`. Raw evidence: `~/Projects/order1886-int-evidence/`
(not in Git).
State: COMPLETE on Linux/RADV, **GO for Windows validation**.
- Native (`bash build.sh --test`): exit 0 (`33befe8a…` runtime, `fe730531…` `libps4gpu.so`, `source_dirty: false`);
  includes `draw-pipe-copies-test` (#91), `vk-device-loss-test`, `shader-cache-version-test` (18 / shaderext 50),
  `spirv-stage-builtins-test`, `vk-subgroup-size-test`, `blob-index-test` (after 1 pre-existing under-load flake).
- Python: 753 tests match `cbf8f7e` baseline (728) by normalized ID and signature; 30/30 targeted Pkg-1/RecompLauncher
  and 19/19 menu/layout tests pass.
- Runtime (4/4 launches; 0 used before takeover):
  1. v17 seed + validation (`r1-v17-migrate`): 347 binary-version refusals, 451 `(11, 18)` metas, 0/451 `spirv-val`
     failures, 0 `Flat-06202`, wave 64, QTE/cinematics/F1 OK, `sun sync 1, htile expand 1, frames queued 1`.
  2. Launcher Play 1 (`r2-launcher-play1`, no `settings.json`, 5 runtime-owned keys): live scaled bottom-right overlay,
     F1 saved `vsync=0`, `linear`, `hdr_knee=85`, `show_fps=0`, kept all 5 runtime-owned keys.
  3. Launcher Play 2 after real worker restart (`r3-launcher-play2-restart`): `settings.json` created from F1 import,
     all F1 + runtime-owned keys persisted live in F1 UI, v18 cache reused (0 binary-version refusals, 0/150 `spirv-val`
     failures), F7/F8/F10 captures written.
  4. Probe v18 reuse + 60 KWin resizes + `present` device loss (`r4-v18-reuse-resize-fault`): 0 binary-version refusals,
     0/795 `spirv-val` failures, 60/60 `Recreate the swapchain` (0 `Skipping frame`), injected fault -> breadcrumbs + exit 23.
- Windows validation bundle: `~/Projects/order1886-int-evidence/v0.2.75-pkg1-windows.bundle` (verified).
No push, public merge, release, or Pkg-2 work performed.

## Pkg-1A Vulkan stability (branch `fix/pkg-1a-vulkan-stability`, from v0.2.74 `cbf8f7e`)

Owner-authorized implementation of audit findings G6-F01 (`Semaphore::Wait` spins forever on a lost
device), G6-F07 (swapchain acquire/present/destroy stop without breadcrumbs on a lost device) and
G6-F02 (swapchain recreation outside `Scheduler::submit_mutex`) only. Record, lock-order contract,
progress table, evidence paths and rollback: `docs/verification/2026-12-08-pkg-1a-vulkan-stability.md`.
Start tag `pkg-1a-start`; raw evidence `~/Projects/order1886-pkg1a-evidence/` (not in Git).
State: COMPLETE on Linux/RADV, tag `pkg-1a-final`. Commits 814332f (analysis), 372195e (G6-F01),
6b8acd5 (G6-F07), 6e92ed6 (G6-F02), cc43beb (pre-runtime + fault layer), e51ded9 (runtime results).
Native + #91 + new vk-device-loss-test pass; Python = v0.2.74 record. Runtime 4/4 launches: 180 recreations,
0 threading errors; F1/persistence pass; injected device loss -> breadcrumbs + exit 23. Run 1 (baseline
resize) invalid (driver PID bug). Recommendation: GO as v0.2.75 candidate pending the Windows handoff in
the record (RTX 5050; not in C:/Projects/order1886-perf-p0). Awaiting owner authorization.
V1 closure (tag `pkg-1a-v1-final`, 4 more launches): resize A/B baseline = candidate (180/180 recreations,
0 threading errors, same validation set and pacing; race not reproduced on baseline). F7/F8/F10 packages and
HDR10 output OK; live HDR switching BLOCKED (title never switches, HDR10 pinned). Present device loss ->
breadcrumbs + exit 23; acquire injection is hidden by implicit layers (use VK_LOADER_LAYERS_DISABLE=~implicit~).
Python failures = baseline by ID and signature. Windows/NVIDIA diagnostics note corrected. Pkg-1B not started.
No push, merge or release is authorized; Pkg-1B is not started.

## Pkg-1B: F1 settings persistence (G3-F16), branch `fix/pkg-1b-f1-persistence`

Base `cbf8f7e` (tag `pkg-1b-start`); record `docs/verification/2026-12-08-pkg-1b-f1-persistence.md`.
State: COMPLETE on Linux, tag `pkg-1b-final`. Python-only fix in order1886.py (d1be661):
A, the five runtime-owned keys (overlay_scale/corner/opacity/layout, vibration) are carried across Play
(no F1 control sets them); B, F1 changes are imported when settings.json does not exist yet (a default
install lost them). 15 new tests; Python = baseline by ID and signature. Runtime 2/2 launches (launch 1
partially valid). Restart verified on the launcher side without the game. Recommendation: GO (Linux dev
candidate); Windows round trip pending. Pkg-1C not started; no push, merge or release.

## Pkg-1C-V1: shader-cache compatibility closure (owner-authorised ShaderBinaryVersion 17 → 18)

Tag `pkg-1c-v1-start` = `3abc807`; record `docs/verification/2026-12-09-pkg-1c-v1-shader-cache.md`.
State: COMPLETE, GO for Linux/RADV (tag `pkg-1c-v1-final`). VERSIONED `0794f8f` (ShaderBinaryVersion 18, short-meta guard, shader-cache-version-test);
pre-runtime checkpoint tagged `pkg-1c-v1-pre-runtime` before any launch. Runtime: v17 seed → 347 binary-version refusals, 451 metas rewritten as v18, 0 spirv-val failures, no Flat-06202; restart reused it (0 version refusals, 60 FPS). Only `.meta` needs a version (every replay passes LoadShaderMeta); keys, profile,
pipeline binaries (driver-keyed), and Enhanced Replay need none. Found: a 1–7 byte `.meta` aborts the
runtime (asserting reader).

## Pkg-1C: SPIR-V decorations and required subgroup size (G3-F01, G3-F02), branch `fix/pkg-1c-spirv-correctness`

Base `cbf8f7e` (tag `pkg-1c-start`); record `docs/verification/2026-12-09-pkg-1c-spirv-subgroup.md`.
State: COMPLETE, GO for Linux/RADV (tag `pkg-1c-final`). CORRECTED: 3ed39ca G3-F01 (no Flat on vertex subgroup built-ins), 5707b7a G3-F02 (64 only on
listed stages). Native suite ok. Cache: ShaderBinaryVersion 17 unchanged; the launcher isolates caches per
build ABI. A bump to 18 was required before release integration: done in Pkg-1C-V1 (`0794f8f`). Pre-runtime checkpoint tagged `pkg-1c-pre-runtime` before any launch (plan in the record). Runtime: Flat-06202 gone in the candidate run and cache (0/451 vs 29/451), no new validation ID, wave sizes 64 in both arms, visuals matched, warm reload 60 FPS. Run 1 was invalid (missing LD_LIBRARY_PATH). No push, merge or release.

## Windows performance overhaul (branch `perf/stutter-frame-pacing`, from verified 2083ef0)

Stutter & pacing phase started (2026-12-04l). §2 RESOLVED with existing evidence: the 13.9 FPS
catastrophe window is a CHECKPOINT LOAD (`save data 'Playthrough01' mounted` at that position;
zero guest flips for 4 s while CPU busy and GPU starved/downclocked) - guest-side streaming,
not a renderer defect; its 17-stall aftermath is cold-cache re-upload. The 46 in-gameplay
stalls could not be localized with old telemetry (all stages stop together), so a bounded
`submit_gfx` frame-trace event was added (228a88c: submit timestamp + pipe backlog; no new
threads) and the report localizes spikes automatically (86fafc7). Validation run clean
(stall-decomp-2: 52.5 FPS, 1 stall >50 ms on the scripted route). §3 CLOSED: display is 60 Hz
FIFO, frames_queued=1, no VRR; controlled A/B fq21 pair showed frames_queued=2 IDENTICAL
presentation cadence (90% vs 87% on-grid), slightly WORSE tail lows (0.1% low 36.8 vs 30.4)
and +17 ms latency by construction -> REJECTED, default unchanged, no code change. Mixed
24-29 ms zones = throughput-boundary quantization, not a presentation defect. (fq22-a died to
the exit-3 boot family again - 6th occurrence, fault.dmp kept, owner stability item.) §4:
ACCELERATE prompt crops inconclusive (route-phase confound); F10 in-session capture added.
Next: developer-controlled live session with submit_gfx localization + F10 capture.

Session #2 COMPLETE (2026-12-04m, live-20261205T020239Z, build d75a0d1b): 156.8 s window,
mean 49.3 / median 58.4 FPS, 32.4% within budget, 87 F7 marks. ALL 40 spikes >50 ms localized
RENDERER-SIDE (guest kept submitting; waits ~0) and root-caused to STREAMING UPLOAD BURSTS:
12/85 windows with 112-166 MB image + 39-83 MB buffer uploads and 140-203 ms GPU-thread CPU
(vs 15-46 steady); the 2 s+ frames are checkpoint loads (excluded). §2 CLOSED with evidence.
§3 CLOSED (q2 rejected, q1 kept). §4 open (no F10 capture taken this session). Report fixes:
honest wait-attribution threshold + quoted-CSV CPU parsing (this commit). NEXT (owner
decision): upload-burst budgeting on stage B (bounded per-frame upload bytes) - reopens the
closed buffer/texture paths ONLY on this new evidence; first step is one instrumentation
round on the per-frame upload distribution inside burst windows. Session evidence outside
Git; game left running; nothing pushed; multiplayer isolation intact.

Upload-burst instrumentation round COMPLETE (2026-12-04n): per-frame histogram, reason split,
ImageId-keyed alias discriminator, staging/detile counts, per-stage CPU times (7412ea6,
25422c7, 40198d5; all FRAME_STATS-gated, zero cost off). Results (report section
"Upload-burst measurement round"): (1) steady streaming (~5 MB buffers + 16-33 MB aliased VT
images per frame) costs 1-2 ms/5 s of stage B and the scripted route shows ZERO >100 ms
frames during movement - upload volume is not the CPU bottleneck; (2) the 300/frame alias
duplicates are real but tick-scoped coalescing records ZERO hits (pair spans submissions;
sizes differ per view) - flip-scoped memo would need arena/staging lifetime ownership
changes = architectural review territory for ~1.3 ms/5 s; coalescing implementation REVERTED
(7e39f45, 9a0f6cd) per the evidence-only rule, instrumentation kept (build 0c3b0536, 61/61);
(3) 19-23 of 21-24 gameplay stalls (60-1500 ms) have NO runtime wait attribution at all
(rb/ticks/recorder/host-copies/compiles all 0; GPU-thread CPU 218 ms of a 2194 ms frame) -
the evidence now points at the game's own streaming/logic pacing, unproven; the next bounded
round is per-thread activity during stalls (etw/xperf one-shot captures on >150 ms events)
to name where the 2 seconds go before ANY further optimization. Checkpoint: 0c3b0536-build
branch tip after docs commit.
ETW stall-attribution round COMPLETE (2026-12-05, investigation only): one-shot elevated WPR
(CPU/FileIO/DiskIO/VirtualAlloc) over the scripted heavy route; 7 stalls >150 ms reproduced
under tracing and attributed via tracerpt XML + scripts/etw_analyze_raw.py (WPT unavailable;
classic CSwitch v5 decoded from its 28-byte binary record; wall alignment anchored on the
frame-trace mtime after boot-arithmetic drifted 7 h). Verdicts: 6/7 stall windows show game
threads ON-CPU in the normal submit/flip path, control-identical - the unattributed gameplay
stalls are heavy-frame CPU work, NOT hidden synchronization (round question closed); the 2.9 s
checkpoint window carries a CONFIRMED runtime-side amplifier: ~2 500 synchronous
create/close cycles + thousands of metadata queries + repeated directory scans from the
pipeline-cache layer (cache_storage.cpp Save/Load, CountBlobs/ForEachBlob) - proposals R1
(async persistence + in-memory blob index) / R2 (handle pool) await ARCHITECTURAL REVIEW,
nothing implemented; one mid-play stall = external disk contention; ~18% of window samples
symbolize to a fmt::format region the gated logger cannot be paying - disassembly follow-up
flagged, not claimed. Evidence: docs/verification/2026-12-05-etw-stall-attribution.md +
etw-stall-3 (ETL kept, 51 GB export cleaned); environment restored (no sessions, Balanced).
R1 pipeline-cache blob index IMPLEMENTED (2026-12-05, authorized architectural review):
contract docs/verification/2026-12-05-r1-blob-index-architecture.md (8225afb), implementation
cc60d87 + stats-print follow-up. In-memory tri-state index (Absent/Pending/Present+size) over
the cache dir, one O(1) mutex, built once at Open(), worker updates post-rename, self-heals on
any Load failure; ORDER1886_BLOB_INDEX=0 restores the exact legacy path. Load skips open-on-miss
and the GetSize metadata query; CountBlobs/ForEachBlob served from memory; capacity-bounded with
filesystem fallback; on-disk format unchanged, no user cache invalidated. 62/62 native checks
incl. 10 new blob-index-test sub-tests. MEASURED (focused continue-route A/B, warm+cold, medians):
2256 GetSize metadata queries eliminated per checkpoint load, directory scans reduced to the
single Open build; NO regression in throughput/p99/lows; NO reliable checkpoint-load improvement
(warm ON ckpt-sum 3168 vs OFF 3386, cold ON 3455 vs OFF 3061 - within +/-25% noise) - confirms the
ETW verdict that the pause is guest-bound. Honest correction: the ETW ~2500 Create/Close storm is
the WRITE path (already async, unchanged by R1); R1 is read-side. R2 (deferred writes): GO
conditional, SEPARATE acceptance (drain-on-close, bounded drop-with-recompile queue, move-capture),
NOT implemented. Diagnostic: ORDER1886_BLOB_INDEX_STATS=1 emits counters via the IO worker.
Evidence C:/Projects/order1886-perf-evidence/r1-blob-index. Nothing pushed; F1/shadow/#91/replay/
frames_queued=1/multiplayer untouched.
R2 cache-persistence reliability IMPLEMENTED (2026-12-05, separately authorized; 0910898 +
04ad9c3): drain accepted writes on clean shutdown (ProcessIO drains after stop, 30s deadline,
remainder dropped+counted); race-free enqueue/shutdown via a shutting_down flag set on EVERY
stop path (explicit Close AND the io_worker jthread destructor at process exit) and held until
next Open; queue bounded by items (ORDER1886_CACHE_QUEUE_ITEMS=2048) + bytes
(ORDER1886_CACHE_QUEUE_BYTES=128MiB), full queue drops regenerable writes (counted, index
Absent) never blocking gameplay; WriteVector payloads moved not copied; async IO + atomic
tmp+rename + FIFO same-key ordering + read-after-write preserved; index consistent on
success/fail/reject; Cache IO counters (dropped/failures/max-items/max-bytes/drain-ms) via
GetCacheIOStats + printf. 62/62 native checks incl. 5 new R2 regression tests (drain, duplicate
ordering, queue bound+drop, concurrent enqueue/shutdown, interrupted persistence). Smoke (warm
continue, 150s): dropped=0 failures=0 max-items=42 max-bytes~828KiB, FPS 54.1 p99 24.38 - NO
regression, no FPS claim (checkpoint pause still guest-bound ~2.2s). LIMITATION: DataBase::Close/
PipelineCache::Sync has NO caller in renderer shutdown (~PipelineCache only stops warm-up); drain
fires via the jthread destructor on normal exit, NOT wired into ~PipelineCache (StopWarmUp documents
an ntdll crash joining parked threads at exit - separate risk-bearing change, out of scope).
drain-ms=0 in smoke because bench kills (no destructors); drain validated by TestShutdownDrain.
Evidence r1-blob-index/r2-smoke*. Nothing pushed; protections untouched.
FINAL PERFORMANCE CONSOLIDATION (2026-12-05, optimization phase CLOSED): clean candidate
built at revision 3950284 (runtime SHA cfc94ffa…, 62/62 native checks; source_dirty=true is the
autocrlf artifact only). Controlled A/B/C (warm seed, same save, continue route, 1080p/native60/
FG-off, instrumentation off, round-robin medians): A v0.2.71 (n=1) 45.9 FPS p50 21.45 p99 30.77
1%low 32.5 ; B 2083ef0 (n=2) 53.05 / 17.81 / 27.2 / 37.1 ; C candidate (n=2) 53.05 / 17.63 /
24.97 / 40.05. => candidate vs production +15.6% FPS, p99 -19%, 1%low +23%; candidate vs accepted
baseline B identical FPS with better p99/lows (NO regression). Checkpoint worst ~2.2-2.4s across
ALL THREE = guest-bound, unchanged (consistent with ETW + R1/R2). Caveat: A n=1 (two v71 runs hit
the exit-3 dark-boot family; only the long-cooldown retry entered game); v71/b2083 run only when
staged IN-TREE (probe adds clang64 PATH solely for out/ runtimes). Correctness gates on the actual
candidate runtime: F1 open/close x3 + Insert alias + settings toggle + F9 pill + exit-with-menu-
open persistence + restart reuse (warm-up 371/668); graceful WM_CLOSE exit 0 in ~2s no hang/crash;
visual frame-sequence white_frac 0.0000 identical luminance vs baseline (real frames, no corrupt).
fmt::format flag CLOSED by disassembly (behind ShouldLog, unreachable at default warn threshold -
attribution artifact, no change). R1 measured: 2256 GetSize queries eliminated/load, no FPS delta;
R2 measured: normal-exit queue peak 42 items/~828KiB dropped=0 failures=0. Reports:
2026-12-05-consolidated-windows-validation.md + linux-amd-validation-checklist.md +
r1-blob-index-architecture.md + etw-stall-attribution.md. DEVELOPER SESSION #3 RUN (live-20261205T172345Z, candidate 3950284): developer-controlled,
harness injected NO input, game NOT auto-terminated (left running after --stop). 284.8s F8 window:
median 58.0 / avg 51.6 FPS, p50 17.25 / p99 33.73 / p99.9 144 ms, 1%/0.1% low 29.6/6.9, 30.8% within
16.67ms, 27 frames >100ms; 70 F7 stutter marks, 2 valid F10 captures (white_frac 0; ACCELERATE-prompt
confirmation pending for the separate baseline). Steady windows 1144 draws/frame, 15.8us/draw, GPU
idle 14.8% = Stage-B saturation; spikes almost all "busy work, no wait attribution" (matches ETW) +
a few GPU-tick saturation + ONE 1941ms cold shader-translation stall (known #71/#79, not new). vs
#1/#2 (ROUTES DIFFER - not a controlled claim): median/within-budget match #2 within variance, no new
stall class. live_report.py hardened (skip partial trace/marker rows). Reports:
2026-12-05-consolidated-windows-validation.md + live-20261205T172345Z/{report.html,summary.md}.
DEVELOPER-EXACT REPRODUCTION SESSION (live-exact-20261205T173900Z, ae1ba4d): same exe (cfc94ffa
verified via running-process path+SHA), byte-identical state-head runtime.ini (native60/1080p/fsr1/
anisotropy0/frames_queued1), Balanced, no scripted input. Developer's 196.4s play: avg 47.3 / median
58.4 / p99 39 / p99.9 196 / max 3496ms, only 31.9% within 16.67ms, 73 F7 marks, GPU idle 30.3%.
RESOLVED the "benchmark higher than felt" question with evidence: 53.05 is a rendered-flip MEDIAN on a
LIGHT fixed route (camera barely moved, cached shaders); real play = lower AVERAGE (heavy right tail:
33ms-cadence judder + checkpoint stalls + NEW shader-compile spikes the scripted route never hit). No
build/config/power mismatch - same binary/settings/plan. Recommendation logged: report avg+within-budget
+stall histogram, not just flip median. Game left running (sha256_stop unchanged); Linux handoff HELD.
FINAL REGRESSION ISOLATION (2026-12-05, four-way manual, same "A Lady in Waiting" ACCELERATE spot,
identical isolated state + warm cache + native1080p/60/FIFO/fsr1/q1, validation/frame-stats/trace OFF,
running-exe SHA verified per build; tool scripts/build4.py 4025dfd): A v0.2.71 29 FPS -> B e211ee0
(recorder+flush+copies) 42 -> C 2083ef0 (+blit) 43 -> D candidate (+R1/R2) 49. NO REGRESSION: monotonic
+69% (29->49). Decisive step A->B (+13, recorder-thread set); B->C +1 (blit neutral here); C->D +6 within
manual variance - R1/R2 do NOT touch render so D ~= C (43-49), not a further gain. Remembered "~55" was
a lighter route/moment. BOTTLENECK: at 43-49 FPS GPU util 31-39% AND CPU 49% both under-utilized, flat
frametime trace, no thermal (72-73C)/power limit -> NEITHER GPU-bound NOR aggregate-CPU-bound; limited by
the single-threaded stage-B submit/recording critical path + presentation cadence (49% CPU ~= 1-2/16
cores). Per-window (live-exact): heavy=CPU/stage-B-bound (submit 26-28ms>budget, submit idle 0%, GPU
starved); light=VSync-capped 60; GPU-bound intervals essentially absent. Remaining 49->60 headroom =
stage-B serial submit = parallel draw recording, owner-decision item CLOSED (f348fa2); no further single-op
lever supported. ACCELERATE prompt CONFIRMED at this spot in D (preserved for Issue #27 visual baseline,
not in perf). state-head restored to render_resolution=native; candidate restored as standing in-tree build
(cfc94ffa/3950284). No engine code changed; no campaign; nothing pushed. Evidence build4/{A,B,C,D}-result.txt
+ verify-*.json; Issue #27 reproduction (live-exact) untouched. Linux/AMD UNVERIFIED. No push/merge/tag;
v0.2.72 not published.
## v0.2.72 unified cross-platform release (2026-12-05)
Release branch release/v0.2.72 from v0.2.71 (620acb6) + merged perf/stutter-frame-pacing (7cb56a2);
runtime rev 3950284 (cfc94ffa). Version bump (wails 0.2.72), docs/releases/v0.2.72.md, CHANGES.md
created, README What's-new, cross-platform compatibility matrix + Issue #27 unavailable status +
accurate per-platform validation levels. **Linux portability defects found + fixed via native CI:**
blob-index-test linked Windows-only onecore (now if(WIN32)) and failed -Werror -Wunused-variable on
the Linux POSIX io_file branch under the stub no-op logger (now -Wno-unused-variable) - both test-only,
production unchanged. **Native Linux CI PASSED** (run 47560862745 on 90ea0c2): native build + all CPU
checks incl blob-index-test + launcher + worker + compat regressions + Linux package + portable smoke.
Windows 62/62 + F1/F9/Insert/persistence/exit + graceful drain + four-way regression (29->42->43->49,
no regression). Issue #27 facial comparison unavailable (Chapter-II scene not reachable; not a blocker
per authorization; no new material graphical regression in reachable scenes). Publication via
order1886-release.yml (builds both packages from the tag commit, publishes after its gates). Physical
CachyOS + native AMD gameplay NOT measured (revised gate = Linux CI build+tests+package). Bundle +
isolated-worktree procedure prepared. No multiplayer merged; #27/#71/#40/#83/#91 stay open. Raw evidence
C:/Projects/order1886-perf-evidence/{r1-blob-index,final-abc,f1gate-candidate}.
Parallel Draw Recording findings preserved on `perf/parallel-draw-recording` (f348fa2, CLOSED).
F1/shadow/#91/accepted optimizations untouched; nothing pushed.

## Windows performance overhaul (branch `perf/windows-runtime-optimization`, in progress)

Live gameplay validation complete (2026-12-04i): developer-controlled 182 s window (25 F7
stutter marks) analysed - mean 41.9 FPS, 13.7% frames inside 16.67 ms, 86 >50 ms. Causes
eliminated by telemetry: compiles (0 mid-game), GC (0 ms), evictions (0), sync (~0), GPU (24%),
scripted limiter (1 switch only). The pinned-30 and juddering 24-29 ms zones are stage-B
SATURATION (idle 0.0% at 2700-3450 draws/f) - the single-threaded recording path IS the
bottleneck in heavy areas; the incremental lever is measured exhausted (sections at floors;
zeroing all non-bind work yields ~30%, the areas need ~2x). Next step is an OWNER DECISION:
parallelize DrawRecord (multi-thread command recording + secondary merge), projected
pinned-30 -> ~45-55 FPS. Session harness + report: scripts/live_session.py / live_report.py /
live_marker.py; evidence live-20261204T231223Z (report.html). Power plan RESTORED to Balanced.
Game left running for the developer.

Round 15 complete (2026-12-04h): final engine optimization found by evidence, not rewrite —
ORDER1886_RECORDER_TRACE callers symbolized (MinGW module-offset fix, 70a24cb): 83% of recorder
drains were ONE function (BlitHelper::CopyBetweenMsImages grabbing the raw cmdbuf ~5/frame).
Recorded through the scheduler with RecordData-staged writes (29bc48b): recorder syncs
1002->164/s, recorder-block 0.8->0.1%, and the storefront is now STEADY: three true-rate runs
51.9/53.5/53.6 (median 53.5, spread 1.7 vs 14 previously), p50 18.5-19.2, p99 22.9-23.4,
1% low 42.8-43.7, ZERO frames >100 ms in all three, F1 gate PASS (f1gate-blit1), forensics
clean (white_frac 0, same-route runs mean_abs 2.9-8.4). Candidate chain: deferred flush ->
recorder thread (VK_RECORD_THREAD=0 control) -> pooled small copies (RECORDER_COPIES=1 control)
-> blit deferral. vs v0.2.71 measured 45.3 on this machine: +18% median, 60 FPS reached in
lighter phases of the same route. Stage-B remaining is bind (buf 1.0 + tex 1.7, both CLOSED,
no safe win) and driver-side desc calls; no further single-op lever short of a rewrite that the
data does NOT support. Live 5-min developer gameplay session: harness committed (4eb8428,
scripts/live_session.py + live_report.py, F8 window / F7 stutter markers, nvidia-smi + typeperf
+ frame-trace, HTML+JSON report); LAUNCHED pending developer participation. High performance
plan active for the session; restore Balanced (381b4222) after. Nothing pushed.

Round 8-14 complete (2026-12-04g): buffer path settled (Round 8/8b: ObtainBuffer is 70% of it,
internally flat, no safe memo) and descriptor path settled (Round 9: driver calls; the
built/audited recorder thread was never enabled). Candidate #4: **recorder thread ON +
small copies on the copy pool** (8e2dca3 + bf520a0) — stage-B 10.75 -> 9.45 us/draw (-12%,
stats-on A/B), true-rate median 49.05 -> 54.05 (+10.2%), best sustained run **60.0 FPS native
at the storefront** (p50 16.66, 0 frames >100 ms) vs 45.3 production v0.2.71. F1 gate
(f1gate-rec1) PASS with defer3-identical luminances; forensics clean (white_frac 0.0000,
8 arms); sun-guard parity (shadow correctness). ACCEPTED, default on; controls retained:
ORDER1886_VK_RECORD_THREAD=0, ORDER1886_RECORDER_COPIES=1. tr21 pair lost to the Issue #83
dark-boot family (control crashed identically). Owner note: real user drops exist beyond
this harness's reach — directed re-measure pending the owner's location. Power plan
RESTORED to Balanced. Nothing pushed; evidence under C:/Projects/order1886-perf-evidence.

Milestone 2026-12-04e (measurement phase closed): Wave 12 finished the 60 FPS matrix on the
accepted build — 1080p internal 44.4-50.2 FPS, 720p internal 52.1-53.8 (p50 18.3, 1% low 44.1),
Enhanced Replay on: refusals 297->0, no steady-state regression, stays experimental/off; every
arm forensically verified as the real storefront (mean ~39, white_frac 0.003), FG off, zero
>100 ms frames. Power plan RESTORED to Balanced (381b4222-f694-41f0-9685-ff5bb260df2e).
Standing: Priority 1 closed (no shadow-hotfix regression; guard ~1.5 ms per 5 s window);
candidate #1 deferred copy-batch flush ACCEPTED (37.4 -> 44-50 FPS storefront, F1 gate passed,
battery green, ORDER1886_FLUSH_DEFER=0 switch retained); LTO tie and texture-bind helper worse
(rejected); candidate #2 texture-memo escape hatch REJECTED by screenshot forensics and
reverted (c20249b) — streaming recreates images at identical address/size/format, so base-info
equality is not identity; rule adopted: every candidate needs frame forensics, timings cannot
see binding bugs. 60 FPS native: reached in lighter scenes and menus; the draw-heavy
storefront sits 45-54 (stage-B bound: tex 1.7, buf 1.0, desc 0.85, enq 0.75 us/draw remain).
Blocked on owner: Ch II/VI/IX waves need a later save (both slots are Chapter I; no unlock
cheat). Exit-3 dark-boot+tap fault: Issue #83 family, owner item; route hardened; fault.dmp
kept. Nothing pushed; evidence under C:/Projects/order1886-perf-evidence.

## Permanent invariant: the F1 in-game menu

The F1 menu (`gpu/shim/ps4_overlay.cpp`, launcher switch `in_game_menu` /
`ORDER1886_SETTINGS_MENU`) is a protected feature. It was broken once by unrelated work and had
to be restored. No change may remove it, disable its activation (F1, Insert, R3+L2), drop any of
its settings, break its keyboard/controller routing or its persistence (`runtime-menu.ini`,
launcher import), or leave it out of a Windows or Linux package. A change that touches the
overlay, input routing, settings files or packaging must check: F1 opens and closes, repeatedly,
in gameplay; live settings apply; settings survive a restart, including closing with the menu
open; gameplay input resumes after closing.

## v0.2.71 production integration

Owner-authorized Stable & Latest publication: Runtime Stability & Diagnostics Update.
Dedicated `release/v0.2.71` starts at published v0.2.70 `69bc506`; clean merge `07b5062`
preserves Issue #40 checkpoint `257f9b6e` and its independent history. Issue #77 is excluded:
its separate-update gameplay/native-package verification is incomplete. Policy B, multiplayer
and recovery branches remain untouched. Runtime corrections do not establish a fix for infinite
chapter loading; #40 stays open. Packaging adds the missing guest-log module, forwards explicit
`ORDER1886_DIAG_SAVE`, runs focused regressions on both CI platforms and verifies the v0.2.70
packaged updater before publication. Final evidence: `docs/verification/V0_2_71_RELEASE.md`.
The first official CI attempt blocked publication at the real-child Windows
environment test. Follow-up review confirmed/fixed a final pipe-drain race:
the child could write/exit after an empty read but before the exit poll.
A controlled real-child regression preserves final errors/exit 23; no gate is
waived. Earlier failed/cancelled unpublished tags have local recovery refs.

## Issue #40: chapter-loading investigation

Dedicated branch `fix/issue-40-infinite-chapter-loading` starts at the published v0.2.70
source `69bc506`, not main. Reporter evidence reviewed; affected checkpoint unavailable.
Guest empty-error emitter statically located in the original local ELF at `0x7f61f0`;
actual failing caller and loading root cause are not established. Independent TH_PRIO
ordering bug corrected and deterministically regression-verified (exact public source
fails); repeated-Set consumption was already correct. Save/dialog progress is not forced.
Bounded log and opt-in callsite diagnostics implemented; focused native build/checks pass.
Code checkpoints: `6a84941690` priority, `ff3e1c4b08` caption trace, `8c329eeae5` log
aggregation, `b07aade8d0` bounded callsite/report tools. Public baseline naturally reached
Chapter II from selected Perceval ending and saved; baseline/candidate Continue succeeded.
Warm/cold candidate and actual F1/F9/input/persistence smoke passed, original saves intact.
No reporter checkpoint or local hang: Issue #40 is NOT declared fixed. Reporter draft:
`docs/verification/ISSUE_40_REPORTER_RESPONSE.md`. Native Windows/NVIDIA validation pending;
Wine event tests and MinGW compile are not native gameplay. No push/release/tag/PR.
No shader/dialog cause assumed. Investigation and private-evidence locations:
`docs/verification/ISSUE_40_INFINITE_CHAPTER_LOADING.md`,
`~/Projects/order1886-issue40-evidence/`. Existing developer work and multiplayer isolated.

## Issue #71: advanced performance and shader precompilation (`fix/issue-71-advanced-performance`)

Status 2026-12-03: Chapter VI baseline reproduced the reporter's drops on RDNA4 (cold 569
translations; warm 260 translations every session, 1.0-1.45 s hitches; 1% low 14.8-20.4).
Diagnosis: the 212 refused SRT-fallback variants retranslate every session; memory pressure
and GPU-bound rendering ruled out (budget and half-res runs unchanged). Enhanced replay:
260 -> 6 translations, max 1231 -> 210 ms, 1% low 28.7. Implemented: launcher **Precompile
cached shaders** session mode (existing warm-up, honest stdout watchdog, graceful close,
recorded result, cache snapshot with real counts) and persisted **Enhanced replay
(experimental)** setting with diagnostic-override precedence; System-page Shader cache
section, EN catalogued everywhere, ES/12-locale subset extended per policy. RUNTIME-VERIFIED
on this machine (367/581 default, 579/581 replay-on, exit 0); F1 gate passed with
screenshots; 16 new tests, full suite = the seven documented baseline failures only.
PENDING: RX 6600/Adrenalin and RTX 4080 SUPER validation (`docs/verification/
ISSUE71_TARGET_HARDWARE.md`); no v0.2.69 release, tag or PR. Raw evidence and harness:
`~/Projects/order1886-issue71-evidence/` (series-ch6.sh, precompile_check.py, runs/*).
Recovery note: the crashed session's staged frame-dump diagnostic is preserved on branch
`recovery/v63-frame-dump` (`af7843e`) in `~/Projects/order1886-hist-v63`.

## v0.2.70 production integration (`release/v0.2.70`)

Based on published v0.2.69 (`4870a29`). Merges: shadow correction `115df1e`
(from developer-validated `hotfix/v0.2.69-single-player-shadows` @ `c13a1f1`), version +
notes `5b61c8e`. Runtime `85974ea1…`, dirty false. Native 9/9 incl. draw-pipe-copies;
Python = seven documented baseline failures; worker checks confirm v0.2.69 features and
#92 refusal intact; F1 gate passed (`runs/f70A`). Correction = SunUploadPieces single-
player port; guard override and trace preserved; no coop symbols. NOT published: no tag,
no CI run, no push. Details: `docs/verification/2026-12-04-v0.2.70-integration.md`.
Hotfix branch preserved untouched; #77, Policy B, co-op untouched.

## v0.2.69 production integration (`release/v0.2.69`)

Branch based on the published v0.2.68 production source (`4ed5fad`), merging
`fix/issue-71-advanced-performance` (integration `a880c67`) and
`fix/issue-92-content-validation` (integration `901e959`); no conflicts, both development
branches preserved. Release preparation `f2ed450` (version 0.2.69, release notes marked
prepared-not-published, `Last warm-up` added to the translated subset). Runtime built from
this branch: SHA256 `4678fb17ce5cd251429296cd520141333719db674bbc49b1e66536a7aeaaeb39`
(GCC 16, LTO on, local configure workarounds `-Wno-changes-meaning` + deps prefix, same as
the issue-71 worktree cache).

Integrated and verified here: launcher Precompile cached shaders + Enhanced replay
(experimental) + cache snapshot (#71) and content validation before preparation/launch
(#92, genuine CATEGORY-ac negative control refused with the reporter's exact metadata).
Combined suites: native 9/9 Linux targets (draw-pipe-copies included; selective-readbacks
remains the documented GCC 16 baseline failure), Python full = the seven documented
baseline failures only, frontend 39/39 + tsc, updater/receipt contracts pass.
F1 and attribution results: `docs/verification/ISSUE_71_ADVANCED_PERFORMANCE.md`
(v0.2.69 integration section).

Packaging: inputs verified (productVersion 0.2.69, frontend dist built, recomplauncher.json
present, receipt/updater contracts green). The Windows zip and Linux tarball build on CI
(no local Go/PyInstaller): `order1886-go-linux-package.yml` / `order1886-go-package.yml`;
receipt needs a workflow run id. NOT published: no tag, release, PR or push.

## Issue #91: policy-A stable v0.2.68 (`release/v0.2.68`)

**Published 3 December 2026, Stable and Latest:** [v0.2.68](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.68).
Release tag/source `4ed5fadf880d5ac919fd88f2ccb1143be790213f`; the production baseline remains
v0.2.67 (`0324783`, bookkeeping `1c553d3`), integration `4c02a43`, original local build `dc07172`.
Official release workflow `47196594935` passed both platforms, native old-updater compatibility,
and uploaded-draft integrity checks before publication. All seven public assets and three checksum
sidecars were independently verified. Replay stays opt-in: unset / `=0` off, `=1` experimental on.
Breadcrumbs remain off by default. No ad-hoc traces, GPU idle waits or new global serialization.

Both draw-pipe handoff directions publish their local Ps4Copy batch before transferring
ownership (`Commit` before `published`, `Run` before `consumed`). The mirror case is reachable:
non-pipelined commands bind/copy on stage A, followed by a packet that can submit on stage B.
The original diagnostic's lack of overlap was not a guarantee. Development correction/review:
`2e2af5a`, `539650c`; mirror test fails 50/50 on the old header, both directions pass 200/200
after correction. Original regression evidence and all policy-B history remain intact.

Earlier clean locally tested policy-A binary: source `dc071722ee99313c70c495194ae01c9a13b8417c`,
runtime SHA256 `66928af6…`, libps4gpu SHA256 `88f605d2…`; local GCC 16, LTO on, PGO off,
RX 9070 XT / RADV 26.3.1. Bounded Prologue: 10 default-off + 5 explicit-on + 2 explicit-off,
all exit 0, no device loss. Evidence: 2 runs each; default-off 338 translations, 325/631
pipelines, 425.8-426.5 ms maximum and 5 >100 ms frames; on 0 translations, 631/631,
32.3-34.3 ms maximum and 0 >100 ms frames. This is not Windows/RDNA2/NVIDIA/campaign-wide proof.
Arson gameplay with FSR 4 off and actually running also exits 0 without observed corruption.
F1 on this binary: complete Graphics/Mods, opening/closing, overlay/F9, input capture and
restoration; changing FPS counter to Off then exiting with F1 still open saved `show_fps=0`.
Developer-assisted launcher import persisted it and generated the same next-launch setting.
The direct restart reused the actual saved config and showed FPS counter Off in F1, exit 0.

Original local tests: ten relevant native targets, 73 Python, four packaging and 12 focused updater
tests pass; GCC 16 selective-readbacks and the same seven Python baseline failures remain.
The final official Windows gate now executes the actual shipped v0.2.67 helper against the exact
published legacy archive: candidate bytes, settings/saves/mods/game-directory preservation and
rollback pass, plus 14 native updater contracts (60 tests/subtests), no skips. Unmodified v0.2.67
source also discovered and downloaded the real stable update after publication on Linux; this is
not a full Windows GUI online-update or gameplay claim. The final Linux package passed portable
smoke and actual F1/Prologue smoke, exit 0. Its binary hashes match the preflight F1/restart checks.
No PR, preview or candidate was created. #77 is not included; independent worktrees were untouched.

Policy B stays on `fix/issue-91-rendering-performance`, replay default-on, with raw measurements
preserved; `fix/issue-91-host-copy-only` retains its original recovery commits. Keep issue #91
open for persistent Triangle, exit 3, RX6600/Adrenalin performance, NVIDIA replay and campaign
stutter. Native Windows procedure: `docs/verification/ISSUE91_TARGET_HARDWARE.md`.
Report: `docs/verification/2026-12-02-issue91-rendering-performance.md`.
Publication, exact official binary/package hashes, workflow provenance, ten issue-comment URLs
and justified skips: `docs/verification/2026-12-03-v0.2.68-release.md`.
Raw evidence/provenance/scripts: `~/Projects/order1886-issue91-evidence/policy-a/`,
`series-policy-a.sh`, `f1-policy-a.sh`; reporter draft retained.

## Issue #92: content identity validation (`fix/issue-92-content-validation`, from release/v0.2.68)

Status: **correction implemented and locally verified; not released; Issue #92 stays open.**
The reporter's launcher log shows a root folder named CUSA00785 whose root `param.sfo` reports
"The Knight's Endurance DLC", TITLE_ID CUSA00035, APP_VER absent. Confirmed defect:
`order1886.inspect_game` classified content by TITLE_ID membership only, so add-on metadata with
a supported title ID passed as a base game whenever executables/data were present. The reporter's
exit code 3 cause is NOT established (their runtime hash matches the official v0.2.67 Windows
runtime EXE only); the matching boot log and `last-run.json` are still required and requested in
the ready-to-post response draft (`docs/verification/ISSUE_92_GITHUB_RESPONSE.md`; posting was
blocked locally — no authenticated GitHub session available in this environment).

Correction (`21a3ead`, tests `6a15773`): the shared inspector now reads only the selected root
SFO and requires structured identity before any preparation/cache use — `ac` is rejected as DLC
with an actionable message; `gd`/`gp` accepted; `gp` requires APP_VER; optional APP_VER/VERSION
must be NN.NN text when present; optional CONTENT_ID must embed the same TITLE_ID; TITLE must be
nonempty text; required files/`_data`/`archivemap.bin` checks preserved and ordered after
metadata; automatic discovery skips invalid candidates; the obsolete "only CUSA00076" wording is
replaced with a limited-validation warning. All callers (worker readiness/start, common direct
play, backend, prepare_game) share it. No parser/editions/cache-fingerprint changes; complete
merged gp installs, all six regional editions, renamed folders and independent cross-edition DLC
(`--addcont`, missing-CATEGORY tolerance) are unchanged.

Verified: focused suites 142 tests, 0 failures/0 errors, 2 environment skips; genuine negative
control on the isolated original code fails 4 subtests ("ValueError not raised"); actual CLI
rejects an ac root before preparation; the real merged CUSA00785 installation launches with the
published v0.2.68 runtime (reused prepared image, exit 0), full F1 smoke passed including
exit-with-F1-open persistence and direct restart; original-file hashes unchanged; RecompLauncher
and 12 updater contracts pass. Branch diff touches only `order1886.py`, four test files and docs;
engine/co-op and #77 worktrees untouched. Report:
`docs/verification/ISSUE_92_CONTENT_VALIDATION.md`; raw evidence:
`~/Projects/order1886-issue92-evidence/`.

Next release: this branch is the **verified candidate for the next stable release,
provisionally v0.2.69**. Integration when authorized: branch `release/v0.2.69` from
`release/v0.2.68` (tag `4ed5fad`), merge or cherry-pick `21a3ead` + `6a15773` (fix + tests;
`fd34796`/`879e2bc`/`682e336` are documentation), bump `launcher-go/wails.json` productVersion
to 0.2.69, re-run the focused suites and the standard release gates, follow
`docs/agents/release.md`. No push, tag, PR or publication without explicit authorization;
v0.2.68 and its synchronization corrections stay untouched. Outstanding reporter evidence:
the matching `20261203T044120.417202Z-boot.log` and `last-run.json`; until they arrive, the
exit-3 cause stays unknown and **Issue #92 stays open** — the ready-to-post follow-up is
`docs/verification/ISSUE_92_GITHUB_RESPONSE.md`.

## Issue #76: overlay storage (released in stable v0.2.67)

Status: published 2 December 2026 as the stable, Latest release `v0.2.67` (tag on `0324783`,
branch `release/v0.2.67`; code = rc4 `fdbaa42`), on the owner's authorization. Overlays
(`user/order1886/mod-overlays-v2`) hold only replaced files; unchanged folders are folder links
(junctions on Windows), files beside a replacement are hard/symbolic links, copies only as a
checked fallback; identical configurations reuse the overlay. v0.2.66 mirrors are removed only
when every file is a hard link to, or a byte-identical copy of, the current game file or selected
mod. Verified: Linux (real game with mods and prompts, in-place update) and native Windows file
system + updater on a CI runner (branch-only `ci/issue-76-windows-validation`). Installed
launchers find and stage v0.2.67 on both channels. Not verified: the game on Windows, F1 by hand,
the RecompLauncher app. Evidence: `docs/verification/ISSUE_76_OVERLAY_STORAGE.md`.

## Issue #85: optional RecompLauncher support (released in stable v0.2.66)

Status: published 2 December 2026 as the stable, Latest release `v0.2.66` (tag on `4e53af8`,
branch `release/v0.2.66`; code identical to the pre-release `v0.2.66-go-preview.1` on `fcf014d`;
feature commits `66086c1`..`3dba218`). Published on the owner's authorization with the manual
gates open and listed in the release notes. `recomplauncher.json` (repo root) starts the existing
direct play (`Play The Order 1886 --game-dir={input:game}`), maps 19 existing `settings.json` keys,
and names saves/logs under `user/order1886`. The in-app updater is off under `RECOMPLAUNCHER=1`.
Direct play adopts F1 changes into `settings.json` when the game ends. The profile ships in the
Linux tarball and the versioned Windows zip only, never in `order1886-go-windows.zip` (released
updaters refuse unknown top-level files). The installed-launcher updater code finds and stages
v0.2.66 on both channels (Wine run). Still PENDING: the F1 checklist by hand on this build, an
install through the RecompLauncher application (GUI only), the game and an in-app update from
v0.2.65 on native Windows. Test kit: `~/Projects/order1886-v0.2.66-validation/`. #85 stays open
until the RecompLauncher check. #76 (overlay storage) is not in this release; its worktree
`~/Projects/order1886-issue76` (`fix/issue-76-overlay-storage`) has no changes yet. Evidence:
`docs/verification/2026-12-02-issue85-recomplauncher.md`,
`docs/verification/2026-12-02-v0.2.66-go-preview.1-release.md`,
`docs/verification/2026-12-02-v0.2.66-release.md`.

## Issue #83: crash after 9 minutes, exit 3 (branch `fix/issue-83-crash`)

Status: allocator identified, crash not reproduced, no fix. The main thread faults writing to null
at guest 0x95e2fa: the game's "Physics Heap" (Elephant memory manager, 350 MB committed at boot,
identified by reading the live process) returned null while a physics pair map grew its
0x1D0-byte record array. The runtime is not on that path, and the resolution recipe does not
touch that heap. The reporter's hospital lycan (IV "Left Behind") and bridge (VIII) were played
at their settings with FSR 1 and with DLSS: no fault; the maps peaked under 8% of capacity.
Change: the Windows fault report now prints r8..r15 and 32 stack words, so the next crash log
shows the requested size (exhaustion vs corruption). F1 checked: open/close, live settings,
persistence across a restart including closing with the menu open.
The analysed log is the bridge crash (the reporter confirmed). Next: a crash log from a build
with this report. The airship flicker
is a separate defect, not investigated. Evidence: `docs/verification/ISSUE_83_CRASH.md`.

## Issue #79: shader recompilation every session (branch `fix/issue-79-cache-replay`)

Status: diagnostics and an opt-in fix implemented, build- and runtime-verified on NVIDIA
(RTX 5050 Laptop, Windows 11). Pending: the newspaper prompt and the
reporter's AMD RX 6600.

- Root cause: the cache is saved correctly, but `LoadShaderMeta` refuses stages whose SRT
  flattening failed (`srt_offset_fallback`, v0.2.26). 45-65% of real stores never replay, so
  those shaders are translated and their pipelines built again in every session.
- Every refusal now has a counted reason in `Pipeline warm-up refusals: …`.
- `ORDER1886_REPLAY_SRT_FALLBACK=1` (passed through by the launcher) replays them. Measured on
  one executable and one cache: translations 299 -> 16, frames >100 ms 7 -> 3, max 469 -> 208 ms.
- Prompt glyphs with replay on: the Prologue QTE prompt and the Turning Point tutorial panel
  render correctly with the whole store replayed (0 translations); replayed SRT-fallback shaders
  draw on screen in that scene. Not proven that the glyph's own shader is a fallback variant, and
  the newspaper prompt (5379433) was not reached.
- Default still off. Making it default-on is the owner's call on this evidence; a newspaper
  prompt check and the reporter's RX 6600 logs would close the remaining gaps.
- Cutscene A/V drift was not reproduced at subtitle granularity at 30 FPS; no timing change.

Evidence: `docs/verification/2026-11-30-issue79-cache-replay.md`.

v0.2.73 integration (2026-12-06, Option A): origin/main (2d277b8, 115 commits, root 12e922a) and the production lineage (root 6849d33) have UNRELATED HISTORIES - a normal merge is impossible. Controlled integration performed instead: branch integration/v73-production (worktree C:/Projects/order1886-integrate) = release/v0.2.73 + --allow-unrelated-histories -X ours merge of main (production code/tests/packaging win; main-only documentation ROADMAP.md + screenshots preserved). Main's mixed-case tests (test_order1886_mixed_case.py) fail against production code because main's mixed-case/prompt fixes (bb37146/6790ebd) are NOT in the production lineage - excluded with a documented commit and reported to owner as a decision (port vs defer); not hidden. Integrated build: native 62 pass; Python 728 = baseline; F1 gate PASS on integrated exe 9c3a76c5 (f1-v73int2.txt). Branch pushed to origin (only branch; no main merge, no tags, nothing published). Local Windows packaging impossible (no Go toolchain on this machine - environment gap); CI workflows (workflow_dispatch confirmed; legacy-zip no-recomplauncher rule + updater tag regex verified at code level) must build both packages - gh CLI absent, owner must trigger: gh workflow run order1886-go-linux-package.yml --ref integration/v73-production and order1886-go-package.yml. Owner gate session on integrated exe live (PID 26232): Igraine, elevator gate occlusion, #67 carpet/lattice, Tesla/Galahad spot-check. Readiness draft: evidence/v73-readiness-draft.md; Issue #27 post-release comment draft: evidence/issue27-release-comment-draft.md. STOP held: no tag, no release, no main merge pending owner approval of this integration report + outstanding gates.

v0.2.73 owner gates COMPLETE (2026-07 integration sessions): integrated exe 9c3a76c5 - Tesla close-ups ALMOST GONE (barely visible, partial reduction confirmed); Atrium opening = documented known limitation (2 artifact marks preserved v73-gates-prev-*); Igraine, #67 carpet + lattice windows, elevator wide/gate occlusion: all good, no regressions, final session 0 marks. Readiness draft updated (evidence/v73-readiness-draft.md). Remaining before publish (all owner-side): mixed-case port-vs-defer decision; CI package triggers for integration/v73-production (gh absent locally); receipt + checksums from CI artifacts; explicit publish approval. Nothing tagged, merged or released.

v0.2.73 PUBLICATION STARTED (2026-12-07): owner approved release. Tag v0.2.73 (annotated) pushed at 17eca4c on integration/v73-production; release workflow run #22 in progress (both packages from the tagged commit + receipt + GitHub release, per order1886-release.yml). Mixed-case main fixes: shipped WITHOUT them (owner release decision by approving; gap documented in readiness draft; port recommended next cycle). Verification pending on CI completion: release exists + prerelease=false, assets (legacy go-windows zip, versioned zip + sha256, linux tar.gz + sha256, receipt), receipt source_dirty=false + source_revision=17eca4c, updater tag regex/channel behavior, download link + checksum spot-check. Post-publication: Issue #27 comment (draft ready; gh CLI absent - owner posts or installs gh). Next major priority per plan: Runtime Stability; #27 remains paused/open.

v0.2.73 CI attempt 1 failed and was diagnosed (2026-12-07): release run #22 failed at child Linux-package step 'Build the Go launcher for Linux' (23 s) and preview checks #86 failed; native runtime build + CPU checks PASSED on Linux. Forensics: launcher-go, workflows, go configs are byte-identical to the release lineage that built v0.2.72 successfully; merge added only 111 doc/legacy files + 1 modified - no build-input change. Conclusion: transient CI/infra failure (precedent: run #20 failed, #21 succeeded on v0.2.72). Nothing was published (release job never reached the publish step; no GitHub release exists for v0.2.73). Re-triggered by tag re-push: release run #23 + Linux #91 + preview #87 in progress on the same verified commit 17eca4c (2026-12-07T05:07Z). If #23 fails at the same step, the transient theory is dead and the launcher build needs a real fix (no blind retries).

Linux CI root cause fixed (2026-12-07, owner-retrieved logs): my ported artifact-capture test used the Windows-only CRT _putenv_s -> Linux native compile died AT that test (last in build.sh), so the receipt line was never reached; step 8 masked it (no pipefail; tee/ls exit codes). Fix 3448230 (release/v0.2.73) = cherry-pick 6344324 (integration/v73-production): (1) portable #ifdef _WIN32/_putenv_s else setenv (repo pattern from test_blob_index.cpp; test NOT disabled); (2) set -euo pipefail on Linux package step 8 (Windows workflow already had it); (3) new pre-packaging gate: runtime-build.json must exist and its runtime_sha256 must equal sha256sum of the built binary. Windows regression: build.sh --test 62 checks pass with the guarded test. Receipt chain was never the fault; packaging step 15 was the messenger. Release tag v0.2.73 still points at 44c4948 (failed tree) - NOT moved, nothing published; awaiting owner authorization to re-tag on the fixed integration tip (6344324) and let CI run to completion. Recovery checkpoint: local tag v0.2.73-attempt3-checkpoint at 6344324.

v0.2.73 PUBLISHED & VERIFIED (2026-12-07, attempt #25): release https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.73 - stable (prerelease=false, draft=false), published 12:31:12Z, tag v0.2.73 -> 6b9fed47 (annotated b41391e; failed targets 44c4948/earlier preserved in reflog + checkpoint tags). Runs: release #25 (47817537242) SUCCESS, Linux package #95 SUCCESS, preview #91 SUCCESS. Assets 7/7; checksums re-downloaded and recomputed locally (evidence/v73-release-verification/verify-report.json): go-windows.zip 7433a241... 200,115,096 B MATCH + NO root recomplauncher.json (legacy rule held); win-x86_64-v0.2.73.zip 12950022... MATCH + carries The Order 1886/recomplauncher.json (RecompLauncher); linux tar.gz 70fe55d6... MATCH. Receipt: source_revision 6b9fed47d06128785cf2220e94a31222f1ca51f8 EXACT, source_dirty false, update_abi order1886-update-2 (updater channel semantics unchanged), windows runtime_sha256 014493cbcbb2f5265b1d3b93dbbfc16851f5805c0cc76396c5f214b25c32a4f1, CI run ids recorded. This commit is documentation-only AFTER the tag - published runtime identity untouched. REMAINING LIMITATIONS (stated in notes): Linux CI = host/package smoke only, gameplay validation on CachyOS/RADV still owed by owner; Windows AMD hardware untested; mixed-case main fixes deferred (decision: next cycle); Atrium facial artifacts NOT fixed (known limitation); Issue #27 comment remains DRAFT for owner review; #27 stays open, investigation paused at frozen checkpoints; next major priority: Runtime Stability (not merged here).
## Issue #104 Phase 1A (2026-12-08, read-only)

Worktree `~/Projects/order1886-issue104`, branch `fix/issue-104-hospital-crash` from `6b9fed4`
(start checkpoint tag `checkpoint/issue104-phase1a-start`). Report:
`docs/verification/2026-12-08-issue104-phase1a.md`. The fault at `0xef9d44` is
`mov r11,[r11]` inside the runtime's Unlimited Health cave (`0xef9d30`, `ps4_cheats.cpp`), not game
code: the damage victim's `[rdi+0x100]` listener is `-1`, and the cave rejects only NULL. The cheat
was validated on CUSA00785 01.02 only and has no edition gate; the cave is unchanged in v0.2.73.
APP_VER 01.00 binary unavailable locally (blocker for the cause of the `-1` value only).
Phase 1B GO: Unlimited Health off/on A/B at the hospital-basement half-blood (approval required).
PHASE2_STATUS.md absent at 6b9fed4: not applicable. Nothing pushed; no GitHub comment.
Issue #104 FIX (2026-12-08, owner confirmed cheat as cause): `f4b2fae` guards the listener
dereference in the Infinite-health (65 B, size unchanged) and One-hit (73->78 B) caves with
`lea r10,[r11-1]; shr r10,47; jnz` (NULL/-1/non-user = not the player). Verified without a game:
objdump, native cave harness (old caves SIGSEGV on -1, new caves don't; valid-listener results
identical), cheats-test + new regression assertion (g++/clang++, -Werror). NOT built/played:
acceptance = Windows build, hospital-basement half-breed with Unlimited Health on (01.00 + 01.02).
Docs `bf8bf7b`. Nothing pushed.
Issue #104 LINUX TEST BUILD (2026-12-08): built from 4a2fae4 (clean) with clang 23, deps from
~/Projects/order1886-deps/install (CMAKE_PREFIX_PATH, ORDER1886_DEPS_LIB, LIBRARY_PATH;
LD_LIBRARY_PATH for tests). build.sh --test exit 0; cheats-test (not in the Linux test list) built
and passed separately. libps4gpu.so carries the new caves (old ones absent). Installed into the
owner's v0.2.72 Linux package (src/ and worker identical between v0.2.72 and v0.2.73): runtime
.bin bc8dfb18, libps4gpu.so d8b11cf8, + libZydis.so.4.1/libZycore.so.1.5 in bin/gpu; wrapper
unchanged (launcher check passes), ldd -r clean, --runtime-info OK. Originals + restore.sh in
`The Order 1886/backup-v0.2.72-runtime-20261208/`. Awaiting owner's in-game test.

## v0.2.74 Cheat Stability Hotfix (2026-12-08)
Release branch release/v0.2.74 from production tip 0949253 (published v0.2.73) + merge of
fix/issue-104-hospital-crash (b70ebda) + release docs (563ce8f: wails 0.2.74, docs/releases/v0.2.74.md,
CHANGES, README What's new). Gates on Linux: build.sh --test exit 0 (dirty false), cheats-test pass,
Python 728 run = v0.2.73 baseline failure set (no new). Owner confirmed #104 fixed in play.
Record: docs/verification/2026-12-08-v0.2.74-release.md. Publication = annotated tag v0.2.74 on the
release commit -> order1886-release.yml (both packages, receipt, GitHub release, Latest). Checkpoint
tag checkpoint/v0.2.74-release-start (local). Tag push awaits explicit owner publish approval.
v0.2.74 PUBLISHED (2026-12-08T20:24:35Z): tag v0.2.74 (annotated) on 7cc2bb3, release run 48147125740
green; Latest; 7 assets, checksums verified, receipt source_revision 7cc2bb3 dirty false, ABI unchanged.
Live updater go test not run (no Go here). Issue #104 comment drafted, not posted; issue stays open.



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

## NM-5A/5B (2026-12-12): F1 Controls tab and live, saved mouse settings (owner 20/20)

NM-4.4 and NM-4.5 owner-accepted 10/10 (observations; protected final NM-4 reference CP-033).
70dc5ba + e4ae57e add F1 tab 3 "Controls" (mouse input mode with Active/Restart/Unavailable
status, sensitivity, ADS multiplier, invert vertical axis, restore control defaults). One store
(runtime.ini), live, saved on F1 close; launch options decide one launch only; cheats stay in
graphics.ini. F1 re-check done headless: open/close via F1 keys, live settings, persistence across a
restart, Mods/Controls alternation; Insert, R3+L2, controller and focus loss are owner checklist
items. Kit ~/Games/order1886-nm5ab-owner-test (ELF 784a992a, libps4gpu 1e51fd44). Details:
docs/research/native-mouse/OMP_RESUME.md §00, VALIDATION.md "NM-5A/5B". NM-5C/5D not authorized.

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

## NM-5AB-R2 (2026-12-13): grenade aim outside cover, at the owner physical gate

NM-5AB-R1 Blacksight owner-accepted 10/10 (observation; protected reference
protected-nm5abr1-accepted-a9b9703, ELF 16d527e0). Reported: grenade aim outside cover ignores the
mouse. Cause: throw aim settles at camera input 0x0c with parameter -0.80, which the native ADS gate
did not admit. b62b5b3 admits that exact profile (and its entry blend); measured headless: mouse X
applied 1:1 at 60/30 fps in throw aim (R1: 0), rifle ADS and look unchanged. Covered throw not
re-tested headless. Kit ~/Games/order1886-nm5abr2-owner-test (ELF 29ff87b6, libps4gpu 1e51fd44),
launched for the owner 2026-12-13 03:46 UTC. Handoff: docs/research/native-mouse/OMP_RESUME.md §0000.
