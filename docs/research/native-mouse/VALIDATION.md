# Native PC mouse — validation record

## Shared input regression suite (commit 11c3a49, local only)

| Check | Result |
|---|---|
| `tests/test_native_mouse_vectors.cpp`, Linux clang++ / g++ | PASS, 785 samples, digest `c98bd888939e04ae` (both) |
| same, MinGW-w64 PE under Wine | same digest, PASS |
| `tests/test_guest_abi.c`, Linux (SysV), with `ABI_TEST_PAD` + SDL3 | PASS (isa_emulate BLSR + pad_read_state; callee-saved GPRs, stack, MXCSR, x87 CW; negative control detected) |
| same, MinGW PE under Wine (MS x64) without pad | PASS; the pad case needs MinGW SDL3 → CI only |
| `isa-stub-test`, MinGW PE under Wine | ok |
| `tests/run_input_regressions.sh`, Linux | all six steps pass |
| `tests/test_order1886_input.py`, Linux | OK (6 tests, 2 skipped) |
| workflow YAML parse; every path filter matches a file except the reserved `src/runtime_camera*` | OK |
| actionlint 1.7.12 + shellcheck | clean |

The workflow was not pushed and no remote run was triggered.

## Diagnostic runs

All gameplay runs used headless gamescope (`--backend headless`, `WAYLAND_DISPLAY` unset) with a
fresh state directory per run; no run touched `user/order1886` or the owner's desktop. The
diagnostic runtime is a byte-identical copy of the release ELF and libps4gpu under gdb.
Screenshots are game-client frames from `gamescopectl`, kept outside Git.
