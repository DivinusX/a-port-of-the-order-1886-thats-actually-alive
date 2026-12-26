# Linux (`RX 9070 XT`) Hardware Validation Protocol — `v0.2.85-rc`

Because this Windows host has no physical Linux/AMD `RX 9070 XT` machine attached, execute this validation directly on the Linux target before public release.

## 1. Build & Automated Tests
```bash
git checkout release/v0.2.85
git submodule update --init --recursive
CC=clang CXX=clang++ ORDER1886_LTO=ON bash build.sh --test
python3 -m unittest discover -s tests -p "test_smooth*.py"
```
Verify:
- Clean compile with **no** missing `<string_view>` or POSIX signal errors (`sigsetjmp` / `siglongjmp` in `src/probe.c` + `gpu/shim/ps4_shader_scan.h`).
- All native tests pass (note `blob-index-test` may flake ~1/5 times on upstream `v0.2.84`).
- Log prints: `ps4: shader look-ahead ready (level 2, 4 workers, compensation 1/4)`.

## 2. Short Hardware Smoke Test (~10–15 min)
1. **Default ON (`ORDER1886_SHADER_LOOKAHEAD` unset):**
   - Load *The Puppet Queen* and play 5–10 min across one chapter transition.
   - Confirm: no visual/rendering regressions, no missing geometry, clean audio, smooth aiming (Native Mouse), F1 menu responsive, clean quit (`exit 0`), no `.tmp` files left in shader cache.
2. **Rollback override (`ORDER1886_SHADER_LOOKAHEAD=0`):**
   - Confirm log prints `ps4: shader look-ahead disabled (ORDER1886_SHADER_LOOKAHEAD=0)`.
   - Confirm game loads the same shader cache with zero errors and renders identically.
3. Record GPU driver/Mesa version, kernel version, runtime SHA-256, and any warnings/errors.
