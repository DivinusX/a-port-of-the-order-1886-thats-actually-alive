/* NM-5C observe-only menu wrapper hooks (src/runtime_menu_hooks.c), run on real machine code: a
 * synthetic wrapper with the verified 8-byte prologue is patched by the production installer and
 * called like the engine calls it. The mirror must see the arguments; the wrapper must behave as
 * if nothing were there; refusals must write nothing. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static void *exec_alloc(size_t n) { return VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); }
#else
#include <sys/mman.h>
static void *exec_alloc(size_t n) { void *p = mmap(NULL, n, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? NULL : p; }
#endif
#include "runtime_menu.h"
#include "runtime_menu_hooks.h"
#include "../gpu/ps4gpu.h"

static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- GPU-library bridge stubs ---- */
static int menu_state_calls, menu_state_open;
void ps4gpu_menu_state(int open) { menu_state_calls++; menu_state_open = open; }
static int pointer_valid, pointer_click;
void ps4gpu_menu_drop_accept(void) { pointer_click = 0; }
static float pointer_x, pointer_y;
int ps4gpu_menu_pointer(float *x, float *y, int *moved, int *left, int *right, int *wheel) {
    *x = pointer_x; *y = pointer_y; *moved = pointer_valid; *left = pointer_click; *right = 0; *wheel = 0;
    pointer_click = 0;
    return pointer_valid;
}
/* runtime_camera.c is linked for camera_verify; its adapter bridge is inert here. */
void ps4gpu_native_mouse_set_adapter(int live) { (void)live; }
void ps4gpu_native_mouse_configure(double y, double p) { (void)y; (void)p; }
void ps4gpu_native_mouse_set_observe(int on) { (void)on; }
void ps4gpu_native_mouse_unavailable(const char *reason) { (void)reason; }
float ps4gpu_native_mouse_ads_scale(void) { return 0.6f; }
int ps4gpu_native_mouse_active(void) { return 0; }
void ps4gpu_mouse_sample(uint8_t axes[2], uint32_t *buttons) { axes[0] = axes[1] = 128; *buttons = 0; }
int ps4gpu_native_mouse_take(int allowed, double now, float *yaw, float *pitch) {
    (void)allowed; (void)now; *yaw = 0; *pitch = 0; return 0;
}
void aim_assist_note_native(double now, float yaw, float pitch) { (void)now; (void)yaw; (void)pitch; }

/* push rbp; mov rbp,rsp; push r15; push r14; rax = rsi+rdx+rcx+r8+r9; pop r14; pop r15; pop rbp; ret */
static const unsigned char wrapper[29] = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x48, 0x89, 0xf0, 0x48, 0x01, 0xd0, 0x48,
                                          0x01, 0xc8, 0x4c, 0x01, 0xc0, 0x4c, 0x01, 0xc8, 0x41, 0x5e, 0x41, 0x5f, 0x5d, 0xc3};
static const char wrapper_sha[] = "7523eede0db5a59509d32ee47ffa9b37d65ac29495dba279abdf6875bb56d93d";
enum { IMG = 0x1000, AT = 0x100, WRAPPERS = 7, SPAN = 0x40 };

/* Calls the wrapper with every callee-saved register set and checks they survive. */
typedef struct { uint64_t rbx, r12, r13, r14, r15, rbp, rsp_before, rsp_after, rax; } Out;
__attribute__((sysv_abi)) void call_wrapper(void *fn, Out *out, uint64_t menu, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
__asm__(".text\n.globl call_wrapper\ncall_wrapper:\n"
        /* rdi=fn rsi=out rdx=menu rcx=a r8=b r9=c [rsp+8]=d */
        "  push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"
        "  push %rsi\n"
        "  mov %rdi, %rax\n"
        "  mov %rdx, %rsi\n  mov %rcx, %rdx\n  mov %r8, %rcx\n  mov %r9, %r8\n  mov 64(%rsp), %r9\n"
        "  movabs $0x1111111111111111, %rbx; movabs $0x2222222222222222, %rbp\n"
        "  movabs $0x3333333333333333, %r12; movabs $0x4444444444444444, %r13\n"
        "  movabs $0x5555555555555555, %r14; movabs $0x6666666666666666, %r15\n"
        "  movabs $0xC0C0C0C0C0C0C0C0, %rdi\n"
        "  mov %rsp, %r10\n"
        "  call *%rax\n"
        "  mov %rsp, %r11\n"
        "  pop %rsi\n"
        "  mov %rbx, 0(%rsi); mov %r12, 8(%rsi); mov %r13, 16(%rsi); mov %r14, 24(%rsi); mov %r15, 32(%rsi)\n"
        "  mov %rbp, 40(%rsi); mov %r10, 48(%rsi); mov %r11, 56(%rsi); mov %rax, 64(%rsi)\n"
        "  pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx\n"
        "  ret\n");

int main(void) {
    unsigned char *img = exec_alloc(1 << 16);
    CHECK(img != NULL, "executable memory");
    if (!img) return 1;
    memset(img, 0xcc, 2 * IMG);
    for (int i = 0; i < WRAPPERS; i++) memcpy(img + AT + i * SPAN, wrapper, sizeof wrapper);
    CameraRange range = {AT, sizeof wrapper, wrapper_sha};
    const MenuWrapper wrappers[WRAPPERS] = {
        {AT, MENU_HOOK_OPEN}, {AT + SPAN, MENU_HOOK_TEXT}, {AT + 2 * SPAN, MENU_HOOK_SELECTED},
        {AT + 3 * SPAN, MENU_HOOK_CHAPTER_OPTION}, {AT + 4 * SPAN, MENU_HOOK_VALUE},
        {AT + 5 * SPAN, MENU_HOOK_CHAPTER_NAME}, {AT + 6 * SPAN, MENU_HOOK_UNSIGNED_VALUE}
    };
    const MenuWrapper add_wrapper[1] = {{AT, MENU_HOOK_ADD}};
    MenuHookBuild build = {{"synthetic", &range, 1, NULL, 0}, wrappers, WRAPPERS};
    unsigned char before[2 * IMG];

    /* Refusals write nothing. */
    memcpy(before, img, sizeof before);
    img[AT + 10] ^= 1;
    CHECK(menu_hook_install_build(&build, img, IMG, img + IMG, MENU_HOOK_STUB_AREA) == CAMERA_HASH_MISMATCH, "changed code refused");
    img[AT + 10] ^= 1;
    img[AT + SPAN + 2] ^= 1; /* second wrapper's prologue differs */
    CHECK(menu_hook_install_build(&build, img, IMG, img + IMG, MENU_HOOK_STUB_AREA) == CAMERA_CALL_MISMATCH, "prologue refused");
    img[AT + SPAN + 2] ^= 1;
    CHECK(menu_hook_install_build(&build, img, IMG, img + IMG, 64) == CAMERA_STUB_AREA_SMALL, "small stub area refused");
    CHECK(!memcmp(before, img, sizeof before), "no refusal wrote anything");

    /* Install, then call each wrapper like the engine. */
    menu_reset();
    CHECK(menu_hook_install_build(&build, img, IMG, img + IMG, MENU_HOOK_STUB_AREA) == CAMERA_OK, "installs");
    CHECK(img[AT] == 0xe9 && img[AT + 5] == 0x0f && !memcmp(img + AT + 8, wrapper + 8, sizeof wrapper - 8), "entry patch layout");
    Out o;
    memset(&o, 0, sizeof o);
    call_wrapper(img + AT, &o, MENU_SETTINGS, 1, 0, 0, 0);
    CHECK(o.rax == MENU_SETTINGS + 1, "wrapper result unchanged: %llu", (unsigned long long)o.rax);
    CHECK(o.rbx == 0x1111111111111111ull && o.rbp == 0x2222222222222222ull && o.r12 == 0x3333333333333333ull &&
          o.r13 == 0x4444444444444444ull && o.r14 == 0x5555555555555555ull && o.r15 == 0x6666666666666666ull,
          "callee-saved preserved");
    CHECK(o.rsp_before == o.rsp_after, "stack balanced");
    CHECK(menu_active() == MENU_SETTINGS && menu_state_calls == 1 && menu_state_open == MENU_SETTINGS, "open reached the mirror and the window");
    call_wrapper(img + AT + SPAN, &o, MENU_SETTINGS, 2, 0x1234, 0x5678, 1);
    CHECK(o.rax == (uint64_t)MENU_SETTINGS + 2 + 0x1234 + 0x5678 + 1, "six-argument wrapper result unchanged");
    call_wrapper(img + AT + 2 * SPAN, &o, MENU_SETTINGS, 2, 0, 0, 0);
    CHECK(menu_selected(MENU_SETTINGS) == 2, "selection reached the mirror: %d", menu_selected(MENU_SETTINGS));

    /* A row needs its text (spacing from the 6th argument) and AddMenuOption. */
    MenuRect r;
    CHECK(!menu_row_rect(MENU_SETTINGS, 2, &r), "text only: no row yet");
    MenuHookBuild add = {{"synthetic", &range, 1, NULL, 0}, add_wrapper, 1};
    unsigned char *img2 = img + 0x8000;
    memset(img2, 0xcc, 2 * IMG);
    memcpy(img2 + AT, wrapper, sizeof wrapper);
    CHECK(menu_hook_install_build(&add, img2, IMG, img2 + IMG, MENU_HOOK_STUB_AREA) == CAMERA_OK, "add wrapper installs");
    call_wrapper(img2 + AT, &o, MENU_SETTINGS, 2, 0, 0, 0);
    CHECK(menu_row_rect(MENU_SETTINGS, 2, &r), "text + add: row laid out");

    /* The pad step reads the pointer and the mirror under the same lock. */
    pointer_valid = 1;
    pointer_x = (r.x0 + r.x1) / 2;
    pointer_y = (r.y0 + r.y1) / 2;
    CHECK(runtime_menu_pad_step(0) == 0, "hovering the highlighted row: nothing to do");
    pointer_valid = 0;

    call_wrapper(img + AT, &o, MENU_PAUSE, 1, 0, 0, 0);
    call_wrapper(img + AT, &o, MENU_PAUSE, 0, 0, 0, 0);
    CHECK(menu_active() == MENU_SETTINGS && menu_state_open == MENU_SETTINGS,
          "OpenMenu(false) closes the submenu without losing the parent");
    call_wrapper(img + AT, &o, MENU_GAME_SETTINGS, 1, 0, 0, 0);
    call_wrapper(img + AT, &o, MENU_GAME_SETTINGS, 0, 0, 1, 0);
    CHECK(menu_active() == 0 && menu_state_open == 0, "OpenMenu(false, clearStack) releases the menu cursor");

    call_wrapper(img + AT + 3 * SPAN, &o, 3, 0, 0, 1, 0); /* chapter 3, row 0, available */
    call_wrapper(img + AT, &o, MENU_CHAPTER_SELECTION, 1, 0, 0, 0);
    call_wrapper(img + AT + 4 * SPAN, &o, MENU_CHAPTER_SELECTION, 0, 3, 0, 0);
    pointer_x = 440; pointer_y = 347;
    pointer_valid = pointer_click = 1;
    CHECK(runtime_menu_pad_step(1) == 0 && runtime_menu_pad_step(0) == 0, "F1 drains a chapter click");
    pointer_click = 1;
    CHECK(runtime_menu_pad_step(0) == MENU_PAD_ACCEPT && runtime_menu_pad_step(0) == 0, "chapter ABI yields one stock accept");
    pointer_click = 1;
    call_wrapper(img + AT + 2 * SPAN, &o, MENU_CHAPTER_SELECTION, 1, 0, 0, 0);
    call_wrapper(img + AT + 2 * SPAN, &o, MENU_CHAPTER_SELECTION, 0, 0, 0, 0);
    CHECK(runtime_menu_pad_step(0) == 0, "a click cannot survive highlight movement away and back");
    call_wrapper(img + AT + 5 * SPAN, &o, 3, 0, 0, 0, 0);
    call_wrapper(img + AT + 5 * SPAN, &o, 8, 0, 0, 0, 0);
    pointer_x = 902; pointer_y = 297; pointer_click = 1;
    CHECK(runtime_menu_pad_step(0) == MENU_PAD_RIGHT, "chapter name order enables the authored next arrow");
    call_wrapper(img + AT + 5 * SPAN, &o, 11, 0, 0, 0, 0);
    const int before_chapter = menu_state_calls;
    call_wrapper(img + AT + 4 * SPAN, &o, MENU_CHAPTER_SELECTION, 0, 8, 0, 0);
    CHECK(menu_state_calls == before_chapter + 1 && menu_state_open == MENU_CHAPTER_SELECTION,
          "observed chapter value renews the pointer generation without leaving the page");
    CHECK(runtime_menu_pad_step(0) == 0, "release after stock chapter change");
    pointer_click = PS4GPU_MENU_REPEAT_CLICK;
    CHECK(runtime_menu_pad_step(0) == MENU_PAD_RIGHT, "grouped press can advance from the acknowledged chapter");
    call_wrapper(img + AT, &o, MENU_CHAPTER_SELECTION, 0, 0, 1, 0);
    call_wrapper(img + AT, &o, MENU_GAMMA, 1, 0, 0, 0);
    pointer_x = 1002.25f; pointer_y = 624; pointer_click = 1;
    CHECK(runtime_menu_pad_step(0) == 0, "gamma has no acknowledged value");
    call_wrapper(img + AT + 6 * SPAN, &o, MENU_GAMMA, 0, 4, 0, 0);
    pointer_click = 1;
    CHECK(runtime_menu_pad_step(0) == MENU_PAD_RIGHT, "gamma unsigned value enables horizontal adjustment");

    if (failures) {
        printf("runtime menu hooks: %d failure(s)\n", failures);
        return 1;
    }
    puts("PASS: runtime menu hooks (verified install, prologue replay, arguments to the mirror, refusals)");
    return 0;
}
