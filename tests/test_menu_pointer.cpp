// SPDX-License-Identifier: GPL-2.0-or-later
#include "ps4_menu_pointer.h"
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
        p.Arm(MENU_ORDER, true);
        p.SetViewport(desktop);
        p.Move(MENU_ORDER, logical);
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
        assert(menu_pointer_step(&click) == 0 && !menu_geometry_verified(MENU_ORDER));
    }
}

int main() {
    check_hover_at_desktop_scales();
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
    p.Arm(3, true);
    p.Click(3, {0.5f, 0.5f}, true); // no prior motion required
    auto click = p.Take();
    assert(click.left && click.stage.inside && click.stage.x == 960 && !p.Take().left);
    p.Click(3, {0.5f, 0.5f}, true);
    p.Move(3, {0.25f, 0.5f});
    assert(!p.Take().left); // movement cannot transfer the click to another row

    p.Wheel(3, {0.5f, 0.5f}, 0.75f);
    assert(p.Take().wheel == 0);
    p.Wheel(3, {0.5f, 0.5f}, 0.25f);
    assert(p.Take().wheel == 1);
    p.Click(3, {0.5f, 0.5f}, false);
    p.Wheel(3, {0.5f, 0.5f}, -2);
    p.SetMenu(4);
    p.Arm(4, true);
    p.Click(3, {0.5f, 0.5f}, true); // stale event for the old page
    const auto switched = p.Take();
    assert(!switched.right && !switched.left && switched.wheel == 0);

    p.Wheel(4, {0.5f, 0.5f}, 0.75f);
    p.Click(4, {0.5f, 0.5f}, true);
    p.Arm(4, false); // F1 or focus loss
    p.Arm(4, true);
    p.Wheel(4, {0.5f, 0.5f}, 0.25f);
    const auto resumed = p.Take();
    assert(!resumed.left && resumed.wheel == 0);
    p.Click(4, {0.5f, 0.5f}, true);
    const Viewport resized{1600, 900, 0, 0, 1600, 900, 0, 1080, 140, 800};
    p.SetViewport(resized); // windowed resize
    assert(!p.Take().left);
    p.Move(4, NormalizeWindowPoint(320, 180, 640, 360)); // same drawable fraction at a different logical size
    assert(p.Take().stage.x == 960);
    p.Click(4, {0.5f, 0.5f}, true);
    p.SetViewport(boxed); // borderless
    assert(!p.Take().left);
    p.Move(4, NormalizeWindowPoint(512, 288, 1024, 576));
    assert(p.Take().stage.y == 400);
    p.Click(4, {0.5f, 0.5f}, true);
    p.SetViewport(band); // fullscreen cropped to the laid-out band
    assert(!p.Take().left);
    p.Move(4, NormalizeWindowPoint(512, 288, 1024, 576));
    assert(p.Take().stage.y == 400);
    std::puts("PASS: logical pointer to actual viewport, retail title hover, scale, resize and transition isolation");
}
