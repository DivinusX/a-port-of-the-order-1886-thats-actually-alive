# PKG-1-W1 — v0.2.75 Windows/NVIDIA Integration Validation

**Project:** The Order: 1886 — Actually Alive
**Worktree:** `C:\Projects\order1886-int-v0.2.75` (isolated; `C:\Projects\order1886-perf-p0` preserved untouched at `perf-p3e-v2-win-final` / `61a61bd`)
**Branch:** `validation/v0.2.75-pkg1-windows` (start tag `pkg1-int-win-start` at `b2afe21`)
**Raw evidence (outside Git):** `C:\Projects\order1886-perf-evidence\pkg1-w1\`

---

## 1. Bundle Import & Baseline Verification (Commit 1)

- **Bundle path:** `C:\Users\jcipa\OneDrive\Documentos\v0.2.75-pkg1-windows.bundle` (`119,783` bytes)
- **Verified SHA-256:** `b71e44b288cdffac7eef2f71af6a245498bf7ed0aa15fa9015cb45f3515c82ec` (exact match)
- **Prerequisite check:** Local repo initially lacked prerequisite `cbf8f7ee42ef81c860625050fb4dfe2801be7575` (`release/v0.2.74`); fetched read-only from `origin` (`refs/heads/release/v0.2.74:refs/remotes/origin/release/v0.2.74`), after which `git bundle verify` passed cleanly (`is okay`).
- **Imported references (all 8 refs imported without modifying existing research branches/tags):**
  - `refs/heads/integration/v0.2.75-pkg1` -> `b2afe218a1d6480b90c4772d27bb6f1231672581`
  - `refs/tags/pkg1-int-final` -> `b2afe218a1d6480b90c4772d27bb6f1231672581`
  - `refs/tags/pkg1-int-pre-runtime` -> `8bd60af2963efd3ddf61d138770c1a263e6ea5e6`
  - `refs/tags/pkg-1a-final` -> `7c6dbcb3ec69b6fd98363ac71c4bb0bff3ac3f0a`
  - `refs/tags/pkg-1a-v1-final` -> `f2793fd13733e291d104701aa5dbaa860d105355`
  - `refs/tags/pkg-1b-final` -> `d042192817e424a40801831ae4f08d1654f70a7d`
  - `refs/tags/pkg-1c-final` -> `3abc80713ff6ba579226819500fd968a781393ce`
  - `refs/tags/pkg-1c-v1-final` -> `3f383a3c0c6a957284f83b010ccf771b55e7d890`
- **Integrated delta (`cbf8f7e..b2afe21`):** 33 files changed (+2,897 / -43 lines), covering Pkg-1A (device-loss & swapchain sync), Pkg-1B (F1 settings persistence across launcher Play), Pkg-1C (SPIR-V vertex-input Flat fix & subgroup-size stage gating), and Pkg-1C-V1 (`ShaderBinaryVersion 18/50` + cache migration).
- **Submodules:** All 6 submodules (`fsr-vulkan`, `imgui`, `magic_enum`, `miniz`, `xbyak`, `LibAtrac9`) initialized cleanly to exact pinned commits.
- **Verified Windows/NVIDIA environment:**
  - OS / CPU / GPU: Windows 11, Intel Core i5-13450HX, NVIDIA GeForce RTX 5050 Laptop GPU, driver `621.47`.
  - Vulkan SDK: `1.4.363.1`; `VK_LAYER_KHRONOS_validation 1.4.363` confirmed available via `vulkaninfo --summary`.
  - RTX 5050 subgroup/fault capabilities (`vulkaninfo`): `subgroupSize = 32`, `minSubgroupSize = 32`, `maxSubgroupSize = 32`, `subgroupSizeControl = true`, `requiredSubgroupSizeStages: count = 14`; fault/marker extensions `VK_AMD_buffer_marker` (rev 1), `VK_EXT_device_fault` (rev 2), `VK_NV_device_diagnostic_checkpoints` (rev 2).
- **Experimental isolation verified:** P3-E worktree untouched (`61a61bd`, `perf-p3e-v2-win-final`); Enhanced Replay, classic pipeline cache, and experimental multiplayer absent/default-OFF (`PHASE2_STATUS.md` absent on `v0.2.74` base).
