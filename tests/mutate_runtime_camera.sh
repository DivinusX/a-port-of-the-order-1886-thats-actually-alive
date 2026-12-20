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
  [focus-handoff-lost]='s/blacksight || focus || focus_blend || muted ? now_us_camera()/blacksight || focus_blend || muted ? now_us_camera()/'
  [focus-band-widened]='s/static int focus_endpoint(float e) { return e > -0.202f/static int focus_endpoint(float e) { return e > -0.25f/'
  [focus-weapon-flags]='s/(flags == 0x0cu || flags == 0x1cu) \&\& focus_endpoint(a0);/(flags == 0x0cu || flags == 0x1cu || flags == 0x2cu) \&\& focus_endpoint(a0);/'
  [focus-partial-blend]='s/if (w\[0\] != 0.0f || w\[1\] != 1.0f || /if (/'
  [focus-third-weight]='s/ || w\[2\] != 0.0f) return 0;/) return 0;/'
  [idle-never]='s/> CAMERA_IDLE_US;/> CAMERA_IDLE_US \&\& 0;/'
  [focus-blend-lost]='s/blacksight || focus || focus_blend || muted ? now_us_camera()/blacksight || focus || muted ? now_us_camera()/'
  [focus-blend-single-estimate]='s/focus_blend = band \&\& transition.focus_band_prev;/focus_blend = band;/'
  [focus-blend-prev-only]='s/focus_blend = band \&\& transition.focus_band_prev;/focus_blend = transition.focus_band_prev;/'
  [focus-blend-drift-through]='s/else if (transition.focus_verified) focus_blend = a0 >= -0.202f;/else if (transition.focus_verified) focus_blend = 1;/'
  [focus-verified-sticky]='s/if ((look || ads || blacksight || (!focus \&\& !handoff_live)) \&\& transition.focus_verified) {/if (0) { transition.focus_verified = 0;/'
  [focus-verified-unbounded]='s/if ((look || ads || blacksight || (!focus \&\& !handoff_live)) \&\& transition.focus_verified) {/if ((look || ads || blacksight) \&\& transition.focus_verified) {/'
  [focus-entry-band-narrow]='s/static int focus_entry_estimate(float e) { return e > -0.21f \&\& e < -0.19f; }/static int focus_entry_estimate(float e) { return e > -0.202f \&\& e < -0.198f; }/'
  [focus-blend-ctl-shared]='s/if (ctl != transition.ctl) { transition.focus_verified = 0; transition.focus_band_prev = 0; }/(void)0;/'
  [idle-pitch-counts]='s/^        atomic_store_explicit(\&last_update_us, now_us_camera(), memory_order_release);$/        (void)0;/;s/^        stats.pitch_calls++;$/        stats.pitch_calls++; atomic_store_explicit(\&last_update_us, now_us_camera(), memory_order_release);/'
  [stick-ownership-ignored]='s/ps4gpu_native_mouse_take(allowed \&\& !stick_owned, /ps4gpu_native_mouse_take(allowed, /'
  [stick-ownership-sticky]='s/atomic_exchange_explicit(\&stick_owned_note, 0, memory_order_acq_rel)/atomic_load_explicit(\&stick_owned_note, memory_order_acquire)/'
  [look-id-unchecked]='s/put8(\&p, 0x0f); put8(\&p, 0x85);/put8(\&p, 0x0f); put8(\&p, 0x80);/'
  [look-any-mapper]='s/if (count < CAMERA_LOOK_ACTION_MIN_ACTIONS || /if (/'
  [look-sign-flipped]='s/yaw < 0.0f ? 1 : -1/yaw < 0.0f ? -1 : 1/'
  [look-no-hold]='s/now_us_camera() + CAMERA_LOOK_HOLD_US/now_us_camera()/'
  [look-hold-unbounded]='s/if (now_us_camera() >= atomic_load_explicit(\&look_until_us, memory_order_acquire)) return;/(void)0;/'
  [look-overrides-stick]='s/ || absf(\*xmm0) >= 0.4f) return;/) return;/'
  [look-armed-when-discarded]='s/^            stats.discarded_gate++;$/            stats.discarded_gate++; atomic_store(\&look_sign, 1); atomic_store(\&look_until_us, now_us_camera() + CAMERA_LOOK_HOLD_US);/'
  [look-cleared-by-idle-update]='s/^        stats.yaw_calls++;$/        stats.yaw_calls++; atomic_store(\&look_until_us, 0);/'
  [look-site-unchecked]='s/if (memcmp(image + build->look_site, look_store_insn, sizeof look_store_insn) != 0) return CAMERA_CALL_MISMATCH;/(void)0;/'
  [muted-handoff-lost]='s/focus_blend || muted ?/focus_blend ?/'
  [muted-any-flags]='s/return flags == 0x00u || flags == 0x10u;/return 1;/'
  [muted-weights-ignored]='s/if (absf(w\[0\]) >= 0.0025f || absf(w\[1\]) >= 0.0025f || a0 != 0.0f) return 0;/(void)0;/'
  [muted-parameter-ignored]='s/ || a0 != 0.0f) return 0;/) return 0;/'
  [look-xmm0-not-propagated]='s/put8(\&p, 0x94); put8(\&p, 0x24); put32(\&p, XMM_SAVE);/put8(\&p, 0x94); put8(\&p, 0x24); put32(\&p, XMM_SAVE + 0x10 * 15);/'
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
