// SPDX-License-Identifier: GPL-2.0-or-later
#include "ps4_menu_pointer.h"
#include "ps4_mouse.h"
#include <cassert>
#include <cstdio>
extern "C" {
#include "runtime_menu.h"
}

using Ps4MenuPointer::NormalizeWindowPoint;
using Ps4MenuPointer::Pointer;
using Ps4MenuPointer::Viewport;

static void check_hover_at_desktop_scales() {
    const int spacing[] = {0, 1, 0, 1, 0, 0}; // the observed title page
    for (const int quarters : {4, 5, 6, 8}) {
        const auto px = [quarters](int units) { return units * quarters / 4; };
        // Logical 1600x1060; a centered 16:9 image is [0,80..1600,980].
        const Viewport desktop{px(1600), px(1060), 0, px(80), px(1600), px(980), 0, 1080, 140, 800};
        // Logical mouse events are the same at 100%, 125%, 150% and 200%.
        const auto logical = NormalizeWindowPoint(400, 538, 1600, 1060);
        assert(!desktop.Map(NormalizeWindowPoint(400, 79, 1600, 1060)).inside);
        assert(!desktop.Map(NormalizeWindowPoint(400, 135, 1600, 1060)).inside); // inside the frame's top bar
        assert(!desktop.Map(NormalizeWindowPoint(1601, 538, 1600, 1060)).inside);
        assert(!desktop.Map(NormalizeWindowPoint(400, 538, 0, 0)).inside);

        menu_reset();
        menu_on_open(MENU_BEGIN);
        for (int row = 0; row < 6; ++row) {
            menu_on_text(MENU_ORDER, row, spacing[row]);
            menu_on_add(MENU_ORDER, row, 5);
        }
        menu_on_open(MENU_ORDER); // no subsequent Text/Add and no selection event yet
        assert(menu_selected(MENU_ORDER) == 0);
        Pointer p;
        p.SetMenu(MENU_ORDER);
        const auto page = p.Current();
        p.Arm(page, true);
        p.SetViewport(desktop);
        p.Move(page, logical);
        for (int step = 0; step < 6; ++step) {
            const auto got = p.Take();
            assert(got.stage.inside && std::fabs(got.stage.x - 480) < 0.002f &&
                   std::fabs(got.stage.y - 409.6f) < 0.002f);
            assert(menu_hit_test(got.stage.x, got.stage.y) == 3);
            const MenuPointer event{got.stage.inside, got.stage.x, got.stage.y, got.moved, 0, 0, 0};
            const auto action = menu_pointer_step(&event);
            assert(action == (step % 2 == 0 ? unsigned(MENU_PAD_DOWN) : 0u));
            if (action) menu_on_selected(MENU_ORDER, menu_selected(MENU_ORDER) + 1);
        }
        assert(menu_selected(MENU_ORDER) == 3);
        const auto stage = desktop.Map(logical);
        const MenuPointer click{stage.inside, stage.x, stage.y, 0, 1, 0, 0};
        assert(menu_pointer_step(&click) == MENU_PAD_ACCEPT);

        menu_on_text(MENU_AUDIO, 0, 1);
        menu_on_add(MENU_AUDIO, 0, 11);
        menu_on_widget_value(MENU_AUDIO, 0, 9);
        menu_on_open(MENU_AUDIO);
        p.SetMenu(MENU_AUDIO);
        p.Arm(p.Current(), true);
        const auto volume = [](float stage_x) {
            return NormalizeWindowPoint(stage_x * (1600.0f / 1920.0f),
                                        80 + (140 + 287) * (900.0f / 1080.0f), 1600, 1060);
        };
        const auto dispatch = [&] {
            const auto s = p.Take();
            const int flags = s.left |
                              (s.left_held ? PS4GPU_MENU_HELD : 0) |
                              (s.reset ? PS4GPU_MENU_RESET : 0) | (s.drag_start ? PS4GPU_MENU_DRAG_START : 0);
            const MenuPointer event{s.stage.inside, s.stage.x, s.stage.y, s.moved, flags, s.right, s.wheel};
            return menu_pointer_step(&event);
        };
        p.Click(p.Current(), volume(695.25f), true);
        assert(dispatch() == MENU_PAD_RIGHT);
        menu_on_widget_value(MENU_AUDIO, 0, 10);
        p.Move(p.Current(), volume(335.25f));
        assert(dispatch() == 0 && dispatch() == MENU_PAD_LEFT);
        menu_on_widget_value(MENU_AUDIO, 0, 9);
        p.ReleaseLeft(p.Current());
        p.SetViewport({px(1500), px(900), 0, 0, px(1500), px(900), 0, 1080, 140, 800});
        p.Move(p.Current(), {0.2f, 0.5f});
        assert(dispatch() == 0 && dispatch() == 0); // resize cannot replay the drag

        p.SetViewport(desktop);
        p.Click(p.Current(), {0.2f, 0.5f}, true); // starts off the track; cannot retarget a drag
        p.Move(p.Current(), volume(695.25f));
        assert(dispatch() == 0 && dispatch() == 0);
        p.ReleaseLeft(p.Current());
        p.Click(p.Current(), volume(335.25f), true);
        p.Move(p.Current(), volume(695.25f)); // press and motion before the very first pad poll
        assert(dispatch() == 0 && dispatch() == MENU_PAD_RIGHT);
        menu_on_widget_value(MENU_AUDIO, 0, 10);
        p.ReleaseLeft(p.Current());
        assert(dispatch() == 0);
        p.Click(p.Current(), volume(335.25f), true);
        p.Move(p.Current(), volume(695.25f));
        assert(dispatch() == 0);
        p.ReleaseLeft(p.Current());
        p.Move(p.Current(), volume(335.25f));
        assert(dispatch() == 0); // movement after release cannot change the value
    }
}

static void check_repeated_pause() {
    menu_reset();
    Pointer pointer;
    pointer.SetViewport({1920, 1080, 0, 0, 1920, 1080, 0, 1080, 140, 800});
    const auto point = [](float x, float y) { return NormalizeWindowPoint(x, y + 140, 1920, 1080); };
    const auto step = [&]() {
        const auto got = pointer.Take();
        const MenuPointer event{got.stage.inside, got.stage.x, got.stage.y, got.moved,
                                got.left, got.right, got.wheel};
        return menu_pointer_step(&event);
    };

    menu_on_text(MENU_ORDER, 0, 0);
    menu_on_add(MENU_ORDER, 0, 5);
    menu_on_open(MENU_ORDER);
    pointer.SetMenu(menu_active());
    pointer.Arm(pointer.Current(), true);
    pointer.Move(pointer.Current(), point(450, 270));
    assert(step() == 0 && menu_hit_test(450, 270) == 0);
    menu_on_close(MENU_ORDER, 1);
    pointer.SetMenu(menu_active());

    for (int cycle = 0; cycle < 2; ++cycle) {
        // Match both recorded transitions: visibility alone doesn't open it; rows precede OpenMenu.
        menu_on_visibility(MENU_PAUSE, 0);
        assert(menu_active() == 0 && menu_open_count() == 0 && step() == 0);
        for (int row = 0; row < 5; ++row) {
            menu_on_text(MENU_PAUSE, row, 0);
            menu_on_add(MENU_PAUSE, row, 5);
        }
        menu_on_availability(MENU_PAUSE, 3, 0);
        menu_on_open(MENU_PAUSE);
        pointer.SetMenu(menu_active());
        const auto page = pointer.Current();
        pointer.Arm(page, true);
        assert(menu_selected(MENU_PAUSE) == 0 && step() == 0); // no old absolute position
        const auto row1 = point(432.3f, 328.2f); // physically sampled on the second pause
        pointer.Move(page, row1);
        assert(step() == MENU_PAD_DOWN);
        menu_on_selected(MENU_PAUSE, 1);
        assert(step() == 0 && menu_selected(MENU_PAUSE) == 1);
        pointer.Move(page, point(445, 387)); // unavailable row 3
        assert(step() == 0);
        pointer.Click(page, row1, true);
        assert(step() == MENU_PAD_ACCEPT && step() == 0);

        pointer.Wheel(page, row1, 1);
        pointer.Arm(page, false); // F1 owns input, not the pause menu
        assert(step() == 0);
        pointer.Arm(page, true);
        assert(step() == 0); // no wheel replay after F1
        pointer.Wheel(page, row1, 1);
        assert(step() == MENU_PAD_UP && step() == 0);
        menu_on_selected(MENU_PAUSE, 0);
        pointer.Click(page, row1, false);
        assert(step() == MENU_PAD_BACK);
        pointer.Click(page, row1, false);
        menu_on_close(MENU_PAUSE, 1);
        pointer.SetMenu(menu_active());
        assert(menu_active() == 0 && step() == 0); // queued edge dies on gameplay resume
    }
}

static void check_repeated_chapter_press() {
    menu_reset();
    for (int ch = 0; ch < 3; ++ch) menu_on_chapter_name(ch);
    menu_on_open(MENU_CHAPTER_SELECTION);
    menu_on_chapter_value(0);
    const Ps4MenuPointer::WindowFraction arrow{900.f / 1920, 437.f / 1080};
    Pointer p;
    Ps4Mouse::ButtonEdges edges;
    p.SetViewport({1920, 1080, 0, 0, 1920, 1080, 0, 1080, 140, 800});
    p.SetMenu(MENU_CHAPTER_SELECTION);
    p.Arm(p.Current(), true);
    const auto press = [&](unsigned count) {
        if (edges.Update(1, true, count, true)) p.Click(p.Current(), arrow, true, count > 1);
    };
    const auto dispatch = [&] {
        const auto s = p.Take();
        const MenuPointer event{s.stage.inside, s.stage.x, s.stage.y, s.moved, s.left, s.right, s.wheel};
        return menu_pointer_step(&event);
    };
    press(1);
    assert(dispatch() == MENU_PAD_RIGHT);
    const auto old = p.Current();
    menu_on_chapter_value(1);
    p.SetMenu(MENU_CHAPTER_SELECTION);
    p.Arm(p.Current(), true);
    assert(dispatch() == 0); // neutral sample after the first Right
    p.Click(old, arrow, true, true);
    assert(dispatch() == 0); // no edge carries across the same-ID generation
    press(2);
    assert(dispatch() == 0); // the button hasn't physically released
    assert(!edges.Update(1, false, 1, true));
    p.ReleaseLeft(p.Current());
    press(2);
    assert(dispatch() == MENU_PAD_RIGHT);
    assert(dispatch() == 0); // one fresh press, one action
}

int main() {
    check_hover_at_desktop_scales();
    check_repeated_pause();
    check_repeated_chapter_press();
    // 1920x1080 source, centered in a 2560x1080 swapchain. The 800-line stage begins at y=140.
    const Viewport boxed{2560, 1080, 320, 0, 2240, 1080, 0, 1080, 140, 800};
    assert(!boxed.Map({319.0f / 2560, 0.5f}).inside);
    assert(!boxed.Map({0.5f, 139.0f / 1080}).inside);
    const auto centre = boxed.Map({0.5f, 0.5f});
    assert(centre.inside && centre.x == 960 && centre.y == 400);
    assert(!boxed.Map({2240.0f / 2560, 0.5f}).inside);
    // Cinematic band blit: interpolates only between source y=140 and 940.
    const Viewport band{2560, 1080, 0, 7, 2560, 1073, 140, 940, 140, 800};
    assert(!band.Map({0.5f, 6.0f / 1080}).inside);
    const auto quarter = band.Map({0.25f, 0.5f});
    assert(quarter.inside && quarter.x == 480 && quarter.y == 400);

    Pointer p;
    p.SetViewport(boxed);
    p.SetMenu(3);
    const auto pause = p.Current();
    p.Arm(pause, true);
    p.Click(pause, {0.5f, 0.5f}, true); // no prior motion required
    auto click = p.Take();
    assert(click.left && click.stage.inside && click.stage.x == 960 && !p.Take().left);
    p.Click(pause, {0.5f, 0.5f}, true);
    p.Move(pause, {0.25f, 0.5f});
    assert(!p.Take().left); // movement cannot transfer the click to another row

    p.Wheel(pause, {0.5f, 0.5f}, 0.75f);
    assert(p.Take().wheel == 0);
    p.Wheel(pause, {0.5f, 0.5f}, 0.25f);
    assert(p.Take().wheel == 1);
    p.Click(pause, {0.5f, 0.5f}, false);
    p.Wheel(pause, {0.5f, 0.5f}, -2);
    p.SetMenu(4);
    const auto old = p.Current();
    p.SetMenu(4); // rebuilding under the same menu ID is still a new page
    const auto settings = p.Current();
    p.Arm(settings, true);
    p.Click(pause, {0.5f, 0.5f}, true); // stale event for the old page
    p.Click(old, {0.5f, 0.5f}, true); // stale event for the same menu, older generation
    const auto switched = p.Take();
    assert(!switched.right && !switched.left && switched.wheel == 0);

    p.Wheel(settings, {0.5f, 0.5f}, 0.75f);
    p.Click(settings, {0.5f, 0.5f}, true);
    p.Arm(settings, false); // F1 or focus loss
    p.Arm(settings, true);
    p.Wheel(settings, {0.5f, 0.5f}, 0.25f);
    const auto resumed = p.Take();
    assert(!resumed.left && resumed.wheel == 0);
    p.Click(settings, {0.5f, 0.5f}, true);
    const Viewport resized{1600, 900, 0, 0, 1600, 900, 0, 1080, 140, 800};
    p.SetViewport(resized); // windowed resize
    assert(!p.Take().left);
    p.Move(settings, NormalizeWindowPoint(320, 180, 640, 360)); // same drawable fraction at a different logical size
    assert(p.Take().stage.x == 960);
    p.Click(settings, {0.5f, 0.5f}, true);
    p.SetViewport(boxed); // borderless
    assert(!p.Take().left);
    p.Move(settings, NormalizeWindowPoint(512, 288, 1024, 576));
    assert(p.Take().stage.y == 400);
    p.Click(settings, {0.5f, 0.5f}, true);
    p.SetViewport(band); // fullscreen cropped to the laid-out band
    assert(!p.Take().left);
    p.Move(settings, NormalizeWindowPoint(512, 288, 1024, 576));
    assert(p.Take().stage.y == 400);
    std::puts("PASS: logical pointer to actual viewport, title and repeated pause hover, transition isolation");
}
