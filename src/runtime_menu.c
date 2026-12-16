/* NM-5C: the original game menus with a PC mouse. See runtime_menu.h for the design. */
#include "runtime_menu.h"
#include <stdatomic.h>
#include <string.h>
#include "../gpu/ps4gpu.h"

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

/* Geometry only; activation has a separate page and row check. */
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

enum {
    OPTION_BOOLEAN = 0, OPTION_DIFFICULTY = 2, OPTION_INVERSION = 3, OPTION_AUDIO_MODE = 4,
    OPTION_CALL = 5, OPTION_OFF_ON = 6, OPTION_SLIDER10 = 10, OPTION_SLIDER11 = 11,
    OPTION_BOOLEAN_TP = 12, MAX_CHAPTERS = 64
};

static int accepts_regular_clicks(int menu) {
    switch (menu) {
    case MENU_ORDER: case MENU_PAUSE: case MENU_SETTINGS: case MENU_GAME_SETTINGS:
    case MENU_CONTROLS: case MENU_DISPLAY: case MENU_AUDIO: case MENU_DISPLAY_SETTINGS:
    case MENU_QUIT_TO_TITLE: case MENU_CHAPTER_SELECTION:
        return 1;
    default:
        return 0;
    }
}

typedef struct {
    uint8_t present, added, unavailable, spacing, type, value_known;
    int16_t value;
} Row;

typedef struct {
    int open, hidden, fading;
    unsigned order;         /* open sequence: the newest open menu is active */
    int selected;           /* option id the engine highlighted, -1 none */
    int top_visible, highest_selected;
    uint64_t text_build, add_build, accept_rows; /* complete Text/Add pairs in this build */
    Row rows[MENU_MAX_OPTIONS];
} MenuState;

static MenuState menus[MENU_MAX_ID];
static unsigned open_sequence;
static _Atomic int open_count;
static struct { uint64_t rows, available; } chapters[MAX_CHAPTERS];
static int chapter_shown = -1;
static uint8_t chapter_rank[MAX_CHAPTERS], named_chapters;

typedef struct {
    MenuRect track;
    float origin, step; /* first notch in stage units, then its spacing */
    int min, max;
    uint32_t decrease, increase;
} Slider;

static struct {
    Slider spec;
    int menu, row, target, dragging;
    int expected, wait;
} adjust;

/* Pointer pacing (game thread): a step is a one-sample press followed by a released sample. */
static int release_pending;
/* Hover follows the pointer only after it moves: the target is the row under the cursor at the
 * last motion, dropped once reached or after FOLLOW_SAMPLES samples without motion, so a resting
 * cursor never fights keyboard or controller navigation. */
enum { FOLLOW_SAMPLES = 2 * MENU_MAX_OPTIONS };
static int follow_target = -1, follow_idle;
/* Only non-activating edges can wait through the mandatory release sample. */
static int pending_right, pending_wheel;
static const char *reason = "idle";

static int valid_menu(int menu) { return menu > 0 && menu < MENU_MAX_ID; }
static int valid_option(int option) { return option >= 0 && option < MENU_MAX_OPTIONS; }

static void clear_pointer(void) {
    release_pending = 0;
    adjust.menu = 0;
    follow_target = -1;
    follow_idle = 0;
    pending_right = pending_wheel = 0;
}

void menu_reset(void) {
    memset(menus, 0, sizeof menus);
    for (int i = 0; i < MENU_MAX_ID; i++) menus[i].selected = -1;
    open_sequence = 0;
    atomic_store(&open_count, 0);
    memset(chapters, 0, sizeof chapters);
    chapter_shown = -1;
    memset(chapter_rank, 0, sizeof chapter_rank);
    named_chapters = 0;
    clear_pointer();
    reason = "idle";
}

static void recount(void) {
    int n = 0;
    for (int i = 1; i < MENU_MAX_ID; i++) n += menus[i].open && !menus[i].hidden;
    atomic_store_explicit(&open_count, n, memory_order_release);
}

static uint64_t row_bit(int option) { return UINT64_C(1) << option; }

void menu_on_open(int menu) {
    if (!valid_menu(menu)) return;
    clear_pointer();
    MenuState *m = &menus[menu];
    if (m->text_build || m->add_build) {
        /* Chapter Select's rows are the shown chapter's missions (menu_on_chapter_value); the page
         * sends one Text/Add placeholder for option 0 before OpenMenu, which must not reduce them
         * to row 0 (V278-INPUT-01). Every other page's rows are its complete Text/Add pairs. */
        m->accept_rows = menu == MENU_CHAPTER_SELECTION
            ? (chapter_shown >= 0 ? chapters[chapter_shown].rows : 0)
            : m->text_build & m->add_build;
        m->text_build = m->add_build = 0;
    }
    m->fading = 0;
    /* MenuApp populates rows before OpenMenu, and its open/close animations keep them.
     * OpenMenuAfterTransition applies SetColorPallete, which highlights option 0. */
    m->selected = (menu == MENU_CHAPTER_SELECTION || (m->rows[0].present && m->rows[0].added)) ? 0 : -1;
    m->top_visible = 0;
    m->highest_selected = kind_of(menu).max_visible - 1;
    m->open = 1;
    m->order = ++open_sequence;
    recount();
}

void menu_on_close(int menu, int clear_stack) {
    if (!valid_menu(menu)) return;
    const int previous = menu_active();
    if (menu == MENU_GAMMA || clear_stack || menu == MENU_LOADING)
        menus[MENU_GAMMA].rows[0].value_known = 0;
    if (menu == MENU_CHAPTER_SELECTION || clear_stack || menu == MENU_LOADING) {
        // OpenMenuVis(false) hides the chapter clips until the next value update.
        chapter_shown = -1;
        menus[MENU_CHAPTER_SELECTION].accept_rows = 0;
        memset(menus[MENU_CHAPTER_SELECTION].rows, 0, sizeof menus[MENU_CHAPTER_SELECTION].rows);
    }
    if (clear_stack || menu == MENU_LOADING) {
        for (int i = 1; i < MENU_MAX_ID; i++) menus[i].open = 0;
        clear_pointer();
    } else {
        if (previous == menu) clear_pointer();
        menus[menu].open = 0;
    }
    const int active = menu_active();
    if (active != previous && active) menus[active].fading = 0;
    recount();
}

void menu_on_visibility(int menu, int hidden) {
    if (!valid_menu(menu)) return;
    const int previous = menu_active();
    menus[menu].hidden = hidden != 0;
    if (!hidden) menus[menu].fading = 0;
    if (menu_active() != previous) clear_pointer();
    recount();
}

void menu_on_fade(int menu) {
    if (valid_menu(menu)) menus[menu].fading = 1;
}

void menu_on_text(int menu, int option, int spacing_type) {
    if (!valid_menu(menu) || !valid_option(option)) return;
    Row *r = &menus[menu].rows[option];
    if (r->present && r->added) r->value_known = 0;
    if (adjust.menu == menu && adjust.row == option) adjust.menu = 0;
    r->present = 1;
    r->spacing = (uint8_t)(spacing_type >= 0 && spacing_type <= 3 ? spacing_type : 0);
    menus[menu].text_build |= row_bit(option);
    menus[menu].accept_rows &= ~row_bit(option);
}

void menu_on_add(int menu, int option, int option_type) {
    if (!valid_menu(menu) || !valid_option(option)) return;
    if (adjust.menu == menu && adjust.row == option) adjust.menu = 0;
    MenuState *m = &menus[menu];
    m->rows[option].added = 1;
    m->rows[option].type = option_type >= 0 && option_type <= OPTION_BOOLEAN_TP
        ? (uint8_t)option_type : UINT8_MAX;
    m->add_build |= row_bit(option);
    m->accept_rows &= ~row_bit(option);
}

void menu_on_availability(int menu, int option, int available) {
    if (!valid_menu(menu) || !valid_option(option)) return;
    menus[menu].rows[option].unavailable = !available;
    if (!available && adjust.menu == menu && adjust.row == option) adjust.menu = 0;
}

static void chapter_row(int row, int available) {
    menus[MENU_CHAPTER_SELECTION].rows[row] = (Row){
        .present = 1, .added = 1, .unavailable = !available, .type = OPTION_CALL
    };
}

void menu_on_chapter_option(int chapter, int option, int available) {
    if (chapter < 0 || chapter >= MAX_CHAPTERS || !valid_option(option)) return;
    const uint64_t bit = row_bit(option);
    chapters[chapter].rows |= bit;
    if (available) chapters[chapter].available |= bit;
    else chapters[chapter].available &= ~bit;
    if (chapter == chapter_shown) {
        chapter_row(option, available);
        menus[MENU_CHAPTER_SELECTION].accept_rows |= bit;
    }
}

void menu_on_chapter_value(int chapter) {
    MenuState *m = &menus[MENU_CHAPTER_SELECTION];
    chapter_shown = chapter >= 0 && chapter < MAX_CHAPTERS ? chapter : -1;
    memset(m->rows, 0, sizeof m->rows);
    m->accept_rows = chapter_shown >= 0 ? chapters[chapter].rows : 0;
    for (int row = 0; row < MENU_MAX_OPTIONS; row++) {
        const uint64_t bit = row_bit(row);
        if (m->accept_rows & bit) chapter_row(row, (chapters[chapter].available & bit) != 0);
    }
    m->top_visible = 0;
    m->highest_selected = kind_of(MENU_CHAPTER_SELECTION).max_visible - 1;
    if (menu_active() == MENU_CHAPTER_SELECTION) {
        // The chapter changes within the same page; the emitted direction still needs release.
        const int release = release_pending;
        clear_pointer();
        release_pending = release;
    }
}

void menu_on_chapter_name(int chapter) {
    if (chapter >= 0 && chapter < MAX_CHAPTERS && !chapter_rank[chapter])
        chapter_rank[chapter] = ++named_chapters;
}

void menu_on_widget_value(int menu, int option, int value) {
    if (!valid_menu(menu) || !valid_option(option) || value < INT16_MIN || value > INT16_MAX) return;
    Row *r = &menus[menu].rows[option];
    if (adjust.menu == menu && adjust.row == option && adjust.wait && value != r->value) {
        if (value == adjust.expected) adjust.wait = 0;
        else adjust.menu = 0; /* an unrelated change or a non-unit stock step */
    }
    r->value = (int16_t)value;
    r->value_known = 1;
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
    if (adjust.menu == menu && adjust.row != index) adjust.menu = 0;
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
        const float x = STAGE_ANCHOR_X + (menu == MENU_LANGUAGE ? 100.0f : 0.0f);
        r.x0 = x - CENTRED_HALF_WIDTH;
        r.x1 = x + CENTRED_HALF_WIDTH;
    } else {
        r.x0 = STAGE_ANCHOR_X + OPTION_X;
        r.x1 = r.x0 + ROW_WIDTH;
    }
    r.y0 = STAGE_ANCHOR_Y + y;
    r.y1 = r.y0 + height;
    *out = r;
    return 1;
}

static int contains(MenuRect rect, float x, float y) {
    return x >= rect.x0 && x < rect.x1 && y >= rect.y0 && y < rect.y1;
}

static int row_ready(const MenuState *m, int row) {
    return valid_option(row) && !m->fading && !m->text_build && !m->add_build &&
           (m->accept_rows & row_bit(row)) && !m->rows[row].unavailable;
}

/* Authored MenuApp track bounds. Controls.OptionSlider10 dot = (value-1)*40;
 * Audio.OptionSlider11 dot = value*36. Gamma's clip is translated +100 on MenuHandler. */
static int slider_type(int menu, const Row *r) {
    if (menu == MENU_CONTROLS && r->type == OPTION_SLIDER10) return OPTION_SLIDER10;
    if (menu == MENU_AUDIO && r->type == OPTION_SLIDER11) return OPTION_SLIDER11;
    return 0;
}

static MenuRect row_track(MenuRect r) {
    return (MenuRect){r.x0 - 0.5f, r.y0 + 34.5f, r.x0 + 360.5f, r.y0 + 45.5f};
}

static int slider_at(int menu, int row, float x, float y, Slider *s) {
    if (menu == MENU_GAMMA) {
        *s = (Slider){{761.75f, 618.45f, 1162.75f, 629.45f}, 762.25f, 40, 0, 10,
                      MENU_PAD_LEFT, MENU_PAD_RIGHT};
        // The 10×10 SliderDot can extend past the track at either endpoint.
        const Row *r = &menus[MENU_GAMMA].rows[0];
        if (r->value_known && r->value >= s->min && r->value <= s->max) {
            const float cx = s->origin + (r->value - s->min) * s->step;
            if (contains((MenuRect){cx - 5, 619.2f, cx + 5, 629.2f}, x, y)) return 1;
        }
    } else {
        if (!valid_option(row)) return 0;
        const int type = slider_type(menu, &menus[menu].rows[row]);
        MenuRect rect;
        if (!type || !menu_row_rect(menu, row, &rect)) return 0;
        *s = (Slider){row_track(rect), rect.x0, type == OPTION_SLIDER10 ? 40 : 36,
                      type == OPTION_SLIDER10 ? 1 : 0, 10, MENU_PAD_LEFT, MENU_PAD_RIGHT};
    }
    return contains(s->track, x, y);
}

static int slider_target(const Slider *s, float x) {
    const float notch = (x - s->origin) / s->step;
    if (notch <= 0) return s->min;
    if (notch >= s->max - s->min) return s->max;
    return s->min + (int)(notch + 0.5f);
}

static int selector_at(int menu, int row, float x, float y) {
    if (menu != MENU_GAME_SETTINGS && menu != MENU_AUDIO && menu != MENU_CONTROLS &&
        menu != MENU_DISPLAY && menu != MENU_DISPLAY_SETTINGS) return 0;
    const MenuState *m = &menus[menu];
    if (!row_ready(m, row) || !m->rows[row].value_known) return 0;
    const Row *r = &m->rows[row];
    switch (r->type) {
    case OPTION_BOOLEAN: case OPTION_INVERSION: case OPTION_OFF_ON: case OPTION_BOOLEAN_TP:
        if (r->value != 0 && r->value != 1) return 0;
        break;
    case OPTION_DIFFICULTY: case OPTION_AUDIO_MODE: break;
    default: return 0;
    }
    MenuRect rect;
    if (!menu_row_rect(menu, row, &rect)) return 0;
    // Authored TextValue field; these widgets have no arrow glyphs.
    return contains((MenuRect){rect.x0 + 376, rect.y0, rect.x0 + 593, rect.y0 + 34.45f}, x, y);
}

static uint32_t tick_slider(int menu) {
    enum { ACK_SAMPLES = 48 };
    const MenuState *m = &menus[menu];
    const Row *r = &m->rows[adjust.row];
    if (m->fading || r->unavailable || !r->value_known ||
        r->value < adjust.spec.min || r->value > adjust.spec.max ||
        (menu != MENU_GAMMA && (m->selected != adjust.row || !row_ready(m, adjust.row)))) {
        adjust.menu = 0;
        reason = "slider unavailable";
        return 0;
    }
    if (adjust.wait) {
        if (--adjust.wait == 0) {
            adjust.menu = 0;
            reason = "slider acknowledgement timed out";
        } else reason = "slider awaiting value";
        return 0;
    }
    const int current = r->value;
    if (current == adjust.target) {
        if (!adjust.dragging) adjust.menu = 0;
        reason = "slider at target";
        return 0;
    }
    const int increase = adjust.target > current;
    adjust.expected = current + (increase ? 1 : -1);
    adjust.wait = ACK_SAMPLES;
    reason = increase ? "slider increase" : "slider decrease";
    return increase ? adjust.spec.increase : adjust.spec.decrease;
}

static int click_widget(int menu, int hovered, int selected, const MenuPointer *p, uint32_t *out) {
    const MenuState *m = &menus[menu];
    const float x = p->x, y = p->y;
    if (menu == MENU_CHAPTER_SELECTION && chapter_shown >= 0 && !m->fading) {
        const int rank = chapter_rank[chapter_shown];
        if (contains((MenuRect){289.2f, 289.5f, 303.2f, 304.5f}, x, y)) {
            if (rank > 1) *out = MENU_PAD_LEFT; /* Left/Right change chapter; Up/Down move checkpoints. */
            reason = *out ? "previous chapter" : "chapter arrow unavailable";
            return 1;
        }
        if (contains((MenuRect){894.15f, 289.5f, 908.15f, 304.5f}, x, y)) {
            if (rank > 0 && rank < named_chapters) *out = MENU_PAD_RIGHT;
            reason = *out ? "next chapter" : "chapter arrow unavailable";
            return 1;
        }
    }
    if (p->left_click & PS4GPU_MENU_REPEAT_CLICK) {
        reason = "repeat refused: no enabled chapter arrow";
        return 1;
    }
    if (menu == MENU_LANGUAGE && !m->fading) {
        // Next/Cancel use the authored button icon and text field separately.
        if (contains((MenuRect){829.05f, 750.05f, 861.05f, 782.05f}, x, y) ||
            contains((MenuRect){865.55f, 752.85f, 976.55f, 781.75f}, x, y)) {
            if (row_ready(m, selected) && m->rows[selected].type == OPTION_CALL) *out = MENU_PAD_ACCEPT;
            reason = *out ? "confirm language" : "language unavailable";
            return 1;
        }
        if (contains((MenuRect){1042.1f, 750.05f, 1074.1f, 782.05f}, x, y) ||
            contains((MenuRect){1078.6f, 752.85f, 1189.6f, 781.75f}, x, y)) {
            *out = MENU_PAD_BACK;
            reason = "cancel language";
            return 1;
        }
    }
    if (hovered == selected && selector_at(menu, selected, x, y)) {
        const Row *r = &m->rows[selected];
        const int cycles = r->type == OPTION_DIFFICULTY || r->type == OPTION_AUDIO_MODE;
        *out = cycles || r->value == 0 ? MENU_PAD_RIGHT : MENU_PAD_LEFT;
        reason = "adjust selector";
        return 1;
    }
    return 0;
}

static int start_slider(int menu, int hovered, int selected, const MenuPointer *p, uint32_t *out) {
    const MenuState *m = &menus[menu];
    const float x = p->x, y = p->y;
    const int drag_start = p->left_click & PS4GPU_MENU_DRAG_START;
    const int row = menu == MENU_GAMMA ? 0 : hovered;
    Slider spec;
    if (!slider_at(menu, row, x, y, &spec)) return 0;
    const Row *r = &m->rows[row];
    if (m->fading || r->unavailable || (menu != MENU_GAMMA && (row != selected || !row_ready(m, row))) ||
        !r->value_known || r->value < spec.min || r->value > spec.max) {
        reason = "slider unavailable or value not observed";
        return 1;
    }
    adjust.spec = spec;
    adjust.menu = menu;
    adjust.row = row;
    adjust.target = drag_start ? r->value : slider_target(&spec, x);
    adjust.dragging = (p->left_click & PS4GPU_MENU_HELD) != 0;
    adjust.wait = 0;
    if (drag_start) reason = "slider drag armed";
    else *out = tick_slider(menu);
    return 1;
}

int menu_hit_test(float stage_x, float stage_y) {
    const int menu = menu_active();
    if (!menu) return -1;
    for (int option = 0; option < MENU_MAX_OPTIONS; option++) {
        MenuRect r;
        if (!menu_row_rect(menu, option, &r)) continue;
        if (contains(r, stage_x, stage_y) ||
            (slider_type(menu, &menus[menu].rows[option]) && contains(row_track(r), stage_x, stage_y)))
            return option;
    }
    return -1;
}

static uint32_t click_action(int menu, int hovered, int selected, const MenuPointer *p) {
    uint32_t out = 0;
    if (click_widget(menu, hovered, selected, p, &out) || start_slider(menu, hovered, selected, p, &out)) return out;
    const MenuState *m = &menus[menu];
    if (m->fading) reason = "click refused: fading";
    else if (!accepts_regular_clicks(menu)) reason = "click refused: unsupported page";
    else if (hovered < 0) reason = "click refused: no row under cursor";
    else if (hovered != selected) reason = "click refused: highlight differs";
    else if (m->rows[hovered].unavailable) reason = "click refused: unavailable";
    else if (!row_ready(m, hovered) || m->rows[hovered].type != OPTION_CALL)
        reason = "click refused: unregistered or unsupported row";
    else {
        reason = "accept";
        return MENU_PAD_ACCEPT;
    }
    return 0;
}

uint32_t menu_pointer_step(const MenuPointer *p) {
    const int menu = menu_active();
    if (!p || !p->valid || !menu) {
        /* Leaving the menu drops everything: nothing queued replays later. */
        clear_pointer();
        reason = "no menu";
        return 0;
    }
    const int pressed = p->left_click & (PS4GPU_MENU_CLICK | PS4GPU_MENU_REPEAT_CLICK);
    const int drag_start = p->left_click & PS4GPU_MENU_DRAG_START;
    const int hovered = menu_hit_test(p->x, p->y);
    const int selected = menus[menu].selected;
    const int selector_wheel = p->wheel && hovered == selected && selector_at(menu, selected, p->x, p->y);
    pending_right |= p->right_click != 0;
    const int wheel = selector_wheel ? 0 : pending_wheel + p->wheel;
    if (!selector_wheel) pending_wheel = wheel < -16 ? -16 : wheel > 16 ? 16 : wheel;
    if ((p->left_click & PS4GPU_MENU_RESET) || pending_right || p->wheel || pressed ||
        drag_start || adjust.menu != menu) adjust.menu = 0;
    if (adjust.menu && adjust.dragging) {
        const int held = p->left_click & PS4GPU_MENU_HELD;
        if (held) adjust.target = slider_target(&adjust.spec, p->x);
        adjust.dragging = held != 0;
    }
    if (p->moved && !adjust.menu) {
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
    } else if (selector_wheel) {
        follow_target = -1;
        out = p->wheel > 0 ? MENU_PAD_LEFT : MENU_PAD_RIGHT;
        reason = "wheel adjust selector";
    } else if (pressed) {
        follow_target = -1;
        out = click_action(menu, hovered, selected, p);
    } else if (drag_start) {
        follow_target = -1;
        reason = "drag refused: no track under press";
        start_slider(menu, hovered, selected, p, &out);
    } else if (adjust.menu) {
        out = tick_slider(menu);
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
