/* NM-4 native mouse camera adapter: production code under test (src/runtime_camera.c).
 *
 * The real executable is never needed: a synthetic image is laid out with the verified call
 * sites, and a test-only build table hashes that synthetic content, so verification, the
 * no-partial-install rule and the production stub are all exercised on real machine code.
 * Mutations: wrong signature accepted, a register corrupted by the stub, double consumption. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* setenv */
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static void *exec_alloc(size_t n) { return VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); }
static void exec_free(void *p, size_t n) { (void)n; VirtualFree(p, 0, MEM_RELEASE); }
#else
#include <sys/mman.h>
#include <time.h>
static void *exec_alloc(size_t n) { void *p = mmap(NULL, n, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? NULL : p; }
static void exec_free(void *p, size_t n) { munmap(p, n); }
#endif
#include "runtime_camera.h"

static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- GPU-library bridge stubs (the adapter's only dependency) ---- */
static float bridge_yaw, bridge_pitch;
static int bridge_pending, bridge_takes, bridge_last_allowed, adapter_set;
void ps4gpu_native_mouse_set_adapter(int live) { adapter_set = live; }
void ps4gpu_native_mouse_configure(double y, double p) { (void)y; (void)p; }
void ps4gpu_native_mouse_set_observe(int on) { (void)on; }
/* NM-5A/5B: the live ADS multiplier F1 sets (0 = none yet: the adapter keeps its startup value)
 * and the reason native was refused. */
static float bridge_ads;
static char unavailable_reason[128];
float ps4gpu_native_mouse_ads_scale(void) { return bridge_ads; }
void ps4gpu_native_mouse_unavailable(const char *reason) {
    snprintf(unavailable_reason, sizeof unavailable_reason, "%s", reason ? reason : "");
}
int ps4gpu_native_mouse_take(int allowed, double now, float *yaw, float *pitch) {
    (void)now;
    bridge_takes++;
    bridge_last_allowed = allowed;
    const int had = bridge_pending; /* consume once, whatever the gate says */
    bridge_pending = 0;
    if (!had || !allowed) { *yaw = 0; *pitch = 0; return 0; }
    *yaw = bridge_yaw; *pitch = bridge_pitch;
    return 1;
}

/* NM-5AB-R4A: native motion the adapter applied, reported to the Aim Assist owner. */
static int native_notes;
static float native_note_yaw, native_note_pitch;
void aim_assist_note_native(double now, float yaw, float pitch) {
    (void)now; native_notes++; native_note_yaw = yaw; native_note_pitch = pitch;
}
/* ---- Production stub: run it as the guest would ---- */
/* The "original integrator" the stub jumps to: records xmm0 and every argument register, and
 * returns xmm0 * 1 in xmm0 plus a sentinel in rax so the caller can see it ran exactly once. */
/* The "original integrator" the stub jumps to, in assembly so nothing touches xmm0 first: it
 * records xmm0 and the argument registers, counts its calls and returns a sentinel in rax. */
unsigned target_calls;
float target_xmm0;
uint64_t target_regs[6];
uint64_t fake_integrator_rsp;
void fake_integrator(void);
__asm__(
    ".text\n.globl fake_integrator\nfake_integrator:\n"
    "  incl target_calls(%rip)\n"
    "  movss %xmm0, target_xmm0(%rip)\n"
    "  mov %rdi, target_regs+0(%rip); mov %rsi, target_regs+8(%rip); mov %rdx, target_regs+16(%rip)\n"
    "  mov %rcx, target_regs+24(%rip); mov %r8, target_regs+32(%rip); mov %r9, target_regs+40(%rip)\n"
    "  mov %rsp, fake_integrator_rsp(%rip)\n"
    "  movabs $0x5151515151515151, %rax\n"
    "  ret\n");

/* Calls `stub` like guest code would: every argument GPR, callee-saved GPR and xmm1/6/15 hold
 * known values; afterwards checks what survived. Stack is 16-byte aligned at the call. */
typedef struct { uint64_t rbx, rbp, r12, r13, r14, r15, rsp_before, rsp_after; float xmm[16]; uint64_t rax; } RegOut;
__asm__(
    ".text\n.globl call_through_asm\n"
    "call_through_asm:\n" /* rdi=stub, rsi=out, rdx=input, r8=state, xmm0=step (SysV) */
    "  push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"
    "  push %rsi\n"                        /* entry rsp%16==8, 7 pushes -> 0: aligned for the call */
    "  movss %xmm0, %xmm1; movss %xmm0, %xmm6; movss %xmm0, %xmm15\n"
    "  mov %rdi, %rax\n"
    "  movabs $0x1111111111111111, %rbx\n"
    "  movabs $0x2222222222222222, %rbp\n"
    "  movabs $0x3333333333333333, %r12\n"
    "  movabs $0x4444444444444444, %r13\n"
    "  movabs $0x5555555555555555, %r14\n"
    "  movabs $0x6666666666666666, %r15\n"
    "  movabs $0xC0C0C0C0C0C0C0C0, %rdi\n"
    "  mov %r8, %rsi\n"
    "  movabs $0xA3A3A3A3A3A3A3A3, %rcx\n"
    "  movabs $0xA4A4A4A4A4A4A4A4, %r8\n"
    "  movabs $0xA5A5A5A5A5A5A5A5, %r9\n"
    "  mov %rsp, %r10\n"
    "  call *%rax\n"
    "  mov %rsp, %r11\n"
    "  pop %rsi\n"
    "  mov %rbx, 0(%rsi); mov %rbp, 8(%rsi); mov %r12, 16(%rsi); mov %r13, 24(%rsi); mov %r14, 32(%rsi); mov %r15, 40(%rsi)\n"
    "  mov %r10, 48(%rsi); mov %r11, 56(%rsi)\n"
    "  movss %xmm0, 64(%rsi); movss %xmm1, 68(%rsi); movss %xmm6, 88(%rsi); movss %xmm15, 124(%rsi)\n"
    "  mov %rax, 128(%rsi)\n"
    "  pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx\n"
    "  ret\n");
__attribute__((sysv_abi)) void call_through_asm(void *stub, RegOut *out, uint64_t a, uint64_t b, uint64_t state, float xmm0);
static uint64_t current_state, current_input;
static void call_through(void *stub, float xmm0_in, RegOut *out) {
    memset(out, 0, sizeof *out);
    call_through_asm(stub, out, current_input, 0, current_state, xmm0_in);
}

static unsigned char *exec_page(void) { return exec_alloc(1 << 16); }

static void set_ads(const char *v) {
#ifdef _WIN32
    _putenv_s("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY", v ? v : "");
#else
    if (v) setenv("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY", v, 1);
    else unsetenv("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY");
#endif
    camera_reset_for_tests();
}

static void test_stub_abi(void) {
    unsigned char *page = exec_page();
    CHECK(page, "mmap");
    if (!page) return;
    const size_t n = camera_emit_stub(page, CAMERA_STUB_BYTES, CAMERA_AXIS_YAW, (uintptr_t)camera_hook, (uintptr_t)fake_integrator);
    CHECK(n > 0 && n <= CAMERA_STUB_BYTES, "stub size %zu", n);
    CHECK(camera_emit_stub(page, n - 1, CAMERA_AXIS_YAW, (uintptr_t)camera_hook, (uintptr_t)fake_integrator) == 0, "capacity overflow must refuse");

    float blend[0xa4 / 4] = {1, 0, 0};
    uint32_t input[0x318 / 4] = {0};
    uint32_t *flags = &input[0x314 / 4];
    current_state = (uintptr_t)blend;
    current_input = (uintptr_t)input;
    set_ads("0.5");
    bridge_pending = 1; bridge_yaw = 0.25f; bridge_pitch = -0.125f; bridge_takes = 0; target_calls = 0; native_notes = 0;
    RegOut r;
    call_through(page, 1.5f, &r);
    CHECK(target_calls == 1, "original called exactly once, got %u", target_calls);
    CHECK(target_xmm0 == 1.25f, "xmm0 = step - yaw (guest +yaw turns left): %f", target_xmm0);
    CHECK(target_regs[0] == 0xC0C0C0C0C0C0C0C0ull && target_regs[1] == current_state && target_regs[2] == current_input &&
          target_regs[3] == 0xA3A3A3A3A3A3A3A3ull && target_regs[4] == 0xA4A4A4A4A4A4A4A4ull && target_regs[5] == 0xA5A5A5A5A5A5A5A5ull, "argument registers preserved");
    CHECK(r.rbx == 0x1111111111111111ull && r.rbp == 0x2222222222222222ull && r.r12 == 0x3333333333333333ull &&
          r.r13 == 0x4444444444444444ull && r.r14 == 0x5555555555555555ull && r.r15 == 0x6666666666666666ull, "callee-saved preserved");
    CHECK(r.rsp_before == r.rsp_after, "stack balanced");
    CHECK(fake_integrator_rsp == r.rsp_before - 8, "original sees the guest's own return address slot (tail jump)");
    CHECK(r.xmm[1] == 1.5f && r.xmm[6] == 1.5f && r.xmm[15] == 1.5f, "xmm1/6/15 preserved through stub (%f %f %f)", r.xmm[1], r.xmm[6], r.xmm[15]);
    CHECK(r.rax == 0x5151515151515151ull, "integrator's return value reaches the caller");
    CHECK(bridge_takes == 1, "one take per yaw call");
    CHECK(native_notes == 1 && native_note_yaw == -0.25f && native_note_pitch == -0.125f,
          "the applied motion (guest signs, scaled) is the Aim Assist native evidence");

    /* pitch half of the same update, same controller */
    const size_t m = camera_emit_stub(page + 2048, CAMERA_STUB_BYTES, CAMERA_AXIS_PITCH, (uintptr_t)camera_hook, (uintptr_t)fake_integrator);
    CHECK(m > 0, "pitch stub");
    target_calls = 0;
    call_through(page + 2048, 0.5f, &r);
    CHECK(target_calls == 1 && target_xmm0 == 0.375f, "pitch adds stashed -0.125: %f", target_xmm0);
    CHECK(bridge_takes == 1, "pitch call must not take again (no double consumption)");
    /* mutation: a second pitch call in the same update must not re-apply */
    call_through(page + 2048, 0.5f, &r);
    CHECK(target_xmm0 == 0.5f, "duplicate pitch call applies nothing: %f", target_xmm0);

    /* Examine: the exact same weights as weapon aim, but a scripted input snapshot. */
    blend[0] = 0; blend[1] = 1; *flags = 0x1c; bridge_pending = 1; target_calls = 0;
    blend[0x94 / 4] = -0.3f; blend[0x98 / 4] = -0.47f;
    native_notes = 0;
    call_through(page, 1.5f, &r);
    CHECK(target_calls == 1 && target_xmm0 == 1.5f && bridge_last_allowed == 0 && bridge_pending == 0, "gate closed: discarded, not queued");
    CHECK(native_notes == 0, "discarded motion is no native evidence");
    blend[0] = 1; blend[1] = 0; bridge_pending = 0;
    call_through(page, 1.5f, &r);
    CHECK(target_xmm0 == 1.5f, "nothing replayed after the gate reopens");

    /* Real guest arguments, nonzero stick steps, and a user scale on the mouse only. */
    blend[0] = 0; blend[1] = 1;
    static const uint32_t weapon_aim[] = {0xac, 0x6c, 0xec};
    for (unsigned w = 0; w < 3; ++w)
    for (unsigned stick = 0; stick <= 3; ++stick) {
        *flags = weapon_aim[w] | stick;
        bridge_takes = 0; target_calls = 0; bridge_pending = 1;
        call_through(page, 0.5f, &r);
        CHECK(target_xmm0 == 0.375f && target_regs[2] == current_input, "ADS yaw + pad %u", stick);
        call_through(page + 2048, -0.25f, &r);
        CHECK(target_xmm0 == -0.3125f && bridge_takes == 1 && target_calls == 2, "ADS pitch + pad %u", stick);
        call_through(page + 2048, -0.25f, &r);
        CHECK(target_xmm0 == -0.25f, "ADS pitch cannot replay");
    }
    /* NM-4.3 aim outside cover: plain 0x2c, admitted only with the weapon-aim camera parameter
     * (state+0xa0 = -0.07, nm43open2). Unarmed zoom (-0.2), constrained (-0.47) and an unset
     * value keep it closed, as do any other flags and an unsettled blend. */
    static const struct { float a0, look, aim, scope; uint32_t flags; int ok; } open_aim[] = {
        {-0.07f, 0, 1, 0, 0x2c, 1}, {-0.0704f, 0, 1, 0, 0x2c, 1}, {-0.0697f, 0, 1, 0, 0x2c, 1},
        {-0.2f, 0, 1, 0, 0x2c, 0}, {-0.47f, 0, 1, 0, 0x2c, 0}, {0.0f, 0, 1, 0, 0x2c, 0}, {-0.08f, 0, 1, 0, 0x2c, 0},
        {-0.07f, 0, 1, 0, 0x0c, 0}, {-0.07f, 0, 1, 0, 0x3c, 0}, {-0.07f, 0, 1, 0, 0x42c, 0}, {-0.07f, 0, 1, 0, 0x22c, 0},
        {-0.07f, 0, 1, 0, 0x1c, 0}, {-0.07f, 0.01f, 0.99f, 0, 0x2c, 0}, {-0.07f, 0, 0, 1, 0x2c, 0}, {-0.07f, 0, 1, 1, 0x2c, 0},
    };
    for (size_t j = 0; j < sizeof open_aim / sizeof *open_aim; ++j)
    for (unsigned stick = 0; stick <= 3; ++stick) {
        blend[0] = open_aim[j].look; blend[1] = open_aim[j].aim; blend[2] = open_aim[j].scope;
        blend[0xa0 / 4] = open_aim[j].a0; *flags = open_aim[j].flags | stick;
        bridge_takes = 0; bridge_pending = 1;
        call_through(page, 0.5f, &r);
        CHECK(target_xmm0 == (open_aim[j].ok ? 0.375f : 0.5f) && !bridge_pending, "open aim yaw case %zu stick %u", j, stick);
        call_through(page + 2048, -0.25f, &r);
        CHECK(target_xmm0 == (open_aim[j].ok ? -0.3125f : -0.25f) && bridge_takes == 1, "open aim pitch case %zu stick %u", j, stick);
    }
    /* Cover aim stays admitted by its flags alone, whatever the parameter (protected NM-4.2 path). */
    blend[0] = 0; blend[1] = 1; blend[2] = 0; blend[0xa0 / 4] = -0.2f; *flags = 0x6c; bridge_pending = 1;
    call_through(page, 0.5f, &r);
    CHECK(target_xmm0 == 0.375f, "cover aim independent of state+0xa0");
    call_through(page + 2048, -0.25f, &r);
    blend[0xa0 / 4] = 0;
    /* Left Behind: flags overlap Examine. Only the complete measured pair qualifies. */
    for (unsigned mask = 0; mask < 4; ++mask) {
        blend[0x94 / 4] = mask & 1 ? -0.5f : -0.3f;
        blend[0x98 / 4] = mask & 2 ? -0.4f : -0.47f;
        for (unsigned stick = 0; stick <= 3; ++stick) {
            *flags = 0x1c | stick;
            bridge_takes = 0; bridge_pending = 1;
            call_through(page, 0.5f, &r);
            CHECK(target_xmm0 == (mask == 3 ? 0.375f : 0.5f), "constrained yaw profile %u stick %u", mask, stick);
            call_through(page + 2048, -0.25f, &r);
            CHECK(target_xmm0 == (mask == 3 ? -0.3125f : -0.25f) && bridge_takes == 1 && !bridge_pending,
                  "constrained pitch profile %u stick %u", mask, stick);
        }
    }
    static const struct { float look, aim, scope; uint32_t flags; } blocked[] = {
        {0, 1, 0, 0x0c}, {0, 1, 0, 0x2f}, {0, 1, 0, 0x8c}, {0, 1, 0, 0xbc},
        {0.01f, 0.99f, 0, 0x1c}, {0, 0, 1, 0x1f},
        {0, 1, 0, 0x4ac}, {0.01f, 0.99f, 0, 0xac}, {0, 0, 1, 0xac}, {0, 1, 1, 0xac},
        {0, 1, 0, 0x2c}, {0, 1, 0, 0x4c}, {0, 1, 0, 0x7c}, {0, 1, 0, 0x46c}, {0.01f, 0.99f, 0, 0x6c}, {0, 1, 1, 0x6c},
    };
    for (size_t j = 0; j < sizeof blocked / sizeof *blocked; ++j) {
        blend[0] = blocked[j].look; blend[1] = blocked[j].aim; blend[2] = blocked[j].scope;
        *flags = blocked[j].flags; bridge_pending = 1;
        call_through(page, 0.75f, &r);
        CHECK(target_xmm0 == 0.75f && !bridge_pending && !bridge_last_allowed, "non-ADS case %zu", j);
        call_through(page + 2048, -0.25f, &r);
        CHECK(target_xmm0 == -0.25f, "blocked pitch %zu", j);
    }
    blend[2] = 0;
    call_through(page, 0.75f, &r);
    CHECK(target_xmm0 == 0.75f && bridge_last_allowed, "no delayed ADS motion");
    static const char *invalid[] = {"nan", "inf", "0", "2oops", "21", NULL};
    for (size_t j = 0; j < sizeof invalid / sizeof *invalid; ++j) {
        set_ads(invalid[j]); bridge_pending = 1;
        call_through(page, 0.0f, &r);
        CHECK(target_xmm0 == -0.15f, "default ADS scale case %zu", j);
    }
    exec_free(page, 1 << 16);
}


/* ---- NM-4.4: aim entry and release blends (owner session 20261212T144330Z-native) ---- */
static float tb[0x110 / 4];
static uint32_t tin[0x318 / 4];
static int tframes_applied;
/* One controller update: yaw call then pitch call. Returns the yaw added (guest sign removed). */
static float tframe(uint64_t ctl, float look, float aim, float a0, uint32_t flags, int motion, float *pitch_out) {
    tb[0] = look; tb[1] = aim; tb[2] = 0; tb[0xa0 / 4] = a0;
    tin[0x314 / 4] = flags;
    bridge_pending = motion; bridge_yaw = 0.01f; bridge_pitch = 0.004f;
    const int takes = bridge_takes;
    float x = 0, p = 0;
    camera_hook(ctl, (uintptr_t)tb, (uintptr_t)tin, &x, CAMERA_AXIS_YAW);
    camera_hook(ctl, (uintptr_t)tb, (uintptr_t)tin, &p, CAMERA_AXIS_PITCH);
    CHECK(bridge_takes == takes + 1 && !bridge_pending, "one take per update, consumed once");
    if (x != 0) tframes_applied++;
    if (pitch_out) *pitch_out = p;
    return -x;
}
#define LOOK_A0 0.475f
#define AIM_A0 -0.07f
/* The measured 60 fps curves: entry 18 frames, release 30 frames (look weight x200). */
static const int entry_lb[] = {195, 184, 171, 157, 143, 129, 115, 101, 88, 74, 60, 46, 32, 21, 12, 6, 2};
static const int release_lb[] = {3, 6, 13, 21, 29, 38, 46, 54, 63, 71, 79, 87, 96, 104, 113, 121, 129, 138, 146,
                                 154, 162, 170, 177, 183, 188, 192, 195, 198, 199};
static float blend_a0(float w0, float pl, float pa) { return w0 * pl + (1 - w0) * pa; }

static void test_transitions(void) {
    set_ads("0.5");
    float p = 0, prev_scale = 1;
    /* Release from uncovered weapon aim, continuous motion: every blend frame applies at the
     * lerped scale, continuous with both endpoints; flags 0x2c (owner) or 0x0c (legacy cover). */
    static const uint32_t release_flags[] = {0x2c, 0x0c, 0x6c, 0xac, 0x8c}, settled_flags[] = {0x2c, 0x2c, 0x6c, 0xac, 0xac};
    for (size_t f = 0; f < 5; ++f) {
        camera_reset_for_tests();
        float y = tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
        CHECK(y == 0.01f, "settled look applies 1x");
        y = tframe(7, 0, 1, AIM_A0, settled_flags[f], 1, &p);
        CHECK(y == 0.005f && p == 0.002f, "settled aim applies 0.5x (%f)", y);
        prev_scale = 0.5f;
        for (size_t k = 0; k < sizeof release_lb / sizeof *release_lb; ++k) {
            const float w0 = release_lb[k] / 200.0f;
            y = tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), release_flags[f] | (k & 3), 1, &p);
            const float want = 0.01f * (w0 + (1 - w0) * 0.5f);
            CHECK(y > want - 1e-7f && y < want + 1e-7f && p > 0.4f * want - 1e-7f && p < 0.4f * want + 1e-7f,
                  "release flags %#x frame %zu applies lerp %f got %f", release_flags[f], k, want, y);
            CHECK(y / 0.01f - prev_scale < 0.06f && y / 0.01f >= prev_scale - 1e-6f, "release scale continuous, no spike");
            prev_scale = y / 0.01f;
        }
        y = tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
        CHECK(y == 0.01f, "look resumes at 1x after release");
    }
    CHECK(camera_stats().transition_applied == 29, "transition counter (%llu)", (unsigned long long)camera_stats().transition_applied);

    /* Entry from look into uncovered weapon aim: the first blend frame waits for a second
     * consistent estimate of the aim endpoint, every later frame applies the lerp. */
    camera_reset_for_tests();
    tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
    tframes_applied = 0;
    for (size_t k = 0; k < sizeof entry_lb / sizeof *entry_lb; ++k) {
        const float w0 = entry_lb[k] / 200.0f;
        const float y = tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 1, &p);
        if (k == 0) CHECK(y == 0, "first entry frame discarded (estimate unconfirmed)");
        else CHECK(y > 0.01f * (w0 + (1 - w0) * 0.5f) - 1e-7f && y < 0.01f * (w0 + (1 - w0) * 0.5f) + 1e-7f, "entry frame %zu lerp", k);
    }
    CHECK(tframes_applied == 16, "entry: 16 of 17 blend frames applied (%d)", tframes_applied);
    CHECK(tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p) == 0.005f, "aim settles admitted");

    /* The owner trace starts open weapon ADS at ~1% aim weight at high refresh, before a
     * usable estimate. Keep the chain, but don't apply until two usable estimates agree. */
    for (uint32_t marker = 0; marker <= 0x100; marker += 0x100) {
        camera_reset_for_tests();
        tframe(7, 1, 0, LOOK_A0, 0x0c | marker, 1, &p);
        static const float weights[] = {0.0125f, 0.025f, 0.045f, 0.08f};
        for (size_t k = 0; k < sizeof weights / sizeof *weights; ++k) {
            const float w1 = weights[k], w0 = 1 - w1;
            const float y = tframe(7, w0, w1, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c | marker, 1, &p);
            const float want = k < 2 ? 0 : w0 + w1 * 0.5f;
            CHECK(y > 0.01f * want - 1e-7f && y < 0.01f * want + 1e-7f &&
                  p > 0.004f * want - 1e-7f && p < 0.004f * want + 1e-7f,
                  "high-refresh entry %#x frame %zu applies %f of both axes (got %f, %f)", marker, k, want, y, p);
        }
    }

    /* Entry into cover aim: the cover bit proves the weapon from the first frame. */
    static const uint32_t cover[] = {0x6c, 0xac};
    for (size_t c = 0; c < 2; ++c) {
        camera_reset_for_tests();
        tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
        tframes_applied = 0;
        for (size_t k = 0; k < sizeof entry_lb / sizeof *entry_lb; ++k) {
            const float w0 = entry_lb[k] / 200.0f;
            tframe(7, w0, 1 - w0, blend_a0(w0, 0.2f, -0.2f), cover[c], 1, &p);
        }
        CHECK(tframes_applied == 17, "cover entry %#x applies every frame (%d)", cover[c], tframes_applied);
    }

    /* The aim bit may trail the blend by one frame (nm44fix60): the first frame waits, the rest apply. */
    for (size_t c = 0; c < 2; ++c) {
        camera_reset_for_tests();
        tframe(7, 1, 0, -0.12f, 0x0c, 1, &p);
        tframes_applied = 0;
        for (size_t k = 0; k < sizeof entry_lb / sizeof *entry_lb; ++k) {
            const float w0 = entry_lb[k] / 200.0f;
            tframe(7, w0, 1 - w0, blend_a0(w0, -0.12f, AIM_A0), k == 0 ? 0x0c : c ? 0x2c : 0x6c, 1, &p);
        }
        CHECK(tframes_applied == (c ? 15 : 16), "late aim flag %zu: applied %d", c, tframes_applied);
    }

    /* Unarmed zoom (-0.2), constrained (-0.47) and Examine stay closed through the whole blend,
     * whatever the look parameter; so do unknown aim flags. */
    static const struct { float aim_a0; uint32_t flags; } closed[] = {
        {-0.2f, 0x2c}, {-0.47f, 0x2c}, {0.0f, 0x2c}, {-0.08f, 0x2c}, {-0.2f, 0x1c}, {-0.07f, 0x1c}, {-0.07f, 0x0c},
        {-0.07f, 0x3c}, {-0.07f, 0x42c}, {-0.07f, 0x22c},
    };
    static const float looks[] = {LOOK_A0, 0.0f, -0.12f, 0.3f};
    for (size_t c = 0; c < sizeof closed / sizeof *closed; ++c)
    for (size_t l = 0; l < 4; ++l) {
        camera_reset_for_tests();
        tframe(7, 1, 0, looks[l], 0x0c, 1, &p);
        tframes_applied = 0;
        tframe(7, 0.9875f, 0.0125f, blend_a0(0.9875f, looks[l], closed[c].aim_a0), closed[c].flags, 1, &p);
        for (size_t k = 0; k < sizeof entry_lb / sizeof *entry_lb; ++k) {
            const float w0 = entry_lb[k] / 200.0f;
            tframe(7, w0, 1 - w0, blend_a0(w0, looks[l], closed[c].aim_a0), closed[c].flags, 1, &p);
        }
        tframe(7, 0, 1, closed[c].aim_a0, closed[c].flags, 1, &p);
        CHECK(tframes_applied == 0, "closed entry case %zu look %zu applied %d", c, l, tframes_applied);
    }

    /* A look parameter that drifts during the entry (nm44legacy60) puts the estimate through the
     * weapon band for one frame only: no two consistent frames, so it stays closed. */
    camera_reset_for_tests();
    tframe(7, 1, 0, 0.2f, 0x0c, 1, &p);
    tframes_applied = 0;
    for (size_t k = 0; k < sizeof entry_lb / sizeof *entry_lb; ++k) {
        const float w0 = entry_lb[k] / 200.0f, w1 = 1 - w0;
        const float drift = k == 6 ? (-0.07f * w1 - (-0.2f) * w1) / w0 : 0.05f * (float)k; /* frame 6 lands on -0.07 */
        tframe(7, w0, w1, w0 * (0.2f + drift) + w1 * -0.2f, 0x2c, 1, &p);
    }
    CHECK(tframes_applied == 0, "drifting unarmed entry stays closed (%d)", tframes_applied);

    /* Rapid re-entry during the release, and release before the entry completes. */
    camera_reset_for_tests();
    tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p);
    tframes_applied = 0;
    static const int rapid[] = {3, 6, 13, 21, 29, 38, 46, 30, 18, 9, 3, 0};
    for (size_t k = 0; k < sizeof rapid / sizeof *rapid; ++k) {
        const float w0 = rapid[k] / 200.0f;
        tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), k < 7 ? 0x0c : 0x2c, 1, &p);
    }
    CHECK(tframes_applied == 12, "release then re-entry: every frame applied (%d)", tframes_applied);
    camera_reset_for_tests();
    tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
    tframes_applied = 0;
    static const int abort_entry[] = {195, 184, 171, 157, 165, 175, 186, 195, 200};
    for (size_t k = 0; k < sizeof abort_entry / sizeof *abort_entry; ++k) {
        const float w0 = abort_entry[k] / 200.0f;
        tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), k < 4 ? 0x2c : 0x0c, 1, &p);
    }
    CHECK(tframes_applied == 8, "entry aborted by release: all but the first frame applied (%d)", tframes_applied);

    /* Zero motion across a release: nothing applied, nothing queued, chain intact. */
    camera_reset_for_tests();
    tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p);
    tframes_applied = 0;
    for (size_t k = 0; k < 10; ++k) {
        const float w0 = release_lb[k] / 200.0f;
        CHECK(tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 0, &p) == 0 && p == 0, "zero motion applies nothing");
    }
    { const float w0 = release_lb[10] / 200.0f;
      CHECK(tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 1, &p) > 0, "motion resumes mid-release with no burst"); }
    CHECK(tframes_applied == 1, "only the frame with motion applied");

    /* Chain breakers: a parked partial blend, a third weight, restricted flags, another
     * controller. Each closes the frame and every later blend frame until a settled endpoint. */
    for (int breaker = 0; breaker < 4; ++breaker) {
        camera_reset_for_tests();
        tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p);
        float w0 = release_lb[0] / 200.0f;
        tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 1, &p);
        tframes_applied = 0;
        uint64_t ctl = 7;
        if (breaker == 0) tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 1, &p);
        if (breaker == 1) { w0 = release_lb[1] / 200.0f; tb[0] = w0; tb[1] = 1 - w0; tb[2] = 0.1f; float x = 0; bridge_pending = 1;
                            camera_hook(7, (uintptr_t)tb, (uintptr_t)tin, &x, CAMERA_AXIS_YAW);
                            CHECK(x == 0, "third weight closes"); tb[2] = 0; }
        if (breaker == 2) { w0 = release_lb[1] / 200.0f; tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x1c, 1, &p); }
        if (breaker == 3) ctl = 8;
        for (size_t k = 2; k < 12; ++k) {
            w0 = release_lb[k] / 200.0f;
            tframe(ctl, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 1, &p);
        }
        CHECK(tframes_applied == 0, "breaker %d closes the rest of the blend (%d)", breaker, tframes_applied);
        CHECK(tframe(ctl, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0.01f, "breaker %d: settled look reopens", breaker);
    }

    /* Entry with no settled look seen on this controller (new controller, checkpoint reload). */
    camera_reset_for_tests();
    tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
    tframes_applied = 0;
    for (size_t k = 0; k < sizeof entry_lb / sizeof *entry_lb; ++k) {
        const float w0 = entry_lb[k] / 200.0f;
        tframe(9, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 1, &p);
    }
    CHECK(tframes_applied == 0, "entry on a controller with no settled look stays closed");

    /* Disarmed accumulator mid-release (focus loss): nothing applied, nothing replayed after. */
    camera_reset_for_tests();
    tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p);
    for (size_t k = 0; k < 6; ++k) {
        const float w0 = release_lb[k] / 200.0f;
        CHECK(tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 0, &p) == 0, "disarmed: nothing");
    }
    { const float w0 = release_lb[6] / 200.0f;
      const float y = tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x2c, 1, &p);
      CHECK(y > 0 && y < 0.01f, "regain: one frame's motion at the lerp, no accumulated burst (%f)", y); }
    set_ads(NULL);
}

/* ---- Verification and install on a synthetic image ---- */
enum { IMG = 0x10000, YAW_SITE = 0x2000, YAW_TGT = 0x1000, PITCH_SITE = 0x3000, PITCH_TGT = 0x1800 };
static void put_call(unsigned char *img, uint64_t site, uint64_t target) {
    img[site] = 0xe8;
    const int32_t rel = (int32_t)((int64_t)target - (int64_t)(site + 5));
    memcpy(img + site + 1, &rel, 4);
}

/* NM-5AB-R1 Blacksight. After the ability the game leaves the target-marker bit 0x100 set (0x10c look,
 * 0x12c weapon aim, owner session 20261212T231558Z): aim, cover aim and both transitions must behave
 * exactly as without it. Restricted profiles keep 0x100 (0x11c is never admitted). While the guest
 * holds its Blacksight aim camera (0x1c / 0x11c, a0 -1.70..-0.97, blend 0,1,0) nothing is applied,
 * motion is consumed once, and the mouse is handed to the stick until 0.1 s after it ends. */
static void test_blacksight(void) {
    set_ads("0.5");
    float p = 0;
    camera_reset_for_tests();
    tb[0x94 / 4] = 0; tb[0x98 / 4] = 0;
    CHECK(!camera_mouse_to_stick(), "no hand-off at start");
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x10c, 1, &p) == 0.01f, "look with stale marker applies 1x");
    CHECK(tframe(7, 0, 1, AIM_A0, 0x12c, 1, &p) == 0.005f && p == 0.002f, "open weapon aim with stale marker applies ADS");
    CHECK(tframe(7, 0, 1, -0.2f, 0x12c, 1, &p) == 0, "unarmed zoom with marker stays closed");
    for (uint32_t cover = 0x40; cover <= 0xc0; cover += 0x40)
        CHECK(tframe(7, 0, 1, -0.2f, 0x12c | cover, 1, &p) == 0.005f, "cover aim %#x with marker", 0x12c | cover);
    static const uint32_t closed[] = {0x11c, 0x13c, 0x112c, 0x10c | 0x400, 0x31c, 0x12c | 0x200};
    for (size_t j = 0; j < sizeof closed / sizeof *closed; ++j)
        CHECK(tframe(7, 0, 1, AIM_A0, closed[j], 1, &p) == 0 && !camera_mouse_to_stick(), "%#x stays closed", closed[j]);
    tb[0x94 / 4] = -0.5f; tb[0x98 / 4] = -0.4f;
    CHECK(tframe(7, 0, 1, -0.47f, 0x1c, 1, &p) == 0.005f, "constrained aim unchanged");
    CHECK(tframe(7, 0, 1, -0.47f, 0x11c, 1, &p) == 0, "constrained profile with marker stays closed");
    tb[0x94 / 4] = 0; tb[0x98 / 4] = 0;
    /* Release then re-entry with the marker: the NM-4.4 chain admits both, lerped as without it. */
    camera_reset_for_tests();
    tframe(7, 1, 0, LOOK_A0, 0x10c, 1, &p);
    for (size_t k = 0; k < sizeof entry_lb / sizeof *entry_lb; ++k) {
        const float w0 = entry_lb[k] / 200.0f;
        tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), 0x12c, 1, &p);
    }
    CHECK(tframe(7, 0, 1, AIM_A0, 0x12c, 1, &p) == 0.005f, "aim settles after a marked entry");
    int released = 0;
    for (size_t k = 0; k < sizeof release_lb / sizeof *release_lb; ++k) {
        const float w0 = release_lb[k] / 200.0f;
        const float y = tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, AIM_A0), k < 4 ? 0x12c : 0x10c, 1, &p);
        const float want = 0.01f * (w0 + (1 - w0) * 0.5f);
        released += y > want - 1e-7f && y < want + 1e-7f;
    }
    CHECK(released == (int)(sizeof release_lb / sizeof *release_lb), "marked release lerps every frame (%d)", released);
    CHECK(camera_stats().transition_applied > 0, "transition frames counted");
    /* The ability itself: nothing applied, consumed once, mouse handed to the stick. */
    camera_reset_for_tests();
    /* NM-6-R3 (CP-110): the settled focus/zoom camera (-0.20, 0x1c) is handed off too, but is not Blacksight. */
    static const struct { float look, aim, a0; uint32_t flags; int stick, blacksight; } bs[] = {
        {0, 1, -1.70f, 0x1c, 1, 1}, {0, 1, -1.17f, 0x11c, 1, 1}, {0, 1, -0.97f, 0x1f, 1, 1}, {0, 1, -1.17f, 0x11e, 1, 1},
        {0, 1, -0.2f, 0x1c, 1, 0}, {0, 1, -0.85f, 0x1c, 0, 0}, {0, 1, -1.85f, 0x1c, 0, 0}, {0.01f, 0.99f, -1.70f, 0x1c, 0, 0},
        {0, 1, -1.70f, 0x2c, 0, 0}, {0, 1, -1.70f, 0x3c, 0, 0}, {0, 1, -1.70f, 0x9c, 0, 0},
    };
    for (size_t j = 0; j < sizeof bs / sizeof *bs; ++j) {
        const uint64_t before = camera_stats().blacksight_frames;
        const uint64_t before_focus = camera_stats().focus_frames;
        const float y = tframe(7, bs[j].look, bs[j].aim, bs[j].a0, bs[j].flags, 1, &p);
        CHECK(y == 0 && p == 0, "Blacksight case %zu applies nothing", j);
        CHECK(camera_mouse_to_stick() == bs[j].stick && camera_stats().blacksight_frames == before + (uint64_t)bs[j].blacksight,
              "Blacksight case %zu hand-off %d", j, bs[j].stick);
        CHECK(camera_stats().focus_frames == before_focus + (uint64_t)(bs[j].stick && !bs[j].blacksight),
              "Blacksight case %zu focus counter", j);
    }
    tframe(7, 0, 1, -1.70f, 0x1c, 1, &p);
    CHECK(camera_mouse_to_stick(), "hand-off while the ability holds");
#ifdef _WIN32
    Sleep(130);
#else
    nanosleep(&(struct timespec){0, 130000000}, NULL);
#endif
    CHECK(!camera_mouse_to_stick(), "hand-off expires 0.1 s after the last Blacksight update");
    tframe(7, 0, 1, -1.70f, 0x1c, 1, &p);
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x10c, 1, &p) == 0.01f && !camera_mouse_to_stick(), "look after the ability: hand-off off, motion applies");
    CHECK(tframe(7, 0, 1, AIM_A0, 0x12c, 1, &p) == 0.005f, "ADS right after the ability");
}

static int close_to(float a, float b) { return a > b - 1e-6f && a < b + 1e-6f; }

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    nanosleep(&(struct timespec){ms / 1000, (long)(ms % 1000) * 1000000L}, NULL);
#endif
}

/* NM-6-R3 BUG-03 (CP-109/CP-110): the player-controlled focus/zoom camera (EXAMINE and the post-focus
 * zoom in Chapter I) settles at blend (0,1,0), camera parameter -0.20, profile 0x0c (0x1c on the restricted
 * rooftop). The guest turns it only through its own stick path (E-A7; Legacy C2 7/7), so the adapter takes
 * and discards native motion there and hands the mouse to the stick, as for Blacksight. Weapon-flag zoom
 * (0x2c at -0.20) is unverified and stays closed; blends into and out of it are not handed off. */
static const int focus_entry_lb[] = {196, 190, 184, 174, 162, 150, 138, 128, 118, 109, 100, 91, 81, 73, 63, 54, 45, 38,
                                     32, 26, 19, 15, 11, 7, 4, 2, 1};      /* Session A 2719.86 s, look weight x200 */
static const int focus_exit_lb[] = {1, 3, 6, 12, 20, 29, 38, 47, 56, 65, 74, 83, 92, 101, 110, 118, 127, 136, 145, 154,
                                    163, 171, 178, 185, 192, 197, 199};    /* Session A 2721.71 s */
#define FOCUS_A0 -0.2f
#define FOCUS_LOOK_A0 0.0f /* Chapter I rooftop look parameter, Session A */
static void test_focus_zoom_handoff(void) {
    set_ads("0.5");
    float p = 0;
    tb[0x94 / 4] = 0; tb[0x98 / 4] = 0;
    /* The measured profiles: post-focus zoom 0x0c, EXAMINE 0x1c; stick-activity bits do not matter. */
    static const uint32_t focus[] = {0x0c, 0x1c, 0x0f, 0x1f};
    for (size_t j = 0; j < sizeof focus / sizeof *focus; ++j) {
        camera_reset_for_tests();
        CHECK(tframe(7, 0, 1, FOCUS_A0, focus[j], 1, &p) == 0 && p == 0, "focus %#x applies nothing on either axis", focus[j]);
        CHECK(camera_mouse_to_stick(), "focus %#x hands the mouse to the stick", focus[j]);
        CHECK(camera_stats().focus_frames == 1 && camera_stats().blacksight_frames == 0,
              "focus %#x counted as focus, not Blacksight", focus[j]);
    }
    /* Unverified or different cameras: no hand-off. */
    static const struct { float look, aim, a0; uint32_t flags; } closed[] = {
        {0, 1, -0.2f, 0x2c}, {0, 1, -0.2f, 0x8c}, {0, 1, -0.2f, 0x40c}, {0, 1, -0.2f, 0x3c}, {0, 1, -0.2f, 0x20c},
        {0.01f, 0.99f, -0.198f, 0x0c}, {0, 1, -0.21f, 0x0c}, {0, 1, -0.19f, 0x0c}, {0, 1, -0.2f, 0x10c | 0x10},
    };
    for (size_t j = 0; j < sizeof closed / sizeof *closed; ++j) {
        camera_reset_for_tests();
        CHECK(tframe(7, closed[j].look, closed[j].aim, closed[j].a0, closed[j].flags, 1, &p) == 0, "closed case %zu applies nothing", j);
        CHECK(!camera_mouse_to_stick(), "closed case %zu keeps the mouse off the stick", j);
    }
    camera_reset_for_tests();
    tb[0] = 0; tb[1] = 1; tb[2] = 0.01f; tb[0xa0 / 4] = FOCUS_A0; tin[0x314 / 4] = 0x0c; /* only the third weight differs */
    float x = 0; bridge_pending = 1;
    camera_hook(7, (uintptr_t)tb, (uintptr_t)tin, &x, CAMERA_AXIS_YAW);
    CHECK(x == 0 && !camera_mouse_to_stick(), "third blend weight: no hand-off");
    tb[2] = 0;
    /* Admitted cameras are unchanged and never hand off. */
    camera_reset_for_tests();
    CHECK(tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p) == 0.005f && p == 0.002f && !camera_mouse_to_stick(), "weapon ADS unchanged");
    CHECK(tframe(7, 0, 1, -0.80f, 0x0c, 1, &p) == 0.005f && !camera_mouse_to_stick(), "throw aim unchanged");
    tb[0x94 / 4] = -0.5f; tb[0x98 / 4] = -0.4f;
    CHECK(tframe(7, 0, 1, -0.47f, 0x1c, 1, &p) == 0.005f && !camera_mouse_to_stick(), "constrained aim unchanged");
    tb[0x94 / 4] = 0; tb[0x98 / 4] = 0;
    /* Entry from look (Session A curve). NM-6-R3-C (CP-116) BUG-04: the blend joins the hand-off after
     * two usable -0.20 endpoint estimates (frame 0 sits below the 0.02 usable floor of the measured
     * curve, frame 1 is the first usable estimate, so frame 2 owns); it is never applied natively. */
    camera_reset_for_tests();
    CHECK(tframe(7, 1, 0, FOCUS_LOOK_A0, 0x0c, 1, &p) == 0.01f, "rooftop look applies 1x");
    int applied = 0, ungarded = 0;
    for (size_t k = 0; k < sizeof focus_entry_lb / sizeof *focus_entry_lb; ++k) {
        const float w0 = focus_entry_lb[k] / 200.0f;
        applied += tframe(7, w0, 1 - w0, blend_a0(w0, FOCUS_LOOK_A0, FOCUS_A0), 0x0c, 1, &p) != 0 || p != 0;
        if (k >= 2) ungarded += !camera_mouse_to_stick();
    }
    CHECK(applied == 0, "focus entry blend: never applied natively (%d)", applied);
    CHECK(ungarded == 0, "focus entry blend: stick-owned from the second usable estimate (%d)", ungarded);
    CHECK(tframe(7, 0, 1, FOCUS_A0, 0x0c, 1, &p) == 0 && camera_mouse_to_stick(), "settled focus hands off");
    /* Exit (Session A curve): every return-blend frame stays stick-owned (the settled focus is the
     * proven endpoint), closing the measured ~0.7 s dead window; nothing applies natively. */
    applied = ungarded = 0;
    for (size_t k = 0; k < sizeof focus_exit_lb / sizeof *focus_exit_lb; ++k) {
        const float w0 = focus_exit_lb[k] / 200.0f;
        applied += tframe(7, w0, 1 - w0, blend_a0(w0, FOCUS_LOOK_A0, FOCUS_A0), 0x0c, 1, &p) != 0 || p != 0;
        ungarded += !camera_mouse_to_stick();
    }
    CHECK(applied == 0, "focus exit blend: never applied natively (%d)", applied);
    CHECK(ungarded == 0, "focus exit blend: stick-owned on every frame (%d)", ungarded);
    CHECK(camera_stats().focus_blend_frames > 0, "blend hand-off frames counted");
    CHECK(tframe(7, 1, 0, FOCUS_LOOK_A0, 0x0c, 1, &p) == 0.01f && p == 0.004f && !camera_mouse_to_stick(),
          "settled look after the focus applies 1x on both axes");
    /* Directly from focus to look and to weapon ADS: the settled update ends the hand-off at once,
     * no double input, ADS scale restored. */
    tframe(7, 0, 1, FOCUS_A0, 0x0c, 1, &p);
    CHECK(tframe(7, 1, 0, FOCUS_LOOK_A0, 0x0c, 1, &p) == 0.01f && !camera_mouse_to_stick(), "focus -> look: no double input");
    tframe(7, 0, 1, FOCUS_A0, 0x0c, 1, &p);
    CHECK(tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p) == 0.005f && p == 0.002f && !camera_mouse_to_stick(), "focus -> weapon ADS at ADS scale");
    /* Expiry when camera updates stop (cinematic cut, load): 0.1 s after the last focus update. */
    tframe(7, 0, 1, FOCUS_A0, 0x1c, 1, &p);
    sleep_ms(50);
    CHECK(camera_mouse_to_stick(), "hand-off still held 50 ms after the last focus update");
    sleep_ms(80);
    CHECK(!camera_mouse_to_stick(), "hand-off expires 0.1 s after the last focus update");
}

/* NM-6-R3-C (CP-116) BUG-04 protections: blends whose endpoint is a proven weapon, throw or
 * Blacksight camera are owned by the existing gates, never by the zoom hand-off; a single band
 * crossing is not two consecutive estimates; the restricted rooftop profile joins like 0x0c; and
 * the verified release is per controller, cleared by the settled look. */
static void test_focus_blend_protections(void) {
    set_ads("0.5");
    float p = 0;
    tb[0x94 / 4] = 0; tb[0x98 / 4] = 0;
    static const float ends[] = {AIM_A0, -0.80f, -0.47f, -1.70f, 0.30f};
    for (size_t e = 0; e < sizeof ends / sizeof *ends; ++e) {
        camera_reset_for_tests();
        tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
        int handed = 0;
        for (size_t k = 0; k < sizeof focus_entry_lb / sizeof *focus_entry_lb; ++k) {
            const float w0 = focus_entry_lb[k] / 200.0f;
            tframe(7, w0, 1 - w0, blend_a0(w0, LOOK_A0, ends[e]), 0x0c, 1, &p);
            handed += camera_mouse_to_stick();
        }
        CHECK(handed == 0, "endpoint %.2f: zoom hand-off never joins (%d)", ends[e], handed);
    }
    /* One frame crossing the band (a drifting look endpoint) is not two consecutive estimates. The
     * fake endpoint -0.55 sits in no estimator band, so the blend stays a wait candidate throughout. */
    camera_reset_for_tests();
    tframe(7, 1, 0, 0.2f, 0x0c, 1, &p);
    int handed = 0;
    for (size_t k = 0; k < sizeof focus_entry_lb / sizeof *focus_entry_lb; ++k) {
        const float w0 = focus_entry_lb[k] / 200.0f, w1 = 1 - w0;
        const float a0 = w0 * (k == 6 ? 0.2f + 0.35f * w1 / w0 : 0.2f) + w1 * -0.55f; /* frame 6 estimates -0.20 */
        tframe(7, w0, w1, a0, 0x0c, 1, &p);
        handed += camera_mouse_to_stick();
    }
    CHECK(handed == 0, "a single band estimate does not join the hand-off (%d)", handed);
    /* The restricted rooftop zoom (0x1c, stick bits in 0x1f) joins the hand-off exactly like 0x0c. */
    camera_reset_for_tests();
    tframe(7, 1, 0, FOCUS_LOOK_A0, 0x1c, 1, &p);
    int unowned = 0;
    for (size_t k = 0; k < sizeof focus_entry_lb / sizeof *focus_entry_lb; ++k) {
        const float w0 = focus_entry_lb[k] / 200.0f;
        tframe(7, w0, 1 - w0, blend_a0(w0, FOCUS_LOOK_A0, FOCUS_A0), 0x1f, 1, &p);
        if (k >= 2) unowned += !camera_mouse_to_stick();
    }
    CHECK(unowned == 0, "restricted zoom entry 0x1f joins the hand-off too (%d)", unowned);
    /* A different controller does not inherit the verified zoom release. */
    camera_reset_for_tests();
    tframe(7, 0, 1, FOCUS_A0, 0x0c, 1, &p);
    handed = 0;
    for (size_t k = 0; k < 10; ++k) {
        const float w0 = focus_exit_lb[k] / 200.0f;
        tframe(9, w0, 1 - w0, blend_a0(w0, FOCUS_LOOK_A0, FOCUS_A0), 0x0c, 1, &p);
        handed += camera_mouse_to_stick();
    }
    CHECK(handed == 0, "the hand-off does not follow another controller (%d)", handed);
    /* After the settled look clears the release evidence, a re-entry must re-prove the endpoint with
     * two usable estimates (measured first blend frame sits below the 0.02 usable floor). */
    camera_reset_for_tests();
    tframe(7, 0, 1, FOCUS_A0, 0x0c, 1, &p);
    tframe(7, 1, 0, FOCUS_LOOK_A0, 0x0c, 1, &p);
    int early_owned = 0, late_unowned = 0;
    for (size_t k = 0; k < 4; ++k) {
        const float w0 = focus_entry_lb[k] / 200.0f;
        tframe(7, w0, 1 - w0, blend_a0(w0, FOCUS_LOOK_A0, FOCUS_A0), 0x0c, 1, &p);
        if (k < 2) early_owned += camera_mouse_to_stick(); else late_unowned += !camera_mouse_to_stick();
    }
    CHECK(!early_owned && !late_unowned, "re-entry re-proves the endpoint (owned after two usable estimates)");
    /* The Blacksight exit (0x0c at -0.97) stays out of the hand-off, as measured (owner session). */
    camera_reset_for_tests();
    tframe(7, 1, 0, 0.0f, 0x0c, 1, &p);
    tframe(7, 0, 1, -0.97f, 0x0c, 1, &p);
    handed = 0;
    for (size_t k = 0; k < sizeof release_lb / sizeof *release_lb; ++k) {
        const float w0 = release_lb[k] / 200.0f;
        tframe(7, w0, 1 - w0, blend_a0(w0, 0.0f, -0.97f), 0x0c, 1, &p);
        handed += camera_mouse_to_stick();
    }
    CHECK(handed == 0, "Blacksight exit (-0.97) stays out of the hand-off (%d)", handed);
    /* R3CReview S1: entry estimates scatter (the throw band is 5x wider for the same reason).
     * Estimates wobbling between -0.1955 and -0.2035 are one camera and must stay owned. */
    camera_reset_for_tests();
    tframe(7, 1, 0, 0.0f, 0x0c, 1, &p);
    static const float wob_b1[] = {0.05f, 0.08f, 0.11f, 0.14f, 0.18f, 0.22f, 0.27f, 0.33f};
    static const float wob_e[] = {-0.2035f, -0.1955f, -0.2030f, -0.1960f, -0.2035f, -0.1950f, -0.2025f, -0.1965f};
    int drop = 0;
    for (size_t k = 0; k < sizeof wob_b1 / sizeof *wob_b1; ++k) {
        const float b1 = wob_b1[k], b0 = 1 - b1; /* look_a0 = 0, so a0 = e * b1 */
        tframe(7, b0, b1, wob_e[k] * b1, 0x0c, 1, &p);
        if (k >= 1) drop += !camera_mouse_to_stick(); /* frame 0 is the first usable estimate */
    }
    CHECK(drop == 0, "wobbling entry estimates keep the hand-off (%d dropouts)", drop);
    /* R3CReview S3: the release-side proof expires with the hand-off. A settled focus older than
     * 0.1 s must not shortcut a later blend into ownership. */
    camera_reset_for_tests();
    tframe(7, 0, 1, FOCUS_A0, 0x0c, 1, &p);
    sleep_ms(130);
    int revived = 0;
    for (size_t k = 0; k < 3; ++k) { /* one frame below the usable floor, one single-band estimate */
        const float b1 = k == 0 ? 0.01f : 0.05f;
        tframe(7, 1 - b1, b1, -0.2f * b1, 0x0c, 1, &p);
        revived += camera_mouse_to_stick();
    }
    CHECK(revived == 0, "stale focus_verified does not revive the hand-off (%d)", revived);
    /* R3CReview N6: a blend heading to a deeper parameter leaves the family on the a0 bound. */
    camera_reset_for_tests();
    tframe(7, 0, 1, FOCUS_A0, 0x0c, 1, &p);
    const uint64_t fb0 = camera_stats().focus_blend_frames;
    for (size_t k = 1; k <= 6; ++k) {
        const float b1 = k / 8.0f; /* a0 lerps -0.20 -> -0.60, below -0.202 from the first frame */
        tframe(7, 1 - b1, b1, -0.2f - 0.4f * b1, 0x0c, 1, &p);
    }
    CHECK(camera_stats().focus_blend_frames == fb0, "blend drifting past -0.202 never joins (%llu new)",
          (unsigned long long)(camera_stats().focus_blend_frames - fb0));
}

/* NM-6-R3 BUG-01 (CP-110/CP-111): the Turning Point runs with the hooked camera idle (owner Sessions B1/B2),
 * so the pad feeds the stick while no yaw update came for more than 0.25 s. Any yaw update (admitted, gated,
 * focus, or without camera state) proves the native consumer is alive; pitch calls alone do not. */
static void test_native_idle(void) {
    set_ads("0.5");
    float p = 0;
    camera_reset_for_tests();
    CHECK(camera_native_idle(), "idle before the first camera update (loading, title)");
    tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
    CHECK(!camera_native_idle(), "admitted look: native camera alive");
    tframe(7, 0, 1, -0.2f, 0x2c, 1, &p);
    CHECK(!camera_native_idle(), "gated update: native camera alive");
    tframe(7, 0, 1, -0.2f, 0x0c, 1, &p);
    CHECK(!camera_native_idle(), "focus/zoom update: native camera alive");
    float x = 0;
    camera_hook(7, 0, 0, &x, CAMERA_AXIS_YAW);
    CHECK(!camera_native_idle(), "yaw update without camera state: native camera alive");
    for (int i = 0; i < 3; ++i) { /* 10 fps */
        sleep_ms(100);
        CHECK(!camera_native_idle(), "100 ms between updates (10 fps, frame %d): not idle", i);
        tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
    }
    sleep_ms(260);
    CHECK(camera_native_idle(), "idle after a 260 ms stall without camera updates");
    camera_hook(7, (uintptr_t)tb, (uintptr_t)tin, &x, CAMERA_AXIS_PITCH);
    CHECK(camera_native_idle(), "a pitch call alone does not end idle");
    tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
    CHECK(!camera_native_idle(), "the next yaw update ends idle");
}

/* CP-111 mutual exclusion: motion that arrived while the stick owned the mouse is never also applied by the
 * adapter. The pad notes stick ownership; the next yaw update takes once with allowed = 0 and clears the note. */
static void test_stick_ownership(void) {
    set_ads("0.5");
    float p = 0;
    camera_reset_for_tests();
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0.01f, "baseline look applies 1x");
    camera_note_stick_owned();
    const int takes = bridge_takes;
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0 && p == 0 && bridge_takes == takes + 1 && !bridge_last_allowed,
          "the update after stick ownership consumes the motion once and applies nothing");
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0.01f && p == 0.004f, "the following update applies 1x");
    camera_note_stick_owned();
    float y = 0;
    camera_hook(7, (uintptr_t)tb, (uintptr_t)tin, &y, CAMERA_AXIS_PITCH);
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0, "only a yaw update clears the note");
    CHECK(tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p) == 0.005f, "weapon ADS applies afterwards");
    camera_note_stick_owned();
    camera_reset_for_tests();
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0.01f, "reset clears the note");
}

static void test_moving_weapon_entry(void) {
    set_ads("0.5");
    /* R3 fast replay at 253.154 s: a0 is not a lerp from the preceding look's +0.3993.
     * Replay the measured weights/parameter and the independent R4 open-weapon profile. */
    static const struct { float aim, a0; } moving[] = {
        {0.0124f, 0.3923f}, {0.0247f, 0.3837f}, {0.045f, 0.3695f}, {0.08f, 0.3486f}, {0.11f, 0.3266f},
    };
    for (int variant = 0; variant < 8; ++variant) {
        camera_reset_for_tests();
        tframe(7, 1, 0, 0.3993f, 0x0c, 1, NULL);
        for (size_t i = 0; i < sizeof moving / sizeof *moving; ++i) {
            const float aim = moving[i].aim, look = 1 - aim;
            tb[0x70 / 4] = variant == 2 ? 0 : -0.1f * aim;
            tb[0xdc / 4] = variant == 3 ? 0.3f * aim : 0;
            tb[0xe0 / 4] = variant == 4 ? 0.1f * aim : 0;
            tb[0x10c / 4] = variant == 5 ? 0.7f : 0.7f * look + aim;
            const uint32_t flags = variant == 6 ? 0x3cu : variant == 1 ? (i ? 0x12cu : 0x10cu) : 0x2cu;
            float p;
            const float a0 = variant == 7 ? -0.60f : moving[i].a0;
            const float y = tframe(7, look, aim, a0, flags, 1, &p);
            const float scale = !variant || (variant == 1 && i) ? look + aim * 0.5f : 0;
            CHECK(close_to(y, 0.01f * scale) && close_to(p, 0.004f * scale),
                  "moving weapon entry variant %d frame %zu: want scale %f, got %f/%f", variant, i, scale, y, p);
        }
    }
    tb[0x70 / 4] = tb[0xdc / 4] = tb[0xe0 / 4] = tb[0x10c / 4] = 0;
}

/* NM-5AB-R2: throw aim outside cover (owner session 20261213T024358Z entry, look a0 0). */
static void test_throw_aim(void) {
    set_ads("0.5");
    float p = 0;
    static const float entry[][3] = {{0.230f, 0.770f, -0.6165f}, {0.160f, 0.840f, -0.6705f}, {0.105f, 0.895f, -0.7168f},
                                     {0.060f, 0.940f, -0.7518f}, {0.030f, 0.970f, -0.7773f}, {0.010f, 0.990f, -0.7934f}};
    camera_reset_for_tests();
    tb[0x94 / 4] = 0; tb[0x98 / 4] = 0;
    CHECK(tframe(9, 1, 0, 0.0f, 0x0c, 1, &p) == 0.01f, "look before the throw aim");
    int lerped = 0;
    for (size_t k = 0; k < sizeof entry / sizeof *entry; ++k) {
        const float y = tframe(9, entry[k][0], entry[k][1], entry[k][2], 0x0c, 1, &p);
        if (k == 0) CHECK(y == 0, "first entry frame waits for a second estimate");
        else lerped += close_to(y, 0.01f * (entry[k][0] + entry[k][1] * 0.5f));
    }
    CHECK(lerped == 5, "throw entry lerps once two estimates agree (%d)", lerped);
    CHECK(tframe(9, 0, 1, -0.80f, 0x0c, 1, &p) == 0.005f && p == 0.002f, "settled throw aim applies at the ADS multiplier, both axes");
    CHECK(tframe(9, 0, 1, -0.80f, 0x10c, 1, &p) == 0.005f, "throw aim with the stale Blacksight marker");
    int released = 0;
    for (size_t k = 0; k < sizeof release_lb / sizeof *release_lb; ++k) {
        const float w0 = release_lb[k] / 200.0f;
        released += close_to(tframe(9, w0, 1 - w0, blend_a0(w0, 0.0f, -0.80f), 0x0c, 1, &p), 0.01f * (w0 + (1 - w0) * 0.5f));
    }
    CHECK(released == (int)(sizeof release_lb / sizeof *release_lb), "throw release lerps every frame (%d)", released);
    /* Closed: restricted, cover without the aim bit, other bits, other parameters, partial settle. */
    static const struct { float a0; uint32_t flags; } closed[] = {
        {-0.80f, 0x1c}, {-0.80f, 0x11c}, {-0.80f, 0x8c}, {-0.80f, 0x4c}, {-0.80f, 0x40c}, {-0.80f, 0x20c}, {-0.80f, 0x80c},
        {-0.97f, 0x0c}, {-0.60f, 0x0c}, {-0.2f, 0x0c}, {-0.47f, 0x0c}, {-0.81f, 0x0c}, {-0.79f, 0x0c}, {-0.07f, 0x0c},
    };
    for (size_t j = 0; j < sizeof closed / sizeof *closed; ++j) {
        camera_reset_for_tests();
        CHECK(tframe(9, 0, 1, closed[j].a0, closed[j].flags, 1, &p) == 0 && p == 0, "throw case %zu (%#x, %.2f) stays closed", j, closed[j].flags, closed[j].a0);
    }
    /* Blacksight on its way out (0x0c, -0.97) blends back without admission. */
    camera_reset_for_tests();
    tframe(9, 1, 0, 0.0f, 0x0c, 1, &p);
    tframe(9, 0, 1, -0.97f, 0x0c, 1, &p);
    int open = 0;
    for (size_t k = 0; k < sizeof release_lb / sizeof *release_lb; ++k) {
        const float w0 = release_lb[k] / 200.0f;
        open += tframe(9, w0, 1 - w0, blend_a0(w0, 0.0f, -0.97f), 0x0c, 1, &p) != 0;
    }
    CHECK(open == 0, "post-Blacksight release stays closed (%d)", open);
    /* Estimates that never agree twice in a row never admit. */
    camera_reset_for_tests();
    tframe(9, 1, 0, 0.0f, 0x0c, 1, &p);
    static const float alt[][3] = {{0.5f, 0.5f, -0.40f}, {0.45f, 0.55f, -0.40f}, {0.4f, 0.6f, -0.48f}, {0.35f, 0.65f, -0.40f}, {0.3f, 0.7f, -0.56f}};
    int got = 0;
    for (size_t k = 0; k < sizeof alt / sizeof *alt; ++k) got += tframe(9, alt[k][0], alt[k][1], alt[k][2], 0x0c, 1, &p) != 0;
    CHECK(got == 0, "non-consecutive throw estimates stay closed (%d)", got);
    /* Back to weapon aim afterwards. */
    CHECK(tframe(9, 0, 1, AIM_A0, 0x2c, 1, &p) == 0.005f, "weapon aim after a throw");
}

static void test_install(void) {
    /* image + stub area in one mapping, as the loader lays it out */
    unsigned char *img = exec_alloc(IMG + CAMERA_STUB_AREA);
    CHECK(img != NULL, "alloc");
    if (!img) return;
    for (size_t i = 0; i < IMG; i++) img[i] = (unsigned char)(i * 131 + 7);
    put_call(img, YAW_SITE, YAW_TGT);
    put_call(img, PITCH_SITE, PITCH_TGT);

    /* The production table must refuse this image (wrong executable) and write nothing. */
    unsigned char *copy = malloc(IMG);
    memcpy(copy, img, IMG);
    const CameraBuild *chosen = NULL;
    CameraStatus st = camera_install(img, IMG, img + IMG, CAMERA_STUB_AREA, &chosen);
    CHECK(st != CAMERA_OK && !chosen, "unknown executable refused (%s)", camera_status_name(st));
    CHECK(!memcmp(copy, img, IMG), "refusal wrote nothing");

    /* A tiny image must be refused without reading past it. */
    st = camera_verify(&camera_builds[0], img, 0x100, NULL);
    CHECK(st == CAMERA_IMAGE_TOO_SMALL, "short image: %s", camera_status_name(st));

    /* Synthetic build hashing this image: exercises the real verify + install path. */
    /* reference digests computed independently (Python hashlib) over the same synthetic bytes */
    CameraRange ranges[2] = {{0x1000, 0x3000, "c26d44ff71d7b38ea8cedacc94ec5d81d1836eb6af2731c36f34b92e82e69104"},
                             {0x8000, 0x100, "abb86b688476d3442c6ec433411148e599dcd34e121af72173a9e550901ccf00"}};
    CameraCallSite sites[2] = {{YAW_SITE, YAW_TGT, CAMERA_AXIS_YAW}, {PITCH_SITE, PITCH_TGT, CAMERA_AXIS_PITCH}};
    CameraBuild b = {"synthetic", ranges, 2, sites, 2, 0};
    CHECK(camera_verify(&b, img, IMG, NULL) == CAMERA_OK, "synthetic verifies");

    /* mutation: one flipped byte inside a hashed range */
    img[0x8010] ^= 1;
    size_t failed = 99;
    CHECK(camera_verify(&b, img, IMG, &failed) == CAMERA_HASH_MISMATCH && failed == 1, "flipped byte rejected");
    img[0x8010] ^= 1;
    /* mutation: call site retargeted (outside hashed ranges: the call check alone must catch it) */
    CameraCallSite moved[2] = {{0x9000, YAW_TGT, CAMERA_AXIS_YAW}, sites[1]};
    put_call(img, 0x9000, YAW_TGT + 16);
    CameraBuild bm = {"moved", ranges, 2, moved, 2, 0};
    CHECK(camera_verify(&bm, img, IMG, NULL) == CAMERA_CALL_MISMATCH, "retargeted call rejected");
    img[0x9000] = 0x90;
    CHECK(camera_verify(&bm, img, IMG, NULL) == CAMERA_CALL_MISMATCH, "non-call opcode rejected");
    exec_free(img, IMG + CAMERA_STUB_AREA);
    free(copy);
}

/* ---- NM-6-R3 BUG-02 (CP-134): native horizontal look on gameplay action 0xd2 ----
 * The LOOK gate (FUN_00b11950, look7) holds the direction of main-gameplay-map action 0xd2 for ~0.5 s and
 * resets on any zero frame. The look stub replaces the evaluator's 5-byte store `vmovss %xmm0,0x64(%rdi)`
 * (FUN_0090bc10, 0x90bd1f): rdi = action (+0 ID, +0x64 value), r13 = mapper (+0x78 action count); the
 * evaluator's own press logic after the store reads the same xmm0, so the stub must leave it there. */
typedef struct { uint64_t id; unsigned char pad[0x5c]; float value; unsigned char tail[0x1c]; } LookAction;
typedef struct { unsigned char head[0x78]; uint64_t count; } LookMapper;
void *look_stub_ptr;
uint64_t look_skew, look_rsp_before, look_rsp_after, look_regs[16];
float look_xmm[4];
/* rdi = action, rsi = mapper, xmm0 = value (SysV). Calls *look_stub_ptr with rsp 16-aligned minus look_skew
 * (0: the stub itself, entered like from the guest site; 8: a patched site, whose own call then enters the
 * stub with the guest's alignment). Every other GPR and xmm1/7/15 carry sentinels; all are recorded. */
__asm__(
    ".text\n.globl look_through_asm\nlook_through_asm:\n"
    "  push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"
    "  sub $8, %rsp\n"                           /* entry 8 mod 16 + 6 pushes + 8 -> 0 mod 16 */
    "  sub look_skew(%rip), %rsp\n"
    "  mov %rsi, %r13\n"
    "  movss %xmm0, %xmm1; movss %xmm0, %xmm7; movss %xmm0, %xmm15\n"
    "  movabs $0x7171717171717171, %rax\n  movabs $0x1111111111111111, %rbx\n  movabs $0x2222222222222222, %rbp\n"
    "  movabs $0x3333333333333333, %r12\n  movabs $0x5555555555555555, %r14\n  movabs $0x6666666666666666, %r15\n"
    "  movabs $0xA3A3A3A3A3A3A3A3, %rcx\n  movabs $0xA2A2A2A2A2A2A2A2, %rdx\n  movabs $0xA1A1A1A1A1A1A1A1, %rsi\n"
    "  movabs $0xA4A4A4A4A4A4A4A4, %r8\n  movabs $0xA5A5A5A5A5A5A5A5, %r9\n  movabs $0xA6A6A6A6A6A6A6A6, %r10\n"
    "  movabs $0xA7A7A7A7A7A7A7A7, %r11\n"
    "  mov %rsp, look_rsp_before(%rip)\n"
    "  call *look_stub_ptr(%rip)\n"
    "  mov %rsp, look_rsp_after(%rip)\n"
    "  mov %rax, look_regs+0(%rip); mov %rbx, look_regs+8(%rip); mov %rcx, look_regs+16(%rip); mov %rdx, look_regs+24(%rip)\n"
    "  mov %rsi, look_regs+32(%rip); mov %rdi, look_regs+40(%rip); mov %rbp, look_regs+48(%rip); mov %r8, look_regs+56(%rip)\n"
    "  mov %r9, look_regs+64(%rip); mov %r10, look_regs+72(%rip); mov %r11, look_regs+80(%rip); mov %r12, look_regs+88(%rip)\n"
    "  mov %r13, look_regs+96(%rip); mov %r14, look_regs+104(%rip); mov %r15, look_regs+112(%rip)\n"
    "  movss %xmm0, look_xmm+0(%rip); movss %xmm1, look_xmm+4(%rip); movss %xmm7, look_xmm+8(%rip); movss %xmm15, look_xmm+12(%rip)\n"
    "  add look_skew(%rip), %rsp\n"
    "  add $8, %rsp\n"
    "  pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx\n"
    "  ret\n");
__attribute__((sysv_abi)) void look_through_asm_c(LookAction *a, LookMapper *m, float v) __asm__("look_through_asm");

/* One evaluator store of `v` on action `a` of mapper `m` through *look_stub_ptr: returns the stored value and
 * checks the guest contract (stored value == xmm0 afterwards, every other register and xmm1/7/15 intact). */
static float look_store(LookAction *a, LookMapper *m, float v, const char *what) {
    a->value = -99.0f;
    look_through_asm_c(a, m, v);
    CHECK(a->value != -99.0f, "%s: the original store happened", what);
    CHECK(look_xmm[0] == a->value, "%s: xmm0 after the stub is the stored value (%f vs %f)", what, look_xmm[0], a->value);
    CHECK(look_xmm[1] == v && look_xmm[2] == v && look_xmm[3] == v, "%s: xmm1/7/15 preserved", what);
    static const uint64_t want[16] = {0x7171717171717171ull, 0x1111111111111111ull, 0xA3A3A3A3A3A3A3A3ull, 0xA2A2A2A2A2A2A2A2ull,
                                      0xA1A1A1A1A1A1A1A1ull, 0, 0x2222222222222222ull, 0xA4A4A4A4A4A4A4A4ull,
                                      0xA5A5A5A5A5A5A5A5ull, 0xA6A6A6A6A6A6A6A6ull, 0xA7A7A7A7A7A7A7A7ull, 0x3333333333333333ull,
                                      0, 0x5555555555555555ull, 0x6666666666666666ull, 0};
    int regs_ok = look_regs[5] == (uintptr_t)a && look_regs[12] == (uintptr_t)m;
    for (int i = 0; i < 15; i++) if (i != 5 && i != 12 && look_regs[i] != want[i]) regs_ok = 0;
    CHECK(regs_ok, "%s: every GPR preserved (rdi = action, r13 = mapper)", what);
    CHECK(look_rsp_before == look_rsp_after, "%s: stack balanced", what);
    return a->value;
}

/* A settled-look camera update (yaw then pitch call) with native motion (core signs: +yaw = mouse right). */
static void look_update(int motion, float yaw, float pitch) {
    tb[0] = 1; tb[1] = 0; tb[2] = 0; tb[0xa0 / 4] = LOOK_A0; tin[0x314 / 4] = 0x0c;
    bridge_pending = motion; bridge_yaw = yaw; bridge_pitch = pitch;
    float x = 0, p = 0;
    camera_hook(7, (uintptr_t)tb, (uintptr_t)tin, &x, CAMERA_AXIS_YAW);
    camera_hook(7, (uintptr_t)tb, (uintptr_t)tin, &p, CAMERA_AXIS_PITCH);
}

static void test_look_action(void) {
    unsigned char *page = exec_page();
    CHECK(page, "mmap");
    if (!page) return;
    const size_t n = camera_emit_look_stub(page, CAMERA_STUB_BYTES, (uintptr_t)camera_look_action_hook);
    CHECK(n > 0 && n <= CAMERA_STUB_BYTES, "look stub size %zu", n);
    CHECK(n == 0 || camera_emit_look_stub(page, n - 1, (uintptr_t)camera_look_action_hook) == 0, "capacity overflow must refuse");
    if (!n) { exec_free(page, 1 << 16); return; }
    look_stub_ptr = page; look_skew = 0;
    static LookAction d2, d3;
    static LookMapper gameplay, camera_map;
    d2.id = CAMERA_LOOK_ACTION_ID; d3.id = 0xd3;
    gameplay.count = 211; camera_map.count = 8;
    set_ads("0.5");

    CHECK(look_store(&d2, &gameplay, 0.0f, "unarmed") == 0.0f, "no native look yet: 0xd2 keeps its own value");
    look_update(1, 0.01f, 0.0f); /* mouse right */
    CHECK(look_store(&d2, &gameplay, 0.0f, "right") == 1.0f, "mouse right drives 0xd2 to +1.0 (Right arrow sign)");
    CHECK(camera_stats().look_action_frames == 1, "one injected evaluation counted");
    look_update(1, -0.01f, 0.0f); /* mouse left */
    CHECK(look_store(&d2, &gameplay, 0.0f, "left") == -1.0f, "mouse left drives 0xd2 to -1.0");
    CHECK(look_store(&d3, &gameplay, 0.25f, "other id") == 0.25f, "any other action (0xd3) is stored untouched");
    CHECK(look_store(&d2, &camera_map, 0.0f, "camera map") == 0.0f, "an 8-action camera map is never touched");
    CHECK(look_store(&d2, &gameplay, 0.7f, "real stick") == 0.7f && look_store(&d2, &gameplay, -0.5f, "real stick left") == -0.5f,
          "a real stick or arrow value past the 0.4 press threshold wins");
    CHECK(look_store(&d2, &gameplay, 0.2f, "sub-threshold") == -1.0f, "a sub-threshold stick value does not mask the mouse direction");

    /* No double rotation: injection is not motion. The arming update applied exactly the native look step;
     * stores take nothing, hand nothing to the stick and leave idle detection alone. */
    camera_reset_for_tests();
    float p = 0;
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0.01f && p == 0.004f, "the arming update applies the 1x native step only");
    const int takes = bridge_takes;
    for (int i = 0; i < 5; i++) look_store(&d2, &gameplay, 0.0f, "repeat");
    CHECK(bridge_takes == takes && !camera_mouse_to_stick() && !camera_native_idle(), "stores take no motion and never feed the stick");
    CHECK(look_store(&d2, &gameplay, 0.0f, "armed by tframe") == 1.0f, "tframe's core +0.01 (mouse right) armed +1.0");

    /* Hold across inter-frame gaps, then a clean decay. */
    camera_reset_for_tests();
    look_update(1, 0.01f, 0.0f);
    for (int i = 0; i < 3; i++) {
        sleep_ms(20);
        look_update(0, 0, 0); /* camera update without motion */
        CHECK(look_store(&d2, &gameplay, 0.0f, "gap") == 1.0f, "held across a zero-motion update %d (%d ms)", i, 20 * (i + 1));
    }
    sleep_ms(60);
    CHECK(look_store(&d2, &gameplay, 0.0f, "expired") == 0.0f, "decays to the game's own value after the 0.1 s hold");
    look_update(1, -0.01f, 0.0f);
    sleep_ms(60);
    look_update(1, -0.01f, 0.0f);
    sleep_ms(60);
    CHECK(look_store(&d2, &gameplay, 0.0f, "rearmed") == -1.0f, "every applied motion re-arms the hold (continuous look)");

    /* Isolation: nothing arms the hold without applied horizontal native motion. */
    static const struct { const char *what; float look, aim, a0; uint32_t flags; } closed[] = {
        {"gate closed (aim, unset parameter)", 0, 1, 0.0f, 0x2c},
        {"focus/zoom hand-off", 0, 1, -0.2f, 0x0c},
        {"Blacksight hand-off", 0, 1, -1.3f, 0x1c},
    };
    for (size_t i = 0; i < sizeof closed / sizeof *closed; i++) {
        camera_reset_for_tests();
        tframe(7, closed[i].look, closed[i].aim, closed[i].a0, closed[i].flags, 1, &p);
        CHECK(look_store(&d2, &gameplay, 0.0f, closed[i].what) == 0.0f, "%s: not armed", closed[i].what);
    }
    camera_reset_for_tests();
    camera_note_stick_owned();
    look_update(1, 0.01f, 0.0f);
    CHECK(look_store(&d2, &gameplay, 0.0f, "stick owned") == 0.0f, "stick-owned motion is discarded and arms nothing");
    look_update(1, 0.0f, 0.01f);
    CHECK(look_store(&d2, &gameplay, 0.0f, "vertical") == 0.0f, "vertical-only motion arms nothing");
    look_update(1, 0.01f, 0.0f);
    camera_reset_for_tests();
    CHECK(look_store(&d2, &gameplay, 0.0f, "reset") == 0.0f, "reset clears the hold");
    exec_free(page, 1 << 16);
}

/* The real install path on a synthetic build with the look site: both call sites and the look store are
 * patched to stubs in one pass, the patched site runs end to end, and any refusal writes nothing. */
static void test_install_look_site(void) {
    enum { LOOK_SITE = 0x5000 };
    unsigned char *img = exec_alloc(IMG + CAMERA_STUB_AREA);
    CHECK(img != NULL, "alloc");
    if (!img) return;
    for (size_t i = 0; i < IMG; i++) img[i] = (unsigned char)(i * 131 + 7);
    put_call(img, YAW_SITE, YAW_TGT);
    put_call(img, PITCH_SITE, PITCH_TGT);
    static const unsigned char store[6] = {0xc5, 0xfa, 0x11, 0x47, 0x64, 0xc3}; /* vmovss %xmm0,0x64(%rdi); ret */
    memcpy(img + LOOK_SITE, store, sizeof store);
    CameraRange ranges[2] = {{0x1000, 0x3000, "c26d44ff71d7b38ea8cedacc94ec5d81d1836eb6af2731c36f34b92e82e69104"},
                             {0x8000, 0x100, "abb86b688476d3442c6ec433411148e599dcd34e121af72173a9e550901ccf00"}};
    CameraCallSite sites[2] = {{YAW_SITE, YAW_TGT, CAMERA_AXIS_YAW}, {PITCH_SITE, PITCH_TGT, CAMERA_AXIS_PITCH}};
    CameraBuild b = {"look", ranges, 2, sites, 2, LOOK_SITE};
    CHECK(camera_verify(&b, img, IMG, NULL) == CAMERA_OK, "synthetic look build verifies");
    unsigned char *copy = malloc(IMG);
    memcpy(copy, img, IMG);

    img[LOOK_SITE + 4] = 0x65; /* vmovss %xmm0,0x65(%rdi): not the verified store */
    CHECK(camera_verify(&b, img, IMG, NULL) == CAMERA_CALL_MISMATCH, "a different instruction at the look site is refused");
    memcpy(copy, img, IMG);
    CHECK(camera_install_build(&b, img, IMG, img + IMG, CAMERA_STUB_AREA) == CAMERA_CALL_MISMATCH && !memcmp(copy, img, IMG),
          "refused look site: nothing written");
    img[LOOK_SITE + 4] = 0x64;
    memcpy(copy, img, IMG);
    CHECK(camera_install_build(&b, img, IMG, img + IMG, 3 * CAMERA_STUB_BYTES - 1) == CAMERA_STUB_AREA_SMALL && !memcmp(copy, img, IMG),
          "a stub area without room for the third stub is refused before any write");

    CHECK(camera_install_build(&b, img, IMG, img + IMG, CAMERA_STUB_AREA) == CAMERA_OK, "synthetic look build installs");
    int32_t rel;
    memcpy(&rel, img + LOOK_SITE + 1, 4);
    CHECK(img[LOOK_SITE] == 0xe8 && img + LOOK_SITE + 5 + rel == img + IMG + 2 * CAMERA_STUB_BYTES,
          "the look store becomes a call to the third stub");
    CHECK(img[LOOK_SITE + 5] == 0xc3, "the bytes after the 5-byte store are untouched");
    memcpy(&rel, img + YAW_SITE + 1, 4);
    CHECK(img + YAW_SITE + 5 + rel == img + IMG, "yaw call site still patched to the first stub");

    /* Run the patched site like the guest: the site's own call enters the stub with the guest's alignment. */
    static LookAction d2;
    static LookMapper gameplay;
    d2.id = CAMERA_LOOK_ACTION_ID; gameplay.count = 211;
    set_ads("0.5");
    look_update(1, -0.01f, 0.0f);
    look_stub_ptr = img + LOOK_SITE; look_skew = 8;
    CHECK(look_store(&d2, &gameplay, 0.0f, "patched site") == -1.0f, "the patched evaluator store injects the native direction");
    look_skew = 0;
    camera_reset_for_tests();
    exec_free(img, IMG + CAMERA_STUB_AREA);
    free(copy);
}

/* SHA-256 known answers through the production verifier; references from Python hashlib. */
static void test_known_answers(void) {
    static const unsigned char abc[3] = {'a', 'b', 'c'};
    CameraRange r = {0, 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"};
    CameraBuild b = {"kat", &r, 1, NULL, 0, 0};
    CHECK(camera_verify(&b, abc, 3, NULL) == CAMERA_OK, "SHA-256(abc)");
    static const struct { size_t n; const char *hex; } kat[] = {
        {0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {1, "ca978112ca1bbdcafac231b39a23dc4da786eff8147c4e72b9807785afee48bb"},
        {55, "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318"},
        {56, "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a"},
        {63, "7d3e74a05d7db15bce4ad9ec0658ea98e3f06eeecf16b4c6fff2da457ddc2f34"},
        {64, "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb"},
        {65, "635361c48bb9eab14198e76ea8ab7f1a41685d6ad62aa9146d301d4f17eb0ae0"},
        {119, "31eba51c313a5c08226adf18d4a359cfdfd8d2e816b13f4af952f7ea6584dcfb"},
        {120, "2f3d335432c70b580af0e8e1b3674a7c020d683aa5f73aaaedfdc55af904c21c"},
        {127, "c57e9278af78fa3cab38667bef4ce29d783787a2f731d4e12200270f0c32320a"},
        {128, "6836cf13bac400e9105071cd6af47084dfacad4e5e302c94bfed24e013afb73e"},
        {200, "c2a908d98f5df987ade41b5fce213067efbcc21ef2240212a41e54b5e7c28ae5"}};
    unsigned char big[200];
    memset(big, 'a', sizeof big);
    for (size_t i = 0; i < sizeof kat / sizeof *kat; i++) {
        CameraRange rr = {0, kat[i].n, kat[i].hex};
        CameraBuild bb = {"len", &rr, 1, NULL, 0, 0};
        CHECK(camera_verify(&bb, big, sizeof big, NULL) == CAMERA_OK, "SHA-256 of %zu x 'a'", kat[i].n);
    }
}

static void test_orphans(void) {
    float weight = 1.0f, x = 0;
    camera_reset_for_tests();
    bridge_pending = 1; bridge_yaw = 0.1f; bridge_pitch = 0.2f;
    camera_hook(1, (uintptr_t)&weight, 0, &x, CAMERA_AXIS_YAW);
    /* the pitch call of this update never comes; next update's yaw must drop the stash */
    bridge_pending = 0;
    camera_hook(1, (uintptr_t)&weight, 0, &x, CAMERA_AXIS_YAW);
    float p = 0;
    camera_hook(1, (uintptr_t)&weight, 0, &p, CAMERA_AXIS_PITCH);
    CHECK(p == 0 && camera_stats().pitch_orphans == 1, "orphan pitch dropped, not replayed (%f)", p);
    /* different controller: never cross-applied */
    bridge_pending = 1;
    camera_hook(1, (uintptr_t)&weight, 0, &x, CAMERA_AXIS_YAW);
    p = 0;
    camera_hook(2, (uintptr_t)&weight, 0, &p, CAMERA_AXIS_PITCH);
    CHECK(p == 0, "pitch for another controller not applied");
    /* null state pointer: gate closed, no dereference */
    bridge_pending = 1; x = 0;
    camera_hook(1, 0, 0, &x, CAMERA_AXIS_YAW);
    CHECK(x == 0 && bridge_pending == 0, "null state: discarded");
}

static void set_mode(const char *v) {
#ifdef _WIN32
    _putenv_s("ORDER1886_NATIVE_MOUSE", v ? v : "");
#else
    if (v) setenv("ORDER1886_NATIVE_MOUSE", v, 1); else unsetenv("ORDER1886_NATIVE_MOUSE");
#endif
}

static void set_config(const char *path) {
#ifdef _WIN32
    _putenv_s("ORDER1886_CONFIG", path ? path : "");
#else
    if (path) setenv("ORDER1886_CONFIG", path, 1); else unsetenv("ORDER1886_CONFIG");
#endif
}
static const char *write_config(const char *text) {
    static const char path[] = "runtime-camera-test-config.ini";
    FILE *f = fopen(path, "w");
    if (f) { fputs(text, f); fclose(f); }
    set_config(path);
    return path;
}

/* NM-5B: without the variable, the choice F1 saved in runtime.ini; the variable wins when set. */
static void test_saved_mode(void) {
    set_mode(NULL);
    set_config("runtime-camera-test-missing.ini");
    CHECK(!runtime_camera_requested(), "no file: legacy");
    const char *path = write_config("mouse_look=1\nnative_mouse=1\n");
    CHECK(runtime_camera_requested(), "saved native");
    write_config("native_mouse=1\nnative_mouse=0\n");
    CHECK(!runtime_camera_requested(), "last line wins");
    write_config("native_mouse=yes\n");
    CHECK(!runtime_camera_requested(), "not a number: legacy");
    write_config("native_mouse=2\n");
    CHECK(!runtime_camera_requested(), "out of range: legacy");
    write_config("native_mouse=1\r\n");
    CHECK(runtime_camera_requested(), "CRLF line");
    set_mode("0");
    CHECK(!runtime_camera_requested(), "launch option legacy beats saved native");
    write_config("native_mouse=0\n");
    set_mode("1");
    CHECK(runtime_camera_requested(), "launch option native beats saved legacy");
    set_mode(NULL);
    remove(path);
    set_config("runtime-camera-test-missing.ini");
}

/* NM-5B: the ADS multiplier is read live from the GPU library on every update. */
static void test_live_ads(void) {
    float blend[0xa4 / 4] = {0, 1, 0};
    uint32_t input[0x318 / 4] = {0};
    input[0x314 / 4] = 0xac; /* settled cover aim (NM-4.2 profile) */
    set_ads(NULL); /* startup value 0.6 */
    float x = 0;
    bridge_ads = 0.0f; bridge_pending = 1; bridge_yaw = 1.0f; bridge_pitch = 0.5f;
    camera_hook(7, (uintptr_t)blend, (uintptr_t)input, &x, CAMERA_AXIS_YAW);
    CHECK(x == -0.6f, "no live value: startup 0.6 (%f)", x);
    float p = 0;
    camera_hook(7, (uintptr_t)blend, (uintptr_t)input, &p, CAMERA_AXIS_PITCH);
    CHECK(p == 0.3f, "pitch at the same scale (%f)", p);
    x = 0; bridge_ads = 1.0f; bridge_pending = 1;
    camera_hook(7, (uintptr_t)blend, (uintptr_t)input, &x, CAMERA_AXIS_YAW);
    CHECK(x == -1.0f, "F1 1.00x applies at the next update (%f)", x);
    x = 0; bridge_ads = 0.25f; bridge_pending = 1;
    camera_hook(7, (uintptr_t)blend, (uintptr_t)input, &x, CAMERA_AXIS_YAW);
    CHECK(x == -0.25f, "F1 0.25x (%f)", x);
    const float bad[] = {0.01f, 25.0f, -1.0f, NAN, INFINITY};
    for (size_t j = 0; j < sizeof bad / sizeof bad[0]; j++) {
        x = 0; bridge_ads = bad[j]; bridge_pending = 1;
        camera_hook(7, (uintptr_t)blend, (uintptr_t)input, &x, CAMERA_AXIS_YAW);
        CHECK(x == -0.6f, "unusable live value %zu keeps the startup scale (%f)", j, x);
    }
    /* Normal look is never scaled by ADS. */
    float look[0xa4 / 4] = {1, 0, 0};
    x = 0; bridge_ads = 0.25f; bridge_pending = 1;
    camera_hook(7, (uintptr_t)look, (uintptr_t)input, &x, CAMERA_AXIS_YAW);
    CHECK(x == -1.0f, "normal look unscaled (%f)", x);
    bridge_ads = 0.0f;
    camera_hook(7, 0, 0, &p, CAMERA_AXIS_PITCH);
    camera_reset_for_tests();
}

/* NM-5C (NM-5B R01/R02): scripted muted-camera views. The player camera keeps calling the
 * verified integrators with every input-response weight at zero, camera parameter exactly 0 and
 * an empty (Tesla's scoped-rifle demo) or restricted (TS-28 monocular) input profile; the view is
 * steered only through the stick path (session-20261220T030929Z: 6782 + 3080 rejected frames,
 * arrow steps moved the monocular 1.37 rad). Motion is taken and discarded and the mouse is
 * handed to the stick, as for Blacksight. Unmeasured states (aim/cover bits, non-zero a0,
 * partial weights, restricted-with-marker) stay closed; return to look/ADS applies at once. */
static void test_scripted_muted_handoff(void) {
    set_ads("0.5");
    float p = 0;
    camera_reset_for_tests();
    tb[0x94 / 4] = 0; tb[0x98 / 4] = 0;
    CHECK(!camera_mouse_to_stick(), "no hand-off at start");
    static const uint32_t muted[] = {0x00, 0x10, 0x01, 0x02, 0x11, 0x13};
    for (size_t j = 0; j < sizeof muted / sizeof *muted; ++j) {
        const uint64_t before = camera_stats().muted_frames;
        CHECK(tframe(7, 0, 0, 0.0f, muted[j], 1, &p) == 0 && p == 0, "muted %#x applies nothing", muted[j]);
        CHECK(camera_mouse_to_stick(), "muted %#x hands the mouse to the stick", muted[j]);
        CHECK(camera_stats().muted_frames == before + 1 && camera_stats().blacksight_frames == 0 &&
                  camera_stats().focus_frames == 0, "muted %#x counted as muted only", muted[j]);
    }
    /* b[2] is never traced (instrument gap, NM-5B) and the stick-steered conclusion does not
     * depend on it: a non-zero third weight must not break the hand-off. */
    tframe(7, 0, 0, 0.0f, 0x00, 0, &p);
    tb[2] = 1.0f; bridge_pending = 1;
    float x2 = 0;
    camera_hook(7, (uintptr_t)tb, (uintptr_t)tin, &x2, CAMERA_AXIS_YAW);
    CHECK(x2 == 0.0f && camera_mouse_to_stick(), "third weight does not break the hand-off");
    tb[2] = 0;
    static const struct { float w0, w1, a0; uint32_t flags; } closed[] = {
        {0, 1, 0.0f, 0x0c}, {0, 0, 0.0f, 0x2c}, {0, 0, 0.0f, 0x110}, {0, 0, 0.475f, 0x00},
        {0.01f, 0, 0.0f, 0x00}, {0, 0.01f, 0.0f, 0x10}, {0, 0, 0.0f, 0x400}, {0, 0, 0.0f, 0x1c},
    };
    for (size_t j = 0; j < sizeof closed / sizeof *closed; ++j) {
        CHECK(tframe(7, closed[j].w0, closed[j].w1, closed[j].a0, closed[j].flags, 1, &p) == 0 &&
                  !camera_mouse_to_stick(), "closed case %zu stays a plain rejection", j);
    }
    camera_reset_for_tests();
    tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p);
    for (int k = 0; k < 4; ++k)
        CHECK(tframe(7, 0, 0, 0.0f, 0x10, 1, &p) == 0, "monocular window frame %d applies nothing", k);
    CHECK(camera_mouse_to_stick(), "hand-off active while the view holds");
    sleep_ms(130);
    CHECK(!camera_mouse_to_stick(), "hand-off expires 0.1 s after the last muted update");
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0.01f && !camera_mouse_to_stick(),
          "settled look after the view: applied 1x, hand-off cleared");
    CHECK(tframe(7, 0, 1, AIM_A0, 0x2c, 1, &p) == 0.005f, "ADS right after the view still applies");
    tframe(7, 0, 0, 0.0f, 0x00, 1, &p);
    CHECK(tframe(7, 1, 0, LOOK_A0, 0x0c, 1, &p) == 0.01f && !camera_mouse_to_stick(),
          "look after a single muted frame re-applies without residue");
}

/* Activation is an exact developer value; anything else keeps the legacy path. */
static void test_activation_modes(void) {
    set_config("runtime-camera-test-missing.ini"); /* no saved choice: the variable alone decides */
    set_mode(NULL);               CHECK(!runtime_camera_requested(), "unset: off");
    set_mode("");                 CHECK(!runtime_camera_requested(), "empty: off");
    set_mode("true");             CHECK(!runtime_camera_requested(), "unknown value: off");
    set_mode("0");                CHECK(!runtime_camera_requested(), "0: off");
    set_mode("1");                CHECK(runtime_camera_requested(), "1: experimental motion");
    unsigned char unknown[1] = {0}, stubs[CAMERA_STUB_AREA];
    unavailable_reason[0] = 0;
    CHECK(!runtime_camera_setup(unknown, sizeof unknown, stubs, sizeof stubs) && !adapter_set,
          "unsupported image must leave the legacy mouse in charge");
    CHECK(unavailable_reason[0] != 0, "the refusal reaches F1 > Controls");
    set_mode("trace");            CHECK(runtime_camera_requested(), "trace: stubs for measurement");
    set_mode(NULL);
}

int main(void) {
    test_activation_modes();
    test_saved_mode();
    test_known_answers();
    test_install();
    test_install_look_site();
    test_look_action();
    test_stub_abi();
    test_orphans();
    test_transitions();
    test_blacksight();
    test_focus_zoom_handoff();
    test_focus_blend_protections();
    test_scripted_muted_handoff();
    test_native_idle();
    test_stick_ownership();
    test_moving_weapon_entry();
    test_throw_aim();
    test_live_ads();
    if (failures) { printf("runtime_camera: %d failure(s)\n", failures); return 1; }
    printf("runtime_camera: all checks passed\n");
    return 0;
}
