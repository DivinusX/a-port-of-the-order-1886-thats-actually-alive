// SPDX-License-Identifier: GPL-2.0-or-later
#include "ps4_menu_pointer.h"
#include <cassert>
#include <cstdio>

using Ps4MenuPointer::Pointer;
using Ps4MenuPointer::Viewport;

int main() {
    // 1920x1080 source, centered in a 2560x1080 swapchain. The 800-line stage begins at y=140.
    const Viewport boxed{2560, 1080, 320, 0, 2240, 1080, 0, 1080, 140, 800};
    assert(!boxed.Map(319.0f / 2560, 0.5f).inside);
    assert(!boxed.Map(0.5f, 139.0f / 1080).inside);
    const auto centre = boxed.Map(0.5f, 0.5f);
    assert(centre.inside && centre.x == 960 && centre.y == 400);
    assert(!boxed.Map(2240.0f / 2560, 0.5f).inside);
    // Cinematic band blit: interpolates only between source y=140 and 940.
    const Viewport band{2560, 1080, 0, 7, 2560, 1073, 140, 940, 140, 800};
    assert(!band.Map(0.5f, 6.0f / 1080).inside);
    const auto quarter = band.Map(0.25f, 0.5f);
    assert(quarter.inside && quarter.x == 480 && quarter.y == 400);

    Pointer p;
    p.SetViewport(boxed);
    p.SetMenu(3);
    p.Arm(3, true);
    p.Click(3, 0.5f, 0.5f, true); // click has its own position, no prior motion required
    auto click = p.Take();
    assert(click.left && click.stage.inside && click.stage.x == 960 && !p.Take().left);
    p.Click(3, 0.5f, 0.5f, true);
    p.Move(3, 0.25f, 0.5f);
    assert(!p.Take().left); // movement cannot transfer the click to another row

    p.Wheel(3, 0.5f, 0.5f, 0.75f);
    assert(p.Take().wheel == 0);
    p.Wheel(3, 0.5f, 0.5f, 0.25f);
    assert(p.Take().wheel == 1);
    p.Click(3, 0.5f, 0.5f, false);
    p.Wheel(3, 0.5f, 0.5f, -2);
    p.SetMenu(4);
    p.Arm(4, true);
    p.Click(3, 0.5f, 0.5f, true); // stale event for the old page
    const auto switched = p.Take();
    assert(!switched.right && !switched.left && switched.wheel == 0);

    p.Wheel(4, 0.5f, 0.5f, 0.75f);
    p.Click(4, 0.5f, 0.5f, true);
    p.Arm(4, false); // F1 or focus loss
    p.Arm(4, true);
    p.Wheel(4, 0.5f, 0.5f, 0.25f);
    const auto resumed = p.Take();
    assert(!resumed.left && resumed.wheel == 0);
    p.Click(4, 0.5f, 0.5f, true);
    p.SetViewport(band);
    assert(!p.Take().left); // resize/crop cannot reinterpret a queued click
    std::puts("PASS: menu pointer viewport, click position, page, focus and resize isolation");
}
