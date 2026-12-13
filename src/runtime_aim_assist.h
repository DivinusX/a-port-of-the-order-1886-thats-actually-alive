/* Live conventional Aim Assist (Issue #109, NM-5AB-R4A).
 *
 * The game keeps its Aim Assist choice as the inverted bit 0x04 of the player-input settings byte
 * +0xfc (profile and retail menu, CP-052). Every player-input update FUN_00ae83c0 tests that bit at
 * RVA 0xae8713 and either copies the actor's assistance terms (actor +0x4d8/+0x4dc) into the input
 * snapshot (+0x300/+0x304, read by the camera controller's slowdown at 0xae1041 / 0xae1bf2) or
 * zeroes them. The override replaces only that 7-byte test with a call to a stub that sets the
 * same flags from the F1 mode, so the game's own branch, terms and consumers stay in charge, the
 * saved setting and the retail menu are never written, and a change applies at the next update.
 *
 * Scope: the F1 mode applies only while the previous update's input profile (+0x314) shows
 * unrestricted weapon aim (aim bit 0x20, restricted bit 0x10 clear) and the guest is not in its
 * Blacksight camera. Everything else (grenade throw aim 0x0c, Blacksight 0x1c / 0x11c, constrained
 * aim, Examine, scripted and restricted cameras) keeps the game's own setting. The separate combat
 * reader at 0x6adf13 is not touched.
 *
 * Auto: Off while a verified native mouse owns the camera, otherwise the game's own setting. The
 * owner changes only on positive evidence from the other device (native motion actually applied
 * to the camera, or clear controller use), never by timeout, so stick drift, keyboard keys, the
 * legacy mouse, the F1 menu and the Blacksight mouse-to-stick path never claim it. */
#ifndef ORDER1886_RUNTIME_AIM_ASSIST_H
#define ORDER1886_RUNTIME_AIM_ASSIST_H
#include <stddef.h>
#include <stdint.h>
#include "runtime_camera.h"

enum { AIM_ASSIST_STUB_BYTES = 512, AIM_ASSIST_STUB_AREA = 4096 };
enum { AIM_ASSIST_OFF = 0, AIM_ASSIST_AUTO = 1, AIM_ASSIST_ON = 2 };
enum { AIM_OWNER_NONE = 0, AIM_OWNER_NATIVE = 1, AIM_OWNER_CONTROLLER = 2 };

/* The reader: its RVA, the exact bytes the override expects (test + the following jcc, which is
 * kept), and the guest register that holds the settings object there. */
typedef struct { uint64_t site; unsigned char expected[9]; uint32_t settings_reg; } AimAssistSite;
typedef struct {
    CameraBuild verify; /* hashed ranges; no call sites */
    AimAssistSite reader;
} AimAssistBuild;
extern const AimAssistBuild aim_assist_builds[];
extern const size_t aim_assist_build_count;

/* Writes the stub: saves every caller-saved register (rax, rcx, rdx, rsi, rdi, r8-r11, xmm0-15),
 * calls hook(settings register, rbx) with a 16-byte aligned stack, restores them all and returns
 * with ZF = 1 when the hook returned 0 (assistance used: the guest's je copies the terms) and ZF = 0
 * otherwise. 0 when the stub would exceed `capacity`. */
size_t aim_assist_emit_stub(unsigned char *code, size_t capacity, uint32_t settings_reg, uintptr_t hook);
/* Verifies, emits the stub, then patches the reader (call rel32 + 2-byte nop). Any status other
 * than CAMERA_OK means nothing was written. */
CameraStatus aim_assist_install(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size,
                                const AimAssistBuild **chosen);
/* The same for one build (tests use a synthetic one). */
CameraStatus aim_assist_install_build(const AimAssistBuild *build, unsigned char *image, size_t size,
                                      unsigned char *stubs, size_t stub_size);
/* Runtime entry (The Order, GPU library present): installs and reports the verdict to the GPU
 * library and stdout. Returns 1 when installed. */
int runtime_aim_assist_setup(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size);

/* Pure policy. in_scope: the F1 mode may apply to this update. Returns 1 to disable the terms. */
int aim_assist_in_scope(uint32_t input_profile, int blacksight);
int aim_assist_disabled(int mode, int stock_disabled, int in_scope, int native_owns);

/* Device ownership evidence (seconds on any monotonic clock). native: radians the native camera
 * actually applied in one update (camera_hook). controller: a physical or scripted pad sample,
 * before the keyboard and mouse are merged: the largest stick deflection from centre (0..128) and
 * whether any button or trigger is pressed. */
void aim_assist_note_native(double now, float yaw, float pitch);
void aim_assist_note_controller(double now, int deflection, int pressed);
int aim_assist_owner(void);
enum { AIM_STICK_CLAIM_DEFLECTION = 64 }; /* half the stick's travel: far above drift */
#define AIM_STICK_CLAIM_S 0.08            /* held that far this long */
#define AIM_NATIVE_CLAIM_WINDOW_S 0.3     /* applied native motion is summed over this window */
#define AIM_NATIVE_CLAIM_RAD 0.012f       /* about ten counts at the default sensitivity */

/* The stub's hook (SysV): the decision for one player-input update. */
#if defined(__x86_64__) || defined(_M_X64)
__attribute__((sysv_abi))
#endif
int aim_assist_hook(uint64_t settings, uint64_t owner);

void aim_assist_reset_for_tests(void);

#endif
