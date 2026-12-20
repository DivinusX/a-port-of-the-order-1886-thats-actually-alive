/* Native mouse camera adapter (Issue #109, NM-4). See runtime_camera.h for the design. */
#define _POSIX_C_SOURCE 200809L
#include "runtime_camera.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <time.h>
#include "../gpu/ps4gpu.h"
#include "runtime_aim_assist.h"

/* ---- SHA-256 (FIPS 180-4), for the code-range check; only digests are stored ---- */
static uint32_t ror32(uint32_t x, int n) { return x >> n | x << (32 - n); }
static void sha256_block(uint32_t h[8], const unsigned char *p) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        const uint32_t s0 = ror32(w[i - 15], 7) ^ ror32(w[i - 15], 18) ^ w[i - 15] >> 3;
        const uint32_t s1 = ror32(w[i - 2], 17) ^ ror32(w[i - 2], 19) ^ w[i - 2] >> 10;
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        const uint32_t t1 = hh + (ror32(e, 6) ^ ror32(e, 11) ^ ror32(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
        const uint32_t t2 = (ror32(a, 2) ^ ror32(a, 13) ^ ror32(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}
static void sha256_hex(const unsigned char *data, uint64_t size, char out[65]) {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint64_t i = 0;
    for (; i + 64 <= size; i += 64) sha256_block(h, data + i);
    unsigned char tail[128] = {0};
    const size_t rest = (size_t)(size - i);
    memcpy(tail, data + i, rest);
    tail[rest] = 0x80;
    const size_t blocks = rest + 9 > 64 ? 2 : 1;
    const uint64_t bits = size * 8;
    for (int b = 0; b < 8; b++) tail[blocks * 64 - 1 - b] = (unsigned char)(bits >> 8 * b);
    for (size_t b = 0; b < blocks; b++) sha256_block(h, tail + 64 * b);
    for (int j = 0; j < 8; j++) snprintf(out + 8 * j, 9, "%08x", h[j]);
}

/* ---- Verified builds ---- */
/* CUSA00785 APP_VER 01.02 (the executable the timing recipes and E-D1..E-D21 were measured on).
 * Ranges: the camera controller FUN_00adfc70 whole, both integrators, the per-frame caller, and the input
 * action evaluator FUN_0090bc10 whose value store becomes the look site (NM-6-R3 BUG-02, CP-134). */
static const CameraRange cusa00785_0102_ranges[] = {
    {0xadfc70, 11920, "e6046880b2e0952782713433a585d5bd815b2b1cfab72c77cfc33c4424580111"},
    {0xadcb60, 1751, "a53f4da435bfe9e5a8eea111f154846669aece8d237097941aaeb5efe690c496"},
    {0xadd560, 459, "ec9e8ede4a2e28dde11b0353b3bbc04a4bc061f205d4dbf64fa02b4285b98b44"},
    {0xae8eb0, 251, "6f60a3a592012099cb592155a6bb7ab29bfa1fc033bea8caa52e7127feb8e367"},
    {0x90bc10, 656, "c398c10df3a8836d6dae9e216350ab126dc9e584c1630dc74cdbdcfbcd35bd75"},
};
static const CameraCallSite cusa00785_0102_sites[] = {
    {0xae11e7, 0xadcb60, CAMERA_AXIS_YAW},   /* call yaw integrator:   xmm0 = yaw step   */
    {0xae1c83, 0xadd560, CAMERA_AXIS_PITCH}, /* call pitch integrator: xmm0 = pitch step */
};
const CameraBuild camera_builds[] = {
    /* look site 0x90bd1f: the evaluator's per-action value store; flags are dead there and the press logic
     * from 0x90bd24 re-reads xmm0 (no calls up to 0x90be9f). */
    {"CUSA00785 01.02", cusa00785_0102_ranges, 5, cusa00785_0102_sites, 2, 0x90bd1f},
};
const size_t camera_build_count = sizeof camera_builds / sizeof *camera_builds;

const char *camera_status_name(CameraStatus s) {
    switch (s) {
    case CAMERA_OK: return "installed";
    case CAMERA_DISABLED: return "disabled";
    case CAMERA_IMAGE_TOO_SMALL: return "image too small";
    case CAMERA_HASH_MISMATCH: return "code range does not match a verified build";
    case CAMERA_CALL_MISMATCH: return "call site does not match a verified build";
    case CAMERA_STUB_RANGE: return "stub area out of rel32 reach";
    case CAMERA_STUB_AREA_SMALL: return "stub area too small";
    case CAMERA_STUB_TOO_LARGE: return "stub too large";
    }
    return "?";
}

/* vmovss %xmm0,0x64(%rdi): the action evaluator's value store (FUN_0090bc10 at the look site). */
static const unsigned char look_store_insn[5] = {0xc5, 0xfa, 0x11, 0x47, 0x64};

CameraStatus camera_verify(const CameraBuild *build, const unsigned char *image, size_t size, size_t *failed_range) {
    for (size_t i = 0; i < build->range_count; i++) {
        const CameraRange *r = &build->ranges[i];
        if (r->offset > size || r->length > size - r->offset) return CAMERA_IMAGE_TOO_SMALL;
        char hex[65];
        sha256_hex(image + r->offset, r->length, hex);
        if (strcmp(hex, r->sha256_hex) != 0) {
            if (failed_range) *failed_range = i;
            return CAMERA_HASH_MISMATCH;
        }
    }
    for (size_t i = 0; i < build->site_count; i++) {
        const CameraCallSite *s = &build->sites[i];
        if (s->site > size || size - s->site < 5) return CAMERA_IMAGE_TOO_SMALL;
        int32_t rel;
        memcpy(&rel, image + s->site + 1, 4);
        if (image[s->site] != 0xe8 || (int64_t)s->site + 5 + rel != (int64_t)s->target) return CAMERA_CALL_MISMATCH;
    }
    if (build->look_site) {
        if (build->look_site > size || size - build->look_site < sizeof look_store_insn) return CAMERA_IMAGE_TOO_SMALL;
        if (memcmp(image + build->look_site, look_store_insn, sizeof look_store_insn) != 0) return CAMERA_CALL_MISMATCH;
    }
    return CAMERA_OK;
}

/* ---- Stub generation ---- */
static void put8(unsigned char **p, uint8_t v) { *(*p)++ = v; }
static void put32(unsigned char **p, uint32_t v) { for (int i = 0; i < 4; i++) put8(p, (uint8_t)(v >> 8 * i)); }
static void put64(unsigned char **p, uint64_t v) { for (int i = 0; i < 8; i++) put8(p, (uint8_t)(v >> 8 * i)); }
/* mov [rsp+disp32], r64 (store=1) or mov r64, [rsp+disp32]: REX.W(.R) 89/8B modrm(10 reg 100) SIB 24 disp32. */
static void gpr_rsp(unsigned char **p, int store, int reg, uint32_t disp) {
    put8(p, reg >= 8 ? 0x4c : 0x48);
    put8(p, store ? 0x89 : 0x8b);
    put8(p, (uint8_t)(0x84 | (reg & 7) << 3));
    put8(p, 0x24);
    put32(p, disp);
}
/* movdqu [rsp+disp32], xmmN (store) or movdqu xmmN, [rsp+disp32]: F3 [REX.R] 0F 7F/6F modrm SIB disp32. */
static void xmm_rsp(unsigned char **p, int store, int reg, uint32_t disp) {
    put8(p, 0xf3);
    if (reg >= 8) put8(p, 0x44);
    put8(p, 0x0f);
    put8(p, store ? 0x7f : 0x6f);
    put8(p, (uint8_t)(0x84 | (reg & 7) << 3));
    put8(p, 0x24);
    put32(p, disp);
}

/* Frame after push rbp / mov rbp,rsp / sub rsp,FRAME: rsp is 16-byte aligned because the call
 * into the stub left rsp = 8 mod 16 and push rbp made it 0 mod 16. */
enum { GPR_SAVE = 0x00, XMM_SAVE = 0x50, FRAME = 0x150 };
static const int saved_gprs[] = {0 /*rax*/, 1 /*rcx*/, 2 /*rdx*/, 6 /*rsi*/, 7 /*rdi*/, 8, 9, 10, 11};

/* Frame and save of every caller-saved GPR and xmm0-15; emit_leave restores them and pops the frame. */
static void emit_enter(unsigned char **pp) {
    unsigned char *p = *pp;
    put8(&p, 0x55);                                         /* push rbp */
    put8(&p, 0x48); put8(&p, 0x89); put8(&p, 0xe5);         /* mov rbp, rsp */
    put8(&p, 0x48); put8(&p, 0x81); put8(&p, 0xec); put32(&p, FRAME); /* sub rsp, FRAME */
    for (size_t i = 0; i < sizeof saved_gprs / sizeof *saved_gprs; i++) gpr_rsp(&p, 1, saved_gprs[i], GPR_SAVE + 8 * (uint32_t)i);
    for (int x = 0; x < 16; x++) xmm_rsp(&p, 1, x, XMM_SAVE + 16 * (uint32_t)x);
    *pp = p;
}
static void emit_leave(unsigned char **pp) {
    unsigned char *p = *pp;
    for (int x = 0; x < 16; x++) xmm_rsp(&p, 0, x, XMM_SAVE + 16 * (uint32_t)x);
    for (size_t i = 0; i < sizeof saved_gprs / sizeof *saved_gprs; i++) gpr_rsp(&p, 0, saved_gprs[i], GPR_SAVE + 8 * (uint32_t)i);
    put8(&p, 0xc9);                                         /* leave */
    *pp = p;
}
static void emit_call_hook(unsigned char **p, uintptr_t hook) {
    put8(p, 0x48); put8(p, 0xb8); put64(p, (uint64_t)hook); /* mov rax, hook */
    put8(p, 0xff); put8(p, 0xd0);                           /* call rax */
}

size_t camera_emit_stub(unsigned char *code, size_t capacity, uint32_t axis, uintptr_t hook, uintptr_t target) {
    unsigned char buf[1024];
    unsigned char *p = buf;
    emit_enter(&p);
    /* Keep the guest's first three SysV arguments: controller, settings and input snapshot. */
    put8(&p, 0x41); put8(&p, 0xb8); put32(&p, axis);         /* mov r8d, axis */
    put8(&p, 0x48); put8(&p, 0x8d); put8(&p, 0x8c); put8(&p, 0x24); put32(&p, XMM_SAVE); /* lea rcx, [rsp+XMM_SAVE] */
    emit_call_hook(&p, hook);
    emit_leave(&p);
    put8(&p, 0xff); put8(&p, 0x25); put32(&p, 0);           /* jmp [rip+0] */
    put64(&p, (uint64_t)target);
    const size_t size = (size_t)(p - buf);
    if (size > capacity) return 0;
    memcpy(code, buf, size);
    return size;
}

/* Entered by `call` from the look site (rsp = 8 mod 16, like the call-site stub). Only action 0xd2 reaches
 * the hook; every other action takes the original store at once (flags are dead at the site). */
size_t camera_emit_look_stub(unsigned char *code, size_t capacity, uintptr_t hook) {
    unsigned char buf[1024];
    unsigned char *p = buf;
    put8(&p, 0x48); put8(&p, 0x81); put8(&p, 0x3f); put32(&p, CAMERA_LOOK_ACTION_ID); /* cmp qword [rdi], id */
    put8(&p, 0x0f); put8(&p, 0x85);                         /* jne store (rel32 below) */
    unsigned char *const jne_rel = p;
    put32(&p, 0);
    emit_enter(&p);
    put8(&p, 0x4c); put8(&p, 0x89); put8(&p, 0xee);         /* mov rsi, r13 (mapper); rdi = action */
    put8(&p, 0x48); put8(&p, 0x8d); put8(&p, 0x94); put8(&p, 0x24); put32(&p, XMM_SAVE); /* lea rdx, [rsp+XMM_SAVE] */
    emit_call_hook(&p, hook);
    emit_leave(&p);                                          /* xmm0 = the value the hook left */
    const uint32_t skip = (uint32_t)(p - (jne_rel + 4));
    for (int i = 0; i < 4; i++) jne_rel[i] = (unsigned char)(skip >> 8 * i);
    for (size_t i = 0; i < sizeof look_store_insn; i++) put8(&p, look_store_insn[i]); /* the original store */
    put8(&p, 0xc3);                                         /* ret (to the instruction after the site) */
    const size_t size = (size_t)(p - buf);
    if (size > capacity) return 0;
    memcpy(code, buf, size);
    return size;
}

CameraStatus camera_install_build(const CameraBuild *build, unsigned char *image, size_t size, unsigned char *stubs,
                                  size_t stub_size) {
    const CameraStatus st = camera_verify(build, image, size, NULL);
    if (st != CAMERA_OK) return st;
    if (stub_size < (build->site_count + (build->look_site != 0)) * CAMERA_STUB_BYTES) return CAMERA_STUB_AREA_SMALL;
    int32_t rel[CAMERA_SITE_COUNT], look_rel = 0;
    if (build->site_count > CAMERA_SITE_COUNT) return CAMERA_STUB_AREA_SMALL;
    /* 1. every stub and every rel32 first: a failure here has written nothing to the image. */
    for (size_t i = 0; i < build->site_count; i++) {
        const CameraCallSite *s = &build->sites[i];
        unsigned char *stub = stubs + i * CAMERA_STUB_BYTES;
        const int64_t delta = (int64_t)((intptr_t)stub - (intptr_t)(image + s->site + 5));
        if (delta < INT32_MIN || delta > INT32_MAX) return CAMERA_STUB_RANGE;
        rel[i] = (int32_t)delta;
        if (!camera_emit_stub(stub, CAMERA_STUB_BYTES, s->axis, (uintptr_t)camera_hook, (uintptr_t)(image + s->target)))
            return CAMERA_STUB_TOO_LARGE;
    }
    if (build->look_site) {
        unsigned char *stub = stubs + build->site_count * CAMERA_STUB_BYTES;
        const int64_t delta = (int64_t)((intptr_t)stub - (intptr_t)(image + build->look_site + 5));
        if (delta < INT32_MIN || delta > INT32_MAX) return CAMERA_STUB_RANGE;
        look_rel = (int32_t)delta;
        if (!camera_emit_look_stub(stub, CAMERA_STUB_BYTES, (uintptr_t)camera_look_action_hook)) return CAMERA_STUB_TOO_LARGE;
    }
    /* 2. only now the call sites (the image is still writable, guest code not yet running). */
    for (size_t i = 0; i < build->site_count; i++) memcpy(image + build->sites[i].site + 1, &rel[i], 4);
    if (build->look_site) {
        image[build->look_site] = 0xe8; /* call look stub (replaces the 5-byte store) */
        memcpy(image + build->look_site + 1, &look_rel, 4);
    }
    return CAMERA_OK;
}

CameraStatus camera_install(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size,
                            const CameraBuild **chosen) {
    CameraStatus last = CAMERA_HASH_MISMATCH;
    for (size_t b = 0; b < camera_build_count; b++) {
        last = camera_install_build(&camera_builds[b], image, size, stubs, stub_size);
        if (last == CAMERA_HASH_MISMATCH || last == CAMERA_IMAGE_TOO_SMALL || last == CAMERA_CALL_MISMATCH) continue;
        if (last == CAMERA_OK && chosen) *chosen = &camera_builds[b];
        return last;
    }
    return last;
}

/* ---- The hook (guest thread) ---- */
static CameraStats stats;
/* NM-5AB-R1: until when (CLOCK_MONOTONIC us) the mouse drives the stick (see guest_blacksight). */
static _Atomic int64_t stick_until_us;
/* NM-6-R3 BUG-01 (CP-110/CP-111): when the last yaw update was (CLOCK_MONOTONIC us), and whether the pad
 * fed the mouse to the stick since the last yaw update (that motion must not also be applied natively). */
static _Atomic int64_t last_update_us;
static atomic_int stick_owned_note;
/* NM-6-R3 BUG-02 (look4-look7, CP-134): the direction (+1 mouse right, -1 left) and the end (CLOCK_MONOTONIC
 * us) of the native look hold that gameplay action 0xd2 reports. Armed by applied native yaw on the camera
 * thread, read by the action evaluator on its own thread. */
static _Atomic int64_t look_until_us;
static atomic_int look_sign;
/* Bridges the gaps between mouse reports and camera updates, so the LOOK condition's held time
 * (FUN_00b11950, reset by any zero frame) keeps accumulating while the mouse keeps turning. */
enum { CAMERA_LOOK_HOLD_US = 100000 };
/* No yaw update for this long: the native adapter has no consumer (loading, title, scripted sequences such as
 * the Prologue Turning Point, Sessions B1/B2). Same bound as Ps4NativeMouse::kMaxGapSeconds, after which
 * pending native motion is stale anyway. */
enum { CAMERA_IDLE_US = 250000 };
/* Measurement mode (developer only): ORDER1886_NATIVE_MOUSE=trace installs the same verified
 * stubs but never takes mouse motion (the legacy stick path stays in charge), so legacy and native
 * runs can be compared on the guest's own camera state. ORDER1886_NATIVE_MOUSE_TRACE=<file> writes
 * one 32-byte record per controller update (bounded). */
static int trace_only;
static FILE *trace_file;
static uint64_t trace_records;
enum { TRACE_MAX_RECORDS = 500000 };
/* Guest convention (CUSA00785 01.02, E-M1): a positive yaw step turns the view LEFT; the legacy
 * path maps mouse right (+dx) to a negative step. The core reports +yaw for mouse right, so the
 * adapter flips it. Pitch: +step looks down, same sign as +dy (legacy and native agree). */
#define CAMERA_GUEST_YAW_SIGN (-1.0f)

typedef struct { double t; float step_in, added, yaw, pitch; uint32_t flags, pad; } TraceRecord;
static uint64_t pending_ctl;
static float pending_pitch;
static int pending_valid;
static float ads_sensitivity;

/* NM-4.4 transition ownership. Aim entry and release are a look/aim blend (state floats 0 and
 * 1 move between the two endpoints, float 2 stays 0): 18 frames in, 30 out at 60 fps (owner
 * session 20261212T144330Z-native). Neither endpoint gate admits those frames, so NM-4.3
 * discarded the mouse for 300 ms on entry and 500 ms on release, while the game itself keeps
 * the right stick live through the blend and lerps its sensitivity by the weights (nm44legacy60:
 * 50/50 frame 0.02829 measured, 0.02825 predicted). A blend frame is admitted only when both
 * endpoints are proven: the look endpoint always is (guest_accepts_look admits any settled look),
 * the aim endpoint either by an admitted settled aim of this same chain (release, re-entry), by
 * cover-aim flags (NM-4.2 rule), or by an open-weapon blend profile (NM-5AB-R4) or two
 * consecutive endpoint estimates from state+0xa0 (NM-4.4). The chain breaks on any frame
 * no rule admits, a third blend weight, a parked blend, a new controller or restricted flags,
 * so Examine, unarmed zoom and scripted cameras stay closed. */
typedef struct {
    uint64_t ctl;
    int chain;          /* previous yaw call of ctl was admitted, or a pending entry candidate */
    int aim_verified;   /* aim endpoint of the current blend proven to be weapon aim */
    int look_a0_valid, estimate_valid;
    float prev_look, look_a0, estimate;
    /* NM-6-R3-C (CP-116) BUG-04: focus/zoom blend ownership. focus_verified: the focus/zoom camera
     * settled on this controller (release-side endpoint proof, cleared by any settled look, weapon
     * aim or Blacksight update); focus_band_prev: the previous eligible blend frame estimated the
     * -0.20 endpoint (entry side needs two consecutive estimates, like the throw band). */
    int focus_verified, focus_band_prev;
} Transition;
static Transition transition;

static float absf(float v) { return v < 0 ? -v : v; }
static int weapon_aim_parameter(float a0) { return a0 > -0.072f && a0 < -0.068f; }
/* NM-6-R3 (CP-109): the settled focus/zoom camera's parameter; NM-6-R3-C (CP-116): the same band
 * gates the settled camera. R3CReview S1: like the throw entry (see throw_aim_estimate), the
 * endpoint estimate of an entry blend scatters, so its proof uses a wider band; a0 itself (the
 * release-side bound) is read directly and stays at the narrow edge. */
static int focus_endpoint(float e) { return e > -0.202f && e < -0.198f; }
static int focus_entry_estimate(float e) { return e > -0.21f && e < -0.19f; }
/* NM-5AB-R2: throw aim outside cover (grenade equipped, L2) settles at input 0x0c (no aim bit
 * 0x20, restricted bit 0x10 clear), blend (0,1,0) and camera parameter exactly -0.80 (owner session
 * 20261213T024358Z: 3 throws, 233 frames; r2g_amb/r2g_own). No other camera measured uses -0.80:
 * Blacksight -1.70..-0.97 (0x1c, and 0x0c a0 -0.97 on its way out), constrained -0.47, Examine and
 * unarmed zoom -0.2, weapon aim -0.07. Its entry parameter is not a linear lerp: the NM-4.4 endpoint
 * estimate scatters about +-0.005 around -0.80, hence the wider entry band. */
static int throw_aim_parameter(float a0) { return a0 > -0.802f && a0 < -0.798f; }
static int throw_aim_estimate(float e) { return e > -0.81f && e < -0.79f; }

/* Open weapon blending can move the look-side a0 after the last settled look, invalidating
 * that endpoint estimate for the whole entry. Verify the other measured weapon blend
 * parameters instead, only on an advancing 0x2c entry. The 0xdc/e0 pair is zero in this
 * weapon blend but nonzero in the recorded 0x2c unarmed zoom, which shares the other fields. */
static int weapon_aim_blend(uint64_t state, float look, float aim, float a0) {
    /* Reject unrelated a0 profiles even when the secondary parameters happen to agree. */
    const float offset = a0 + 0.07f * aim;
    if (!(offset >= -0.12f * look - 0.003f && offset <= 0.475f * look + 0.003f)) return 0;
    float pair[2], profile, scale;
    memcpy(pair, (const void *)(uintptr_t)(state + 0xdc), sizeof pair);
    if (pair[0] != 0.0f || pair[1] != 0.0f) return 0;
    memcpy(&profile, (const void *)(uintptr_t)(state + 0x70), sizeof profile);
    memcpy(&scale, (const void *)(uintptr_t)(state + 0x10c), sizeof scale);
    return absf(profile + 0.1f * aim) < 1e-5f && absf(scale - (0.7f * look + aim)) < 1e-5f;
}

static float read_ads_sensitivity(void) {
    const char *s = getenv("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY");
    if (s && *s) {
        char *end;
        const double scale = strtod(s, &end);
        if (!*end && scale >= 0.05 && scale <= 20.0) return (float)scale;
    }
    return 0.6f;
}

/* NM-5B: the live ADS multiplier F1 > Controls sets (libps4gpu holds it; launch override, then
 * runtime.ini, then 0.6). Read on every yaw call, so a change applies at the next camera update;
 * one value per call scales both halves of that update. An unusable answer keeps the startup one. */
static float live_ads(void) {
    const float v = ps4gpu_native_mouse_ads_scale();
    return v >= 0.05f && v <= 20.0f ? v : ads_sensitivity;
}

CameraStats camera_stats(void) { return stats; }
void camera_reset_for_tests(void) {
    memset(&stats, 0, sizeof stats);
    pending_ctl = 0; pending_valid = 0; pending_pitch = 0;
    atomic_store(&stick_until_us, 0);
    atomic_store(&last_update_us, 0);
    atomic_store(&stick_owned_note, 0);
    atomic_store(&look_until_us, 0);
    atomic_store(&look_sign, 0);
    memset(&transition, 0, sizeof transition);
    ads_sensitivity = read_ads_sensitivity();
}

static double now_seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

/* NM-4 normal-look endpoint. Partial blends must still drain and discard motion. */
static int guest_accepts_look(uint64_t state) {
    float weight;
    if (!state) return 0;
    memcpy(&weight, (const void *)(uintptr_t)state, sizeof weight);
    return weight >= 0.999f && weight <= 1.001f;
}

/* The input profile word input+0x314 without what the gates must not key on. Bits 0/1 report stick
 * activity. NM-5AB-R1: bit 0x100 is the Blacksight target marker. The player controller's setter
 * (vtable +0x260, 0xaea2d0) is called from the Blacksight update (0x55064e / 0x55067f / 0x551b2f), and
 * the game leaves it set after the ability ends: 0x12c weapon aim until the next Blacksight or a
 * respawn (owner session 20261212T231558Z, r1fs60h). The camera reads it only together with the
 * restricted bit 0x10 (ae3a96, ae47c9: (f & 0x110) == 0x10 / 0x110), and the controller FUN_00adfc70
 * never tests it. So it is dropped only while 0x10 is clear, and every restricted profile (0x11c)
 * stays exactly as strict as before. */
static uint32_t input_profile(uint64_t input) {
    uint32_t flags;
    memcpy(&flags, (const void *)(uintptr_t)(input + 0x314), sizeof flags);
    flags &= ~3u;
    if (!(flags & 0x10u)) flags &= ~0x100u;
    return flags;
}

/* Require a settled aim endpoint and a measured input profile. Neither L2 nor the blend
 * distinguishes Examine (E-A8/14). The verified controller reads the arguments at adfcef…adfd62
 * and ae137e. */
static int guest_accepts_ads(uint64_t state, uint64_t input) {
    if (!state || !input) return 0;
    float blend[3];
    memcpy(blend, (const void *)(uintptr_t)state, sizeof blend);
    if (blend[0] != 0.0f || blend[1] != 1.0f || blend[2] != 0.0f) return 0;
    const uint32_t flags = input_profile(input);
    /* Aim from cover: the controller's own aim bit 0x20 (it branches on it at ae1385 and
     * ae1e04), the restricted-input bit 0x10 clear, and a cover bit 0x80 or 0x40 (pistol 0xac
     * E-A10; carbine 0x6c and 0xac, owner-confirmed NM-4.2). Nothing else may be set, so armed
     * cover without aim (0x8c) and 0x400 stay closed. Protected: unchanged since NM-4.2. */
    if ((flags & ~0xc0u) == 0x2cu && (flags & 0xc0u) != 0) return 1;
    /* NM-4.3: bits 0x40/0x80 turned out to track cover, not the weapon: carbine aim in cover
     * gives 0x6c or 0xac depending on cover position, and aim outside cover is plain 0x2c
     * (nm43open2), the flags unarmed zoom also reports (E-A16/19). The active camera mode's
     * parameter at state+0xa0 separates them: -0.07 in every weapon aim measured (pistol and
     * carbine, in and out of cover), -0.2 for unarmed zoom and Examine, -0.47 constrained. */
    if (flags == 0x2cu) {
        float weapon_aim;
        memcpy(&weapon_aim, (const void *)(uintptr_t)(state + 0xa0), sizeof weapon_aim);
        return weapon_aim_parameter(weapon_aim);
    }
    if (flags == 0x0cu) { /* NM-5AB-R2: throw aim outside cover (see throw_aim_parameter) */
        float throw_aim;
        memcpy(&throw_aim, (const void *)(uintptr_t)(state + 0xa0), sizeof throw_aim);
        return throw_aim_parameter(throw_aim);
    }
    if (flags != 0x1cu) return 0;

    /* Constrained aim (E-A18/19) shares flags with Examine, even at the yaw
     * limit. Match its fixed settings pair, not the transient clamp state. */
    float profile[2];
    memcpy(profile, (const void *)(uintptr_t)(state + 0x94), sizeof profile);
    return profile[0] == -0.5f && profile[1] == -0.4f;
}

/* NM-5AB-R1: settled Blacksight aim. The ability takes the camera with the restricted bit 0x10 (input
 * 0x1c, with 0x100 once a target is marked: 0x11c) at blend (0,1,0), and its camera parameter
 * state+0xa0 lies far below every other mode measured: -1.70, -1.17 and -0.97 (owner session, r1bs2,
 * r1fs60h; the stick moves it between -1.17 and -0.97), against -0.47 constrained aim, -0.2 Examine and
 * unarmed zoom, -0.12..+0.475 look and -0.07 weapon aim. The guest turns the view there only from its
 * own stick input (the yaw integrator step stays 0), so native motion is never added: while this
 * holds, the mouse drives the stick exactly as in legacy mode (camera_mouse_to_stick). */
static int guest_blacksight(uint64_t state, uint64_t input) {
    if (!state || !input) return 0;
    float b[3], a0;
    uint32_t flags;
    memcpy(b, (const void *)(uintptr_t)state, sizeof b);
    memcpy(&a0, (const void *)(uintptr_t)(state + 0xa0), sizeof a0);
    memcpy(&flags, (const void *)(uintptr_t)(input + 0x314), sizeof flags);
    flags &= ~3u;
    if (b[0] != 0.0f || b[1] != 1.0f || b[2] != 0.0f) return 0;
    return (flags == 0x1cu || flags == 0x11cu) && a0 > -1.8f && a0 < -0.9f;
}

/* NM-6-R3 BUG-03 (CP-109/CP-110): the player-controlled focus/zoom camera (Chapter I EXAMINE and the
 * post-focus zoom; combat is not available there) settles at blend (0,1,0) with camera parameter -0.20 and
 * profile 0x0c (0x1c on the restricted rooftop), without the aim bit. The guest turns it only through its
 * own stick path (E-A7; Legacy owner session C2 7/7), so it is handed to the stick exactly like Blacksight.
 * Only the measured profiles: the -0.20 zoom with the aim bit (0x2c, E-A16/19) and every blend stay closed. */
static int guest_focus_zoom(uint64_t state, uint64_t input) {
    if (!state || !input) return 0;
    float w[3], a0;
    memcpy(w, (const void *)(uintptr_t)state, sizeof w);
    memcpy(&a0, (const void *)(uintptr_t)(state + 0xa0), sizeof a0);
    if (w[0] != 0.0f || w[1] != 1.0f || w[2] != 0.0f) return 0;
    const uint32_t flags = input_profile(input);
    return (flags == 0x0cu || flags == 0x1cu) && focus_endpoint(a0);
}

/* NM-5C (NM-5B R01/R02, session-20261220T030929Z): scripted muted-camera views — Tesla's scoped
 * rifle demo and the TS-28 monocular — keep calling the verified integrators with every
 * input-response weight at zero, camera parameter exactly 0 and an empty (0x00) or restricted
 * (0x10) input profile; the views are steered only through the game's own stick path (arrows moved
 * the monocular 1.37 rad inside the rejected window). Hand the mouse to the stick here exactly as
 * for Blacksight/focus. Everything unmeasured stays closed: any aim/cover/restricted-with-marker
 * bit, a non-zero parameter, or a partially blended weight. b[2] is deliberately not a key: the
 * trace cannot see it and the stick-steered conclusion does not depend on it.
 * shortcut: cinematic/QTE mute states were not profiled; if one shows this exact signature the
 * mouse behaves Legacy there (stick-fed, game-gated). Census in NM-5D owner checks decides
 * whether a narrower key is needed. */
static int guest_scripted_muted_camera(uint64_t state, uint64_t input) {
    if (!state || !input) return 0;
    float w[2], a0;
    memcpy(w, (const void *)(uintptr_t)state, sizeof w);
    memcpy(&a0, (const void *)(uintptr_t)(state + 0xa0), sizeof a0);
    if (absf(w[0]) >= 0.0025f || absf(w[1]) >= 0.0025f || a0 != 0.0f) return 0;
    const uint32_t flags = input_profile(input);
    return flags == 0x00u || flags == 0x10u;
}

/* The hand-off lasts until the last Blacksight or focus/zoom camera update plus 0.1 s, so it ends with
 * the guest camera even if camera updates stop. */
static int64_t now_us_camera(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}
int camera_mouse_to_stick(void) {
    return atomic_load_explicit(&stick_until_us, memory_order_acquire) > now_us_camera();
}
int camera_native_idle(void) {
    return now_us_camera() - atomic_load_explicit(&last_update_us, memory_order_acquire) > CAMERA_IDLE_US;
}
void camera_note_stick_owned(void) {
    atomic_store_explicit(&stick_owned_note, 1, memory_order_release);
}

/* NM-4.4: decide a blend frame (see Transition). Returns 1 to admit it with *w_look and *w_aim the
 * blend weights; 2 for an entry frame still waiting for usable endpoint evidence (chain kept,
 * nothing applied); 0 to close. *estimate_q gets the entry estimate x1000 for the trace. */
static int transition_accepts(uint64_t ctl, uint64_t state, uint64_t input, float *w_look, float *w_aim, int *estimate_q) {
    *estimate_q = 0;
    if (!state || !input || ctl != transition.ctl || !transition.chain) return 0;
    float b[3], a0;
    memcpy(b, (const void *)(uintptr_t)state, sizeof b);
    memcpy(&a0, (const void *)(uintptr_t)(state + 0xa0), sizeof a0);
    const uint32_t flags = input_profile(input);
    if (b[2] != 0.0f || !(b[0] > 0.0f && b[0] < 1.0f) || !(b[1] > 0.0f && b[1] < 1.0f)) return 0;
    if (absf(b[0] + b[1] - 1.0f) > 1e-3f) return 0;
    if (!(absf(b[0] - transition.prev_look) > 1e-6f)) return 0; /* parked partial blend: not a transition */
    *w_look = b[0]; *w_aim = b[1];
    if (transition.aim_verified) /* release or re-entry: no restricted, scripted or unknown bits */
        return (flags & ~0xe0u) == 0x0cu;
    /* Entry needs the settled aim gate's own profile. The aim bit can trail the blend by a frame
     * (nm44fix60: first frame 0x0c, then 0x6c), so plain look flags wait without applying. */
    if (flags == 0x0cu && transition.look_a0_valid && b[1] >= 0.02f) {
        /* NM-5AB-R2: throw aim entry keeps flags 0x0c throughout. Two consecutive endpoint
         * estimates in the throw band admit it; anything else waits as before. Only a throw-band
         * estimate is stored, so a weapon entry whose aim bit trails (0x0c first) is unchanged. */
        const float e = (a0 - b[0] * transition.look_a0) / b[1];
        if (throw_aim_estimate(e)) {
            const int consistent = transition.estimate_valid && throw_aim_estimate(transition.estimate);
            transition.estimate = e; transition.estimate_valid = 1;
            if (consistent) { transition.aim_verified = 1; return 1; }
        } else if (transition.estimate_valid && throw_aim_estimate(transition.estimate)) {
            transition.estimate_valid = 0; /* not consecutive: start over */
        }
        return 2;
    }
    if ((flags & ~0xc0u) != 0x2cu) return (flags & ~0xe0u) == 0x0cu && !(flags & 0x20u) ? 2 : 0;
    if (flags & 0xc0u) { transition.aim_verified = 1; return 1; } /* cover aim (NM-4.2 rule) */
    if (!transition.look_a0_valid) return 0;
    if (b[0] < transition.prev_look && weapon_aim_blend(state, b[0], b[1], a0)) {
        transition.aim_verified = 1;
        return 1;
    }
    /* At high refresh the aim flag can arrive before the 2% estimation floor. This is not
     * negative evidence: wait without applying, or the entire entry loses its look anchor. */
    if (b[1] < 0.02f) {
        transition.estimate_valid = 0;
        return 2;
    }
    const float e = (a0 - b[0] * transition.look_a0) / b[1];
    const float q = e * 1000.0f;
    *estimate_q = !(q == q) ? 0 : q > 127.0f ? 127 : q < -128.0f ? -128 : (int)(q < 0 ? q - 0.5f : q + 0.5f);
    const int consistent = transition.estimate_valid && weapon_aim_parameter(transition.estimate) &&
                           absf(e - transition.estimate) <= 0.001f;
    transition.estimate = e; transition.estimate_valid = 1;
    if (weapon_aim_parameter(e) && consistent) { transition.aim_verified = 1; return 1; }
    return 2;
}

/* Trace word `pad` (diagnostic only, NM-4.2): the guest's aim profile at this update, so a
 * physical session shows why motion was or was not applied: bits 0-15 input+0x314, bits 16-23
 * look blend and 24-31 aim blend (state floats 0 and 1, x200 rounded, clamped to 255). */
static uint32_t trace_profile(uint64_t state, uint64_t input) {
    if (!state || !input) return 0;
    float b[2];
    uint32_t f;
    memcpy(b, (const void *)(uintptr_t)state, sizeof b);
    memcpy(&f, (const void *)(uintptr_t)(input + 0x314), sizeof f);
    uint32_t q[2];
    for (int i = 0; i < 2; i++) {
        const float v = b[i] * 200.0f + 0.5f;
        q[i] = !(v > 0.0f) ? 0u : v >= 255.0f ? 255u : (uint32_t)v;
    }
    return (f & 0xffffu) | q[0] << 16 | q[1] << 24;
}

static void trace_update(uint64_t ctl, uint64_t state, uint64_t input, float step_in, float added, uint32_t flags) {
    if (!trace_file || trace_records >= TRACE_MAX_RECORDS || !ctl) return;
    /* NM-4.3: flags bits 16-31 carry the camera parameter state+0xa0 x10000 (signed; -700 =
     * weapon aim), so a physical session shows why an aim was or was not admitted. NM-4.4: bit 4
     * admitted blend frame, bit 5 entry frame awaiting its second estimate, bits 8-15 the entry
     * estimate of the aim endpoint parameter x1000 (signed; -70 = weapon aim). Bit 6: Blacksight hand-off,
     * bit 7: focus/zoom hand-off (NM-6-R3), bit 2: focus/zoom blend hand-off (NM-6-R3-C; in trace-only
     * runs bit 2 keeps its NM-4 meaning "motion would have been taken"). */
    if (state) {
        float a0;
        memcpy(&a0, (const void *)(uintptr_t)(state + 0xa0), sizeof a0);
        const float q = a0 * 10000.0f;
        const int32_t v = !(q == q) ? 0 : q > 32767.0f ? 32767 : q < -32768.0f ? -32768 : (int32_t)(q < 0 ? q - 0.5f : q + 0.5f);
        flags |= (uint32_t)(uint16_t)(int16_t)v << 16;
    }
    TraceRecord r = {now_seconds(), step_in, added, 0, 0, flags, trace_profile(state, input)};
    memcpy(&r.yaw, (const void *)(uintptr_t)(ctl + 0xd0), 4);   /* committed yaw (rendered view) */
    memcpy(&r.pitch, (const void *)(uintptr_t)(ctl + 0xcc), 4); /* committed pitch */
    fwrite(&r, sizeof r, 1, trace_file);
    if (++trace_records % 256 == 0) fflush(trace_file);
}

__attribute__((sysv_abi)) void camera_hook(uint64_t ctl, uint64_t state, uint64_t input, float *xmm0, uint32_t axis) {
    if (axis == CAMERA_AXIS_YAW) {
        stats.yaw_calls++;
        atomic_store_explicit(&last_update_us, now_us_camera(), memory_order_release);
        const int stick_owned = atomic_exchange_explicit(&stick_owned_note, 0, memory_order_acq_rel);
        float yaw = 0, pitch = 0, w_look = 1, w_aim = 0;
        int estimate_q = 0;
        const int look = guest_accepts_look(state);
        const int ads = !look && guest_accepts_ads(state, input);
        const int blend = look || ads ? 0 : transition_accepts(ctl, state, input, &w_look, &w_aim, &estimate_q);
        const int moving = blend == 1;
        const int allowed = look || ads || moving;
        const int blacksight = !allowed && guest_blacksight(state, input);
        const int focus = !allowed && !blacksight && guest_focus_zoom(state, input);
        const int muted = !allowed && !blacksight && !focus && guest_scripted_muted_camera(state, input);
        /* NM-6-R3-C (CP-116) BUG-04: the guest also turns the focus/zoom camera from its stick during the
         * camera's entry and release blends (Legacy C2 recovery; acceptance session 20261215T030759Z:
         * ~0.4-0.5 s estimator wait on press, ~0.7 s unowned after the settled hand-off expires). A partial
         * blend joins the hand-off while family evidence holds: measured zoom profiles (0x0c/0x1c after
         * input_profile, so aim, cover and unknown bits never match), weights b0+b1=1 with b2=0, this
         * controller, and either the settled focus of this chain (release side) or two consecutive -0.20
         * endpoint estimates against the settled look (entry side, the throw-band discipline). Weapon,
         * throw, constrained and Blacksight endpoints cannot produce either proof; nothing is applied
         * natively on these frames - the stick owns the mouse (CP-111 mutual exclusion unchanged). */
        if (ctl != transition.ctl) { transition.focus_verified = 0; transition.focus_band_prev = 0; }
        /* R3CReview S3: the release-side proof lives exactly as long as the hand-off it proved
         * (0.1 s): an interrupted focus episode cannot shortcut a much later blend into ownership.
         * Evaluated before this frame consults focus_verified. */
        const int handoff_live = atomic_load_explicit(&stick_until_us, memory_order_acquire) > now_us_camera();
        if ((look || ads || blacksight || (!focus && !handoff_live)) && transition.focus_verified) {
            transition.focus_verified = 0;
            transition.focus_band_prev = 0;
        }
        int focus_blend = 0;
        if (!allowed && !blacksight && !focus && state && input) {
            float b[3], a0;
            memcpy(b, (const void *)(uintptr_t)state, sizeof b);
            memcpy(&a0, (const void *)(uintptr_t)(state + 0xa0), sizeof a0);
            const uint32_t flags = input_profile(input);
            const int partial = b[2] == 0.0f && b[0] > 0.0f && b[0] < 1.0f && b[1] > 0.0f && b[1] < 1.0f &&
                                absf(b[0] + b[1] - 1.0f) <= 1e-3f;
            if (!partial || (flags != 0x0cu && flags != 0x1cu)) transition.focus_band_prev = 0;
            else if (transition.focus_verified) focus_blend = a0 >= -0.202f; /* release side: the settled
                * zoom is the proof; deeper parameters (throw -0.80, Blacksight -1.70..-0.97) are other
                * families and never join. */
            else if (transition.look_a0_valid && b[1] >= 0.02f) {
                const int band = focus_entry_estimate((a0 - b[0] * transition.look_a0) / b[1]);
                focus_blend = band && transition.focus_band_prev;
                transition.focus_band_prev = band;
            } else transition.focus_band_prev = 0;
        }
        if (look || ads || blacksight || focus) transition.focus_band_prev = 0; /* a settled update restarts the entry estimator */
        if (focus) transition.focus_verified = 1;
        if (blacksight) stats.blacksight_frames++;
        if (focus) stats.focus_frames++;
        if (focus_blend) stats.focus_blend_frames++;
        if (muted) stats.muted_frames++;
        atomic_store_explicit(&stick_until_us, blacksight || focus || focus_blend || muted ? now_us_camera() + 100000 : 0, memory_order_release);
        /* Settled aim scales by the ADS multiplier; a blend frame by the weight lerp the game
         * applies to its own stick step, so sensitivity moves continuously between endpoints. */
        const float ads_now = live_ads();
        const float scale = ads ? ads_now : moving ? w_look + w_aim * ads_now : 1.0f;
        uint32_t flags = (uint32_t)allowed << 1 | (uint32_t)focus_blend << 2 | (uint32_t)ads << 3 | (uint32_t)moving << 4 |
                         (uint32_t)(blend == 2) << 5 | (uint32_t)blacksight << 6 |
                         (uint32_t)focus << 7 | (uint32_t)(uint8_t)(int8_t)estimate_q << 8;
        /* Chain bookkeeping for the next yaw call of this controller. */
        if (state) memcpy(&transition.prev_look, (const void *)(uintptr_t)state, sizeof transition.prev_look);
        transition.ctl = ctl;
        transition.chain = allowed || blend == 2;
        if (look) {
            memcpy(&transition.look_a0, (const void *)(uintptr_t)(state + 0xa0), sizeof transition.look_a0);
            transition.look_a0_valid = 1; transition.aim_verified = 0;
        } else if (ads) {
            transition.aim_verified = 1;
        }
        if (!transition.chain) transition.aim_verified = 0;
        if (!blend) transition.estimate_valid = 0;
        const float step_in = *xmm0;
        if (trace_only) { /* record what native would add (bit 2), apply nothing; the focus-blend
                           * bit 2 is a production flag and is replaced here, keeping the NM-4 meaning */
            const int seen = ps4gpu_native_mouse_take(1, now_seconds(), &yaw, &pitch);
            yaw *= scale;
            trace_update(ctl, state, input, step_in, seen ? yaw * CAMERA_GUEST_YAW_SIGN : 0,
                         (flags & ~4u) | (uint32_t)seen << 2);
            return;
        }
        /* One take per controller update: the pitch half waits for this update's pitch call. A
         * pitch left over from an update whose pitch call never came is dropped, not replayed. Motion that
         * arrived while the stick owned the mouse is taken and dropped (CP-111 mutual exclusion). */
        if (pending_valid) stats.pitch_orphans++;
        pending_valid = 0;
        const double now = now_seconds();
        const int got = ps4gpu_native_mouse_take(allowed && !stick_owned, now, &yaw, &pitch);
        if (got) {
            yaw *= scale;
            pitch *= scale;
            yaw *= CAMERA_GUEST_YAW_SIGN;
            *xmm0 += yaw;
            pending_ctl = ctl; pending_pitch = pitch; pending_valid = 1;
            stats.applied++;
            if (moving) stats.transition_applied++;
            aim_assist_note_native(now, yaw, pitch); /* NM-5AB-R4A: native motion reached the camera */
            if (yaw != 0.0f) { /* guest yaw step < 0 is mouse right */
                atomic_store_explicit(&look_sign, yaw < 0.0f ? 1 : -1, memory_order_relaxed);
                atomic_store_explicit(&look_until_us, now_us_camera() + CAMERA_LOOK_HOLD_US, memory_order_release);
            }
        } else if (!allowed) {
            stats.discarded_gate++;
        }
        trace_update(ctl, state, input, step_in, got ? yaw : 0, flags | (uint32_t)got);
    } else if (axis == CAMERA_AXIS_PITCH) {
        stats.pitch_calls++;
        if (pending_valid && pending_ctl == ctl) *xmm0 += pending_pitch;
        pending_valid = 0;
    }
}

/* Action 0xd2 of the main gameplay map is what the LOOK tutorial condition holds (look7); the mouse never
 * reached it, the arrows/stick do (look5). Real input past the evaluator's 0.4 press threshold wins. */
__attribute__((sysv_abi)) void camera_look_action_hook(uint64_t action, uint64_t mapper, float *xmm0) {
    (void)action; /* the stub already matched its ID */
    uint64_t count;
    memcpy(&count, (const void *)(uintptr_t)(mapper + 0x78), sizeof count);
    if (count < CAMERA_LOOK_ACTION_MIN_ACTIONS || absf(*xmm0) >= 0.4f) return;
    if (now_us_camera() >= atomic_load_explicit(&look_until_us, memory_order_acquire)) return;
    *xmm0 = (float)atomic_load_explicit(&look_sign, memory_order_relaxed);
    stats.look_action_frames++;
}

/* ---- Runtime entry ---- */
/* Mouse mode at startup (NM-5B): ORDER1886_NATIVE_MOUSE when set (a launch option for this launch
 * only), otherwise native_mouse in runtime.ini (F1 > Controls), otherwise legacy (the default):
 *   1      experimental native camera motion, gated on the camera blend weight. The integrators
 *          only run while the game itself updates the gameplay camera: no call during the pause
 *          menu, title or loading (E-P1), so motion there is never applied and is discarded as
 *          stale on resume. ADS uses a separate multiplier on the mouse contribution alone.
 *   trace  stubs installed, nothing applied (measurement of the legacy path). */
/* NM-5B: without the variable, the choice saved by F1 > Controls (native_mouse=1 in runtime.ini,
 * ORDER1886_CONFIG; the last line wins, any other value is legacy). The variable, when set, decides
 * for this launch (1 or trace native, any other value legacy). Same rule as ps4_mouse_settings.h. */
static int saved_native_mouse(void) {
    const char *path = getenv("ORDER1886_CONFIG");
    FILE *f = fopen(path && *path ? path : "order1886.ini", "r");
    if (!f) return 0;
    char line[256];
    int native = 0;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "native_mouse=", 13)) continue;
        char *end;
        const long v = strtol(line + 13, &end, 10);
        while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') end++;
        if (end != line + 13 && !*end && (v == 0 || v == 1)) native = (int)v;
    }
    fclose(f);
    return native;
}

int runtime_camera_requested(void) {
    const char *v = getenv("ORDER1886_NATIVE_MOUSE");
    if (v && *v) return !strcmp(v, "1") || !strcmp(v, "trace");
    return saved_native_mouse();
}

int runtime_camera_setup(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size) {
    if (!runtime_camera_requested()) return 0;
    const char *ys = getenv("ORDER1886_NATIVE_MOUSE_YAW_SCALE"), *ps = getenv("ORDER1886_NATIVE_MOUSE_PITCH_SCALE");
    const CameraBuild *build = NULL;
    const CameraStatus st = stubs ? camera_install(image, size, stubs, stub_size, &build) : CAMERA_STUB_AREA_SMALL;
    if (st != CAMERA_OK) {
        printf("Native mouse: not installed (%s); the mouse keeps driving the right stick\n", camera_status_name(st));
        ps4gpu_native_mouse_unavailable(camera_status_name(st));
        fflush(stdout);
        return 0;
    }
    const char *mode = getenv("ORDER1886_NATIVE_MOUSE"), *trace = getenv("ORDER1886_NATIVE_MOUSE_TRACE");
    trace_only = mode && !strcmp(mode, "trace");
    ads_sensitivity = read_ads_sensitivity();
    if (trace && *trace) trace_file = fopen(trace, "wb");
    if (trace_only) {
        ps4gpu_native_mouse_configure(ys ? strtod(ys, NULL) : 1.0, ps ? strtod(ps, NULL) : 1.0);
        ps4gpu_native_mouse_set_observe(1);
        printf("Native mouse: trace-only adapter installed for %s (legacy mouse path active)\n", build->name);
        fflush(stdout);
        return 1;
    }
    ps4gpu_native_mouse_configure(ys ? strtod(ys, NULL) : 1.0, ps ? strtod(ps, NULL) : 1.0);
    ps4gpu_native_mouse_set_adapter(1);
    printf("Native mouse: EXPERIMENTAL camera adapter installed for %s (2 call sites + LOOK action 0xd2; ADS sensitivity %.4g; unverified: other aim profiles, QTEs, in-game cinematics)\n",
           build->name, live_ads());
    fflush(stdout);
    return 1;
}
