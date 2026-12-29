/* C interface of the GPU library (gpu/): shadPS4's Liverpool/Vulkan video core,
 * GnmDriver, VideoOut and kernel event queues, adapted to the native loader. */
#ifndef PS4GPU_H
#define PS4GPU_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    const char *title;          /* window title */
    const char *serial;         /* CUSA id, names the pipeline cache */
    const char *user_dir;       /* pipeline cache/logs directory */
    uint32_t sdk_version;       /* from the eboot's procparam */
    uint32_t psf_attributes;    /* param.sfo ATTRIBUTE */
    int32_t width, height;      /* initial window size */
} Ps4GpuConfig;
/* Registers kernel event queues (needed with or without graphics). */
void ps4gpu_register_kernel(void);
/* Creates window, Vulkan device, presenter and GPU command processor. */
int ps4gpu_init(const Ps4GpuConfig *config);
/* Idempotent GPU drain before process exit (window close, guest exit, fatal abort). */
void ps4gpu_shutdown(void);
void ps4gpu_shutdown_fast(void);
/* Function for an imported NID ("NID#lib#mod"), or 0 when the GPU library does not provide it. */
uintptr_t ps4gpu_resolve(const char *scoped_nid);
/* Called first by the loader's SIGSEGV handler: 1 when a GPU page-tracking fault was handled. */
int ps4gpu_handle_fault(void *ucontext, void *address);
/* ORDER1886_WRITE_LOG=1: prints the logged GPU-side writes to guest memory near the fault. */
void ps4gpu_dump_guest_writes(void *ucontext);
/* Keyboard text entry through the game window (IME dialog). begin returns 0 when
 * no window exists; poll returns 0 typing, 1 confirmed, 2 cancelled (UTF-8 text). */
int ps4gpu_text_input_begin(const char *initial_utf8, const char *prompt_utf8);
int ps4gpu_text_input_poll(char *out_utf8, uint64_t size);
/* A list for the player to choose from, drawn over the game (save list). images: a PNG path per
 * item drawn beside it (NULL array or entry: none). begin: 0 when no window exists.
 * poll: -1 while open, -2 cancelled, else the chosen index. */
int ps4gpu_choice_begin(const char *title, const char *const *items, const char *const *images, int count, int focus);
int ps4gpu_choice_poll(void);
/* The loaded executable image, for the in-game menu's live frame-rate switch (ps4_guest_image.h). */
void ps4gpu_set_guest_image(void *base, size_t size);
/* 1: run the game at its native 30 FPS for now (the prologue lift cutscene, #38); 0: back to the
 * player's frame rate. Returns 0 when the loaded image is not the verified executable. */
int ps4gpu_hold_native_frame_rate(int on);
/* Lets the render size change while the game runs (ps4_render_size.h). Before the image's pages are
 * protected; returns 0, changing nothing, when the image is not the verified executable. */
int ps4gpu_render_size_install(void *image, size_t size);
/* 1 while the in-game settings menu is open: the game's pad input is held neutral. */
int ps4gpu_overlay_captures_input(void);
/* Snapshot of window-thread mouse-to-stick input; no SDL calls on the guest thread. */
void ps4gpu_mouse_sample(uint8_t axes[2], uint32_t *buttons);
/* NM-6-R3: drop the mouse-to-stick motion history (buttons and capture stay); see Ps4Mouse::Input::DiscardMotion. */
void ps4gpu_mouse_discard_motion(void);
/* Native mouse camera (Issue #109, NM-4, experimental): the runtime calls set_adapter(1) once its
 * guest camera adapter is installed on a verified executable. Only then does mouse motion stop
 * feeding the virtual right stick (active() returns 1 while the mouse is also captured). take()
 * hands the motion since the last call to the guest thread exactly once, as radians (yaw right +,
 * pitch down +); allowed = 0 discards it. Returns 1 when *yaw / *pitch hold motion to apply. */
void ps4gpu_native_mouse_set_adapter(int live);
void ps4gpu_native_mouse_configure(double yaw_scale, double pitch_scale);
/* Measurement only (ORDER1886_NATIVE_MOUSE=trace): take() works but active() stays 0. */
void ps4gpu_native_mouse_set_observe(int on);
int ps4gpu_native_mouse_active(void);
int ps4gpu_native_mouse_take(int allowed, double now_seconds, float *yaw, float *pitch);
/* NM-5A/5B: native was requested at startup but not installed (reason shown in F1 > Controls). */
void ps4gpu_native_mouse_unavailable(const char *reason);
/* NM-5A/5B: this session's ADS multiplier (F1 > Controls, live; launch override or runtime.ini). */
float ps4gpu_native_mouse_ads_scale(void);
/* NM-5AB-R4A conventional Aim Assist (F1 > Controls, live). mode(): the requested mode, read by the
 * runtime's guest hook on every player-input update: 0 Off, 1 Auto (default), 2 On. installed():
 * the runtime's startup verdict, NULL when its reader override is installed, else why not.
 * report(): the hook's latest decision as PS4GPU_AIM_* bits, for the F1 status. */
enum {
    PS4GPU_AIM_SEEN = 1u << 0,          /* the hook ran at least once */
    PS4GPU_AIM_STOCK_ON = 1u << 1,      /* the game's own Aim Assist setting is On */
    PS4GPU_AIM_EFFECTIVE_ON = 1u << 2,  /* the guest used its assistance terms this update */
    PS4GPU_AIM_IN_SCOPE = 1u << 3,      /* unrestricted weapon aim: the F1 mode applies */
    PS4GPU_AIM_NATIVE_OWNS = 1u << 4,   /* the native mouse is the input device that last claimed */
    PS4GPU_AIM_CONTROLLER_OWNS = 1u << 5, /* a controller is the input device that last claimed */
    PS4GPU_AIM_NATIVE_LIVE = 1u << 6    /* native owns and turns the camera now (adapter live, captured) */
};
int ps4gpu_aim_assist_mode(void);
void ps4gpu_aim_assist_installed(const char *problem);
void ps4gpu_aim_assist_report(uint32_t status);
/* PROJECT AUDIO: the speaker count the runtime told the game when it opened the main audio port
 * (src/runtime_audio.c), and the output device's channel count then; F1 > Audio shows both. */
void ps4gpu_audio_speakers(int game_speakers, int device_channels);
/* NM-5C original menus with a PC mouse. menu_state(): active original menu ID (0 = none);
 * while one is open in native mouse mode the window releases the mouse and shows the
 * system cursor. The runtime calls this on a menu transition, dropping old pointer input.
 * menu_pointer() returns stage coordinates (1920x800), motion and clicks; edges and
 * wheel notches are taken once. On DRAG_START the coordinates are the original press,
 * not the latest pointer position; only a slider can use that sample. Returns 1 when
 * a native menu owns the pointer with F1 closed and the position is over the picture. */
void ps4gpu_menu_state(int active_menu);
/* Invalidate an unconsumed accept after a highlight, availability or fade change. */
void ps4gpu_menu_drop_accept(void);
/* REPEAT_CLICK carries a fresh grouped left edge, usable only on chapter arrows. */
enum { PS4GPU_MENU_CLICK = 1, PS4GPU_MENU_HELD = 2, PS4GPU_MENU_RESET = 4,
       PS4GPU_MENU_DRAG_START = 8, PS4GPU_MENU_REPEAT_CLICK = 16 };
int ps4gpu_menu_pointer(float *x, float *y, int *moved, int *left, int *right, int *wheel);
/* Controller vibration strength set in the menu, 0 (off) to 100 (the game's own). */
int ps4gpu_vibration_percent(void);
/* Number of symbols registered by the vendored libraries (diagnostics). */
unsigned ps4gpu_symbol_count(void);
#ifdef __cplusplus
}
#endif
#endif
