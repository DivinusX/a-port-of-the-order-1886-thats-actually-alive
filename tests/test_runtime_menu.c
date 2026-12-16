/* NM-5C original menus with a PC mouse: the mirror, geometry, hit-test and pointer decisions
 * (src/runtime_menu.c). The game is simulated by applying each D-pad step to the mirrored
 * selection, the way the engine would answer with SetMenuOptionSelected. */
#include <math.h>
#include <stdio.h>
#include "runtime_menu.h"
#include "../gpu/ps4gpu.h"

static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void build(int menu, int rows, const int *spacing) {
    for (int i = 0; i < rows; i++) {
        menu_on_text(menu, i, spacing ? spacing[i] : 0);
        menu_on_add(menu, i, 5); /* kOptionCall */
    }
    menu_on_open(menu); /* production pages send Text/Add before OpenMenu */
}

/* Centre of a row in stage units. */
static void centre(int menu, int option, float *x, float *y) {
    MenuRect r = {0, 0, 0, 0};
    menu_row_rect(menu, option, &r);
    *x = (r.x0 + r.x1) / 2;
    *y = (r.y0 + r.y1) / 2;
}

/* One pad sample: the decision, applied by the "game". */
static uint32_t sample(int menu, MenuPointer p) {
    const uint32_t out = menu_pointer_step(&p);
    const int sel = menu_selected(menu);
    if (out & MENU_PAD_UP) menu_on_selected(menu, sel - 1);
    if (out & MENU_PAD_DOWN) menu_on_selected(menu, sel + 1);
    return out;
}

static void test_geometry(void) {
    menu_reset();
    const int spacing[4] = {0, 1, 0, 2};
    build(MENU_SETTINGS, 4, spacing);
    MenuRect r;
    CHECK(menu_row_rect(MENU_SETTINGS, 0, &r) && fabsf(r.y0 - 246.8f) < 0.01f && fabsf(r.x0 - 335.25f) < 0.01f,
          "first row at the anchor + kOptionX/kOptionYStart: %f %f", r.x0, r.y0);
    CHECK(menu_row_rect(MENU_SETTINGS, 1, &r) && fabsf(r.y0 - (246.8f + 41.3f)) < 0.01f, "default spacing: %f", r.y0);
    CHECK(menu_row_rect(MENU_SETTINGS, 2, &r) && fabsf(r.y0 - (246.8f + 41.3f + 60.0f)) < 0.01f, "spacing type 1 adds 60: %f", r.y0);
    CHECK(menu_row_rect(MENU_SETTINGS, 3, &r) && fabsf(r.y0 - (246.8f + 41.3f + 60.0f + 41.3f)) < 0.01f, "row 3: %f", r.y0);
    CHECK(!menu_row_rect(MENU_SETTINGS, 4, &r), "no row beyond the list");
    float x, y;
    centre(MENU_SETTINGS, 2, &x, &y);
    CHECK(menu_hit_test(x, y) == 2, "hit-test the row centre");
    CHECK(menu_hit_test(x, 100.0f) == -1 && menu_hit_test(100.0f, y) == -1, "outside the rows: no hit");
    /* A text without AddMenuOption is not a row yet. */
    menu_on_text(MENU_SETTINGS, 5, 0);
    CHECK(!menu_row_rect(MENU_SETTINGS, 5, &r), "text only: not laid out");

    /* The retail pause page uses AddMenuOption (not the centered variant). */
    menu_reset();
    build(MENU_PAUSE, 5, NULL);
    CHECK(menu_hit_test(471.0f, 284.6f) == 0, "physical first-pause point on row 0");
    CHECK(menu_hit_test(432.3f, 328.2f) == 1, "physical second-pause point on row 1");
    CHECK(menu_hit_test(21.1f, 461.7f) == -1 && menu_hit_test(386.3f, 522.5f) == -1, "outside the pause list");
    /* LanguageMenu is centered under its authored +100 x placement. */
    menu_reset();
    build(MENU_LANGUAGE, 4, NULL);
    CHECK(menu_row_rect(MENU_LANGUAGE, 0, &r) && fabsf(r.y0 - (400.0f - 41.3f * 2)) < 0.01f &&
          fabsf((r.x0 + r.x1) / 2 - 960.8f) < 0.01f, "centered language page placement");

    /* Scrolling list: only the visible window has rows. */
    menu_reset();
    build(MENU_CHAPTER_SELECTION, 9, NULL);
    CHECK(menu_row_rect(MENU_CHAPTER_SELECTION, 4, &r) && !menu_row_rect(MENU_CHAPTER_SELECTION, 5, &r), "window of 5");
    for (int i = 1; i <= 6; i++) menu_on_selected(MENU_CHAPTER_SELECTION, i);
    CHECK(!menu_row_rect(MENU_CHAPTER_SELECTION, 1, &r) && menu_row_rect(MENU_CHAPTER_SELECTION, 2, &r) &&
          menu_row_rect(MENU_CHAPTER_SELECTION, 6, &r), "window follows the highlight down");
    CHECK(menu_row_rect(MENU_CHAPTER_SELECTION, 2, &r) && fabsf(r.y0 - (400.0f - 70.0f)) < 0.01f, "top visible row at the chapter start");
    menu_on_selected(MENU_CHAPTER_SELECTION, 8);
    CHECK(menu_row_rect(MENU_CHAPTER_SELECTION, 4, &r) && menu_row_rect(MENU_CHAPTER_SELECTION, 8, &r), "last row: window at the end");
}

static void test_stack(void) {
    menu_reset();
    CHECK(menu_active() == 0 && menu_open_count() == 0, "nothing open");
    build(MENU_PAUSE, 3, NULL);
    build(MENU_SETTINGS, 3, NULL);
    CHECK(menu_active() == MENU_SETTINGS && menu_open_count() == 2, "newest open menu is active");
    menu_on_visibility(MENU_SETTINGS, 1);
    CHECK(menu_active() == MENU_PAUSE && menu_open_count() == 1, "back to the pause menu");
    menu_on_visibility(MENU_SETTINGS, 0);
    CHECK(menu_active() == MENU_SETTINGS && menu_open_count() == 2, "unhide restores the same page");
    menu_on_close(MENU_SETTINGS, 0);
    CHECK(menu_active() == MENU_PAUSE && menu_open_count() == 1, "child close restores its parent");
    menu_on_visibility(MENU_SETTINGS, 0);
    CHECK(menu_active() == MENU_PAUSE, "visibility cannot open a closed page");
    menu_on_open(MENU_SETTINGS);
    CHECK(menu_selected(MENU_SETTINGS) == 0 && menu_row_rect(MENU_SETTINGS, 0, &(MenuRect){0}),
          "rows persist through close and reopen, highlight initializes at row 0");
    menu_on_close(MENU_SETTINGS, 1);
    CHECK(menu_active() == 0 && menu_open_count() == 0, "clear stack returns to gameplay");
}

static void test_hover_follow(void) {
    menu_reset();
    build(MENU_SETTINGS, 6, NULL);
    float x, y;
    centre(MENU_SETTINGS, 4, &x, &y);
    MenuPointer p = {1, x, y, 1, 0, 0, 0};
    int presses = 0, samples = 0;
    while (menu_selected(MENU_SETTINGS) != 4 && samples < 40) {
        const uint32_t out = sample(MENU_SETTINGS, p);
        CHECK(!(out & (MENU_PAD_ACCEPT | MENU_PAD_BACK | MENU_PAD_UP)), "only down steps towards row 4");
        presses += out != 0;
        samples++;
        p.moved = 0;
    }
    CHECK(menu_selected(MENU_SETTINGS) == 4 && presses == 4 && samples == 7, "4 distinct presses, released in between: %d in %d",
          presses, samples);
    for (int i = 0; i < 5; i++) CHECK(sample(MENU_SETTINGS, p) == 0, "on the hovered row: nothing");
    /* The controller moves the highlight; a resting cursor does not pull it back. */
    menu_on_selected(MENU_SETTINGS, 1);
    for (int i = 0; i < 10; i++) CHECK(sample(MENU_SETTINGS, p) == 0, "resting cursor never fights the controller");
    /* Motion re-arms the hover. */
    p.moved = 1;
    CHECK(sample(MENU_SETTINGS, p) == MENU_PAD_DOWN, "moving the mouse again follows it");
    /* An unavailable row is never stepped to. */
    menu_on_availability(MENU_SETTINGS, 4, 0);
    menu_on_selected(MENU_SETTINGS, 1);
    p.moved = 1;
    sample(MENU_SETTINGS, (MenuPointer){0, 0, 0, 0, 0, 0, 0}); /* clear the pacing */
    CHECK(sample(MENU_SETTINGS, p) == 0, "unavailable row: no steps");
}

static void test_clicks(void) {
    menu_reset();
    build(MENU_SETTINGS, 4, NULL);
    float x, y;
    centre(MENU_SETTINGS, 0, &x, &y);
    MenuPointer p = {1, x, y, 0, 1, 0, 0};
    CHECK(sample(MENU_SETTINGS, p) == MENU_PAD_ACCEPT, "verified, highlighted and under the cursor: accept");
    p.left_click = 0;
    CHECK(sample(MENU_SETTINGS, p) == 0, "release sample after the press");
    /* Click over another row than the highlighted one: refused. */
    centre(MENU_SETTINGS, 2, &x, &y);
    MenuPointer q = {1, x, y, 0, 1, 0, 0};
    CHECK(sample(MENU_SETTINGS, q) == 0, "hovered differs from the highlight: no accept");
    /* Click outside every row: refused. */
    MenuPointer o = {1, 1800.0f, 700.0f, 0, 1, 0, 0};
    CHECK(sample(MENU_SETTINGS, o) == 0, "no row under the cursor: no accept");
    /* Right click: back, wherever the cursor is; wheel: one step per notch. */
    MenuPointer b = {1, 1800.0f, 700.0f, 0, 0, 1, 0};
    CHECK(sample(MENU_SETTINGS, b) == MENU_PAD_BACK, "right click backs out");
    MenuPointer w = {1, 1800.0f, 700.0f, 0, 0, 0, -2};
    CHECK(sample(MENU_SETTINGS, w) == 0, "release sample keeps the wheel notches");
    w.wheel = 0;
    CHECK(sample(MENU_SETTINGS, w) == MENU_PAD_DOWN, "first notch down");
    CHECK(sample(MENU_SETTINGS, w) == 0, "release");
    CHECK(sample(MENU_SETTINGS, w) == MENU_PAD_DOWN, "second notch down");
    CHECK(sample(MENU_SETTINGS, w) == 0 && sample(MENU_SETTINGS, w) == 0, "nothing left over");
    /* An edge that arrives during a release sample is kept for the next one. */
    MenuPointer r1 = {1, 1800.0f, 700.0f, 0, 0, 1, 0};
    sample(MENU_SETTINGS, r1); /* back */
    MenuPointer r2 = {1, 1800.0f, 700.0f, 0, 0, 1, 0};
    CHECK(sample(MENU_SETTINGS, r2) == 0, "release sample");
    r2.right_click = 0;
    CHECK(sample(MENU_SETTINGS, r2) == MENU_PAD_BACK, "the edge from the release sample is not lost");
    /* Leaving the menus drops anything pending. */
    MenuPointer late = {1, 1800.0f, 700.0f, 0, 0, 1, 0};
    sample(MENU_SETTINGS, late);
    menu_on_close(MENU_SETTINGS, 0);
    CHECK(menu_pointer_step(&late) == 0, "no menu: nothing");
    build(MENU_SETTINGS, 4, NULL);
    MenuPointer still = {1, 1800.0f, 700.0f, 0, 0, 0, 0};
    CHECK(sample(MENU_SETTINGS, still) == 0, "nothing replays after reopening");

    /* A click during the forced release cannot activate a later highlight. */
    centre(MENU_SETTINGS, 0, &x, &y);
    CHECK(sample(MENU_SETTINGS, b) == MENU_PAD_BACK, "back starts a release sample");
    CHECK(sample(MENU_SETTINGS, (MenuPointer){1, x, y, 0, 1, 0, 0}) == 0, "busy click is discarded");
    CHECK(sample(MENU_SETTINGS, (MenuPointer){1, x, y, 0, 0, 0, 0}) == 0, "busy click cannot replay");

    CHECK(sample(MENU_SETTINGS, b) == MENU_PAD_BACK, "back starts another release sample");
    w.wheel = -2;
    CHECK(sample(MENU_SETTINGS, w) == 0, "wheel queued on the original page");
    build(MENU_GAME_SETTINGS, 4, NULL);
    CHECK(sample(MENU_GAME_SETTINGS, still) == 0, "wheel cannot scroll a newly opened page");
    menu_on_close(MENU_GAME_SETTINGS, 0);
    CHECK(sample(MENU_SETTINGS, still) == 0, "wheel cannot replay on return either");
}

static void test_activation_coverage(void) {
    const int pages[] = {MENU_ORDER, MENU_PAUSE, MENU_SETTINGS, MENU_GAME_SETTINGS, MENU_CONTROLS,
                         MENU_DISPLAY, MENU_AUDIO, MENU_DISPLAY_SETTINGS, MENU_QUIT_TO_TITLE};
    for (size_t i = 0; i < sizeof pages / sizeof *pages; i++) {
        const int menu = pages[i];
        menu_reset();
        build(menu, 2, NULL);
        float x, y;
        centre(menu, 0, &x, &y);
        const MenuPointer click = {1, x, y, 0, 1, 0, 0};
        CHECK(sample(menu, click) == MENU_PAD_ACCEPT, "menu %d sends one stock accept", menu);
        CHECK(menu_pointer_step(NULL) == 0, "release");
        menu_on_availability(menu, 0, 0);
        CHECK(sample(menu, click) == 0, "menu %d disabled item", menu);
        menu_on_availability(menu, 0, 1);
        menu_on_fade(menu);
        CHECK(sample(menu, click) == 0, "menu %d fading", menu);
        menu_on_visibility(menu, 1);
        CHECK(sample(menu, click) == 0, "menu %d hidden", menu);
    }

    menu_reset();
    build(MENU_ORDER, 2, NULL);
    build(MENU_QUIT_TO_TITLE, 2, NULL);
    CHECK(menu_active() == MENU_QUIT_TO_TITLE, "the confirmation is a separate page");
    CHECK(sample(MENU_QUIT_TO_TITLE, (MenuPointer){1, 440, 262, 0, 1, 0, 0}) == MENU_PAD_ACCEPT,
          "a confirmation needs its own matching click");
    menu_on_close(MENU_QUIT_TO_TITLE, 0);
    CHECK(menu_active() == MENU_ORDER, "the original close action returns to the parent");

    menu_on_text(MENU_ORDER, 0, 0);
    menu_on_add(MENU_ORDER, 0, 10); /* slider: not a click action */
    menu_on_open(MENU_ORDER);
    CHECK(sample(MENU_ORDER, (MenuPointer){1, 440, 262, 0, 1, 0, 0}) == 0, "slider is refused");
    menu_on_selected(MENU_ORDER, 1);
    CHECK(sample(MENU_ORDER, (MenuPointer){1, 440, 310, 0, 1, 0, 0}) == 0, "row from older build is refused");
    build(MENU_ARMORY, 1, NULL);
    CHECK(sample(MENU_ARMORY, (MenuPointer){1, 860.8f, 400, 0, 1, 0, 0}) == 0, "unsupported costume page");
}

static void test_chapter_activation(void) {
    menu_reset();
    for (int row = 0; row < 7; row++) menu_on_chapter_option(0, row, 1);
    menu_on_chapter_option(1, 0, 1);
    menu_on_chapter_option(1, 1, 0);
    menu_on_open(MENU_CHAPTER_SELECTION);
    const MenuPointer first = {1, 440, 347, 0, 1, 0, 0};
    CHECK(menu_pointer_step(&first) == 0, "nothing clickable before the chapter value is published");
    menu_on_chapter_value(0);
    CHECK(menu_pointer_step(&first) == MENU_PAD_ACCEPT, "first chapter row activates");
    menu_pointer_step(NULL);
    for (int row = 1; row < 7; row++) menu_on_selected(MENU_CHAPTER_SELECTION, row);
    const MenuPointer last = {1, 440, 510, 0, 1, 0, 0};
    CHECK(menu_pointer_step(&last) == MENU_PAD_ACCEPT, "last chapter row follows the scroll window");
    menu_pointer_step(NULL);
    menu_on_selected(MENU_CHAPTER_SELECTION, 0);
    menu_on_chapter_value(1);
    CHECK(menu_hit_test(last.x, last.y) == -1, "old chapter rows are no longer visible");
    menu_on_selected(MENU_CHAPTER_SELECTION, 1);
    CHECK(menu_pointer_step(&(MenuPointer){1, 440, 385, 0, 1, 0, 0}) == 0, "locked chapter row");
    menu_on_close(MENU_CHAPTER_SELECTION, 0);
    menu_on_open(MENU_CHAPTER_SELECTION);
    CHECK(menu_pointer_step(&first) == 0, "a reopened page awaits the current chapter");
}

/* V278-INPUT-01: the production order seen in every traced Chapter Select entry
 * (nm5c 20261213T162752Z, nm6r3 20261215T045149Z): the page sends one generic Text/Add for
 * option 0, then the chapter value, then OpenMenu. Opening must keep the shown chapter's
 * mission rows; the option-0 placeholder build must not shrink them to row 0. */
static void test_chapter_open_after_placeholder_build(void) {
    menu_reset();
    for (int row = 0; row < 5; row++) menu_on_chapter_option(0, row, 1);
    menu_on_text(MENU_CHAPTER_SELECTION, 0, 0);
    menu_on_add(MENU_CHAPTER_SELECTION, 0, 5);
    menu_on_chapter_value(0);
    menu_on_open(MENU_CHAPTER_SELECTION);
    for (int row = 0; row < 5; row++) {
        menu_on_selected(MENU_CHAPTER_SELECTION, row);
        float x, y;
        centre(MENU_CHAPTER_SELECTION, row, &x, &y);
        CHECK(menu_pointer_step(&(MenuPointer){1, x, y, 0, 1, 0, 0}) == MENU_PAD_ACCEPT,
              "mission row %d confirms by click right after opening", row);
        menu_pointer_step(NULL);
    }
    /* Locked missions stay refused, and right click stays Back. */
    menu_on_chapter_option(0, 3, 0);
    menu_on_selected(MENU_CHAPTER_SELECTION, 3);
    float x, y;
    centre(MENU_CHAPTER_SELECTION, 3, &x, &y);
    CHECK(menu_pointer_step(&(MenuPointer){1, x, y, 0, 1, 0, 0}) == 0, "locked mission row is refused");
    menu_pointer_step(NULL);
    CHECK(menu_pointer_step(&(MenuPointer){1, x, y, 0, 0, 1, 0}) == MENU_PAD_BACK, "right click stays Back");
}

static uint32_t widget(float x, float y, int flags, int moved, int wheel) {
    return menu_pointer_step(&(MenuPointer){1, x, y, moved, flags, 0, wheel});
}

static void test_settings_widgets(void) {
    menu_reset();
    menu_on_text(MENU_AUDIO, 0, 1);
    menu_on_add(MENU_AUDIO, 0, 11);
    menu_on_text(MENU_AUDIO, 1, 0);
    menu_on_add(MENU_AUDIO, 1, 4);
    menu_on_open(MENU_AUDIO);
    CHECK(widget(695, 287, 1, 0, 0) == 0, "track waits for the engine's initial value");
    menu_on_widget_value(MENU_AUDIO, 0, 8);
    CHECK(widget(695, 279, 1, 0, 0) == 0, "slider label is not the track");
    CHECK(widget(695, 287, 1, 0, 0) == MENU_PAD_RIGHT, "track click targets volume maximum");
    CHECK(widget(695, 287, 0, 0, 0) == 0 && widget(695, 287, 0, 0, 0) == 0,
          "no second step without acknowledgement");
    menu_on_widget_value(MENU_AUDIO, 0, 9);
    CHECK(widget(695, 287, 0, 0, 0) == MENU_PAD_RIGHT, "acknowledged step continues to the target");
    menu_on_widget_value(MENU_AUDIO, 0, 10);
    CHECK(widget(695, 287, 0, 0, 0) == 0 && widget(695, 287, 0, 0, 0) == 0, "no step past volume 10");
    CHECK(widget(695, 287, PS4GPU_MENU_CLICK | PS4GPU_MENU_HELD, 0, 0) == 0, "drag starts at thumb");
    CHECK(widget(200, 287, PS4GPU_MENU_HELD, 1, 0) == MENU_PAD_LEFT, "drag outside track clamps to 0");
    menu_on_widget_value(MENU_AUDIO, 0, 9);
    CHECK(widget(200, 287, PS4GPU_MENU_HELD, 0, 0) == 0, "release between drag steps");
    CHECK(widget(400, 290, PS4GPU_MENU_RESET, 1, 0) == 0, "viewport change drops the rest of the drag");
    menu_on_availability(MENU_AUDIO, 0, 0);
    CHECK(widget(335, 287, 1, 0, 0) == 0, "disabled track cannot adjust");
    menu_on_availability(MENU_AUDIO, 0, 1);
    menu_on_widget_value(MENU_AUDIO, 0, 0);
    CHECK(widget(335, 287, 1, 0, 0) == 0, "no decrement past volume 0");
    menu_on_selected(MENU_AUDIO, 1);
    menu_on_widget_value(MENU_AUDIO, 1, 1);
    CHECK(widget(755, 319, 1, 0, 0) == MENU_PAD_RIGHT, "audio mode value click advances");
    menu_pointer_step(NULL);
    CHECK(widget(755, 319, 0, 0, 1) == MENU_PAD_LEFT, "wheel over value goes previous");
    menu_pointer_step(NULL);
    CHECK(widget(400, 319, 0, 0, 1) == MENU_PAD_UP, "wheel over the label still navigates rows");

    menu_reset();
    menu_on_text(MENU_CONTROLS, 0, 1);
    menu_on_add(MENU_CONTROLS, 0, 10);
    menu_on_text(MENU_CONTROLS, 1, 0);
    menu_on_add(MENU_CONTROLS, 1, 3);
    menu_on_open(MENU_CONTROLS);
    menu_on_widget_value(MENU_CONTROLS, 0, 1);
    CHECK(widget(336, 287, 1, 0, 0) == 0, "sensitivity has a minimum of 1");
    CHECK(widget(375, 287, 1, 0, 0) == MENU_PAD_RIGHT, "40-unit sensitivity notch");
    for (int i = 0; i < 60; ++i)
        CHECK(widget(375, 287, 0, 0, 0) == 0, "missing slider ACK never repeats");
    menu_on_widget_value(MENU_CONTROLS, 0, 2);
    CHECK(widget(375, 287, 0, 0, 0) == 0, "late ACK cannot revive a gesture");
    menu_on_selected(MENU_CONTROLS, 1);
    menu_on_widget_value(MENU_CONTROLS, 1, 0);
    CHECK(widget(755, 301, 1, 0, 0) == MENU_PAD_RIGHT, "inversion off to on");
    menu_pointer_step(NULL);
    menu_on_widget_value(MENU_CONTROLS, 1, 1);
    CHECK(widget(755, 301, 1, 0, 0) == MENU_PAD_LEFT, "inversion on to off");
}

static void test_gamma(void) {
    menu_reset();
    menu_on_open(MENU_GAMMA);
    menu_on_widget_value(MENU_GAMMA, 0, 5);
    CHECK(widget(761, 614, PS4GPU_MENU_CLICK, 0, 0) == 0, "outside authored track and thumb");
    CHECK(widget(922.25f, 624, PS4GPU_MENU_CLICK, 0, 0) == MENU_PAD_LEFT, "stock Gamma decrement is Left");
    CHECK(widget(922.25f, 624, 0, 0, 0) == 0 && widget(922.25f, 624, 0, 0, 0) == 0,
          "Gamma waits for a value update, rather than driving the dot itself");
    menu_on_widget_value(MENU_GAMMA, 0, 4);
    CHECK(widget(922.25f, 624, 0, 0, 0) == 0, "observed target stops the track click");
    CHECK(widget(1002.25f, 624, PS4GPU_MENU_CLICK, 0, 0) == MENU_PAD_RIGHT, "stock Gamma increment is Right");
    menu_on_widget_value(MENU_GAMMA, 0, 5);
    CHECK(widget(1002.25f, 624, 0, 0, 0) == 0 && widget(1002.25f, 624, 0, 0, 0) == MENU_PAD_RIGHT,
          "Gamma reaches the next notch only after release and acknowledgement");
    menu_on_widget_value(MENU_GAMMA, 0, 6);
    CHECK(widget(1002.25f, 624, 0, 0, 0) == 0 && widget(1002.25f, 624, 0, 0, 0) == 0, "track click stops at notch 6");

    CHECK(widget(1002.25f, 624, PS4GPU_MENU_CLICK | PS4GPU_MENU_HELD, 0, 0) == 0, "Gamma drag starts at current thumb");
    for (int value = 5; value >= 0; --value) {
        CHECK(widget(740, 614, PS4GPU_MENU_HELD, 1, 0) == MENU_PAD_LEFT, "Gamma drag decrements to %d", value);
        menu_on_widget_value(MENU_GAMMA, 0, value);
        CHECK(widget(740, 614, PS4GPU_MENU_HELD, 1, 0) == 0, "release between Gamma decrements");
    }
    CHECK(widget(740, 614, 0, 0, 0) == 0, "no decrement past Gamma 0");
    CHECK(widget(759, 624, PS4GPU_MENU_CLICK | PS4GPU_MENU_HELD, 0, 0) == 0, "thumb extends left of track at Gamma 0");
    for (int value = 1; value <= 10; ++value) {
        CHECK(widget(1180, 635, PS4GPU_MENU_HELD, 1, 0) == MENU_PAD_RIGHT, "Gamma drag increments to %d", value);
        menu_on_widget_value(MENU_GAMMA, 0, value);
        CHECK(widget(1180, 635, PS4GPU_MENU_HELD, 1, 0) == 0, "release between Gamma increments");
    }
    CHECK(widget(1180, 635, 0, 0, 0) == 0, "no increment past Gamma 10");
    CHECK(widget(1166, 624, PS4GPU_MENU_CLICK | PS4GPU_MENU_HELD, 0, 0) == 0, "thumb extends right of track at Gamma 10");
    CHECK(widget(1122.25f, 624, PS4GPU_MENU_HELD, 1, 0) == MENU_PAD_LEFT, "right-end thumb can drag");
    menu_on_close(MENU_GAMMA, 0);
    menu_on_open(MENU_GAMMA);
    CHECK(widget(1162.25f, 624, 1, 0, 0) == 0, "reopened Gamma requires a new observation");
}

static void test_language_and_arrows(void) {

    menu_reset();
    build(MENU_LANGUAGE, 4, NULL);
    CHECK(widget(970, 350, 1, 0, 0) == 0, "no guessed localized label width for activation");
    CHECK(widget(848, 768, 1, 0, 0) == MENU_PAD_ACCEPT, "authored language Confirm icon");
    menu_pointer_step(NULL);
    CHECK(widget(1110, 762, 1, 0, 0) == MENU_PAD_BACK, "authored language Cancel text");

    menu_reset();
    const float y = 297;
    const int click = PS4GPU_MENU_CLICK, repeat = PS4GPU_MENU_REPEAT_CLICK;
    const int chapters[] = {3, 9, 18, 25}; // registration order, not ID arithmetic
    for (int i = 0; i < 4; ++i) {
        menu_on_chapter_name(chapters[i]);
        menu_on_chapter_option(chapters[i], 0, i != 3);
    }
    menu_on_chapter_name(9); /* duplicate names update text, not the order */
    menu_on_open(MENU_CHAPTER_SELECTION);
    menu_on_chapter_value(chapters[0]);
    CHECK(widget(296, y, repeat, 0, 0) == 0, "first chapter cannot decrement");
    CHECK(widget(900, 305, repeat, 0, 0) == 0, "outside authored next arrow");
    CHECK(widget(898, 304.49f, click | PS4GPU_MENU_HELD, 0, 0) == MENU_PAD_RIGHT,
          "first next-arrow hit sends horizontal navigation only");
    for (int i = 1; i < 3; ++i) {
        menu_on_chapter_value(chapters[i]);
        CHECK(widget(900, y, repeat, 0, 0) == 0, "acknowledgement cannot skip the mandatory release");
        CHECK(widget(900, y, PS4GPU_MENU_HELD, 0, 0) == 0, "holding never repeats");
        CHECK(widget(900, y, repeat, 0, 0) == MENU_PAD_RIGHT, "repeat next arrow from chapter %d", chapters[i]);
    }
    menu_on_chapter_value(chapters[3]);
    CHECK(widget(900, y, 0, 0, 0) == 0 && widget(900, y, repeat, 0, 0) == 0,
          "last chapter cannot increment");
    CHECK(widget(440, 348, click, 0, 0) == 0, "locked checkpoint still cannot accept");
    for (int i = 3; i > 0; --i) {
        CHECK(widget(296, y, repeat, 0, 0) == MENU_PAD_LEFT, "repeat previous arrow from chapter %d", chapters[i]);
        menu_on_chapter_value(chapters[i - 1]);
        CHECK(widget(296, y, 0, 0, 0) == 0, "released sample after previous");
    }
    CHECK(widget(440, 348, repeat, 0, 0) == 0 && menu_selected(MENU_CHAPTER_SELECTION) == 0,
          "a repeat cannot accept an unlocked checkpoint or move its highlight");
    CHECK(widget(900, y, repeat, 0, 0) == MENU_PAD_RIGHT, "alternate to next");
    menu_on_chapter_value(chapters[1]);
    CHECK(widget(296, y, 0, 0, 0) == 0 && widget(296, y, repeat, 0, 0) == MENU_PAD_LEFT,
          "alternate to previous after release");
    menu_on_fade(MENU_CHAPTER_SELECTION);
    CHECK(widget(900, y, repeat, 0, 0) == 0, "transition cannot queue a chapter press");
    menu_on_close(MENU_CHAPTER_SELECTION, 0);
    menu_on_open(MENU_CHAPTER_SELECTION);
    CHECK(widget(900, y, repeat, 0, 0) == 0, "reopen awaits current chapter publication");
    menu_on_chapter_value(chapters[0]);
    CHECK(widget(900, y, click, 0, 0) == MENU_PAD_RIGHT, "reopened chapter arrows resume from stock state");
}

int main(void) {
    test_geometry();
    test_stack();
    test_hover_follow();
    test_clicks();
    test_activation_coverage();
    test_chapter_activation();
    test_chapter_open_after_placeholder_build();
    test_settings_widgets();
    test_gamma();
    test_language_and_arrows();
    if (failures) {
        printf("runtime menu: %d failure(s)\n", failures);
        return 1;
    }
    puts("PASS: runtime menu mirror, stock clicks, guarded sliders, selectors, language and chapter arrows");
    return 0;
}
