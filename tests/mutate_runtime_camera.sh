#!/usr/bin/env bash
# Mutation check for src/runtime_camera.c (NM-4): each mutant is a copy of the production source
# with one deliberate defect; tests/test_runtime_camera.c must FAIL on every one of them, or the
# test is not guarding what it claims to. Usage: bash tests/mutate_runtime_camera.sh [CC]
set -euo pipefail
cd "$(dirname "$0")/.."
CC=${1:-${CC:-cc}}
OUT=${OUT:-out/input-regressions}/camera-mutants
EXE=
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) EXE=.exe ;; esac
mkdir -p "$OUT"
declare -A MUTANTS=(
  [wrong-signature-accepted]='s/if (strcmp(hex, r->sha256_hex) != 0) {/if (0 \&\& strcmp(hex, r->sha256_hex) != 0) {/'
  [call-site-unchecked]='s/if (image\[s->site\] != 0xe8 || /if (0 \&\& /'
  [xmm-not-restored]='s/for (int x = 0; x < 16; x++) xmm_rsp(\&p, 0,/for (int x = 16; x < 16; x++) xmm_rsp(\&p, 0,/'
  [gpr-not-restored]='s/for (size_t i = 0; i < sizeof saved_gprs \/ sizeof \*saved_gprs; i++) gpr_rsp(\&p, 0,/for (size_t i = 3; i < sizeof saved_gprs \/ sizeof *saved_gprs; i++) gpr_rsp(\&p, 0,/'
  [double-consumption]='s/if (pending_valid \&\& pending_ctl == ctl) \*xmm0 += pending_pitch;/{ float y_, p_; if (ps4gpu_native_mouse_take(1, now_seconds(), \&y_, \&p_)) *xmm0 += p_; if (pending_valid \&\& pending_ctl == ctl) *xmm0 += pending_pitch; }/'
  [pitch-replayed]='s/        pending_valid = 0;\n    }/    }/;s/^        pending_valid = 0;$/        (void)0;/'
  [yaw-sign-dropped]='s/^#define CAMERA_GUEST_YAW_SIGN (-1.0f)/#define CAMERA_GUEST_YAW_SIGN (1.0f)/'
  [any-value-enables]='s/return v \&\& (!strcmp(v, "1") || !strcmp(v, "trace"));/return v \&\& *v;/'
  [gate-ignored]='s/const int allowed = look || ads;/const int allowed = 1;/'
  [examine-as-ads]='s/return profile\[0\] == -0.5f \&\& profile\[1\] == -0.4f;/return 1;/'
  [constrained-aim-lost]='s/if (flags != 0x1cu) return 0;/return 0;/'
  [weapon-bit-ignored]='s/ \&\& (flags \& 0xc0u) != 0) return 1;/) return 1;/'
  [rifle-aim-lost]='s/(flags \& 0xc0u) != 0) return 1;/(flags \& 0x80u) != 0) return 1;/'
  [open-aim-parameter-ignored]='s/return weapon_aim > -0.072f \&\& weapon_aim < -0.068f;/return 1;/'
  [open-aim-lost]='s/return weapon_aim > -0.072f \&\& weapon_aim < -0.068f;/return 0;/'
  [open-aim-unarmed-band]='s/return weapon_aim > -0.072f/return weapon_aim > -0.25f/'
  [ads-pitch-unscaled]='s/pitch \*= ads_sensitivity;/pitch *= 1.0f;/'
)
failed=0
for name in "${!MUTANTS[@]}"; do
  src="$OUT/runtime_camera-$name.c"
  sed -e "${MUTANTS[$name]}" src/runtime_camera.c > "$src"
  if cmp -s "$src" src/runtime_camera.c; then echo "MUTANT $name: sed did not apply"; failed=1; continue; fi
  if ! "$CC" -std=c11 -O2 -w -Isrc -I. tests/test_runtime_camera.c "$src" -o "$OUT/t-$name$EXE" 2>/dev/null; then
    echo "MUTANT $name: does not compile"; failed=1; continue
  fi
  if "$OUT/t-$name$EXE" >/dev/null 2>&1; then echo "MUTANT $name: SURVIVED"; failed=1; else echo "mutant $name: killed"; fi
done
[ $failed = 0 ] && echo "camera mutation check: every mutant killed"
exit $failed
