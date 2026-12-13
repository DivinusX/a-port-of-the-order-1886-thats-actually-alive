#!/usr/bin/env bash
# Shared input regression suite (Issue #109): the same commands, sources and test vectors on Linux
# and Windows (MSYS2 CLANG64). Used by .github/workflows/order1886-input-regressions.yml and runnable
# locally from the worktree root:  bash tests/run_input_regressions.sh
# Needs clang/clang++ (or CC/CXX), pkg-config and SDL3. Every test builds production sources.
set -euo pipefail
cd "$(dirname "$0")/.."

CC=${CC:-clang}
CXX=${CXX:-clang++}
OUT=${OUT:-out/input-regressions}
EXE=
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) EXE=.exe ;; esac
mkdir -p "$OUT"
read -r -a SDL_CFLAGS <<<"$(pkg-config --cflags sdl3)"
read -r -a SDL_LIBS <<<"$(pkg-config --libs sdl3)"
CWARN=(-UNDEBUG -Wall -Wextra -Werror)

run() { echo "== $*"; "$@"; }

# 1. Existing pad mapping and pad service tests (src/runtime_pad.c), unchanged.
run "$CC" -std=c11 "${CWARN[@]}" -I. "${SDL_CFLAGS[@]}" tests/test_pad_map.c -o "$OUT/pad-map-test$EXE" "${SDL_LIBS[@]}" -pthread
run "$CC" -std=c11 "${CWARN[@]}" -I. "${SDL_CFLAGS[@]}" tests/test_pad.c -o "$OUT/pad-test$EXE" "${SDL_LIBS[@]}" -pthread
run "$OUT/pad-map-test$EXE"
run "$OUT/pad-test$EXE"

# 2. Host mouse capture and transfer (gpu/shim/ps4_mouse.h), as gpu/CMakeLists.txt builds it.
run "$CXX" -std=c++23 "${CWARN[@]}" -Igpu/shim tests/test_mouse_look.cpp -o "$OUT/mouse-look-test$EXE"
run "$OUT/mouse-look-test$EXE"

# 3. Deterministic mouse vectors: one expected file for every platform.
run "$CXX" -std=c++23 "${CWARN[@]}" -Igpu/shim tests/test_native_mouse_vectors.cpp -o "$OUT/native-mouse-vectors-test$EXE"
run "$OUT/native-mouse-vectors-test$EXE" tests/data/native_mouse_vectors_v1.txt

# 4. Guest ABI boundary: SysV contract of guest-callable host functions on a SysV (Linux) and an
#    MS x64 (Windows) host. isa_emulate is built like the runtime (-mgeneral-regs-only).
run "$CC" -std=c11 -O2 -Wall -Wextra -Werror -mgeneral-regs-only -c src/isa_emulate.c -o "$OUT/isa_emulate.o"
run "$CC" -std=c11 -O2 "${CWARN[@]}" -pthread -DABI_TEST_PAD -I. -Isrc "${SDL_CFLAGS[@]}" tests/test_guest_abi.c \
    "$OUT/isa_emulate.o" -o "$OUT/guest-abi-test$EXE" "${SDL_LIBS[@]}"
run "$OUT/guest-abi-test$EXE"

# 5. Guest code stubs (the mechanism a guest camera hook would reuse): generated stubs run real
#    patched code and must preserve guest state on both hosts.
run "$CC" -std=c11 -O2 "${CWARN[@]}" -mbmi -mlzcnt -I. -Isrc tests/test_isa_stub.c src/isa_rewrite.c "$OUT/isa_emulate.o" \
    -o "$OUT/isa-stub-test$EXE"
run "$OUT/isa-stub-test$EXE" tests/data/isa_fixture.bin

# 6. Native mouse camera (NM-4): the core (gpu/shim/ps4_native_mouse.h) and the guarded guest
#    adapter (src/runtime_camera.c): verification, no partial install, the production stub run as
#    guest code (register/stack preservation, exactly-once original call), then mutants that the
#    tests must kill (wrong signature accepted, register corruption, double consumption).
run "$CXX" -std=c++23 "${CWARN[@]}" -pthread -Igpu/shim tests/test_native_mouse_core.cpp -o "$OUT/native-mouse-core-test$EXE"
run "$OUT/native-mouse-core-test$EXE"
run "$CC" -std=c11 -O2 "${CWARN[@]}" -I. -Isrc tests/test_runtime_camera.c src/runtime_camera.c -o "$OUT/runtime-camera-test$EXE"
run "$OUT/runtime-camera-test$EXE"
run bash tests/mutate_runtime_camera.sh "$CC"
# 7. Live conventional Aim Assist (NM-5AB-R4A, src/runtime_aim_assist.c): verified install on a
#    synthetic reader, the flag-only stub run as guest code, Off/Auto/On decisions, scope, ownership.
run "$CC" -std=c11 -O2 "${CWARN[@]}" -I. -Isrc tests/test_runtime_aim_assist.c src/runtime_aim_assist.c src/runtime_camera.c \
    -o "$OUT/runtime-aim-assist-test$EXE"
run "$OUT/runtime-aim-assist-test$EXE"
# 8. Original game menus with a PC mouse (NM-5C, src/runtime_menu.c): mirror, geometry, hit-test,
#    hover pacing that never fights the controller, and the click gate.
run "$CC" -std=c11 -O2 "${CWARN[@]}" -Isrc -c src/runtime_menu.c -o "$OUT/runtime-menu.o"
run "$CC" -std=c11 -O2 "${CWARN[@]}" -Isrc tests/test_runtime_menu.c "$OUT/runtime-menu.o" -lm -o "$OUT/runtime-menu-test$EXE"
run "$OUT/runtime-menu-test$EXE"
run "$CC" -std=c11 -O2 "${CWARN[@]}" -I. -Isrc tests/test_runtime_menu_hooks.c src/runtime_menu_hooks.c src/runtime_menu.c src/runtime_camera.c \
    -o "$OUT/runtime-menu-hooks-test$EXE"
run "$OUT/runtime-menu-hooks-test$EXE"
run "$CXX" -std=c++23 "${CWARN[@]}" -pthread -Isrc -Igpu/shim tests/test_menu_pointer.cpp "$OUT/runtime-menu.o" -o "$OUT/menu-pointer-test$EXE"
run "$OUT/menu-pointer-test$EXE"

echo "input regressions: all native tests passed"
