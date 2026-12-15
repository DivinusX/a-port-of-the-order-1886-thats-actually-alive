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
  [any-value-enables]='s/if (v \&\& \*v) return !strcmp(v, "1") || !strcmp(v, "trace");/if (v \&\& *v) return 1;/'
  [gate-ignored]='s/const int allowed = look || ads || moving;/const int allowed = 1;/'
  [examine-as-ads]='s/return profile\[0\] == -0.5f \&\& profile\[1\] == -0.4f;/return 1;/'
  [constrained-aim-lost]='s/if (flags != 0x1cu) return 0;/return 0;/'
  [weapon-bit-ignored]='s/ \&\& (flags \& 0xc0u) != 0) return 1;/) return 1;/'
  [rifle-aim-lost]='s/(flags \& 0xc0u) != 0) return 1;/(flags \& 0x80u) != 0) return 1;/'
  [open-aim-parameter-ignored]='s/return weapon_aim_parameter(weapon_aim);/return 1;/'
  [open-aim-lost]='s/return weapon_aim_parameter(weapon_aim);/return 0;/'
  [open-aim-unarmed-band]='s/return a0 > -0.072f/return a0 > -0.25f/'
  [ads-pitch-unscaled]='s/pitch \*= scale;/pitch *= 1.0f;/'
  [transition-off]='s/const int moving = blend == 1;/const int moving = 0;/'
  [transition-entry-unproven]='s/if (weapon_aim_parameter(e) \&\& consistent) {/if (1) {/'
  [transition-single-estimate]='s/if (weapon_aim_parameter(e) \&\& consistent) {/if (weapon_aim_parameter(e)) {/'
  [transition-parked-blend]='s/if (!(absf(b\[0\] - transition.prev_look) > 1e-6f)) return 0;/(void)0;/'
  [transition-third-weight]='s/if (b\[2\] != 0.0f || /if (/'
  [transition-release-flags-unchecked]='s/return (flags \& ~0xe0u) == 0x0cu;/return 1;/'
  [transition-unscaled]='s/moving ? w_look + w_aim \* ads_now : 1.0f/moving ? 1.0f : 1.0f/'
  [transition-ads-scale-spike]='s/moving ? w_look + w_aim \* ads_now : 1.0f/moving ? ads_now : 1.0f/'
  [transition-ctl-ignored]='s/ctl != transition.ctl || !transition.chain/!transition.chain/'
  [transition-chain-never-breaks]='s/transition.chain = allowed || blend == 2;/transition.chain = 1;/'
  [transition-late-aim-flag-breaks]='s/return (flags \& ~0xe0u) == 0x0cu \&\& !(flags \& 0x20u) ? 2 : 0;/return 0;/'
  [transition-late-flag-applies]='s/return (flags \& ~0xe0u) == 0x0cu \&\& !(flags \& 0x20u) ? 2 : 0;/return (flags \& ~0xe0u) == 0x0cu ? 1 : 0;/'
  [transition-cover-entry-lost]='s/if (flags \& 0xc0u) { transition.aim_verified = 1; return 1; }/if (0) {}/'
  [focus-handoff-lost]='s/blacksight || focus || focus_blend ? now_us_camera()/blacksight || focus_blend ? now_us_camera()/'
  [focus-band-widened]='s/static int focus_endpoint(float e) { return e > -0.202f/static int focus_endpoint(float e) { return e > -0.25f/'
  [focus-weapon-flags]='s/(flags == 0x0cu || flags == 0x1cu) \&\& focus_endpoint(a0);/(flags == 0x0cu || flags == 0x1cu || flags == 0x2cu) \&\& focus_endpoint(a0);/'
  [focus-partial-blend]='s/if (w\[0\] != 0.0f || w\[1\] != 1.0f || /if (/'
  [focus-third-weight]='s/ || w\[2\] != 0.0f) return 0;/) return 0;/'
  [idle-never]='s/> CAMERA_IDLE_US;/> CAMERA_IDLE_US \&\& 0;/'
  [focus-blend-lost]='s/blacksight || focus || focus_blend ? now_us_camera()/blacksight || focus ? now_us_camera()/'
  [focus-blend-single-estimate]='s/focus_blend = band \&\& transition.focus_band_prev;/focus_blend = band;/'
  [focus-blend-prev-only]='s/focus_blend = band \&\& transition.focus_band_prev;/focus_blend = transition.focus_band_prev;/'
  [focus-blend-drift-through]='s/else if (transition.focus_verified) focus_blend = a0 >= -0.202f;/else if (transition.focus_verified) focus_blend = 1;/'
  [focus-verified-sticky]='s/if ((look || ads || blacksight || (!focus \&\& !handoff_live)) \&\& transition.focus_verified) {/if (0) { transition.focus_verified = 0;/'
  [focus-verified-unbounded]='s/if ((look || ads || blacksight || (!focus \&\& !handoff_live)) \&\& transition.focus_verified) {/if ((look || ads || blacksight) \&\& transition.focus_verified) {/'
  [focus-entry-band-narrow]='s/static int focus_entry_estimate(float e) { return e > -0.21f \&\& e < -0.19f; }/static int focus_entry_estimate(float e) { return e > -0.202f \&\& e < -0.198f; }/'
  [focus-blend-ctl-shared]='s/if (ctl != transition.ctl) { transition.focus_verified = 0; transition.focus_band_prev = 0; }/(void)0;/'
  [stick-hook-inert]='s/} else if (axis == CAMERA_AXIS_STICK) {/} else if (0) {/'
  [stick-hook-gate-dropped]='s/if (ctl \&\& ps4gpu_native_mouse_active())/if (ctl \&\& 0)/'
  [stick-bits-swapped]='s/const uint32_t out = flags | (uint32_t)(dx ? 2 : 0) | (uint32_t)(dy ? 4 : 0);/const uint32_t out = flags | (uint32_t)(dx ? 4 : 0) | (uint32_t)(dy ? 2 : 0);/'
  [stick-deadzone-skipped]='s/if (nx \* nx + ny \* ny > 0.15f \* 0.15f) {/if (1) {/'
  [stick-overwrites-flags]='s/const uint32_t out = flags | /const uint32_t out = 0 | /'
  [stick-writes-floats]='s/stats.stick_or_frames++;/{ float z = 0.5f; memcpy((void *)(uintptr_t)(ctl + 0xf0), \&z, 4); } stats.stick_or_frames++;/'
  [stick-original-skipped]='s/put64(\&p, (uint64_t)target); \/\* mov rax, target \*\//put64(\&p, (uint64_t)hook); \/* mov rax, target *\//'
  [stick-rdi-not-reloaded]='s|gpr_rsp(\&p, 0, 7, GPR_SAVE + 8 \* 4); /\* reload-2 rdi \*/|gpr_rsp(\&p, 0, 7, GPR_SAVE + 8 * 5); /* reload-2 rdi */|'
  [idle-pitch-counts]='s/^        atomic_store_explicit(\&last_update_us, now_us_camera(), memory_order_release);$/        (void)0;/;s/^        stats.pitch_calls++;$/        stats.pitch_calls++; atomic_store_explicit(\&last_update_us, now_us_camera(), memory_order_release);/'
  [stick-ownership-ignored]='s/ps4gpu_native_mouse_take(allowed \&\& !stick_owned, /ps4gpu_native_mouse_take(allowed, /'
  [stick-ownership-sticky]='s/atomic_exchange_explicit(\&stick_owned_note, 0, memory_order_acq_rel)/atomic_load_explicit(\&stick_owned_note, memory_order_acquire)/'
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
