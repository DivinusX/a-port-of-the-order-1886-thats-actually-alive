# CURRENT_TASK — CL-E86 Clean Environment Qualification

- **Branch:** `release/v0.2.82-rc` (isolated from `release/v0.2.81` @ `34997204`)
- **Status:** **Pre-reboot sealed (`CLARITY-CP-113`) — Publication on HOLD**
- **Verified RC Runtime:** `C:\Projects\order1886-v0282-rc\out\order1886-runtime.exe`
  - **SHA-256:** `5d1e3e5f2b4682a03ba394af9129fd175a9d500966a605568b9a7a762fda80c9`
  - **Native tests:** `74/74` PASS
  - **NbN fixes (default ON):** `VS 0x1077f760` (`CLARITY-01A`, `-vs1077pi`) and `VS 0x5c48f680` (`CLARITY-01B`, `-vs5c48pi`); default cache namespace `CUSA00785-vs1077pi-vs5c48pi`
  - **SPIR-V verification:** both `0x000000001077f760_0.spv` (`21,988 B`) and `0x000000005c48f680_0.spv` (`39,880 B`) pass `spirv-val --target-env vulkan1.3 rc=0` with `Broadcast=0`

## Completed Pre-Reboot Matrix (`CL-E83`..`CL-E85`)

| Run | Binary | NbN | Save (`Playthrough01`) | Duration | Allocs | Fault |
|---|---|---|---|---:|---:|---|
| `CL-E83` | `v0.2.82-rc` | ON | `E54C08DE6A23E891` (`12/21`) | `3m44s` | `1,361` | `write 0x0` @ `0x95e2fa` (Issue #83) |
| `CL-E83R` | `v0.2.82-rc` | ON | `E54C08DE6A23E891` (`12/21`) | `2m5s` | `1,361` | `read 0x000ffff7` @ `0xb5799a` (`#0 0x2d58fc`) |
| `CL-E84-A` | `v0.2.82-rc` | OFF | `E54C08DE6A23E891` (`12/21`) | `1m49s` | `1,361` | `read 0x000ffff7` @ `0xb5799a` (`#0 0x2d58fc`) |
| `CL-E84-B` | `v0.2.81` | N/A | `E54C08DE6A23E891` (`12/21`) | `1m39s` | `1,361` | `read 0x000ffff7` @ `0xb5799a` (`#0 0x2d58fc`) |
| `CL-E85` | `v0.2.82-rc` | ON | `25FAC2EFDE3AE73E` (`12/19`) | `2m3s` | `1,361` | `read 0x000ffff7` @ `0xb5799a` (`#0 0x2d58fc`) |

## Post-Reboot Steps (`CL-E86`)

1. Create a fresh isolated `v0.2.82-rc` test directory (do **not** reuse previous caches, configs, or diagnostic state).
2. Copy **only** the owner's `savedata` (leave originals untouched).
3. Empty shader cache and pipeline binary cache; fresh production settings; F1 enabled; auto-updates disabled; both NbN fixes default ON with zero `ORDER1886_VS*` or diagnostic overrides.
4. Verify actual cache paths, runtime settings, visible & responsive window (`HWND != 0`, `Responding == True`).
5. Owner validates Chapter IV cinematic route, Atrium, character movement, artifacts, F1, performance, and any guest fault.
6. If clean run passes, run one warm-cache follow-up. If fault persists, preserve exact signature and report without speculative edits.
7. **STOP before publication.** Linux (`RX 9070 XT`) remains untested physically on this host.
