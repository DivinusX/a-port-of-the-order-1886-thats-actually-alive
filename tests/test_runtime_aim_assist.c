/* NM-5AB-R4A live conventional Aim Assist: production code under test (src/runtime_aim_assist.c, with
 * src/runtime_camera.c for the shared verification and the native-motion evidence).
 *
 * The real executable is never needed: a synthetic guest reader with the exact verified instruction
 * bytes is hashed by a test-only build, patched by the production installer and executed, so the
 * no-partial-install rule, the flag-only stub and the live decision all run on real machine code. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static void *exec_alloc(size_t n) { return VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); }
#else
#include <sys/mman.h>
static void *exec_alloc(size_t n) { void *p = mmap(NULL, n, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? NULL : p; }
#endif
#include "gpu/ps4gpu.h"
#include "runtime_aim_assist.h"

static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- GPU-library bridge stubs ---- */
static int bridge_mode = AIM_ASSIST_AUTO, bridge_native_active, installed_calls;
static uint32_t bridge_status;
static char installed_problem[64];
int ps4gpu_aim_assist_mode(void) { return bridge_mode; }
void ps4gpu_aim_assist_report(uint32_t status) { bridge_status = status; }
void ps4gpu_aim_assist_installed(const char *problem) {
    installed_calls++;
    snprintf(installed_problem, sizeof installed_problem, "%s", problem ? problem : "");
}
int ps4gpu_native_mouse_active(void) { return bridge_native_active; }
/* The camera adapter's bridge (linked for camera_verify and the native evidence). */
static float take_yaw, take_pitch;
static int take_pending;
void ps4gpu_native_mouse_set_adapter(int live) { (void)live; }
void ps4gpu_native_mouse_configure(double y, double p) { (void)y; (void)p; }
void ps4gpu_native_mouse_set_observe(int on) { (void)on; }
void ps4gpu_native_mouse_unavailable(const char *reason) { (void)reason; }
float ps4gpu_native_mouse_ads_scale(void) { return 0.6f; }
int ps4gpu_native_mouse_take(int allowed, double now, float *yaw, float *pitch) {
    (void)now;
    const int had = take_pending;
    take_pending = 0;
    if (!had || !allowed) { *yaw = 0; *pitch = 0; return 0; }
    *yaw = take_yaw; *pitch = take_pitch;
    return 1;
}

/* ---- Stub ABI harness ---- */
typedef struct {
    uint64_t rbx, rbp, r12, r13, r14, r15, rcx, rdx, rsi, rdi, r8, r9, r10, r11, rax, flags;
    unsigned char xmm[16][16];
} AimRegs;
unsigned char xmm_in[16][16];
/* Calls `stub` (rdi) with every GPR and xmm register holding a known value and records them all,
 * plus RFLAGS, after the return into `out` (rsi). EXTRA is 8 when the call must happen with the
 * stack SysV-aligned and 0 when it is 8 bytes off (the reader can be reached either way). */
#define STUB_THROUGH(NAME, EXTRA, SLOT)                                                            \
    ".text\n.globl " NAME "\n" NAME ":\n"                                                      \
    "  push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"                     \
    "  push %rsi; push %rdi\n"                                                                 \
    "  sub $" EXTRA ", %rsp\n"                                                                 \
    "  movabs $0x1111111111111111, %rbx; movabs $0x2222222222222222, %rbp\n"                    \
    "  movabs $0x3333333333333333, %r12; movabs $0x4444444444444444, %r13\n"                    \
    "  movabs $0x5555555555555555, %r14; movabs $0x6666666666666666, %r15\n"                    \
    "  movabs $0xA0A0A0A0A0A0A0A0, %rax; movabs $0xC1C1C1C1C1C1C1C1, %rcx\n"                    \
    "  movabs $0xA2A2A2A2A2A2A2A2, %rdx; movabs $0xA6A6A6A6A6A6A6A6, %rsi\n"                    \
    "  movabs $0xA7A7A7A7A7A7A7A7, %rdi; movabs $0xA8A8A8A8A8A8A8A8, %r8\n"                     \
    "  movabs $0xA9A9A9A9A9A9A9A9, %r9;  movabs $0xAAAAAAAAAAAAAAAA, %r10\n"                    \
    "  movabs $0xABABABABABABABAB, %r11\n"                                                     \
    "  movdqu xmm_in+0(%rip), %xmm0;    movdqu xmm_in+16(%rip), %xmm1\n"                        \
    "  movdqu xmm_in+32(%rip), %xmm2;   movdqu xmm_in+48(%rip), %xmm3\n"                        \
    "  movdqu xmm_in+64(%rip), %xmm4;   movdqu xmm_in+80(%rip), %xmm5\n"                        \
    "  movdqu xmm_in+96(%rip), %xmm6;   movdqu xmm_in+112(%rip), %xmm7\n"                       \
    "  movdqu xmm_in+128(%rip), %xmm8;  movdqu xmm_in+144(%rip), %xmm9\n"                       \
    "  movdqu xmm_in+160(%rip), %xmm10; movdqu xmm_in+176(%rip), %xmm11\n"                      \
    "  movdqu xmm_in+192(%rip), %xmm12; movdqu xmm_in+208(%rip), %xmm13\n"                      \
    "  movdqu xmm_in+224(%rip), %xmm14; movdqu xmm_in+240(%rip), %xmm15\n"                      \
    "  call *" SLOT "(%rsp)\n"                                                                 \
    "  pushfq\n  push %rax\n"                                                                  \
    "  mov 16+8+" SLOT "(%rsp), %rax\n" /* out */                                              \
    "  mov %rbx, 0(%rax); mov %rbp, 8(%rax); mov %r12, 16(%rax); mov %r13, 24(%rax)\n"         \
    "  mov %r14, 32(%rax); mov %r15, 40(%rax); mov %rcx, 48(%rax); mov %rdx, 56(%rax)\n"       \
    "  mov %rsi, 64(%rax); mov %rdi, 72(%rax); mov %r8, 80(%rax); mov %r9, 88(%rax)\n"         \
    "  mov %r10, 96(%rax); mov %r11, 104(%rax)\n"                                              \
    "  pop %rbx; mov %rbx, 112(%rax)\n  pop %rbx; mov %rbx, 120(%rax)\n"                       \
    "  movdqu %xmm0, 128(%rax);  movdqu %xmm1, 144(%rax);  movdqu %xmm2, 160(%rax)\n"         \
    "  movdqu %xmm3, 176(%rax);  movdqu %xmm4, 192(%rax);  movdqu %xmm5, 208(%rax)\n"         \
    "  movdqu %xmm6, 224(%rax);  movdqu %xmm7, 240(%rax);  movdqu %xmm8, 256(%rax)\n"         \
    "  movdqu %xmm9, 272(%rax);  movdqu %xmm10, 288(%rax); movdqu %xmm11, 304(%rax)\n"        \
    "  movdqu %xmm12, 320(%rax); movdqu %xmm13, 336(%rax); movdqu %xmm14, 352(%rax)\n"        \
    "  movdqu %xmm15, 368(%rax)\n"                                                             \
    "  add $" EXTRA ", %rsp\n"                                                                 \
    "  pop %rdi; pop %rsi\n"                                                                   \
    "  pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx\n"                           \
    "  ret\n"
__asm__(STUB_THROUGH("stub_through_aligned", "8", "8"));
__asm__(STUB_THROUGH("stub_through_offset", "0", "0"));
__attribute__((sysv_abi)) void stub_through_aligned(void *stub, AimRegs *out);
__attribute__((sysv_abi)) void stub_through_offset(void *stub, AimRegs *out);

/* Trashes every SysV caller-saved register, as the guest hook may. */
__attribute__((sysv_abi)) void clobber_caller_saved(void);
__asm__(".text\n.globl clobber_caller_saved\nclobber_caller_saved:\n"
        "  mov $0xdead, %eax; mov %rax, %rcx; mov %rax, %rdx; mov %rax, %rsi; mov %rax, %rdi\n"
        "  mov %rax, %r8; mov %rax, %r9; mov %rax, %r10; mov %rax, %r11\n"
        "  pxor %xmm0, %xmm0; pxor %xmm1, %xmm1; pxor %xmm2, %xmm2; pxor %xmm3, %xmm3\n"
        "  pxor %xmm4, %xmm4; pxor %xmm5, %xmm5; pxor %xmm6, %xmm6; pxor %xmm7, %xmm7\n"
        "  pxor %xmm8, %xmm8; pxor %xmm9, %xmm9; pxor %xmm10, %xmm10; pxor %xmm11, %xmm11\n"
        "  pxor %xmm12, %xmm12; pxor %xmm13, %xmm13; pxor %xmm14, %xmm14; pxor %xmm15, %xmm15\n"
        "  ret\n");

static uint64_t hook_settings, hook_owner;
static int hook_result, hook_calls, hook_aligned;
__attribute__((sysv_abi)) static int recording_hook(uint64_t settings, uint64_t owner) {
    hook_calls++;
    hook_settings = settings;
    hook_owner = owner;
    hook_aligned = ((uintptr_t)__builtin_frame_address(0) & 15) == 0; /* rbp after push: rsp was aligned at the call */
    clobber_caller_saved();
    return hook_result;
}

static void test_stub_abi(unsigned char *page) {
    CHECK(aim_assist_emit_stub(page, AIM_ASSIST_STUB_BYTES, 4, (uintptr_t)recording_hook) == 0, "rsp refused as the settings register");
    CHECK(aim_assist_emit_stub(page, AIM_ASSIST_STUB_BYTES, 5, (uintptr_t)recording_hook) == 0, "rbp refused as the settings register");
    const size_t n = aim_assist_emit_stub(page, AIM_ASSIST_STUB_BYTES, 1, (uintptr_t)recording_hook);
    CHECK(n > 0 && n <= AIM_ASSIST_STUB_BYTES, "stub size %zu", n);
    CHECK(aim_assist_emit_stub(page, n - 1, 1, (uintptr_t)recording_hook) == 0, "capacity overflow must refuse");
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 16; j++) xmm_in[i][j] = (unsigned char)(i * 16 + j + 1);
    for (int variant = 0; variant < 2; variant++)
        for (int result = 0; result < 2; result++) {
            AimRegs r;
            memset(&r, 0, sizeof r);
            hook_result = result; hook_calls = 0; hook_aligned = 0;
            (variant ? stub_through_offset : stub_through_aligned)(page, &r);
            CHECK(hook_calls == 1, "hook called once");
            CHECK(hook_aligned, "hook stack aligned (variant %d)", variant);
            CHECK(hook_settings == 0xC1C1C1C1C1C1C1C1ull && hook_owner == 0x1111111111111111ull,
                  "hook gets the settings register (rcx) and the input owner (rbx)");
            CHECK(r.rbx == 0x1111111111111111ull && r.rbp == 0x2222222222222222ull && r.r12 == 0x3333333333333333ull &&
                  r.r13 == 0x4444444444444444ull && r.r14 == 0x5555555555555555ull && r.r15 == 0x6666666666666666ull,
                  "callee-saved preserved");
            CHECK(r.rax == 0xA0A0A0A0A0A0A0A0ull && r.rcx == 0xC1C1C1C1C1C1C1C1ull && r.rdx == 0xA2A2A2A2A2A2A2A2ull &&
                  r.rsi == 0xA6A6A6A6A6A6A6A6ull && r.rdi == 0xA7A7A7A7A7A7A7A7ull && r.r8 == 0xA8A8A8A8A8A8A8A8ull &&
                  r.r9 == 0xA9A9A9A9A9A9A9A9ull && r.r10 == 0xAAAAAAAAAAAAAAAAull && r.r11 == 0xABABABABABABABABull,
                  "every caller-saved GPR restored (the guest's rax is live after the reader)");
            CHECK(!memcmp(r.xmm, xmm_in, sizeof xmm_in), "xmm0-15 restored");
            const int zf = (r.flags >> 6) & 1;
            CHECK(zf == !result, "ZF %d for hook result %d (je copies the terms only when the hook returns 0)", zf, result);
        }
}

/* ---- Synthetic reader, patched by the production installer ---- */
/* testb $0x4,0xfc(%rcx); je +13; mov $1,%eax; ret; nop x7; mov $0,%eax; ret
 * Returns 1 where the guest would zero the terms (Aim Assist off) and 0 where it copies them. */
static const unsigned char reader[28] = {0xf6, 0x81, 0xfc, 0x00, 0x00, 0x00, 0x04, 0x74, 0x0d, 0xb8, 0x01, 0x00, 0x00, 0x00,
                                         0xc3, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0xb8, 0x00, 0x00, 0x00, 0x00, 0xc3};
static const char reader_sha[] = "490d5f3e939d88d9d1bd8d2dc1b532529840982629982a987e27bb9c79b36d61";
static const char reader_tail_sha[] = "a6a8dfcf2400ee3f5e545354e25afd1741a2c9d2abbce1ab04f16864c638eadf";
enum { IMG = 0x1000, AT = 0x100 };

/* Calls the reader like FUN_00ae83c0: settings in rcx, the input owner in rbx. */
__attribute__((sysv_abi)) int call_reader(void *fn, uint64_t settings, uint64_t owner);
__asm__(".text\n.globl call_reader\ncall_reader:\n"
        "  push %rbx\n  mov %rdx, %rbx\n  mov %rsi, %rcx\n  call *%rdi\n  pop %rbx\n  ret\n");

static unsigned char settings_obj[0x100];
static unsigned char owner_obj[0xd00];
static void set_profile(uint32_t profile) { memcpy(owner_obj + 0x958 + 0x314, &profile, sizeof profile); }
static int run(unsigned char *img) { return call_reader(img + AT, (uintptr_t)settings_obj, (uintptr_t)owner_obj); }

static void test_install_and_live_decision(unsigned char *img) {
    memset(img, 0xcc, 2 * IMG);
    memcpy(img + AT, reader, sizeof reader);
    const CameraRange full = {AT, sizeof reader, reader_sha};
    const AimAssistBuild build = {{"synthetic", &full, 1, NULL, 0, 0}, {AT, {0xf6, 0x81, 0xfc, 0x00, 0x00, 0x00, 0x04, 0x74, 0x0d}, 1}};
    unsigned char before[2 * IMG];

    /* Unpatched: the game's own bit decides. */
    settings_obj[0xfc] = 0x00; CHECK(run(img) == 0, "unpatched: stock On copies the terms");
    settings_obj[0xfc] = 0x04; CHECK(run(img) == 1, "unpatched: stock Off zeroes them");

    /* Refusals write nothing. */
    memcpy(before, img, sizeof before);
    img[AT + 20] ^= 1;
    CHECK(aim_assist_install_build(&build, img, IMG, img + IMG, AIM_ASSIST_STUB_AREA) == CAMERA_HASH_MISMATCH, "changed code refused");
    img[AT + 20] ^= 1;
    CHECK(!memcmp(before, img, sizeof before), "hash refusal wrote nothing");
    const CameraRange tail = {AT + 9, sizeof reader - 9, reader_tail_sha};
    const AimAssistBuild moved = {{"moved", &tail, 1, NULL, 0, 0}, {AT, {0xf6, 0x81, 0xfc, 0x00, 0x00, 0x00, 0x04, 0x75, 0x0d}, 1}};
    CHECK(aim_assist_install_build(&moved, img, IMG, img + IMG, AIM_ASSIST_STUB_AREA) == CAMERA_CALL_MISMATCH, "other reader bytes refused");
    CHECK(aim_assist_install_build(&build, img, IMG, img + IMG, 16) == CAMERA_STUB_AREA_SMALL, "small stub area refused");
    CHECK(aim_assist_install_build(&build, img, AT + 8, img + IMG, AIM_ASSIST_STUB_AREA) == CAMERA_IMAGE_TOO_SMALL, "short image refused");
    CHECK(!memcmp(before, img, sizeof before), "no refusal wrote anything");
    /* The real table never matches this image. */
    unsigned char *blank = calloc(1, 0xae9000);
    CHECK(blank && aim_assist_install(blank, 0xae9000, img + IMG, AIM_ASSIST_STUB_AREA, NULL) == CAMERA_HASH_MISMATCH, "unknown executable refused");
    installed_calls = 0;
    CHECK(blank && runtime_aim_assist_setup(blank, 0xae9000, img + IMG, AIM_ASSIST_STUB_AREA) == 0 && installed_calls == 1 &&
          !strcmp(installed_problem, camera_status_name(CAMERA_HASH_MISMATCH)), "refusal reported to F1: '%s'", installed_problem);
    free(blank);
    CHECK(!memcmp(before, img, sizeof before), "unknown executable: nothing written");

    /* Install: call rel32 + 2-byte nop over the test only; the je stays. */
    CHECK(aim_assist_install_build(&build, img, IMG, img + IMG, AIM_ASSIST_STUB_AREA) == CAMERA_OK, "synthetic installs");
    int32_t rel;
    memcpy(&rel, img + AT + 1, 4);
    CHECK(img[AT] == 0xe8 && AT + 5 + rel == IMG && img[AT + 5] == 0x66 && img[AT + 6] == 0x90 &&
          img[AT + 7] == 0x74 && img[AT + 8] == 0x0d && !memcmp(img + AT + 9, reader + 9, sizeof reader - 9),
          "patch layout");

    /* Live decisions through the patched reader; nothing is restarted between them. */
    aim_assist_reset_for_tests();
    bridge_native_active = 0;
    settings_obj[0xfc] = 0x00; /* game setting On */
    set_profile(0x2c);         /* weapon aim outside cover */
    bridge_mode = AIM_ASSIST_AUTO; CHECK(run(img) == 0, "Auto, no device yet: the game's On stays");
    CHECK(bridge_status == (PS4GPU_AIM_SEEN | PS4GPU_AIM_STOCK_ON | PS4GPU_AIM_EFFECTIVE_ON | PS4GPU_AIM_IN_SCOPE), "status 0x%x", bridge_status);
    bridge_mode = AIM_ASSIST_OFF; CHECK(run(img) == 1, "Off applies at the next update");
    CHECK(bridge_status == (PS4GPU_AIM_SEEN | PS4GPU_AIM_STOCK_ON | PS4GPU_AIM_IN_SCOPE), "status 0x%x", bridge_status);
    bridge_mode = AIM_ASSIST_ON; settings_obj[0xfc] = 0x04; CHECK(run(img) == 0, "On overrides the game's Off");
    CHECK(settings_obj[0xfc] == 0x04, "the game's setting is never written");
    bridge_mode = 7; settings_obj[0xfc] = 0x04; CHECK(run(img) == 1, "an unknown mode behaves as Auto");
    settings_obj[0xfc] = 0x00;
    /* Out of scope: the game's own setting, whatever the mode. */
    static const uint32_t protected_profiles[] = {0x0c, 0x0f, 0x1c, 0x11c, 0x3c, 0x8c};
    for (size_t i = 0; i < sizeof protected_profiles / sizeof *protected_profiles; i++) {
        set_profile(protected_profiles[i]);
        bridge_mode = AIM_ASSIST_OFF; settings_obj[0xfc] = 0x00;
        CHECK(run(img) == 0 && !(bridge_status & PS4GPU_AIM_IN_SCOPE), "Off keeps the game's On for 0x%x", protected_profiles[i]);
        bridge_mode = AIM_ASSIST_ON; settings_obj[0xfc] = 0x04;
        CHECK(run(img) == 1, "On keeps the game's Off for 0x%x", protected_profiles[i]);
    }
    settings_obj[0xfc] = 0x00;
    static const uint32_t aim_profiles[] = {0x2c, 0x2f, 0x6c, 0xac, 0x12c};
    for (size_t i = 0; i < sizeof aim_profiles / sizeof *aim_profiles; i++) {
        set_profile(aim_profiles[i]);
        bridge_mode = AIM_ASSIST_OFF;
        CHECK(run(img) == 1 && (bridge_status & PS4GPU_AIM_IN_SCOPE), "Off applies in weapon aim 0x%x", aim_profiles[i]);
    }

    /* Auto follows the native mouse only while it is the live camera input. */
    set_profile(0x2c);
    bridge_mode = AIM_ASSIST_AUTO;
    aim_assist_note_native(10.0, 0.02f, 0.0f);
    bridge_native_active = 1;
    CHECK(run(img) == 1 && (bridge_status & PS4GPU_AIM_NATIVE_OWNS) && (bridge_status & PS4GPU_AIM_NATIVE_LIVE), "Auto + native mouse: off");
    settings_obj[0xfc] = 0x04; CHECK(run(img) == 1, "Auto + native mouse with the game's Off: off");
    settings_obj[0xfc] = 0x00;
    bridge_native_active = 0; /* switched to legacy in F1, or the mouse released */
    CHECK(run(img) == 0 && (bridge_status & PS4GPU_AIM_NATIVE_OWNS) && !(bridge_status & PS4GPU_AIM_NATIVE_LIVE),
          "Auto + legacy mouse (or released): the game's On; the mouse is still the last device");
    bridge_native_active = 1;
    aim_assist_note_controller(11.0, 0, 1);
    CHECK(run(img) == 0 && (bridge_status & PS4GPU_AIM_CONTROLLER_OWNS), "Auto + controller: the game's On");
    bridge_mode = AIM_ASSIST_OFF; CHECK(run(img) == 1, "Off + controller: off");
    bridge_mode = AIM_ASSIST_AUTO; settings_obj[0xfc] = 0x04; CHECK(run(img) == 1, "Auto + controller: the game's Off");
    settings_obj[0xfc] = 0x00;
    bridge_native_active = 0;
}

static void test_policy(void) {
    CHECK(aim_assist_in_scope(0x2c, 0) && aim_assist_in_scope(0x6c, 0) && aim_assist_in_scope(0xac, 0) &&
          aim_assist_in_scope(0x2f, 0) && aim_assist_in_scope(0x12c, 0), "weapon aim profiles");
    CHECK(!aim_assist_in_scope(0x0c, 0) && !aim_assist_in_scope(0x1c, 0) && !aim_assist_in_scope(0x11c, 0) &&
          !aim_assist_in_scope(0x3c, 0) && !aim_assist_in_scope(0x8c, 0) && !aim_assist_in_scope(0, 0),
          "look, throw, Blacksight, restricted and cover without aim are out of scope");
    CHECK(!aim_assist_in_scope(0x2c, 1), "Blacksight hand-off is out of scope");
    for (int stock = 0; stock < 2; stock++)
        for (int native = 0; native < 2; native++) {
            CHECK(aim_assist_disabled(AIM_ASSIST_OFF, stock, 1, native) == 1, "Off");
            CHECK(aim_assist_disabled(AIM_ASSIST_ON, stock, 1, native) == 0, "On");
            CHECK(aim_assist_disabled(AIM_ASSIST_AUTO, stock, 1, native) == (native || stock), "Auto stock %d native %d", stock, native);
            for (int mode = 0; mode < 3; mode++)
                CHECK(aim_assist_disabled(mode, stock, 0, native) == stock, "out of scope keeps the game's setting");
        }
}

static void test_ownership(void) {
    aim_assist_reset_for_tests();
    CHECK(aim_assist_owner() == AIM_OWNER_NONE, "nobody owns at start");
    /* Stick drift, however long, and short flicks never claim. */
    for (int i = 0; i < 200; i++) aim_assist_note_controller(1.0 + i * 0.01, 40, 0);
    aim_assist_note_controller(4.00, 70, 0);
    aim_assist_note_controller(4.05, 70, 0);
    aim_assist_note_controller(4.06, 20, 0);
    CHECK(aim_assist_owner() == AIM_OWNER_NONE, "drift and a 50 ms flick do not claim");
    /* Tiny native motion and motion spread past the window do not claim. */
    aim_assist_note_native(5.0, 0.004f, 0.0f);
    aim_assist_note_native(5.1, 0.0f, -0.004f);
    aim_assist_note_native(5.5, 0.004f, 0.0f);
    CHECK(aim_assist_owner() == AIM_OWNER_NONE, "jitter does not claim");
    aim_assist_note_native(5.6, 0.005f, 0.004f);
    CHECK(aim_assist_owner() == AIM_OWNER_NATIVE, "deliberate native motion claims");
    /* Drift keeps the native owner; a held stick past half travel claims for the controller. */
    for (int i = 0; i < 100; i++) aim_assist_note_controller(6.0 + i * 0.01, 50, 0);
    CHECK(aim_assist_owner() == AIM_OWNER_NATIVE, "drift never takes it back");
    aim_assist_note_controller(8.00, 90, 0);
    aim_assist_note_controller(8.05, 90, 0);
    CHECK(aim_assist_owner() == AIM_OWNER_NATIVE, "not yet: under 80 ms");
    aim_assist_note_controller(8.09, 90, 0);
    CHECK(aim_assist_owner() == AIM_OWNER_CONTROLLER, "held stick claims");
    aim_assist_note_controller(8.10, 0, 0);
    aim_assist_note_native(9.0, 0.02f, 0.0f);
    CHECK(aim_assist_owner() == AIM_OWNER_NATIVE, "mouse back");
    /* A button press claims once; a button held down does not keep claiming. */
    aim_assist_note_controller(9.5, 0, 1);
    CHECK(aim_assist_owner() == AIM_OWNER_CONTROLLER, "button press claims");
    aim_assist_note_native(9.6, 0.02f, 0.0f);
    for (int i = 0; i < 50; i++) aim_assist_note_controller(9.7 + i * 0.01, 0, 1);
    CHECK(aim_assist_owner() == AIM_OWNER_NATIVE, "a held button does not oscillate the owner");
}

/* The adapter's applied motion is the native evidence (src/runtime_camera.c camera_hook). */
static void test_camera_evidence(void) {
    aim_assist_reset_for_tests();
    camera_reset_for_tests();
    float state[0xa4 / 4] = {1, 0, 0};
    uint32_t input[0x318 / 4] = {0};
    input[0x314 / 4] = 0x0c;
    float step = 0;
    take_pending = 1; take_yaw = 0.002f; take_pitch = 0.0f;
    camera_hook(0x1000, (uintptr_t)state, (uintptr_t)input, &step, CAMERA_AXIS_YAW);
    CHECK(aim_assist_owner() == AIM_OWNER_NONE, "one small step is not enough");
    take_pending = 1; take_yaw = 0.02f;
    camera_hook(0x1000, (uintptr_t)state, (uintptr_t)input, &step, CAMERA_AXIS_YAW);
    CHECK(aim_assist_owner() == AIM_OWNER_NATIVE, "applied native motion claims");
    aim_assist_reset_for_tests();
    state[0] = 0.5f; state[1] = 0.25f; /* not a look, aim or admitted blend: discarded */
    take_pending = 1; take_yaw = 0.5f;
    camera_hook(0x2000, (uintptr_t)state, (uintptr_t)input, &step, CAMERA_AXIS_YAW);
    CHECK(aim_assist_owner() == AIM_OWNER_NONE, "discarded motion (menus, Blacksight, scripted) never claims");
}

/* The install order (src/probe.c: Aim Assist, then the camera adapter) holds only while the bytes
 * the override patches lie outside every range and call site the camera adapter verifies. */
static void test_coexists_with_camera_adapter(void) {
    for (size_t a = 0; a < aim_assist_build_count; a++) {
        const AimAssistSite *s = &aim_assist_builds[a].reader;
        for (size_t c = 0; c < camera_build_count; c++) {
            const CameraBuild *b = &camera_builds[c];
            for (size_t i = 0; i < b->range_count; i++)
                CHECK(s->site + 7 <= b->ranges[i].offset || s->site >= b->ranges[i].offset + b->ranges[i].length,
                      "reader 0x%llx inside camera range 0x%llx", (unsigned long long)s->site, (unsigned long long)b->ranges[i].offset);
            for (size_t i = 0; i < b->site_count; i++)
                CHECK(s->site + 7 <= b->sites[i].site || s->site >= b->sites[i].site + 5, "reader overlaps a camera call site");
            CHECK(!b->look_site || s->site + 7 <= b->look_site || s->site >= b->look_site + 5, "reader overlaps the camera look site");
        }
    }
}

int main(void) {
    unsigned char *page = exec_alloc(1 << 16);
    CHECK(page != NULL, "executable memory");
    if (!page) return 1;
    test_stub_abi(page);
    test_install_and_live_decision(page + 0x4000);
    test_policy();
    test_ownership();
    test_camera_evidence();
    test_coexists_with_camera_adapter();
    if (failures) {
        printf("runtime aim assist: %d failure(s)\n", failures);
        return 1;
    }
    puts("PASS: runtime aim assist (stub ABI, verified install, live Off/Auto/On, scope, ownership)");
    return 0;
}
