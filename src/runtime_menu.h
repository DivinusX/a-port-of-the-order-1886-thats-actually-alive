/* NM-5C: the original game menus with a PC mouse (Issue #109).
 *
 * The menus are the Flash movie rad.apps.MenuApp (stage 1920x800), driven by the engine: it opens
 * and hides menus, fills their rows and tells the movie which row is highlighted through a few
 * wrapper calls (OpenMenu, HideMenu, SetMenuOptionText, AddMenuOption, SetMenuOptionAvailability,
 * SetMenuOptionSelected). The movie has no mouse handling. This module mirrors that state from the
 * observed calls, lays the rows out with the movie's own rules (RADMenu.as), hit-tests the pointer
 * and turns pointer intent into the same pad actions a controller would send: one D-pad step at a
 * time towards the hovered row, Cross to accept, Circle to go back. The engine therefore keeps
 * every selection, scroll, sound and transition.
 *
 * Accept is restricted to registered call rows on known pages; the game handles the action and
 * any confirmation. A pointer edge never moves the highlight or carries over to another page.
 *
 * Pure logic: no guest memory or SDL; the hook adapter serializes all access. */
#ifndef ORDER1886_RUNTIME_MENU_H
#define ORDER1886_RUNTIME_MENU_H
#include <stdint.h>

enum { MENU_MAX_ID = 32, MENU_MAX_OPTIONS = 64 };

/* Menu ids (MenuInterop.as). */
enum {
    MENU_BEGIN = 1, MENU_ORDER = 2, MENU_PAUSE = 3, MENU_SETTINGS = 4, MENU_GAME_SETTINGS = 5,
    MENU_CONTROLS = 6, MENU_DISPLAY = 7, MENU_AUDIO = 8, MENU_BEGIN_DEMO = 9, MENU_END_OF_DEMO = 10,
    MENU_QUIT_TO_TITLE = 11, MENU_CHAPTER_SELECTION = 12, MENU_LOADING = 13, MENU_DISPLAY_SETTINGS = 14,
    MENU_GAMMA = 15, MENU_TUTORIAL_E3 = 16, MENU_LANGUAGE = 17, MENU_EXTRAS = 18, MENU_SAVE = 19,
    MENU_AUDIO_CYLINDER = 20, MENU_ARMORY = 21
};

/* Mirror updates (from the wrapper hooks, game thread). */
void menu_reset(void);
void menu_on_open(int menu);
void menu_on_close(int menu, int clear_stack);
void menu_on_visibility(int menu, int hidden);
void menu_on_fade(int menu);
void menu_on_text(int menu, int option, int spacing_type);
void menu_on_add(int menu, int option, int option_type);
void menu_on_availability(int menu, int option, int available);
void menu_on_selected(int menu, int index);
/* Chapter rows are registered separately from normal Text/Add options. */
void menu_on_chapter_option(int chapter, int option, int available);
void menu_on_chapter_value(int chapter);
void menu_on_chapter_name(int chapter);
void menu_on_widget_value(int menu, int option, int value);

/* The menu the pointer works on (the most recently opened one still open), or 0. */
int menu_active(void);
/* Open and not explicitly hidden menus (atomic early-out for pad sampling). */
int menu_open_count(void);
int menu_selected(int menu);

typedef struct { float x0, y0, x1, y1; } MenuRect; /* stage units (1920x800) */
/* Row of `option` in the active layout; 0 when the row is not laid out or not visible. */
int menu_row_rect(int menu, int option, MenuRect *out);
/* The row under the stage point in the active menu: its option index, or -1. */
int menu_hit_test(float stage_x, float stage_y);

/* Pointer state for one pad sample (window thread snapshot, stage coordinates). */
typedef struct {
    int valid;          /* cursor over the game picture with a menu open */
    float x, y;         /* stage units */
    int moved;          /* the cursor moved since the previous sample */
    int left_click;     /* PS4GPU_MENU_*; DRAG_START supplies the coalesced press position */
    int right_click;
    int wheel;          /* + up, - down, notches since the previous sample */
} MenuPointer;

/* What the pad sample should add (PS4 button bits, see runtime_pad.c). */
enum {
    MENU_PAD_UP = 1, MENU_PAD_DOWN = 2, MENU_PAD_ACCEPT = 4, MENU_PAD_BACK = 8,
    MENU_PAD_LEFT = 16, MENU_PAD_RIGHT = 32
};
/* One decision per pad sample. Presses last one sample and are separated by a released sample, so
 * the game sees distinct presses. Returns MENU_PAD_* bits. */
uint32_t menu_pointer_step(const MenuPointer *p);

/* Diagnostics: the last decision's reason (static string). */
const char *menu_last_reason(void);

#endif
