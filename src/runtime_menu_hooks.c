/* NM-5C: observe-only entry hooks on the engine's menu wrappers. See runtime_menu_hooks.h. */
#define _POSIX_C_SOURCE 200809L
#include "runtime_menu_hooks.h"
#include "runtime_menu.h"
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../gpu/ps4gpu.h"

/* ---- Verified build: CUSA00785 01.02 ---- */
static const CameraRange cusa00785_0102_menu_ranges[] = {
    /* Open/Hide, row setters and chapter option registration. */
    {0x771930, 9472, "724372d5fc71608e2ae98e1dba2928e1b84d34a585a643eded8097c7c76590b6"},
    /* Shared one-number movie dispatcher, observed only for FadeOutMenu. */
    {0x309310, 128, "1f0d0b58d78859f0cc1c4a61f9d0b2698c4db36f1d222da015ed3d0a43517126"},
};
static const MenuWrapper cusa00785_0102_wrappers[] = {
    {0x771930, MENU_HOOK_OPEN},     {0x771bd0, MENU_HOOK_HIDE},         {0x7720e0, MENU_HOOK_SELECTED},
    {0x772340, MENU_HOOK_TEXT},     {0x772b90, MENU_HOOK_AVAILABILITY}, {0x773330, MENU_HOOK_ADD},
    {0x773b60, MENU_HOOK_CHAPTER_OPTION}, {0x772640, MENU_HOOK_VALUE}, {0x309310, MENU_HOOK_ONE_NUMBER},
    {0x771e40, MENU_HOOK_UNSIGNED_VALUE}, {0x7738b0, MENU_HOOK_CHAPTER_NAME},
};
const MenuHookBuild menu_hook_builds[] = {
    {{"CUSA00785 01.02", cusa00785_0102_menu_ranges, 2, NULL, 0, 0},
     cusa00785_0102_wrappers, sizeof cusa00785_0102_wrappers / sizeof *cusa00785_0102_wrappers},
};
const size_t menu_hook_build_count = sizeof menu_hook_builds / sizeof *menu_hook_builds;
static const unsigned char prologue[8] = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56};
static uintptr_t fade_out_method; /* address of the retail call site's literal, not a guest dereference */

/* ---- Stub generation ---- */
static void put8(unsigned char **p, uint8_t v) { *(*p)++ = v; }
static void put32(unsigned char **p, uint32_t v) { for (int i = 0; i < 4; i++) put8(p, (uint8_t)(v >> 8 * i)); }
static void put64(unsigned char **p, uint64_t v) { for (int i = 0; i < 8; i++) put8(p, (uint8_t)(v >> 8 * i)); }
static void gpr_rsp(unsigned char **p, int store, int reg, uint32_t disp) {
    put8(p, reg >= 8 ? 0x4c : 0x48);
    put8(p, store ? 0x89 : 0x8b);
    put8(p, (uint8_t)(0x84 | (reg & 7) << 3));
    put8(p, 0x24);
    put32(p, disp);
}
static void xmm_rsp(unsigned char **p, int store, int reg, uint32_t disp) {
    put8(p, 0xf3);
    if (reg >= 8) put8(p, 0x44);
    put8(p, 0x0f);
    put8(p, store ? 0x7f : 0x6f);
    put8(p, (uint8_t)(0x84 | (reg & 7) << 3));
    put8(p, 0x24);
    put32(p, disp);
}
enum { GPR_SAVE = 0x00, XMM_SAVE = 0x50, FRAME = 0x150 };
static const int saved_gprs[] = {0 /*rax*/, 1 /*rcx*/, 2 /*rdx*/, 6 /*rsi*/, 7 /*rdi*/, 8, 9, 10, 11};

size_t menu_hook_emit_stub(unsigned char *code, size_t capacity, uint32_t kind, uintptr_t hook, uintptr_t resume) {
    unsigned char buf[512];
    unsigned char *p = buf;
    put8(&p, 0x55);                                          /* push rbp */
    put8(&p, 0x48); put8(&p, 0x89); put8(&p, 0xe5);          /* mov rbp, rsp */
    put8(&p, 0x48); put8(&p, 0x83); put8(&p, 0xe4); put8(&p, 0xf0); /* and rsp, -16 */
    put8(&p, 0x48); put8(&p, 0x81); put8(&p, 0xec); put32(&p, FRAME); /* sub rsp, FRAME */
    for (size_t i = 0; i < sizeof saved_gprs / sizeof *saved_gprs; i++) gpr_rsp(&p, 1, saved_gprs[i], GPR_SAVE + 8 * (uint32_t)i);
    for (int x = 0; x < 16; x++) xmm_rsp(&p, 1, x, XMM_SAVE + 16 * (uint32_t)x);
    /* hook(kind, rsi, rdx, rcx, r8, r9): the guest's arguments are already in place after rdi. */
    put8(&p, 0xbf); put32(&p, kind);                         /* mov edi, kind */
    put8(&p, 0x48); put8(&p, 0xb8); put64(&p, (uint64_t)hook); /* mov rax, hook */
    put8(&p, 0xff); put8(&p, 0xd0);                          /* call rax */
    for (int x = 0; x < 16; x++) xmm_rsp(&p, 0, x, XMM_SAVE + 16 * (uint32_t)x);
    for (size_t i = 0; i < sizeof saved_gprs / sizeof *saved_gprs; i++) gpr_rsp(&p, 0, saved_gprs[i], GPR_SAVE + 8 * (uint32_t)i);
    put8(&p, 0xc9);                                          /* leave: rsp and rbp as at the entry */
    memcpy(p, prologue, sizeof prologue);                    /* the displaced prologue */
    p += sizeof prologue;
    put8(&p, 0xff); put8(&p, 0x25); put32(&p, 0);            /* jmp [rip+0] */
    put64(&p, (uint64_t)resume);
    const size_t size = (size_t)(p - buf);
    if (size > capacity) return 0;
    memcpy(code, buf, size);
    return size;
}

CameraStatus menu_hook_install_build(const MenuHookBuild *build, unsigned char *image, size_t size,
                                     unsigned char *stubs, size_t stub_size) {
    const CameraStatus verified = camera_verify(&build->verify, image, size, NULL);
    if (verified != CAMERA_OK) return verified;
    if (!stubs || stub_size < build->wrapper_count * MENU_HOOK_STUB_BYTES) return CAMERA_STUB_AREA_SMALL;
    int32_t rel[16];
    if (build->wrapper_count > sizeof rel / sizeof *rel) return CAMERA_STUB_AREA_SMALL;
    /* 1. every prologue and displacement, then every stub: a refusal writes nothing at all. */
    for (size_t i = 0; i < build->wrapper_count; i++) {
        const MenuWrapper *w = &build->wrappers[i];
        if (w->entry > size || size - w->entry < sizeof prologue) return CAMERA_IMAGE_TOO_SMALL;
        if (memcmp(image + w->entry, prologue, sizeof prologue)) return CAMERA_CALL_MISMATCH;
        const int64_t delta = (int64_t)((intptr_t)(stubs + i * MENU_HOOK_STUB_BYTES) - (intptr_t)(image + w->entry + 5));
        if (delta < INT32_MIN || delta > INT32_MAX) return CAMERA_STUB_RANGE;
        rel[i] = (int32_t)delta;
    }
    unsigned char probe[MENU_HOOK_STUB_BYTES];
    if (!menu_hook_emit_stub(probe, sizeof probe, 0, (uintptr_t)menu_hook, (uintptr_t)image)) return CAMERA_STUB_TOO_LARGE;
    for (size_t i = 0; i < build->wrapper_count; i++) {
        const MenuWrapper *w = &build->wrappers[i];
        menu_hook_emit_stub(stubs + i * MENU_HOOK_STUB_BYTES, MENU_HOOK_STUB_BYTES, w->kind, (uintptr_t)menu_hook,
                            (uintptr_t)(image + w->entry + sizeof prologue));
    }
    /* 2. only now the entries: jmp rel32 + 3-byte nop over the 8-byte prologue. */
    for (size_t i = 0; i < build->wrapper_count; i++) {
        unsigned char *e = image + build->wrappers[i].entry;
        e[0] = 0xe9;
        memcpy(e + 1, &rel[i], 4);
        e[5] = 0x0f; e[6] = 0x1f; e[7] = 0x00;
    }
    return CAMERA_OK;
}

/* ---- Mirror access: the hooks (any guest thread) and the pad sampler share one lock ---- */
static atomic_flag menu_lock = ATOMIC_FLAG_INIT;
static void lock(void) { while (atomic_flag_test_and_set_explicit(&menu_lock, memory_order_acquire)) {} }
static void unlock(void) { atomic_flag_clear_explicit(&menu_lock, memory_order_release); }

/* Developer trace: ORDER1886_MENU_TRACE=<file> logs every wrapper call and every pointer decision
 * change (bounded), for calibrating the geometry on the desktop. */
static FILE *trace_file;
static unsigned long trace_lines;
enum { TRACE_MAX = 200000 };
static double now_seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
static void trace(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void trace(const char *fmt, ...) {
    if (!trace_file || trace_lines >= TRACE_MAX) return;
    va_list ap;
    va_start(ap, fmt);
    fprintf(trace_file, "%.6f ", now_seconds());
    vfprintf(trace_file, fmt, ap);
    fputc('\n', trace_file);
    va_end(ap);
    trace_lines++;
    fflush(trace_file);
}

__attribute__((sysv_abi)) void menu_hook(uint32_t kind, uint64_t menu64, uint64_t a, uint64_t b, uint64_t c, uint64_t d) {
    const int menu = (int)(uint32_t)menu64, option = (int)(uint32_t)a;
    if (kind == MENU_HOOK_ONE_NUMBER && (!fade_out_method || b != fade_out_method)) return;
    if (kind == MENU_HOOK_UNSIGNED_VALUE && (menu != MENU_GAMMA || b > 10)) return;
    if (kind == MENU_HOOK_VALUE && menu != MENU_CHAPTER_SELECTION && menu != MENU_GAME_SETTINGS &&
        menu != MENU_CONTROLS && menu != MENU_AUDIO && menu != MENU_DISPLAY && menu != MENU_DISPLAY_SETTINGS) return;
    if (kind >= MENU_HOOK_COUNT) return;
    lock();
    const int previous = menu_active();
    int page_rebuilt = 0, drop_accept = 0;
    const int affected = kind == MENU_HOOK_CHAPTER_OPTION || kind == MENU_HOOK_CHAPTER_NAME
        ? MENU_CHAPTER_SELECTION : menu;
    switch (kind) {
    case MENU_HOOK_OPEN:
        if ((uint32_t)a) menu_on_open(menu);
        else menu_on_close(menu, (uint32_t)c != 0);
        break;
    case MENU_HOOK_HIDE: menu_on_visibility(menu, (uint32_t)a != 0); break;
    case MENU_HOOK_SELECTED:
        drop_accept = menu_selected(menu) != option;
        menu_on_selected(menu, option);
        break;
    case MENU_HOOK_TEXT: menu_on_text(menu, option, (int)(uint32_t)d); break;
    case MENU_HOOK_AVAILABILITY:
        menu_on_availability(menu, option, (int)(b & 0xff));
        drop_accept = 1;
        break;
    case MENU_HOOK_ADD: menu_on_add(menu, option, (int)(uint32_t)b); break;
    case MENU_HOOK_CHAPTER_OPTION:
        menu_on_chapter_option(menu, option, (uint32_t)c != 0);
        page_rebuilt = 1;
        break;
    case MENU_HOOK_VALUE:
        if (menu == MENU_CHAPTER_SELECTION) {
            menu_on_chapter_value((int)(uint32_t)b);
            page_rebuilt = 1;
        } else {
            menu_on_widget_value(menu, option, (int)(uint32_t)b);
        }
        break;
    case MENU_HOOK_ONE_NUMBER: menu_on_fade(menu); drop_accept = 1; break;
    case MENU_HOOK_UNSIGNED_VALUE: menu_on_widget_value(menu, option, (int)(uint32_t)b); break;
    case MENU_HOOK_CHAPTER_NAME: menu_on_chapter_name(menu); page_rebuilt = 1; break;
    default: break;
    }
    const int open = menu_open_count(), active = menu_active();
    page_rebuilt |= kind == MENU_HOOK_TEXT || kind == MENU_HOOK_ADD ||
                    (kind == MENU_HOOK_OPEN && (uint32_t)a);
    if (active != previous || (page_rebuilt && active == affected)) ps4gpu_menu_state(active);
    else if (drop_accept && active == affected) ps4gpu_menu_drop_accept();
    static const char *const names[] = {"open", "hide", "selected", "text", "availability", "add",
                                        "chapter-option", "value", "fade", "unsigned-value", "chapter-name"};
    const char *name = kind == MENU_HOOK_VALUE && menu == MENU_CHAPTER_SELECTION ? "chapter-value" : names[kind];
    trace("wrapper %s menu=%d a=%d b=%d c=%d d=%d active=%d open=%d", name, menu, option,
          (int)(uint32_t)b, (int)(uint32_t)c, (int)(uint32_t)d, active, open);
    unlock();
}

uint32_t runtime_menu_pad_step(int blocked) {
    if (!menu_open_count()) return 0;
    MenuPointer p = {0};
    lock();
    const int menu = menu_active();
    if (!menu) {
        unlock();
        return 0;
    }
    int moved = 0, left = 0, right = 0, wheel = 0;
    p.valid = ps4gpu_menu_pointer(&p.x, &p.y, &moved, &left, &right, &wheel);
    p.moved = moved;
    p.left_click = left;
    p.right_click = right;
    p.wheel = wheel;
    const uint32_t out = menu_pointer_step(blocked ? NULL : &p);
    if (trace_file && p.valid) {
        const int selected = menu_selected(menu), hovered = menu_hit_test(p.x, p.y);
        const char *why = menu_last_reason();
        /* Trace decision changes and every click, not the steady state. */
        static int last_menu = -2, last_hovered = -2, last_selected = -2;
        static const char *last_reason;
        const int repeat = (left & PS4GPU_MENU_REPEAT_CLICK) != 0;
        const int click = (left & PS4GPU_MENU_CLICK) != 0 || repeat;
        if (out || click || (left & PS4GPU_MENU_DRAG_START) || right || wheel ||
            menu != last_menu || hovered != last_hovered || selected != last_selected || why != last_reason) {
            trace("pointer menu=%d x=%.1f y=%.1f hovered=%d selected=%d out=%u moved=%d blocked=%d left=%d right=%d wheel=%d held=%d reset=%d drag_start=%d repeat=%d reason=%s",
                  menu, p.x, p.y, hovered, selected, out, moved, blocked, click, right, wheel,
                  !!(left & PS4GPU_MENU_HELD), !!(left & PS4GPU_MENU_RESET), !!(left & PS4GPU_MENU_DRAG_START), repeat, why);
            last_menu = menu; last_hovered = hovered; last_selected = selected; last_reason = why;
        }
    }
    unlock();
    return out;
}

int runtime_menu_hooks_setup(unsigned char *image, size_t size, unsigned char *stubs, size_t stub_size) {
    menu_reset();
    CameraStatus st = CAMERA_HASH_MISMATCH;
    const MenuHookBuild *build = NULL;
    for (size_t b = 0; b < menu_hook_build_count && st != CAMERA_OK; b++) {
        st = menu_hook_install_build(&menu_hook_builds[b], image, size, stubs, stub_size);
        if (st == CAMERA_OK) build = &menu_hook_builds[b];
    }
    if (st != CAMERA_OK) {
        printf("Menus: original menu pointer not installed (%s)\n", camera_status_name(st));
        fflush(stdout);
        return 0;
    }
    fade_out_method = (uintptr_t)(image + 0x149b326);
    const char *path = getenv("ORDER1886_MENU_TRACE");
    if (path && *path) trace_file = fopen(path, "w");
    printf("Menus: original menu pointer installed for %s (%zu wrappers; works in native mouse mode)\n",
           build->verify.name, build->wrapper_count);
    fflush(stdout);
    return 1;
}
