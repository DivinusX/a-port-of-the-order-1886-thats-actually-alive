/* NM-5C: observe-only entry hooks on the engine's menu wrappers (runtime_menu.h has the design).
 *
 * Each hooked wrapper (CUSA00785 01.02) starts with the same 8-byte prologue
 * `push rbp; mov rbp,rsp; push r15; push r14`. The entry becomes `jmp stub`; the stub saves every
 * caller-saved register, reports (kind, menu, args) to the mirror, restores them, replays the
 * prologue and jumps back to entry+8. Nothing the wrapper does changes. Installed only when the
 * wrapper range hashes to the verified build and every prologue matches; otherwise nothing is
 * written. */
#ifndef ORDER1886_RUNTIME_MENU_HOOKS_H
#define ORDER1886_RUNTIME_MENU_HOOKS_H
#include <stddef.h>
#include <stdint.h>
#include "runtime_camera.h"

enum { MENU_HOOK_OPEN, MENU_HOOK_HIDE, MENU_HOOK_SELECTED, MENU_HOOK_TEXT, MENU_HOOK_AVAILABILITY,
       MENU_HOOK_ADD, MENU_HOOK_CHAPTER_OPTION, MENU_HOOK_VALUE, MENU_HOOK_ONE_NUMBER,
       MENU_HOOK_UNSIGNED_VALUE, MENU_HOOK_CHAPTER_NAME, MENU_HOOK_COUNT,
       MENU_HOOK_STUB_BYTES = 512, MENU_HOOK_STUB_AREA = MENU_HOOK_COUNT * MENU_HOOK_STUB_BYTES };

typedef struct { uint64_t entry; uint32_t kind; } MenuWrapper;
typedef struct {
    CameraBuild verify; /* hashed range covering every wrapper */
    const MenuWrapper *wrappers;
    size_t wrapper_count;
} MenuHookBuild;
extern const MenuHookBuild menu_hook_builds[];
extern const size_t menu_hook_build_count;

/* The stub for one wrapper laid out at `code`: calls hook(kind, rsi, rdx, rcx, r8, r9) with the
 * stack aligned, restores rax, rcx, rdx, rsi, rdi, r8-r11 and xmm0-15, replays the 8-byte prologue
 * and jumps to `resume`. 0 when it would exceed `capacity`. */
size_t menu_hook_emit_stub(unsigned char *code, size_t capacity, uint32_t kind, uintptr_t hook, uintptr_t resume);
CameraStatus menu_hook_install_build(const MenuHookBuild *build, unsigned char *image, size_t size,
                                     unsigned char *stubs, size_t stub_size);
int runtime_menu_hooks_setup(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size);

#if defined(__x86_64__) || defined(_M_X64)
__attribute__((sysv_abi))
#endif
void menu_hook(uint32_t kind, uint64_t menu, uint64_t a, uint64_t b, uint64_t c, uint64_t d);

/* The pad sampler's pointer decision, serialized with the hooks. Blocked drains input without
 * acting (overlay, release hold or deliberate keyboard/controller input). Returns MENU_PAD_*. */
uint32_t runtime_menu_pad_step(int blocked);

#endif
