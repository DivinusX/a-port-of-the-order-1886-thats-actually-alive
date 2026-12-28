// SPDX-License-Identifier: GPL-2.0-or-later
// PROJECT TSR: changes the game's scene render size while it runs.
//
// The engine still carries its own resize path (0x89ec00): it releases every
// size-dependent render target, creates them again in place, and tells the subsystems and views.
// Retail never calls it, and its display part fails (it opens the display again), so the
// runtime calls the other parts, in the same order. The runtime points the device's begin-frame method (one entry of its
// function table, called on the render thread before anything of the frame is recorded) at
// itself; when the player chose other upscaling (Ps4Settings::ChangeUpscaling) it waits until the GPU has finished all submitted work and
// runs that path. Otherwise a frame pays one comparison.
//
// The display buffers cannot follow (their resize is a stub on this platform): they keep the
// size the prepared image was made for (Capacity), and a smaller frame is drawn into their
// top-left corner, which is all the presenter shows (Current).
#pragma once

#include <cstddef>
#include <cstdint>

namespace Ps4RenderSize {

/// The 16:9 frame for a render width, as scripts/order1886_resolution.py size() has it.
constexpr int HeightFor(int width) {
    const int rows = (width * 9 + 64) / 128;
    const bool tie = width * 9 % 128 == 64; // Python rounds a tie to the even number
    return (tie ? rows & ~1 : rows) * 8;
}
/// The 2.4:1 scene inside it (scene_size() there).
constexpr int SceneHeightFor(int width) {
    return (width * 5 + 6) / 12;
}

/// Installs the begin-frame method; false (and nothing changed) when the image is not the
/// verified build. Before the image's pages are protected.
bool Install(unsigned char* image, std::size_t size);

/// The width of the frames drawn now, 0 until the first frame or without the method installed.
int Current();
/// The width the display buffers and memory pools were made for, 0 as above.
int Capacity();
/// True for the few flips after a change: the last frame of the old size arrives late, and the
/// first of the new one has no history (its exposure flashes). Once per flip.
bool HoldFlip();

} // namespace Ps4RenderSize
