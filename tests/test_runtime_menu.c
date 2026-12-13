/* NM-5C original menus with a PC mouse: the mirror, geometry, hit-test and pointer decisions
 * (src/runtime_menu.c). The game is simulated by applying each D-pad step to the mirrored
 * selection, the way the engine would answer with SetMenuOptionSelected. */
#include <math.h>
#include <stdio.h>
#include "runtime_menu.h"

static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void build(int menu, int rows, const int *spacing) {
    for (int i = 0; i < rows; i++) {
        menu_on_text(menu, i, spacing ? spacing[i] : 0);
        menu_on_add(menu, i, 0);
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
    /* The unrelated centered language page keeps its layout. */
    menu_reset();
    build(MENU_LANGUAGE, 4, NULL);
    CHECK(menu_row_rect(MENU_LANGUAGE, 0, &r) && fabsf(r.y0 - (400.0f - 41.3f * 2)) < 0.01f &&
          fabsf((r.x0 + r.x1) / 2 - 860.8f) < 0.01f, "centered language layout unchanged");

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
    CHECK(sample(MENU_SETTINGS, p) == 0, "unverified geometry: no accept");
    CHECK(menu_last_reason()[0] == 'c', "the refusal is reported: %s", menu_last_reason());
    menu_set_verified(MENU_SETTINGS, 1);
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
    menu_set_verified(MENU_SETTINGS, 0);

    /* A click during the forced release cannot activate a later highlight. */
    menu_set_verified(MENU_SETTINGS, 1);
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

int main(void) {
    test_geometry();
    test_stack();
    test_hover_follow();
    test_clicks();
    if (failures) {
        printf("runtime menu: %d failure(s)\n", failures);
        return 1;
    }
    puts("PASS: runtime menu (mirror, geometry, hit-test, hover pacing, click gate, back, wheel)");
    return 0;
}
