#!/usr/bin/env bash
# Fail unless the GPU library build in <cmake build dir> really used link-time optimization, and PGO exactly
# as ORDER1886_PGO says (off when unset, or use).
#   packaging/linux/order1886-verify-lto.sh out/gpu [build log]
#
# gpu/CMakeLists.txt asks for LTO with check_ipo_supported() and, when the probe fails, only prints
# "LTO unavailable" and carries on. On a runner without llvm-ar (CMAKE_CXX_COMPILER_AR-NOTFOUND) that
# produced a non-LTO libps4gpu.so with nothing but a warning. A release build must not do that
# silently, so this checks what CMake and Ninja actually generated, not what was requested:
#   - the cache says ORDER1886_LTO=ON and the expected ORDER1886_PGO;
#   - CMake found an archiver and ranlib for the compiler (the probe's prerequisite);
#   - the libps4gpu.so link command and every object of the ps4gpu target are compiled with -flto;
#   - no command uses -fprofile-* with PGO off; every ps4gpu object uses -fprofile-use with PGO on;
#   - the build log, when given, has no "LTO unavailable" warning.
set -euo pipefail
build=${1:?usage: order1886-verify-lto.sh <cmake build dir> [build log]}
log=${2:-}
cache=$build/CMakeCache.txt
fail() { echo "::error::LTO verification failed: $*" >&2; exit 1; }
[[ -f $cache ]] || fail "$cache not found"

value() { sed -n "s/^$1:[A-Z]*=//p" "$cache" | head -1; }
[[ $(value ORDER1886_LTO) == ON ]] || fail "ORDER1886_LTO is '$(value ORDER1886_LTO)', expected ON"
pgo=${ORDER1886_PGO:-off}
[[ $pgo == off || $pgo == use ]] || fail "ORDER1886_PGO=$pgo is not a release build"
[[ $(value ORDER1886_PGO) == "$pgo" ]] || fail "ORDER1886_PGO is '$(value ORDER1886_PGO)', expected $pgo"
for tool in CMAKE_CXX_COMPILER_AR CMAKE_CXX_COMPILER_RANLIB; do
    path=$(value "$tool")
    [[ -n $path && $path != *NOTFOUND* && -x $path ]] || fail "$tool is '$path' (install llvm)"
done

commands=$(ninja -C "$build" -t commands libps4gpu.so)
link=$(printf '%s\n' "$commands" | tail -1)
[[ $link == *" -o libps4gpu.so"* ]] || fail "could not find the libps4gpu.so link command"
[[ $link == *-flto* ]] || fail "libps4gpu.so is linked without -flto"
objects=$(printf '%s\n' "$commands" | grep -F 'CMakeFiles/ps4gpu.dir/' | grep -E ' -c ' || true)
total=$(printf '%s\n' "$objects" | grep -c . || true)
(( total > 0 )) || fail "no ps4gpu object compile commands found"
without=$(printf '%s\n' "$objects" | grep -vc -- '-flto' || true)
(( without == 0 )) || fail "$without of $total ps4gpu objects are compiled without -flto"
if [[ $pgo == use ]]; then
    without=$(printf '%s\n' "$objects" | grep -vc -- '-fprofile-use=' || true)
    (( without == 0 )) || fail "$without of $total ps4gpu objects are compiled without -fprofile-use"
elif printf '%s\n' "$commands" | grep -q -- '-fprofile-'; then
    fail "a command uses -fprofile-* (PGO must be off)"
fi
if [[ -n $log ]]; then
    [[ -f $log ]] || fail "build log $log not found"
    if grep -q 'LTO unavailable' "$log"; then fail "the build log reports 'LTO unavailable'"; fi
fi
echo "LTO verified: $total ps4gpu objects and the libps4gpu.so link use -flto;" \
     "archiver $(value CMAKE_CXX_COMPILER_AR); PGO $pgo"
