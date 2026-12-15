/* Live conventional Aim Assist (Issue #109, NM-5AB-R4A). See runtime_aim_assist.h for the design. */
#define _POSIX_C_SOURCE 200809L
#include "runtime_aim_assist.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../gpu/ps4gpu.h"

/* ---- Verified builds ---- */
/* CUSA00785 APP_VER 01.02. Ranges: FUN_00ae83c0 from the settings load (0xae86dc, owner+0xca0)
 * through the reader, both branches and the input-profile write at 0xae876b; and the camera
 * controller FUN_00adfc70 that consumes input +0x300/+0x304 (same digest as the camera adapter). */
static const CameraRange cusa00785_0102_aim_ranges[] = {
    {0xae86dc, 149, "c3fc295a1cb8becddc426d0e8ed12bd86df8b680f13abd68b15c7e495a1e2933"},
    {0xadfc70, 11920, "e6046880b2e0952782713433a585d5bd815b2b1cfab72c77cfc33c4424580111"},
};
const AimAssistBuild aim_assist_builds[] = {
    {{"CUSA00785 01.02", cusa00785_0102_aim_ranges, 2, NULL, 0, 0},
     /* testb $0x4,0xfc(%rcx); je 0xae8729 */
     {0xae8713, {0xf6, 0x81, 0xfc, 0x00, 0x00, 0x00, 0x04, 0x74, 0x0d}, 1 /* rcx */}},
};
const size_t aim_assist_build_count = sizeof aim_assist_builds / sizeof *aim_assist_builds;

/* ---- Stub generation ---- */
static void put8(unsigned char **p, uint8_t v) { *(*p)++ = v; }
static void put32(unsigned char **p, uint32_t v) { for (int i = 0; i < 4; i++) put8(p, (uint8_t)(v >> 8 * i)); }
static void put64(unsigned char **p, uint64_t v) { for (int i = 0; i < 8; i++) put8(p, (uint8_t)(v >> 8 * i)); }
/* mov [rsp+disp32], r64 (store=1) or mov r64, [rsp+disp32]. */
static void gpr_rsp(unsigned char **p, int store, int reg, uint32_t disp) {
    put8(p, reg >= 8 ? 0x4c : 0x48);
    put8(p, store ? 0x89 : 0x8b);
    put8(p, (uint8_t)(0x84 | (reg & 7) << 3));
    put8(p, 0x24);
    put32(p, disp);
}
/* movdqu [rsp+disp32], xmmN (store) or movdqu xmmN, [rsp+disp32]. */
static void xmm_rsp(unsigned char **p, int store, int reg, uint32_t disp) {
    put8(p, 0xf3);
    if (reg >= 8) put8(p, 0x44);
    put8(p, 0x0f);
    put8(p, store ? 0x7f : 0x6f);
    put8(p, (uint8_t)(0x84 | (reg & 7) << 3));
    put8(p, 0x24);
    put32(p, disp);
}

/* The call can land mid-function with any stack alignment, so the frame is aligned explicitly. */
enum { GPR_SAVE = 0x00, XMM_SAVE = 0x50, RESULT = 0x150, FRAME = 0x160 };
static const int saved_gprs[] = {0 /*rax*/, 1 /*rcx*/, 2 /*rdx*/, 6 /*rsi*/, 7 /*rdi*/, 8, 9, 10, 11};

size_t aim_assist_emit_stub(unsigned char *code, size_t capacity, uint32_t settings_reg, uintptr_t hook) {
    if (settings_reg > 15 || settings_reg == 4 || settings_reg == 5) return 0; /* rsp / rbp are the frame */
    unsigned char buf[1024];
    unsigned char *p = buf;
    put8(&p, 0x55);                                          /* push rbp */
    put8(&p, 0x48); put8(&p, 0x89); put8(&p, 0xe5);          /* mov rbp, rsp */
    put8(&p, 0x48); put8(&p, 0x83); put8(&p, 0xe4); put8(&p, 0xf0); /* and rsp, -16 */
    put8(&p, 0x48); put8(&p, 0x81); put8(&p, 0xec); put32(&p, FRAME); /* sub rsp, FRAME */
    for (size_t i = 0; i < sizeof saved_gprs / sizeof *saved_gprs; i++) gpr_rsp(&p, 1, saved_gprs[i], GPR_SAVE + 8 * (uint32_t)i);
    for (int x = 0; x < 16; x++) xmm_rsp(&p, 1, x, XMM_SAVE + 16 * (uint32_t)x);
    /* mov rdi, <settings register> (still the guest's value: nothing written to it yet) */
    put8(&p, settings_reg >= 8 ? 0x4c : 0x48); put8(&p, 0x89); put8(&p, (uint8_t)(0xc7 | (settings_reg & 7) << 3));
    put8(&p, 0x48); put8(&p, 0x89); put8(&p, 0xde);          /* mov rsi, rbx (input owner) */
    put8(&p, 0x48); put8(&p, 0xb8); put64(&p, (uint64_t)hook); /* mov rax, hook */
    put8(&p, 0xff); put8(&p, 0xd0);                          /* call rax */
    put8(&p, 0x89); put8(&p, 0x84); put8(&p, 0x24); put32(&p, RESULT); /* mov [rsp+RESULT], eax */
    for (int x = 0; x < 16; x++) xmm_rsp(&p, 0, x, XMM_SAVE + 16 * (uint32_t)x);
    for (size_t i = 0; i < sizeof saved_gprs / sizeof *saved_gprs; i++) gpr_rsp(&p, 0, saved_gprs[i], GPR_SAVE + 8 * (uint32_t)i);
    put8(&p, 0x83); put8(&p, 0xbc); put8(&p, 0x24); put32(&p, RESULT); put8(&p, 0x00); /* cmp dword [rsp+RESULT], 0 */
    put8(&p, 0xc9);                                          /* leave (flags untouched) */
    put8(&p, 0xc3);                                          /* ret */
    const size_t size = (size_t)(p - buf);
    if (size > capacity) return 0;
    memcpy(code, buf, size);
    return size;
}

CameraStatus aim_assist_install_build(const AimAssistBuild *build, unsigned char *image, size_t size,
                                      unsigned char *stubs, size_t stub_size) {
    const CameraStatus verified = camera_verify(&build->verify, image, size, NULL);
    if (verified != CAMERA_OK) return verified;
    const AimAssistSite *s = &build->reader;
    if (s->site > size || size - s->site < sizeof s->expected) return CAMERA_IMAGE_TOO_SMALL;
    if (memcmp(image + s->site, s->expected, sizeof s->expected)) return CAMERA_CALL_MISMATCH;
    if (!stubs || stub_size < AIM_ASSIST_STUB_BYTES) return CAMERA_STUB_AREA_SMALL;
    const int64_t delta = (int64_t)((intptr_t)stubs - (intptr_t)(image + s->site + 5));
    if (delta < INT32_MIN || delta > INT32_MAX) return CAMERA_STUB_RANGE;
    if (!aim_assist_emit_stub(stubs, AIM_ASSIST_STUB_BYTES, s->settings_reg, (uintptr_t)aim_assist_hook))
        return CAMERA_STUB_TOO_LARGE;
    /* Only now the reader: call rel32 + 2-byte nop over the 7-byte test; the jcc stays. */
    const int32_t rel = (int32_t)delta;
    image[s->site] = 0xe8;
    memcpy(image + s->site + 1, &rel, 4);
    image[s->site + 5] = 0x66;
    image[s->site + 6] = 0x90;
    return CAMERA_OK;
}

CameraStatus aim_assist_install(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size,
                                const AimAssistBuild **chosen) {
    CameraStatus last = CAMERA_HASH_MISMATCH;
    for (size_t b = 0; b < aim_assist_build_count; b++) {
        last = aim_assist_install_build(&aim_assist_builds[b], image, size, stubs, stub_size);
        if (last == CAMERA_OK) {
            if (chosen) *chosen = &aim_assist_builds[b];
            return CAMERA_OK;
        }
        if (last != CAMERA_HASH_MISMATCH && last != CAMERA_IMAGE_TOO_SMALL) return last; /* this build, but unusable */
    }
    return last;
}

/* ---- Policy ---- */
int aim_assist_in_scope(uint32_t input_profile, int blacksight) {
    const uint32_t f = input_profile & ~3u; /* bits 0/1: stick activity */
    return !blacksight && !(f & 0x10u) && (f & 0x20u) != 0;
}

int aim_assist_disabled(int mode, int stock_disabled, int in_scope, int native_owns) {
    if (!in_scope) return stock_disabled != 0;
    if (mode == AIM_ASSIST_OFF) return 1;
    if (mode == AIM_ASSIST_ON) return 0;
    return native_owns ? 1 : stock_disabled != 0; /* Auto, and any unknown value */
}

/* ---- Ownership ---- */
static _Atomic int owner;
/* Producer-local: native evidence comes from the camera thread, pad evidence from the pad reader. */
static double native_window_start = -1;
static float native_sum;
static double stick_since = -1;
static int was_pressed;

void aim_assist_note_native(double now, float yaw, float pitch) {
    if (!(native_window_start >= 0) || now < native_window_start || now - native_window_start > AIM_NATIVE_CLAIM_WINDOW_S) {
        native_window_start = now;
        native_sum = 0;
    }
    const float step = fabsf(yaw) + fabsf(pitch);
    if (step == step) native_sum += step;
    if (native_sum >= AIM_NATIVE_CLAIM_RAD) atomic_store_explicit(&owner, AIM_OWNER_NATIVE, memory_order_release);
}

void aim_assist_note_controller(double now, int deflection, int pressed) {
    int claim = pressed && !was_pressed;
    was_pressed = pressed != 0;
    if (deflection >= AIM_STICK_CLAIM_DEFLECTION) {
        if (!(stick_since >= 0) || now < stick_since) stick_since = now;
        if (now - stick_since >= AIM_STICK_CLAIM_S) claim = 1;
    } else {
        stick_since = -1;
    }
    if (claim) atomic_store_explicit(&owner, AIM_OWNER_CONTROLLER, memory_order_release);
}

int aim_assist_owner(void) { return atomic_load_explicit(&owner, memory_order_acquire); }

void aim_assist_reset_for_tests(void) {
    atomic_store(&owner, AIM_OWNER_NONE);
    native_window_start = -1; native_sum = 0;
    stick_since = -1; was_pressed = 0;
}

/* ---- The hook (guest thread) ---- */
/* Developer measurement: ORDER1886_AIM_ASSIST_TRACE=<file> writes one text line per decision change
 * and per update whose actor terms are nonzero (bounded): seconds, status bits, mode, input profile,
 * actor terms +0x4d8/+0x4dc. */
static FILE *trace_file;
static uint64_t trace_lines;
static uint32_t trace_last = ~0u;
enum { TRACE_MAX_LINES = 200000 };

static double now_seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static void trace_update(uint64_t owner_obj, uint32_t status, int mode, uint32_t profile) {
    if (trace_lines >= TRACE_MAX_LINES) return;
    float terms[2] = {0, 0};
    uint64_t actor;
    memcpy(&actor, (const void *)(uintptr_t)(owner_obj + 0x80), sizeof actor);
    if (actor) memcpy(terms, (const void *)(uintptr_t)(actor + 0x4d8), sizeof terms);
    const uint32_t change = status | (uint32_t)(mode & 0xff) << 8; /* an F1 change is on record too */
    if (change == trace_last && terms[0] == 0.0f && terms[1] == 0.0f) return;
    trace_last = change;
    fprintf(trace_file, "%.6f 0x%02x %d 0x%04x %.9g %.9g\n", now_seconds(), status, mode, profile & 0xffffu, terms[0], terms[1]);
    trace_lines++;
    fflush(trace_file); /* rare lines; a run ends with SIGTERM */
}

__attribute__((sysv_abi)) int aim_assist_hook(uint64_t settings, uint64_t owner_obj) {
    uint8_t bits;
    uint32_t profile;
    memcpy(&bits, (const void *)(uintptr_t)(settings + 0xfc), sizeof bits);
    memcpy(&profile, (const void *)(uintptr_t)(owner_obj + 0x958 + 0x314), sizeof profile); /* last update's input profile */
    const int stock_disabled = (bits & 0x04) != 0;
    const int in_scope = aim_assist_in_scope(profile, camera_mouse_to_stick());
    const int device = aim_assist_owner();
    const int native = device == AIM_OWNER_NATIVE && ps4gpu_native_mouse_active();
    const int mode = ps4gpu_aim_assist_mode();
    const int disabled = aim_assist_disabled(mode, stock_disabled, in_scope, native);
    const uint32_t status = PS4GPU_AIM_SEEN | (stock_disabled ? 0u : PS4GPU_AIM_STOCK_ON) |
                            (disabled ? 0u : PS4GPU_AIM_EFFECTIVE_ON) | (in_scope ? PS4GPU_AIM_IN_SCOPE : 0u) |
                            (device == AIM_OWNER_NATIVE ? PS4GPU_AIM_NATIVE_OWNS : 0u) |
                            (native ? PS4GPU_AIM_NATIVE_LIVE : 0u) |
                            (device == AIM_OWNER_CONTROLLER ? PS4GPU_AIM_CONTROLLER_OWNS : 0u);
    ps4gpu_aim_assist_report(status);
    if (trace_file) trace_update(owner_obj, status, mode, profile);
    return disabled;
}

/* ---- Runtime entry ---- */
int runtime_aim_assist_setup(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size) {
    const AimAssistBuild *build = NULL;
    const CameraStatus st = stubs ? aim_assist_install(image, size, stubs, stub_size, &build) : CAMERA_STUB_AREA_SMALL;
    if (st != CAMERA_OK) {
        printf("Aim Assist: live override not installed (%s); the game's own setting stays in charge\n", camera_status_name(st));
        ps4gpu_aim_assist_installed(camera_status_name(st));
        fflush(stdout);
        return 0;
    }
    const char *trace = getenv("ORDER1886_AIM_ASSIST_TRACE");
    if (trace && *trace) trace_file = fopen(trace, "w");
    ps4gpu_aim_assist_installed(NULL);
    static const char *const names[] = {"Off", "Auto", "On"};
    const int mode = ps4gpu_aim_assist_mode();
    printf("Aim Assist: live override installed for %s (1 reader; F1 mode %s)\n", build->verify.name,
           mode >= 0 && mode <= 2 ? names[mode] : "Auto");
    fflush(stdout);
    return 1;
}
