# Pkg-1A: Vulkan stability and device-loss handling (G6-F01, G6-F07, G6-F02)

Status: COMPLETE on Linux/RADV (tag `pkg-1a-final`); Windows validation pending; not released. Branch `fix/pkg-1a-vulkan-stability` (worktree `~/Projects/order1886-pkg1a`),
from production `cbf8f7e` (v0.2.74 release tip; `origin/release/v0.2.74` has not moved since the
audit). Start tag `pkg-1a-start` = `cbf8f7e`. Audit source: `research/gpu-rendering-architecture-audit`
at `gpu-audit-g8-final` (`8f860ae`), `docs/research/gpu-audit/engineering-backlog.md` and
`finding-dependency-map.md`. Scope is exactly G6-F01, G6-F07, G6-F02; nothing else from G3–G7.

## Baseline

| Item | Value |
|---|---|
| Source | `cbf8f7e`, clean, submodules from the local release checkout |
| Build | `bash build.sh --test`, clang, deps `~/Projects/order1886-deps/install` (CMAKE_PREFIX_PATH, ORDER1886_DEPS_LIB, LIBRARY_PATH, LD_LIBRARY_PATH), LTO on, PGO off |
| Result | exit 0, every native check passes, incl. `draw pipe copies: ok` (#91) |
| Runtime | `out/order1886-runtime` SHA256 `eaa37c0f93fc146cead9c07ba9694842e7fdc3b360344f868511fb859c13d052`, `source_dirty false` |
| GPU library | `out/gpu/libps4gpu.so` SHA256 `912d28bc263364afbc7fdc9b72383a60dae6d7339587fbfd2e207ce1fe2d1c9d` |
| Copies | `~/Projects/order1886-pkg1a-evidence/baseline-cbf8f7e/` (outside Git) |

## Established device-loss policy (reused, not replaced)

Every existing device-loss site does `Breadcrumbs::ReportDeviceLost()` and then asserts:
queue submit (`vk_scheduler.cpp:525–528`), sparse bind (`buffer_cache.cpp:1424–1428`), semaphore
counter read (`vk_semaphore.cpp:36–41`), frame and present fences (`vk_presenter.cpp:530–541,
1165–1171`). `ReportDeviceLost` prints the breadcrumbs once (first thread; others wait for it) and
does nothing when `ORDER1886_GPU_BREADCRUMBS` is off. The GPU library's `assert_fail_impl`
(`gpu/shim/common/assert.cpp`) flushes stdout, prints `STOP: GPU library assertion failed` and
calls `std::_Exit(23)`. Exit 23 is therefore the device-loss contract; Pkg-1A routes the three
uncovered paths into it and adds no second policy. `RunSemaphoreWait` appears only in the audit
documents, in no commit on any local ref, so there is no historical handler to reconcile.

## G6-F01 — `Semaphore::Wait`

`vk_semaphore.cpp:69–70` repeated `waitSemaphores(UINT64_MAX)` until `eSuccess`. A lost device
returns immediately each time: a 100 % CPU spin, no breadcrumbs, no exit. Callers
(`Scheduler::Wait` `vk_scheduler.cpp:411`, retirement `:555`, `vk_resource_pool.cpp:116`) and, through
`Scheduler::Wait`, the buffer/texture/fault/constant-ring/presenter waits all assume the tick has
completed when the call returns; returning early would hand freed GPU memory back for reuse.
Policy: `eSuccess` completes; `eTimeout` waits again (blocking, `UINT64_MAX`, as before);
`eErrorDeviceLost` reports breadcrumbs then stops with exit 23; any other error stops with exit 23.
No path returns without the tick being reached.

## G6-F07 — swapchain acquire and present

- `AcquireNextImage` (`vk_swapchain.cpp:123–146`): success; suboptimal, surface lost, out of date and
  `eErrorUnknown` set `needs_recreation` (unchanged). Everything else, including
  `eErrorDeviceLost`, reached `UNREACHABLE()` without breadcrumbs.
- `Present` (`:148–167`): out of date and suboptimal set `needs_recreation` (unchanged); anything
  else asserted without breadcrumbs.
- `Destroy` (`:279–284`, used by every recreation): a failed `waitIdle` only logged a warning, so a
  lost device went on into `vkCreateSwapchainKHR` and failed there, again without breadcrumbs.

Policy: device loss on all three reports breadcrumbs and stops with exit 23; the recoverable sets
are unchanged, so a lost device can neither loop through recreation nor count as presented.

## G6-F02 — lock-order contract for swapchain recreation

`Swapchain::Recreate` → `Create` → `Destroy` → `vkDeviceWaitIdle`, which requires every queue of the
device to be externally synchronized.

| Queue use | Where | Lock held |
|---|---|---|
| Graphics submit | `Scheduler::SubmitExecution` (`vk_scheduler.cpp:467`, submit at `:525`) | `Scheduler::submit_mutex` |
| Sparse bind | `BufferCache::SubmitPendingArenaBinds` via the submit callback (`vk_rasterizer.cpp:117–120`, called at `vk_scheduler.cpp:478`) | `submit_mutex` (inside `SubmitExecution`) |
| Present | `Presenter::Present` `:1131`, `PresentLoadingFrame` `:952` | `submit_mutex` |
| Overlay uploads | `ps4_overlay.cpp:2592` | `submit_mutex` |
| `waitIdle` | `UpdateVsync` (`vk_swapchain.cpp:237`) | `submit_mutex` |

Graphics and present are the same `VkQueue` (`vk_instance.cpp:788–790`); the sparse queue may be
another family but is only used inside the submit lock. `Liverpool::submit_mutex` and
`cache_storage.cpp`'s `submit_mutex` are different mutexes and are never taken around queue calls.

Recreate callers:

| Site | Thread | Lock before Pkg-1A |
|---|---|---|
| `PresentLoadingFrame` `vk_presenter.cpp:908` | presenter | none |
| `Present` `:981` (size changed) | presenter (swap thread) | none |
| `Present` `:985` (acquire failed) | presenter | none |
| `Present` `:1134` (present failed) | presenter | `submit_mutex` (already) |
| `Swapchain::SetHDR` `vk_swapchain.cpp:106–121` (from `Presenter::SetHDR`, `driver.cpp:314`, swap thread) | presenter | none, and its own `waitIdle` too |

Contract:
1. `submit_mutex` is the only lock held across `vkDeviceWaitIdle` and swapchain destruction or
   creation. It is a plain `std::mutex`: never taken recursively.
2. `UpdateVsync` takes and releases it before returning, so `UpdateVsync(); Recreate()` must lock
   twice in sequence, never nested; `:1134` stays inside its existing scope unchanged.
3. Nothing inside `Recreate`/`Create`/`Destroy`/`SetupImages`/`RefreshSemaphores`/
   `SetSurfaceProperties` takes `submit_mutex`, `free_mutex` or calls ImGui. `SetHDR`'s
   `ImGui::Core::OnSurfaceFormatChange` stays outside the lock.
4. `free_mutex` is taken only in `free_frame` (`:965`) and `GetRenderFrame` (`:1149`), neither of
   which holds or takes `submit_mutex`; the two never nest, so no lock-order cycle is possible.
5. Holding `submit_mutex` over `vkDeviceWaitIdle` cannot wait on work that needs the lock: every
   submitted batch has all its waits already submitted (the existing `UpdateVsync` and `:1134`
   paths have done exactly this since before v0.2.74). No new idle wait is added: the waits are
   the ones `Destroy` and `SetHDR` already perform.

Correction: `:908`, `:981`, `:985` and `Swapchain::SetHDR` (wait + recreate) run under
`submit_mutex` via one helper; `:1134` is untouched.

## Changes

| Finding | Change |
|---|---|
| G6-F01 | `vk_semaphore.cpp`: the wait loop goes through `DeviceLoss::WaitUntilSettled`; only `eTimeout` waits again; `eErrorDeviceLost` → `Breadcrumbs::ReportDeviceLost()` → assert (exit 23); any other error → assert. Never returns before the tick. |
| G6-F07 | `vk_swapchain.cpp`: acquire and present classify through `DeviceLoss::ClassifyAcquire/ClassifyPresent` (recoverable sets unchanged); device loss reports breadcrumbs then stops; `Destroy` stops with breadcrumbs when its device wait reports device loss (other failures keep the warning). |
| G6-F02 | `vk_presenter.{h,cpp}`: `Presenter::RecreateSwapchain()` recreates under `Scheduler::submit_mutex` at the loading-frame, size-change and failed-acquire sites; `:1135` unchanged. `Swapchain::SetHDR` runs its device wait and recreation under the same lock, ImGui format change outside. |
| Shared | `vk_device_loss.h` (header-only policy + `RecreateUnderSubmitLock`), `tests/test_vk_device_loss.cpp` (`vk-device-loss-test`, in both `build.sh --test` lists). |
| Test tool | `tools/vk_fault_layer/`: explicit pass-through Vulkan layer; once `ORDER1886_FAULT_TRIGGER` exists, `vkWaitSemaphores` returns `VK_ERROR_DEVICE_LOST` without calling the driver. Never packaged or loaded unless requested. |

## Native and Python gates (pre-runtime)

| Gate | Baseline `cbf8f7e` | Candidate `6e92ed6` |
|---|---|---|
| `bash build.sh --test` | exit 0 | exit 0, same checks plus `vk device loss: ok` |
| #91 `draw-pipe-copies-test` | `draw pipe copies: ok` | `draw pipe copies: ok` |
| `vk-device-loss-test` | n/a | ok: wait success, timeout retry, device loss (direct and after timeout), other error; acquire/present classification incl. unchanged out-of-date/suboptimal/surface-lost/unknown; recreation lock held against another thread, released after, sequential with an `UpdateVsync`-style lock |
| `python3 -m unittest discover -s tests` (deps `LD_LIBRARY_PATH`) | v0.2.74 record: 728 run, 3 failures + 5 errors | 728 run, 3 failures + 5 errors (same tests: glyph keyboard labels, image-mode contract, HTILE read-backing; 5 setup errors) |
| Compiler warnings in changed files | — | none (20 pre-existing `-Wformat` in unchanged `driver.cpp`, rebuilt because `vk_presenter.h` changed) |

A first Python run without the deps `LD_LIBRARY_PATH` showed 36 failures: the runtime test binaries could not load `libZydis`. Environment only; kept as `python-unittest-candidate.log` beside the valid `-env` log.

Staged runtimes (under `out/`, not in Git):

| Arm | `order1886-runtime` | `gpu/libps4gpu.so` |
|---|---|---|
| `out/baseline-cbf8f7e/` | `eaa37c0f…3d052` | `912d28bc…d1c9d` |
| `out/candidate-6e92ed6/` | `eaa37c0f…3d052` (runtime unchanged) | `adbfe458…7a32a` |

## Runtime plan (≤ 4 launches, RX 9070 XT / RADV, CachyOS)

All runs: `tools/order1886_graphics_probe.py` through `~/Projects/order1886-pkg1a-evidence/drive_pkg1a.py`,
game `~/Documents/PS4/CUSA00785`, own state directories with copied savedata, cache seeded from a
copy of the G2-V1 v0.2.74 cache, 60 FPS, launcher defaults otherwise.

1. Baseline: KDE windowed, Khronos validation 1.4.363 (core + threading + synchronization),
   `ORDER1886_GPU_LOG=debug`, a scripted KWin resize storm of the runtime window, SIGTERM.
2. Candidate: identical.
3. Candidate: gamescope headless, F1 menu open/close ×3, Insert alias, one setting toggled, F9,
   gameplay, exit with the menu open.
4. Candidate: launcher-equivalent restart of the same state (`menu_settings_import`), check the
   setting persisted, then `VK_LAYER_ORDER1886_fault` + `ORDER1886_GPU_BREADCRUMBS=1`: touch the
   trigger in gameplay, expect breadcrumbs and exit 23.

## Runtime results (RX 9070 XT, RADV, CachyOS; 4 of 4 launches used)

Evidence: `~/Projects/order1886-pkg1a-evidence/runs/` (`native.log`, `run.json`, `frame-trace.csv`,
driver logs, `runtime.ini` snapshots, game-only gamescope screenshots, contact sheets `r3-sheet.png`,
`r4-sheet.png`). Driver: `~/Projects/order1886-pkg1a-evidence/drive_pkg1a.py`. Validation layer:
Khronos 1.4.363.1 extracted at `~/Projects/order1886-issue91-evidence/vvl/` (core + threading +
`validate_sync` through `ORDER1886_VK_VALIDATION=1`, `ORDER1886_VK_VALIDATION_SYNC=1`).

| # | Arm | Result |
|---|---|---|
| 1 | Baseline `912d28bc`, KDE windowed, validation, `ORDER1886_GPU_LOG=debug`, resize storm | **Invalid for the resize comparison.** The driver located the window by `pgrep -f`, which matched the probe (PID 334671), not the runtime (334679): no KWin resize reached the game (0 `Recreate the swapchain` lines). Its `quit` step's `pkill -f` also ended the probe and driver, so no exit code was recorded. Kept as the baseline's validation reference without resizes: 59.82 fps, p99 16.89 ms, worst 163 ms over 107 s. Driver fixed to match `/proc/<pid>/exe` and verified on a throwaway `kdialog` window before run 2. |
| 2 | Candidate `adbfe458`, same configuration, 120 resizes at 0.35 s then 60 at 0.1 s | **Pass.** 180 KWin resizes, **180 `Recreate the swapchain`** (8 sizes, 22–23 each), **0 threading errors**, 0 `Skipping frame`, 0 device loss. The validation messages are the same categories run 1 produced without resizes (each hit the layer's duplicate limit): `VUID-StandaloneSpirv-Flat` (G3-F01), `VUID-VkRenderingInfo-imageView`, `SYNC-HAZARD-WRITE-AFTER-WRITE/-WRITE-AFTER-PRESENT/-READ-AFTER-WRITE`. No new category. 59.85 fps, p99 18.02 ms, worst 154 ms over 113 s. SIGTERM → clean exit 0. |
| 3 | Candidate, gamescope headless 1920×1080, F1 flow | **Pass.** F1 open/close ×3 on the title screen, Insert opens/closes, FPS counter toggled Off→On live (`runtime.ini` rewritten at once: `show_fps=1`, `menu_settings=2`), gameplay reached (cinematic + QTE prompt), F1 open/close in gameplay, game pause menu then resume (input returns), F9 hides/shows the counter, exit with the menu open (SIGTERM) → exit 0, `show_fps=1` kept. Log: `sun sync 1, htile expand 1, frames queued 1`, `SRT fallback replay off`, no assertion, no device loss. |
| — | (rejected invocation) | The first run-4 call passed `--setting show_fps=1`, which the probe rejects during argument parsing; it exited 2 before starting any runtime (no game process, no output directory). Preserved as `rejected-r4-argparse*`; not a game launch. |
| 4 | Candidate, same state, launcher-equivalent restart + injected device loss | **Pass.** The launcher's own `menu_settings_import` on the run-3 state returned `show_fps: True` (`r4-menu-import.json`); the restart passed it as Play does (`--show-fps`). The FPS counter is visible from the title screen and F1 opens. In gameplay `VK_LAYER_ORDER1886_fault` was armed: **one** injected `vkWaitSemaphores → VK_ERROR_DEVICE_LOST` (no retry), then `GPU breadcrumbs: device lost; last started #1495347, last completed #1495346, last recorded #1496167`, `vk_semaphore.cpp:79 Wait: Assertion Failed! Failed to wait for GPU tick 6617: ErrorDeviceLost`, `STOP: GPU library assertion failed`, **exit 23** about 10 s after the trigger. No timeout, no hang. |

What runtime validation did not cover:
- No **real** device loss was produced (deliberately: no GPU or driver destabilisation). Run 4 proves
  the application's G6-F01 path end to end at the API boundary; G6-F07's acquire/present/destroy
  device-loss branches are covered by `vk-device-loss-test` and code review only.
- The resize race (G6-F02) is timing-dependent; the baseline arm with resizes was lost (run 1), so
  there is no baseline-vs-candidate threading comparison. The candidate showed no threading error
  over 180 recreations; the fix rests on the lock-order contract above.
- `Swapchain::SetHDR` recreation was not exercised (the game did not change HDR mode).
- Linux / RADV only. No Windows, NVIDIA or Intel result is claimed.

## Regression gates

| Gate | Result |
|---|---|
| #91 Stage A/B host copies | `draw-pipe-copies-test` ok (baseline and candidate); DrawPipe untouched |
| #27 Linux/Windows facial bias, SunUploadPieces, solar snapshot placement, HTILE, ClampIndexedIndirect, shadows | untouched (no file in those paths changed); run 3 log: `sun sync 1, htile expand 1` |
| F1 menu, live settings, persistence, exit with menu open, restart | pass (runs 3–4); `gpu/shim` untouched; known G3-F16 gaps left for Pkg-1B |
| F7/F8/F10 diagnostics, saves, cinematics/QTEs, HDR/SDR | code untouched; cinematic + QTE ran in runs 3–4; saves only in copied state dirs; HDR off (SDR) path ran; HDR10 not exercised |
| Shader-cache versions | unchanged (`ShaderBinaryVersion = 17`); no recompiler file changed |
| Launcher, auto-updater, RecompLauncher, `order1886.py` | untouched; Python suite equals the v0.2.74 record |
| Enhanced Replay / persistent `VkPipelineCache` / multiplayer | defaults unchanged (`SRT fallback replay off`); no P3-E code; `docs/PHASE2_STATUS.md` untouched |
| Performance | resize run 59.85 fps vs 59.82 fps baseline reference; no new idle wait on any hot path |

## Windows validation handoff (RTX 5050 Laptop / Windows 11)

Do not run in `C:\Projects\order1886-perf-p0` (Qwen's P3-E work); use a separate worktree of
`fix/pkg-1a-vulkan-stability` at `pkg-1a-final`.
1. `bash build.sh --test`: expect all checks, including `vk device loss: ok` and `draw pipe copies: ok`.
2. Resize storm, windowed, `ORDER1886_VK_VALIDATION=1` (+ `_SYNC=1` if affordable): drag/resize the
   window repeatedly and toggle Window/Borderless in F1; expect no `UNASSIGNED-Threading` error, no
   crash, no new validation category against a v0.2.74 run with the same settings.
3. F1: open/close ×3 (F1, Insert, R3+L2), a live toggle, exit with the menu open, Play again:
   setting kept.
4. Optional device-loss check: build `tools/vk_fault_layer` as a DLL (the source is Linux-only as
   written: `stat`, `__attribute__`; a Windows port needs `_stat` and `__declspec(dllexport)`), or
   skip and rely on the native test. Expected: breadcrumbs (`ORDER1886_GPU_BREADCRUMBS=1`; NVIDIA has no
   `VK_AMD_buffer_marker`, so the report may be empty) and exit 23.
Cross-platform correctness is not claimed until this is done.

## Recommendation

**GO (Linux/RADV) for Pkg-1A as a v0.2.75 candidate, pending Windows validation.** All three findings are
fixed in a reviewable 4-file runtime change; native, #91 and Python gates match the baseline; F1 and
persistence pass; the G6-F01 exit-23/breadcrumb contract is proven at the API boundary. Not
publishable before the Windows handoff above and the owner's decision.

## Progress

| Step | Commit | State |
|---|---|---|
| 1. Baseline, scope, lock-order analysis | this document | done |
| 2. G6-F01 + tests | `372195e` | done |
| 3. G6-F07 + tests | `6b8acd5` | done |
| 4. G6-F02 + tests | `6e92ed6` | done |
| 5. Pre-runtime checkpoint | this commit (tag `pkg-1a-pre-runtime`) | done |
| 6. Runtime validation (4 launches) | this commit | done |
| 7. Final | this commit (tag `pkg-1a-final`) | done |

## Rollback

Tags: `pkg-1a-start` (= `cbf8f7e`), `pkg-1a-pre-runtime` (`cc43beb`), `pkg-1a-final`. Staged binaries
`out/baseline-cbf8f7e/` and `out/candidate-6e92ed6/` (not in Git). Revert per finding:
`git revert 6e92ed6` (G6-F02), `6b8acd5` (G6-F07), `372195e` (G6-F01; also removes the shared header,
so revert in that order). `cc43beb` adds only the test layer.
Every runtime change is confined to `vk_semaphore.cpp`, `vk_swapchain.cpp`, `vk_presenter.{h,cpp}` and the
new `vk_device_loss.h`; tests and the fault-layer tool add files only. `git revert` of the Pkg-1A commits, or building `pkg-1a-start`,
restores v0.2.74 behaviour exactly. No settings, shader-cache versions, saves or defaults change.
