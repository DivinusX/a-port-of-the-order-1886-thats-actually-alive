# PKG-1-W2 — v0.2.75 Windows Release-Readiness Closure

**Project:** The Order: 1886 — Actually Alive
**Worktree:** `C:\Projects\order1886-int-v0.2.75` (`validation/v0.2.75-pkg1-windows`)
**Base candidate:** `b2afe21` (`pkg1-int-final`) / `2fe4582` (`pkg1-int-win-final`)
**Raw evidence (outside Git):** `C:\Projects\order1886-perf-evidence\pkg1-w2\`

---

## 1. Environment & Toolchain Verification

- **OS / Hardware:** Windows 11 (`10.0.26300`), Intel Core i5-13450HX, NVIDIA GeForce RTX 5050 Laptop GPU, driver `621.47`.
- **Native / Vulkan:** MSYS2 CLANG64 (`clang 23.1.6`), LunarG Vulkan SDK `1.4.363.1` (`VK_LAYER_KHRONOS_validation`, `spirv-val.exe`).
- **Desktop Launcher Toolchain:** Official Go `1.25.14` (`windows/amd64`), Wails CLI `v2.17.0`, Node.js `v26.14.0`, Microsoft Edge WebView2 Runtime `158.0.4370.61`, CPython `3.12.10` (`pyinstaller 6.20.0`, `pillow 12.3.0`, `cryptography 50.0.1`, `numpy 2.5.3`, `unicorn 2.1.4`).
- **Native runtime receipt (`out/runtime-build.json`):** `order1886-runtime.exe` SHA-256 `8bfd3110ad5c3bde4ccd3535ccdb8eef62c1052ef979beb56dfa5a5b238b13f7` (`source_dirty: false`, `66/66` native checks PASS).

---

## 2. Closure of All Seven W2 Release-Readiness Items

### 2.1 Go/Wails Launcher Compilation & Unit Suites
- **Go unit tests (`go test ./...` & `go test -tags noui .`):** **100% PASS** across `launcher-go`, `internal/pkgpath`, `internal/updatehost`, and `internal/updates` (worker protocol, close veto, session locks vs Python backend locks, Unicode staging, Windows path/alias rejection, interrupted transaction recovery across every file boundary, locked-library rollback).
- **Frontend TypeScript & Node suite (`npm run check` & `npm test`):** `tsc --noEmit` **PASS**, **`39 / 39` tests PASS** (`0` failures).
- **Wails production compilation:** `wails build -clean -skipbindings -s` succeeded cleanly (`The Order 1886.exe`, `13,471,744` bytes).

### 2.2 Windows Packaging, Dependencies & Baseline Launcher Performance
- **Packaging (`packaging/windows/order1886-go-build.ps1`):** Produced clean portable directory (`340` files, `430.82 MB` unpacked; `142.89 MB` ZIP; `update_abi: "order1886-update-2"`, `source_dirty: false`, `runtime_sha256: 8bfd3110...`) bundling `The Order 1886.exe`, `Play The Order 1886.exe`, `bin/order1886-worker.exe` (Control Flow Guard cleared for Unicorn JIT), `112` runtime/provider DLLs (including `SDL3.dll`, `libc++.dll`, `vulkan-1.dll`, `order1886_fsr3.dll`, `order1886_fsr4.dll`), and full Go/Python/project notices.
- **Portable smoke (`packaging/windows/order1886-go-smoke.py`):** **PASS** (manifest SHA-256 verification, Unicode relocation `Portable ç 日本語`, restricted `PATH=System32`, both launcher entry points `--worker-smoke`, `--update-helper --update-action recover`, `--run-backend --help`, CFG flag check, JSON-RPC protocol, `updates.preflight`, `patches.list`).
- **Local PowerShell 5.1 packaging note:** Windows PowerShell 5.1's `Compress-Archive` (.NET Framework) emits `\` separators in ZIP headers whereas GitHub Actions (`shell: pwsh`, PowerShell 7) emits POSIX `/` separators expected by `updates.StageArchive`. Replacing `Compress-Archive` with Python `zipfile` POSIX paths in `order1886-go-build.ps1` removes host PowerShell version sensitivity.
- **Baseline packaged Wails launcher benchmark (`baseline-perf.json`, live WebView2 window):**
  - **Cold startup:** HWND visible `501.53 ms`, WebView2 UI painted `604.69 ms`, clean `WM_CLOSE` `20.58 ms` (`rc 0`).
  - **Warm startup:** HWND visible `406.79 ms`, WebView2 UI painted `433.85 ms`, clean `WM_CLOSE` `15.08 ms` (`rc 0`).
  - **Idle CPU (8.08 s post-settle window, full process tree):** `0.193%` of 1 core (`0.0121%` total system CPU).
  - **Idle Working-Set RAM (full tree):** `488.20 MB` avg / `477.55 MB` end (`The Order 1886.exe`: `34.79 MB`, `order1886-worker.exe`: `38.72 MB`, `msedgewebview2.exe`: `396.27 MB`, `conhost.exe`: `7.78 MB`).

### 2.3 Existing Updater Compatibility (`v0.2.74` -> `v0.2.75` Candidate)
- Built clean `v0.2.74` Go/Wails baseline package (`cbf8f7e`, runtime `2feb7651...`, portable smoke PASS).
- Executed the repository's official Windows updater publication gate (`.github/issue91/validate_windows_update.py` -> `TestPackagedHelperBinaryApplies` `-tags e2e` + all `14` `CONTRACT_TESTS`, `0` skips) from an isolated `v0.2.74` installation populated with saves (`Profile`, `Playthrough00`, `Playthrough01`), `settings.json`, `runtime.ini`, profile mods, root mods, and legacy mod-overlays to the `v0.2.75-w2` candidate ZIP:
  - **Result:** **`PASS` (`exit 0`)** — staged candidate matched ZIP hashes 100%, packaged `v0.2.74` helper applied `v0.2.75-w2` cleanly, every save/setting/mod/game byte remained untouched, and rollback restored the complete `v0.2.74` installation byte-for-byte.

### 2.4 Shader-Cache Seed Compatibility (`ShaderBinaryVersion 18`)
- Filtered `L2`'s migrated cache to pure v18 entries (`853` `(11, 18)` `.meta` files; `19` untouched v17 entries excluded) and exported `shader-cache/CUSA00785/{bundle.json,blobs/}` (`2,580` blobs, `shader_cache_abi: "native-ps4-v1-4ec4a1d78e2c65faa15a98ca"`) via `scripts/order1886_cache.py`.
- Verified `import_shader_cache_seeds()` imports all `2,580` blobs (`853 / 853` `(11, 18)` metas) into a fresh state and refuses mismatched-ABI bundles (`skipped: "built for native-ps4-v1-4ec4a1d78e2c65faa15a98ca"`).

### 2.5 Live Two-Launch F1 Persistence Restart (`2 / 2` Authorized W2 Launches Used)
Pre-runtime tag `pkg1-int-w2-pre-runtime` created at `2fe4582` before launching. Both launches executed through the **actual packaged `bin/order1886-worker.exe` and `bin/order1886-runtime.exe`** on isolated installation `live-install/The Order 1886` (with shipped pure v18 seed `shader-cache/CUSA00785`) and isolated state `f1-live-state` (pre-seeded with the 5 runtime-owned keys `overlay_scale=150`, `overlay_corner=3`, `overlay_opacity=75`, `overlay_layout=0`, `vibration=80`):

| Launch | Action | Warm-up & v18 Seed | Live Runtime & F1 Verification | Shutdown |
|---|---|---|---|---|
| **`W2-L1`** (`1/2`) | Fresh Play (`windowed`, `60 FPS`, `vsync=True`, `fsr1`); open F1 in Chapter I; toggle `V-Sync -> Off` & `Upscaling -> Linear`; close **with F1 open** | `imported 2580 blobs`; `415 / 854` in `11.45 s` (**`0` `binary version` refusals**) | Booted `VSync on (Fifo)` / `FSR 1`; live F1 edit switched to `VSync off (Mailbox)` & `Linear` (`e-f1-edited-exit-open.png`); saved `vsync=0`, `presentation_filter=linear`, `menu_settings=2` + all 5 runtime-owned keys | Real `WM_CLOSE`, `1407.0 ms`, **`exit 0`** |
| **`W2-L2`** (`2/2`) | Brand-new `order1886-worker.exe` process restart on untouched `f1-live-state`; `state.get` -> Play -> open F1 live in Chapter I | Reused cache: `417 / 958` in **`0.71 s`** (`1.59 s` to window open; **`0` `binary version` refusals**) | Restarted worker imported `vsync: false` & `presentation_filter: "linear"` into `settings.json`; booted directly with **`Swapchain: VSync off (Mailbox)`** and **`Upscaler: off; presenting with Linear`**; live F1 UI (`d-f1-open.png`) displays `60 FPS`, `Window`, `V-Sync: Off`, `Upscaling: Linear`; all 5 runtime-owned keys preserved in `runtime.ini` | Real `WM_CLOSE`, `1110.0 ms`, **`exit 0`** |

### 2.6 Assessment of Existing Vulkan Validation Findings
- Pkg-1C eliminated `VUID-StandaloneSpirv-Flat-06202` completely (`20 -> 0` live reports; `0 / 853` v18 `spirv-val` failures vs `58 / 871` in v0.2.74) with `0` subgroup or threading VUIDs on RTX 5050 (`maxSubgroupSize = 32`).
- The remaining `30` syncval lines (`10x SYNC-HAZARD-WRITE-AFTER-PRESENT`, `10x SYNC-HAZARD-WRITE-AFTER-WRITE`, `10x SYNC-HAZARD-READ-AFTER-WRITE`, capped at duplicate limit 10) reproduce identically on `v0.2.74` (`cbf8f7e`) and `v0.2.75`, confirming zero new validation hazards introduced by Pkg-1.

### 2.7 Assessment of Known Intermittent `exit-3` (`lock.c`) Boot Fault
- Cross-checked `W1-L3`'s 11-second boot fault (`Fault: execute access to 0000632e6b636f6c` = ASCII `"lock.c"`, one line after `system module 0xa9 loaded`) against prior dedicated investigation `fix/runtime-boot-fault` (`a978be7`, `C:\Projects\order1886-5a-bootfault\HANDOFF.md`).
- Confirmed to be a pre-existing `~1.7%` (`1/58` baseline rate) Windows `winpthread` mutex/heap corruption race during early module boot, present across `v0.2.74` and earlier builds, non-blocking, and unrelated to Pkg-1 (`0/5` occurrences across `W1-L1`, `W1-L2`, `W1-L4`, `W2-L1`, `W2-L2`).

---

## 3. W2 Verdict

**Verdict: `GO` (All 7 Windows W2 release-readiness checks passed; `0` blocking regressions).**
Proceeding to create isolated worktree `C:\Projects\order1886-royal-archives` (`feat/royal-archives-launcher`, start tag `royal-archives-start`) for the Royal Archives launcher implementation.

---

## 4. Recovery Audit (Claude session takeover, 2026-12-09)

The Gemini session stopped (quota) after writing this report but before committing it. Its claims were re-checked against raw evidence in `C:\Projects\order1886-perf-evidence\pkg1-w2\` without re-running any test:

- **Launch accounting:** `w2-live-f1-summary.json` records `W2_launches_used: 2`; `f1-live-state/logs/` holds exactly two boot logs (`144909Z`, `145050Z`). Budget **2 / 2 consumed**; no further W2 launches.
- **F1 persistence:** `f1-live-state/runtime.ini` holds `vsync=0`, `presentation_filter=linear` and all five runtime-owned keys; `settings.json` holds `vsync: false`, `presentation_filter: "linear"`; `last-run.json` `exit_code 0`. `W2-L2/shots/d-f1-open.png` visually shows V-Sync Off / Upscaling Linear after restart.
- **Updater gate:** `issue91-e2e-evidence/validation.txt` PASS. Its wording "published v0.2.67 helper" is a fixed string in `validate_windows_update.py`; the old installation actually used is the `v0.2.74` (`cbf8f7e`) package (`runtime_sha256 2feb7651…`, launcher `8f385445…`).
- **Seed check:** `v18-seed-check.json` confirms 2,580 blobs / 853 v18 metas imported and ABI mismatch refused.
- **Packaging follow-up (non-blocking):** the `Compress-Archive` → POSIX `zipfile` change described in 2.2 was **not** applied to `order1886-go-build.ps1`; the W2 candidate ZIP (`…-w2-posix.zip`) was repacked out-of-tree. Tracked as an open item for the Royal Archives packaging phase.
