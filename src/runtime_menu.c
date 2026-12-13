/* NM-5C: the original game menus with a PC mouse. See runtime_menu.h for the design. */
#include "runtime_menu.h"
#include <stdatomic.h>
#include <string.h>

/* ---- Layout constants (rad.apps.MenuApp, RADMenu.as / ChapterSelectionMenu.as) ---- */
#define STAGE_ANCHOR_X 860.8f   /* MenuHandler clip on the stage (movie root placement) */
#define STAGE_ANCHOR_Y 400.0f
#define OPTION_X (-525.55f)     /* kOptionX */
#define OPTION_Y_START (-153.2f) /* kOptionYStart */
#define OPTION_Y_OFFSET 41.3f   /* kOptionYOffset = kOptionSpacingDefaultHeight */
#define CHAPTER_Y_START (-70.0f)
/* Row hit box: the label starts at the option clip's x (TextDisplay at +2) and the value column
 * at +378 (OptionMultiple TextValue); rows are one spacing tall, centred on the clip's text line. */
#define ROW_WIDTH 640.0f
#define CENTRED_HALF_WIDTH 260.0f
static const float spacing_by_type[4] = {41.3f, 60.0f, 80.0f, 115.0f}; /* DetermineSpacingAmount */

typedef struct {
    int centred, scroll, max_visible;
    float y_start;
} MenuKind;

/* Per menu id: how the movie lays it out, and whether a click may accept there. Verified only
 * after owner calibration (NM-5C physical gate); everything starts unverified. */
static MenuKind kind_of(int menu) {
    MenuKind k = {0, 0, 7, OPTION_Y_START};
    switch (menu) {
    // Pause inherits AddMenuOption -> AddMenuOptionCenter(false), like the title.
    case MENU_EXTRAS: case MENU_LANGUAGE: case MENU_ARMORY:
        k.centred = 1;
        break;
    case MENU_CHAPTER_SELECTION:
        k.scroll = 1; k.max_visible = 5; k.y_start = CHAPTER_Y_START;
        break;
    case MENU_CONTROLS: case MENU_AUDIO_CYLINDER:
        k.scroll = 1;
        break;
    default:
        break;
    }
    return k;
}

typedef struct {
    uint8_t present, added, unavailable, spacing;
} Row;

typedef struct {
    int open, hidden;
    unsigned order;         /* open sequence: the newest open menu is active */
    int selected;           /* option id the engine highlighted, -1 none */
    int top_visible, highest_selected;
    Row rows[MENU_MAX_OPTIONS];
} MenuState;

static MenuState menus[MENU_MAX_ID];
static unsigned open_sequence;
static _Atomic int open_count;

/* Pointer pacing (game thread): a step is a one-sample press followed by a released sample. */
static int release_pending;
/* Hover follows the pointer only after it moves: the target is the row under the cursor at the
 * last motion, dropped once reached or after FOLLOW_SAMPLES samples without motion, so a resting
 * cursor never fights keyboard or controller navigation. */
enum { FOLLOW_SAMPLES = 2 * MENU_MAX_OPTIONS };
static int follow_target = -1, follow_idle;
static uint8_t verified_menu[MENU_MAX_ID];
/* Only non-activating edges can wait through the mandatory release sample. */
static int pending_right, pending_wheel;
static const char *reason = "idle";

static int valid_menu(int menu) { return menu > 0 && menu < MENU_MAX_ID; }
static int valid_option(int option) { return option >= 0 && option < MENU_MAX_OPTIONS; }

static void clear_pointer(void) {
    release_pending = 0;
    follow_target = -1;
    follow_idle = 0;
    pending_right = pending_wheel = 0;
}

void menu_reset(void) {
    memset(menus, 0, sizeof menus);
    for (int i = 0; i < MENU_MAX_ID; i++) menus[i].selected = -1;
    open_sequence = 0;
    atomic_store(&open_count, 0);
    memset(verified_menu, 0, sizeof verified_menu);
    clear_pointer();
    reason = "idle";
}

static void recount(void) {
    int n = 0;
    for (int i = 1; i < MENU_MAX_ID; i++) n += menus[i].open && !menus[i].hidden;
    atomic_store_explicit(&open_count, n, memory_order_release);
}

void menu_on_open(int menu) {
    if (!valid_menu(menu)) return;
    clear_pointer();
    MenuState *m = &menus[menu];
    /* MenuApp populates rows before OpenMenu, and its open/close animations keep them.
     * OpenMenuAfterTransition applies SetColorPallete, which highlights option 0. */
    m->selected = m->rows[0].present && m->rows[0].added ? 0 : -1;
    m->top_visible = 0;
    m->highest_selected = kind_of(menu).max_visible - 1;
    m->open = 1;
    m->order = ++open_sequence;
    recount();
}

void menu_on_close(int menu, int clear_stack) {
    if (!valid_menu(menu)) return;
    if (clear_stack || menu == MENU_LOADING) {
        for (int i = 1; i < MENU_MAX_ID; i++) menus[i].open = 0;
        clear_pointer();
    } else {
        if (menu_active() == menu) clear_pointer();
        menus[menu].open = 0;
    }
    recount();
}

void menu_on_visibility(int menu, int hidden) {
    if (!valid_menu(menu)) return;
    const int previous = menu_active();
    menus[menu].hidden = hidden != 0;
    if (menu_active() != previous) clear_pointer();
    recount();
}

void menu_on_text(int menu, int option, int spacing_type) {
    if (!valid_menu(menu) || !valid_option(option)) return;
    Row *r = &menus[menu].rows[option];
    r->present = 1;
    r->spacing = (uint8_t)(spacing_type >= 0 && spacing_type <= 3 ? spacing_type : 0);
}

void menu_on_add(int menu, int option, int option_type) {
    (void)option_type;
    if (!valid_menu(menu) || !valid_option(option)) return;
    menus[menu].rows[option].added = 1;
}

void menu_on_availability(int menu, int option, int available) {
    if (!valid_menu(menu) || !valid_option(option)) return;
    menus[menu].rows[option].unavailable = !available;
}

static int row_count(const MenuState *m) {
    int n = 0;
    for (int i = 0; i < MENU_MAX_OPTIONS; i++)
        if (m->rows[i].present && m->rows[i].added) n = i + 1;
    return n;
}

/* RADMenu.SetMenuOptionSelectedScrollBar: the scroll window follows the highlight one row at a time. */
static void scroll_to(MenuState *m, int max_visible, int selected) {
    const int last = row_count(m) - 1;
    const int visible_max = max_visible - 1;
    if (selected == 0) {
        m->top_visible = 0;
        m->highest_selected = visible_max;
    } else if (selected == last) {
        m->top_visible = last - visible_max;
        m->highest_selected = last;
    }
    if (selected < m->top_visible) {
        m->top_visible--;
        m->highest_selected--;
    } else if (selected > m->highest_selected) {
        m->top_visible++;
        m->highest_selected++;
    }
    if (m->top_visible < 0) {
        m->top_visible = 0;
        m->highest_selected = visible_max;
    }
}

void menu_on_selected(int menu, int index) {
    if (!valid_menu(menu) || !valid_option(index)) return;
    MenuState *m = &menus[menu];
    const MenuKind k = kind_of(menu);
    if (k.scroll) scroll_to(m, k.max_visible, index);
    m->selected = index;
}

int menu_active(void) {
    int best = 0;
    unsigned order = 0;
    for (int i = 1; i < MENU_MAX_ID; i++)
        if (menus[i].open && !menus[i].hidden && menus[i].order >= order) { best = i; order = menus[i].order; }
    return best;
}

int menu_open_count(void) { return atomic_load_explicit(&open_count, memory_order_acquire); }
int menu_selected(int menu) { return valid_menu(menu) ? menus[menu].selected : -1; }
int menu_geometry_verified(int menu) { return valid_menu(menu) && verified_menu[menu]; }
void menu_set_verified(int menu, int verified) {
    if (valid_menu(menu)) verified_menu[menu] = verified != 0;
}

int menu_row_rect(int menu, int option, MenuRect *out) {
    if (!valid_menu(menu) || !valid_option(option)) return 0;
    const MenuState *m = &menus[menu];
    const MenuKind k = kind_of(menu);
    if (!m->rows[option].present || !m->rows[option].added) return 0;
    const int count = row_count(m);
    float y, height = OPTION_Y_OFFSET;
    if (k.scroll) {
        if (option < m->top_visible || option >= m->top_visible + k.max_visible) return 0;
        y = k.y_start + OPTION_Y_OFFSET * (float)(option - m->top_visible);
    } else if (k.centred) {
        y = -(OPTION_Y_OFFSET * (float)count) / 2.0f + OPTION_Y_OFFSET * (float)option;
    } else {
        y = k.y_start;
        for (int i = 0; i < option; i++)
            if (m->rows[i].present && m->rows[i].added) y += spacing_by_type[m->rows[i].spacing];
        height = spacing_by_type[m->rows[option].spacing];
        if (height > OPTION_Y_OFFSET) height = OPTION_Y_OFFSET; /* detail rows: only the label line */
    }
    MenuRect r;
    if (k.centred) {
        r.x0 = STAGE_ANCHOR_X - CENTRED_HALF_WIDTH;
        r.x1 = STAGE_ANCHOR_X + CENTRED_HALF_WIDTH;
    } else {
        r.x0 = STAGE_ANCHOR_X + OPTION_X;
        r.x1 = r.x0 + ROW_WIDTH;
    }
    r.y0 = STAGE_ANCHOR_Y + y;
    r.y1 = r.y0 + height;
    *out = r;
    return 1;
}

int menu_hit_test(float stage_x, float stage_y) {
    const int menu = menu_active();
    if (!menu) return -1;
    for (int option = 0; option < MENU_MAX_OPTIONS; option++) {
        MenuRect r;
        if (menu_row_rect(menu, option, &r) && stage_x >= r.x0 && stage_x < r.x1 && stage_y >= r.y0 && stage_y < r.y1)
            return option;
    }
    return -1;
}

uint32_t menu_pointer_step(const MenuPointer *p) {
    const int menu = menu_active();
    if (!p || !p->valid || !menu) {
        /* Leaving the menu drops everything: nothing queued replays later. */
        clear_pointer();
        reason = "no menu";
        return 0;
    }
    pending_right |= p->right_click != 0;
    const int wheel = pending_wheel + p->wheel;
    pending_wheel = wheel < -16 ? -16 : wheel > 16 ? 16 : wheel;
    const int hovered = menu_hit_test(p->x, p->y);
    if (p->moved) {
        follow_target = hovered;
        follow_idle = 0;
    } else if (follow_target >= 0 && ++follow_idle > FOLLOW_SAMPLES) {
        follow_target = -1;
    }
    /* A press is followed by one released sample before the next press. */
    if (release_pending) {
        release_pending = 0;
        reason = "release";
        return 0;
    }
    const int selected = menus[menu].selected;
    uint32_t out = 0;
    if (pending_right) {
        pending_right = 0;
        follow_target = -1;
        out = MENU_PAD_BACK;
        reason = "back";
    } else if (pending_wheel) {
        out = pending_wheel > 0 ? MENU_PAD_UP : MENU_PAD_DOWN;
        pending_wheel += pending_wheel > 0 ? -1 : 1;
        follow_target = -1;
        reason = "wheel";
    } else if (p->left_click) {
        follow_target = -1;
        /* Check the click on the same sample; never defer activation to a different highlight. */
        if (hovered >= 0 && hovered == selected && !menus[menu].rows[hovered].unavailable &&
            menu_geometry_verified(menu)) {
            out = MENU_PAD_ACCEPT;
            reason = "accept";
        } else {
            reason = !menu_geometry_verified(menu) ? "click refused: geometry unverified"
                     : hovered < 0                   ? "click refused: no row under cursor"
                                                     : "click refused: highlight differs";
        }
    } else if (follow_target >= 0 && follow_target == hovered && selected >= 0 && follow_target != selected &&
               !menus[menu].rows[follow_target].unavailable) {
        out = follow_target < selected ? MENU_PAD_UP : MENU_PAD_DOWN;
        reason = "follow hover";
    } else {
        if (follow_target == selected) follow_target = -1;
        reason = hovered < 0 ? "no row" : "on selection";
    }
    if (out) release_pending = 1;
    return out;
}

const char *menu_last_reason(void) { return reason; }
