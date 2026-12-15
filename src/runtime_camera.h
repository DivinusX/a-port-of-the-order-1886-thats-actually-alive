/* Native mouse camera adapter (Issue #109, NM-4, experimental, off by default).
 *
 * The game's camera controller (FUN_00adfc70 in CUSA00785 01.02) integrates the right stick into a
 * yaw / pitch target by calling its own integrators: the yaw call at RVA 0xae11e7 and the pitch
 * call at RVA 0xae1c83 each pass the frame's angle step in xmm0 (stick velocity x frame time); the
 * integrators clamp it to the scene's limits and wrap it. The adapter redirects those two calls
 * through small stubs that add the mouse motion (radians) to xmm0 and then jump to the original
 * integrator, so clamps, wrapping, smoothing, aim assist and offsets all stay the game's own.
 *
 * Activation: developer-only, ORDER1886_NATIVE_MOUSE=1. Installed only when every verified code
 * range hashes to its recorded SHA-256 and both call sites hold the expected call; otherwise
 * nothing is written and the legacy mouse-to-stick path stays in charge. Only digests are stored
 * here, never game bytes. */
#ifndef ORDER1886_RUNTIME_CAMERA_H
#define ORDER1886_RUNTIME_CAMERA_H
#include <stddef.h>
#include <stdint.h>

enum { CAMERA_SITE_COUNT = 3, CAMERA_STUB_BYTES = 1024, CAMERA_STUB_AREA = 4096 };
/* YAW/PITCH: called before the integrator, may add to xmm0 (pre-injection). STICK (NM-6-R3-D):
 * the player controller's stick-component call; the stub runs the ORIGINAL first (it recomputes
 * its activity flags fresh) and then the hook, which may OR flags bits only. */
enum { CAMERA_AXIS_YAW = 0, CAMERA_AXIS_PITCH = 1, CAMERA_AXIS_STICK = 2 };

typedef struct { uint64_t offset, length; const char *sha256_hex; } CameraRange;
typedef struct { uint64_t site, target; uint32_t axis; } CameraCallSite;
typedef struct {
    const char *name;
    const CameraRange *ranges; size_t range_count;
    const CameraCallSite *sites; size_t site_count;
} CameraBuild;

typedef enum {
    CAMERA_OK = 0, CAMERA_DISABLED, CAMERA_IMAGE_TOO_SMALL, CAMERA_HASH_MISMATCH,
    CAMERA_CALL_MISMATCH, CAMERA_STUB_RANGE, CAMERA_STUB_AREA_SMALL, CAMERA_STUB_TOO_LARGE
} CameraStatus;

/* Builds the adapter knows (only CUSA00785 01.02 today). */
extern const CameraBuild camera_builds[];
extern const size_t camera_build_count;

/* Checks `image` against `build`: every range's SHA-256, every call site's e8 rel32 to its target.
 * Writes nothing. On a hash mismatch *failed_range is its index. */
CameraStatus camera_verify(const CameraBuild *build, const unsigned char *image, size_t size, size_t *failed_range);

/* Writes the stub for one call site into `code` laid out to run at `at`: saves rax, rcx, rdx, rsi,
 * rdi, r8-r11 and xmm0-15, calls hook(rdi, rsi, rdx, &saved_xmm0, axis) with the stack 16-byte
 * aligned (SysV), restores everything (xmm0 as the hook left it) and jumps to `target` with the
 * guest's return address untouched. Returns the size, 0 when it would exceed `capacity`. */
size_t camera_emit_stub(unsigned char *code, size_t capacity, uint32_t axis, uintptr_t hook, uintptr_t target);

/* Verifies, emits all stubs, then patches all call sites (never a partial install). `stubs` is a
 * writable area of `stub_size` bytes within rel32 reach of the image. Returns CAMERA_OK and sets
 * *chosen when installed; any other status means nothing was patched. */
CameraStatus camera_install(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size,
                            const CameraBuild **chosen);

/* Runtime entry: reads ORDER1886_NATIVE_MOUSE; installs; tells the GPU library and prints one line. */
int runtime_camera_setup(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size);
/* 1 when ORDER1886_NATIVE_MOUSE=1 asks for the adapter (the loader reserves the stub area then). */
int runtime_camera_requested(void);
const char *camera_status_name(CameraStatus status);

/* The stub hook (SysV). Adds the mouse step to *xmm0 when the game accepts look input. */
#if defined(__x86_64__) || defined(_M_X64)
__attribute__((sysv_abi))
#endif
void camera_hook(uint64_t ctl, uint64_t state, uint64_t input, float *xmm0, uint32_t axis);

/* Counters for diagnostics and tests. */
typedef struct { uint64_t yaw_calls, pitch_calls, applied, discarded_gate, pitch_orphans, transition_applied, blacksight_frames, focus_frames, focus_blend_frames, stick_calls, stick_or_frames; } CameraStats;
CameraStats camera_stats(void);
void camera_reset_for_tests(void);

/* NM-5AB-R1: 1 while the guest holds its Blacksight aim camera, or (NM-6-R3) its settled focus/zoom camera
 * and (NM-6-R3-C, CP-116) that camera's entry and release blends (the last such camera update less than
 * 0.1 s ago). The pad then lets the mouse drive the right stick even in native mode, the game's own input
 * path there. Always 0 when the adapter is not installed. */
int camera_mouse_to_stick(void);

/* NM-6-R3 (CP-110/CP-111): 1 while no yaw camera update came for more than 0.25 s (or none yet): the native
 * adapter has no consumer (the Prologue Turning Point runs this way), so the pad feeds the mouse to the stick.
 * camera_note_stick_owned(): the pad gave the mouse to the stick; the next yaw update takes the pending native
 * motion once and drops it, so no motion is applied by both paths. */
int camera_native_idle(void);
void camera_note_stick_owned(void);

#endif
