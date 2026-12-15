/* Guest ABI boundary (Issue #109, native mouse research): host functions that guest code reaches must
 * honour the SysV x86-64 contract on both hosts. Linux is a SysV host; Windows is an MS x64 host,
 * where these functions are compiled with ABI (sysv_abi) and call MS x64 code (CRT, SDL) internally.
 *
 * abi_probe is a hand-written SysV caller: it loads sentinels into every SysV callee-saved register
 * (rbx, rbp, r12-r15), calls the production function with a 16-byte aligned stack exactly as a guest
 * call site would, then records those registers and the stack pointer. MXCSR and the x87 control
 * word (callee-saved control bits in SysV) are checked around the call.
 *
 * Functions under test (production code, unchanged):
 *   isa_emulate     (src/isa_emulate.c)  - the host function the generated guest stubs call
 *   pad_read_state  (src/runtime_pad.c)  - the guest's scePadReadState, including the mouse merge;
 *                                          built when ABI_TEST_PAD is defined (needs SDL3)
 * The future native camera adapter's guest entry gets a case here before it can land. */
#define _GNU_SOURCE
#include <assert.h>
#include <immintrin.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef ABI_TEST_PAD
#include <unistd.h>
#include "../src/runtime_pad.c"
#ifdef _WIN32
#define setenv(name, value, overwrite) _putenv_s(name, value)
#endif
#endif
#include "isa_emulate.h"

/* saved: [0..5] rbx rbp r12 r13 r14 r15 after the call, [6] rsp before, [7] rsp after. */
uint64_t ABI abi_probe(const void *fn, uint64_t a0, uint64_t a1, uint64_t *saved);
__asm__(
    ".text\n"
    ".globl abi_probe\n"
#ifdef __ELF__
    ".type abi_probe, @function\n"
#endif
    "abi_probe:\n"
    "  push %rbx\n  push %rbp\n  push %r12\n  push %r13\n  push %r14\n  push %r15\n"
    "  push %rcx\n"                          /* 7 pushes: rsp is 16-byte aligned at the call */
    "  mov %rdi, %rax\n  mov %rsi, %rdi\n  mov %rdx, %rsi\n"
    "  movabs $0x1111111111111111, %rbx\n  movabs $0x2222222222222222, %rbp\n"
    "  movabs $0x3333333333333333, %r12\n  movabs $0x4444444444444444, %r13\n"
    "  movabs $0x5555555555555555, %r14\n  movabs $0x6666666666666666, %r15\n"
    "  mov %rsp, 48(%rcx)\n"
    "  call *%rax\n"
    "  mov %rsp, %r11\n  pop %rcx\n  mov %r11, 56(%rcx)\n"
    "  mov %rbx, 0(%rcx)\n  mov %rbp, 8(%rcx)\n  mov %r12, 16(%rcx)\n"
    "  mov %r13, 24(%rcx)\n  mov %r14, 32(%rcx)\n  mov %r15, 40(%rcx)\n"
    "  pop %r15\n  pop %r14\n  pop %r13\n  pop %r12\n  pop %rbp\n  pop %rbx\n"
    "  ret\n");

/* Negative control: a callee that breaks the contract (clobbers r12) must be detected by abi_probe. */
uint64_t ABI abi_bad_callee(uint64_t a0, uint64_t a1);
__asm__(
    ".text\n"
    ".globl abi_bad_callee\n"
#ifdef __ELF__
    ".type abi_bad_callee, @function\n"
#endif
    "abi_bad_callee:\n"
    "  xor %r12d, %r12d\n  mov %rdi, %rax\n  ret\n");

static unsigned checks;

static uint64_t call_checked(const char *what, const void *fn, uint64_t a0, uint64_t a1) {
    static const uint64_t sentinel[6] = {0x1111111111111111ull, 0x2222222222222222ull, 0x3333333333333333ull,
                                         0x4444444444444444ull, 0x5555555555555555ull, 0x6666666666666666ull};
    static const char *names[6] = {"rbx", "rbp", "r12", "r13", "r14", "r15"};
    uint64_t saved[8] = {0};
    const unsigned csr = 0x1f80u | 0x8040u /* FTZ+DAZ */ | 0x2000u /* round down */;
    const unsigned old_csr = _mm_getcsr();
    uint16_t fcw = 0x027f, fcw_after = 0; /* 53-bit precision, all exceptions masked */
    __asm__ volatile("fldcw %0" : : "m"(fcw));
    _mm_setcsr(csr);
    const uint64_t r = abi_probe(fn, a0, a1, saved);
    const unsigned csr_after = _mm_getcsr();
    _mm_setcsr(old_csr);
    __asm__ volatile("fnstcw %0" : "=m"(fcw_after));
    uint16_t fcw_default = 0x037f;
    __asm__ volatile("fldcw %0" : : "m"(fcw_default));
    for (int i = 0; i < 6; ++i)
        if (saved[i] != sentinel[i]) {
            fprintf(stderr, "FAIL: %s clobbered callee-saved %s (%016llx)\n", what, names[i], (unsigned long long)saved[i]);
            assert(0);
        }
    if (saved[6] != saved[7]) {
        fprintf(stderr, "FAIL: %s unbalanced stack (%llx != %llx)\n", what, (unsigned long long)saved[6],
                (unsigned long long)saved[7]);
        assert(0);
    }
    if (csr_after != csr || fcw_after != fcw) {
        fprintf(stderr, "FAIL: %s changed MXCSR %#x->%#x or x87 CW %#x->%#x\n", what, csr, csr_after, fcw, fcw_after);
        assert(0);
    }
    checks++;
    return r;
}

static void test_isa_emulate(void) {
    IsaSite s;
    memset(&s, 0, sizeof s);
    s.kind = ISA_BLSR;
    s.width = 64;
    s.dst = 1;  /* rcx */
    s.src1 = 2; /* rdx */
    s.src2 = ISA_NO_REG;
    s.mem_slot = ISA_MEM_NONE;
    s.base = ISA_NO_REG;
    s.index = ISA_NO_REG;
    IsaRegs regs;
    memset(&regs, 0, sizeof regs);
    regs.gpr[2] = 0xf0f0f0f0f0f0f000ull;
    call_checked("isa_emulate", (const void *)isa_emulate, (uint64_t)(uintptr_t)&s, (uint64_t)(uintptr_t)&regs);
    assert(regs.gpr[1] == 0xf0f0f0f0f0f0e000ull); /* blsr: lowest set bit cleared */
    assert(regs.gpr[2] == 0xf0f0f0f0f0f0f000ull);
}

#ifdef ABI_TEST_PAD
static uint8_t mouse_axes[2] = {128, 128};
int ps4gpu_native_mouse_active(void) { return 0; }
int camera_mouse_to_stick(void) { return 0; }
int camera_native_idle(void) { return 0; }
void camera_note_stick_owned(void) {}
void ps4gpu_mouse_discard_motion(void) {}
void aim_assist_note_controller(double now, int amount, int pressed) { (void)now; (void)amount; (void)pressed; }
uint32_t runtime_menu_pad_step(int blocked) { (void)blocked; return 0; }
void ps4gpu_mouse_sample(uint8_t axes[2], uint32_t *buttons) {
    memcpy(axes, mouse_axes, 2);
    *buttons = 0;
}
int ps4gpu_overlay_captures_input(void) { return 0; }
int ps4gpu_vibration_percent(void) { return 100; }
uintptr_t runtime_lookup(const RuntimeExport *table, size_t count, const char *name) {
    (void)table; (void)count; (void)name;
    return 0;
}

static void test_pad_read_state(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !*tmp) tmp = getenv("TEMP");
    if (!tmp || !*tmp) tmp = ".";
    char path[1024];
    snprintf(path, sizeof path, "%s/order1886-abi-pad-XXXXXX", tmp);
    int fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    setenv("ORDER1886_PAD_FILE", path, 1);
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x1d50/0x6189");
    assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD));
    assert(pad_init() == 0 && pad_open(1, 0, 0, NULL) == 1);
    PadData d;
    memset(&d, 0xcc, sizeof d);
    mouse_axes[0] = 200; /* production mouse merge: the larger right-stick deflection wins */
    assert((int32_t)call_checked("pad_read_state", (const void *)pad_read_state, 1, (uint64_t)(uintptr_t)&d) == 0);
    assert(d.connected == 1 && d.right_x == 200 && d.right_y == 128);
    mouse_axes[0] = 128;
    memset(&d, 0xcc, sizeof d);
    assert((int32_t)call_checked("pad_read_state", (const void *)pad_read_state, 1, (uint64_t)(uintptr_t)&d) == 0);
    assert(d.right_x == 128 && d.right_y == 128);
    remove(path);
    SDL_Quit();
}
#endif

int main(void) {
#ifdef _WIN32
    _set_error_mode(_OUT_TO_STDERR);
#endif
    {
        uint64_t saved[8] = {0};
        assert(abi_probe((const void *)abi_bad_callee, 7, 0, saved) == 7);
        assert(saved[2] == 0 && saved[0] == 0x1111111111111111ull && saved[6] == saved[7]);
    }
    test_isa_emulate();
#ifdef ABI_TEST_PAD
    test_pad_read_state();
#endif
    printf("PASS: %u guest ABI boundary calls kept rbx/rbp/r12-r15, stack, MXCSR and x87 CW (%s host)\n", checks,
#ifdef _WIN32
           "MS x64"
#else
           "SysV"
#endif
    );
    return 0;
}
