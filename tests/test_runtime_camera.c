/* NM-4 native mouse camera adapter: production code under test (src/runtime_camera.c).
 *
 * The real executable is never needed: a synthetic image is laid out with the verified call
 * sites, and a test-only build table hashes that synthetic content, so verification, the
 * no-partial-install rule and the production stub are all exercised on real machine code.
 * Mutations: wrong signature accepted, a register corrupted by the stub, double consumption. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* setenv */
#endif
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
    bridge_pending = 1; bridge_yaw = 0.25f; bridge_pitch = -0.125f; bridge_takes = 0; target_calls = 0;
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
    call_through(page, 1.5f, &r);
    CHECK(target_calls == 1 && target_xmm0 == 1.5f && bridge_last_allowed == 0 && bridge_pending == 0, "gate closed: discarded, not queued");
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

/* ---- Verification and install on a synthetic image ---- */
enum { IMG = 0x10000, YAW_SITE = 0x2000, YAW_TGT = 0x1000, PITCH_SITE = 0x3000, PITCH_TGT = 0x1800 };
static void put_call(unsigned char *img, uint64_t site, uint64_t target) {
    img[site] = 0xe8;
    const int32_t rel = (int32_t)((int64_t)target - (int64_t)(site + 5));
    memcpy(img + site + 1, &rel, 4);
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
    CameraBuild b = {"synthetic", ranges, 2, sites, 2};
    CHECK(camera_verify(&b, img, IMG, NULL) == CAMERA_OK, "synthetic verifies");

    /* mutation: one flipped byte inside a hashed range */
    img[0x8010] ^= 1;
    size_t failed = 99;
    CHECK(camera_verify(&b, img, IMG, &failed) == CAMERA_HASH_MISMATCH && failed == 1, "flipped byte rejected");
    img[0x8010] ^= 1;
    /* mutation: call site retargeted (outside hashed ranges: the call check alone must catch it) */
    CameraCallSite moved[2] = {{0x9000, YAW_TGT, CAMERA_AXIS_YAW}, sites[1]};
    put_call(img, 0x9000, YAW_TGT + 16);
    CameraBuild bm = {"moved", ranges, 2, moved, 2};
    CHECK(camera_verify(&bm, img, IMG, NULL) == CAMERA_CALL_MISMATCH, "retargeted call rejected");
    img[0x9000] = 0x90;
    CHECK(camera_verify(&bm, img, IMG, NULL) == CAMERA_CALL_MISMATCH, "non-call opcode rejected");
    exec_free(img, IMG + CAMERA_STUB_AREA);
    free(copy);
}

/* SHA-256 known answers through the production verifier; references from Python hashlib. */
static void test_known_answers(void) {
    static const unsigned char abc[3] = {'a', 'b', 'c'};
    CameraRange r = {0, 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"};
    CameraBuild b = {"kat", &r, 1, NULL, 0};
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
        CameraBuild bb = {"len", &rr, 1, NULL, 0};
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

/* Activation is an exact developer value; anything else keeps the legacy path. */
static void test_activation_modes(void) {
    set_mode(NULL);               CHECK(!runtime_camera_requested(), "unset: off");
    set_mode("");                 CHECK(!runtime_camera_requested(), "empty: off");
    set_mode("true");             CHECK(!runtime_camera_requested(), "unknown value: off");
    set_mode("0");                CHECK(!runtime_camera_requested(), "0: off");
    set_mode("1");                CHECK(runtime_camera_requested(), "1: experimental motion");
    unsigned char unknown[1] = {0}, stubs[CAMERA_STUB_AREA];
    CHECK(!runtime_camera_setup(unknown, sizeof unknown, stubs, sizeof stubs) && !adapter_set,
          "unsupported image must leave the legacy mouse in charge");
    set_mode("trace");            CHECK(runtime_camera_requested(), "trace: stubs for measurement");
    set_mode(NULL);
}

int main(void) {
    test_activation_modes();
    test_known_answers();
    test_install();
    test_stub_abi();
    test_orphans();
    if (failures) { printf("runtime_camera: %d failure(s)\n", failures); return 1; }
    printf("runtime_camera: all checks passed\n");
    return 0;
}
