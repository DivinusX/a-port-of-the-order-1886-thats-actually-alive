# Changelog

New first. Full per-release notes live in [`docs/releases/`](docs/releases/).

## v0.2.75 — Vulkan Stability, Shader Correctness & Settings Persistence Update

- **Vulkan stability (PKG-1A):** device-loss handling and breadcrumbs across `Semaphore::Wait` and
  swapchain acquire/present/destroy; swapchain recreation synchronized under
  `Scheduler::submit_mutex`.
- **Shader & SPIR-V correctness (PKG-1C / PKG-1C-V1):** eliminated invalid `Flat` decorations on
  vertex-stage subgroup built-ins (`VUID-StandaloneSpirv-Flat-06202`), gated `subgroupSize=64` by
  supported device stages, and bumped `ShaderBinaryVersion` to 18 (50 with `shaderext`) with
  short-meta validation so pre-v18 caches regenerate cleanly.
- **Settings persistence (PKG-1B):** F1 in-game menu edits now import into `settings.json` on
  fresh installs; runtime-owned overlay and vibration keys survive launcher writes across Play.
- **Launcher & packaging:** original Go/Wails launcher interface preserved; Windows ZIP packaging
  now writes POSIX `/` member paths on any PowerShell host (`order1886_zip.py`); the Linux packager
  bundles libraries by soname when `ldd` prints a path as the name (non-Ubuntu hosts).
- **Upgrading:** Windows through the in-app updater or by extracting the ZIP; Linux by extracting
  the tarball over the existing folder (the `user` folder is kept; no in-app updater on Linux).
  The shader cache is rebuilt once at version 18.
- **Validated** on Linux (RX 9070 XT, RADV) on the release source, including the v17 → v18 cache
  migration, a tarball upgrade from v0.2.74 and F1 persistence across a restart; frame pacing and
  memory equal to v0.2.74 (no performance change claimed). Windows checks on the same native code
  on an RTX 5050 Laptop. Evidence: `docs/verification/V0275_LINUX_FINAL_VALIDATION.md`,
  `docs/verification/RELEASE_INTEGRITY_FINAL_REPORT.md`.

## v0.2.74 — Cheat Stability Hotfix

- **Fixed a crash to desktop with Infinite Health enabled (Issue #104):** firing at certain
  enemies (for example the hospital-basement half-breed) closed the game with exit code 3. The
  cheat followed a pointer on the damaged character that can be `-1`; it now follows it only
  when it is a valid address. Enemy One-Hit Kill received the same guard. No change with cheats
  off. Owner-confirmed in play on Linux (CUSA00785 1.02); Windows packages built by CI.

## v0.2.73 — Windows Facial Rendering & Visual Stability Update (published 2026-12-07)

- **Windows-only facial-artifact mitigation (Issue #27, frozen B5 candidate):** eleven additional
  shader-pair slope-bias entries joined the Windows redraw pair list (constant 16 / slope 0.25
  unchanged; full-screen composite excluded as validated unnecessary). Owner-validated partial
  reduction on Tesla cinematic faces; session-dependent; Issue #27 remains open. Linux keeps the
  v0.2.72 four-pair default.
- **New F1 Debugging tab (public):** Mark Visual Issue (F7), Mark Clean Reference (F8), Capture
  Diagnostics (F10) as buttons and keyboard shortcuts, with plain-language descriptions, capture
  status and output folder. Captures are local, explicit-user-action only, never uploaded.
- **Performance preserved:** matched-route warm-window comparison vs v0.2.72: Atrium +0.52% FPS
  (P99 20.11→17.99 ms), Tesla lift +0.09% FPS (P99 26.73→26.01 ms); no regression, diagnostic
  idle overhead within noise. All v0.2.72 optimizations retained.

## v0.2.72 — Performance & Stability Update (prepared; publication pending mandatory gates)

- Accepted performance optimizations: Deferred Copy-Batch Flush, Recorder Thread (small guest
  copies on copy threads), Blit Deferral, R1 Pipeline Cache Blob Index, R2 Pipeline Cache
  Persistence Reliability. `frames_queued=1` default; Enhanced Shader Replay default-off.
- Preliminary local Windows (limited samples): controlled warm-cache rendered-flip FPS 45.9 → 53.05
  (≈+15.6%), P99 30.77 → 24.97 ms, 1% low 32.5 → 40.05; one demanding *A Lady in Waiting* spot
  29 → 49 FPS (individual observation). No sustained-60 or stutter-elimination promise.
- Known limitations: heavy gameplay can remain CPU-thread-bound (stage-B serial submit); cold
  shader compilation can still stutter; Issue #27 facial artifacts under investigation (v0.2.73);
  Linux/AMD native gameplay validation pending.
- Notes: [docs/releases/v0.2.72.md](docs/releases/v0.2.72.md).

## v0.2.71 — Runtime Stability & Diagnostics Update

- Event-flag TH_PRIO priority ordering corrected; safer MsgDialog diagnostics; bounded empty
  guest-error log aggregation; final runtime output preserved on Windows; opt-in
  `ORDER1886_DIAG_SAVE=1` loading evidence.
- Notes: [docs/releases/v0.2.71.md](docs/releases/v0.2.71.md).

## v0.2.70 and earlier

See [`docs/releases/`](docs/releases/) for v0.2.70, v0.2.69, v0.2.68, … and the preview series.
