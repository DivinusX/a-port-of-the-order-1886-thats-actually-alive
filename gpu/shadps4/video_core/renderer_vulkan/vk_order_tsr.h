// SPDX-License-Identifier: GPL-2.0-or-later
// PROJECT TSR: temporal super resolution for The Order: 1886 (docs/tsr/).
//
// The game renders its whole scene at R (the prepared image's render size). With runtime.ini
// `tsr=<output width>` and a provider (DLSS, FSR) that starts:
//  1. every scene draw is shifted by the frame's sub-pixel jitter (viewport offset, DrawJitter);
//  2. R == T (native AA): the provider replaces the game's temporal resolve, as before, now with
//     the jitter it needs. R < T: the resolve only prepares the provider's inputs, and the
//     provider turns the HDR scene the tonemap reads into a T-sized one (vk_order_resolve.h);
//  3. R < T: the tonemap, HUD and letterbox draws are recorded a second time into T-sized host
//     images (AfterDraw, Rasterizer::ReplayDraw). The presenter shows that image.
// The game's own R-sized draws all still run: later frames and the HDR passes read them, and they
// are what is shown whenever a T-sized frame is not available (menus, movies, provider failure).
#pragma once

#include <array>
#include <span>

#include "common/types.h"
#include "video_core/renderer_vulkan/vk_common.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/texture_cache/types.h"

namespace VideoCore {
struct ImageViewInfo;
class TextureCache;
} // namespace VideoCore

namespace Vulkan {

class Rasterizer;

namespace OrderTsr {

/// The width super resolution presents now, 0 when it is off. Changes only in Switch().
[[nodiscard]] u32 OutputWidth();
[[nodiscard]] inline bool Enabled() {
    return OutputWidth() != 0;
}

/// Changes the provider and the presented width between two frames. On the GPU thread, with no
/// frame in flight; everything of the old choice, its history included, is dropped.
void Switch(Rasterizer& rasterizer, int upscaler, u32 output_width);

/// T for a w x h image of the game.
struct Extent {
    u32 width, height;
};
[[nodiscard]] Extent OutputExtent(u32 w, u32 h);
/// The part of a w x h display buffer the game draws: the top-left corner while it renders below
/// the size it was started with (ps4_render_size.h), otherwise all of it.
[[nodiscard]] Extent FrameExtent(u32 w, u32 h);

/// What a graphics draw is, for DrawJitter.
struct SceneDraw {
    VideoCore::ImageId color, depth;
    u32 num_indices, num_instances;
    bool depth_tested; ///< against real scene depth, not a full-screen copy
};
struct Jittered {
    std::array<float, 2> offset{}; ///< viewport shift in pixels of the draw's target
    float lod_bias = 0.0f;
};
/// The jitter and mip bias of a draw; zeros for everything that is not scene geometry.
[[nodiscard]] Jittered DrawJitter(VideoCore::TextureCache& texture_cache, const SceneDraw& draw);

/// The jitter this frame's scene was drawn with (zeros when the scene's depth target was not
/// known yet).
[[nodiscard]] std::array<float, 2> FrameJitter(VideoCore::ImageId scene_depth);
/// The jitter of the last finished scene (diagnostics).
[[nodiscard]] std::array<float, 2> LastJitter();
/// Called when the provider consumed the scene: no later draw of this frame is jittered.
void EndScene();

/// A recorded draw, as AfterDraw needs it.
struct Draw {
    u64 ps_hash;
    VideoCore::ImageId color, depth;
    const VideoCore::ImageViewInfo* color_view;
    VAddr display_address; ///< color target when it is a display buffer, else 0
    const RenderState* state;
    std::span<const VideoCore::ImageId> images; ///< sampled images
};
/// The same draw once more, into T-sized images.
struct Replay {
    RenderState state;
    std::array<float, 2> scale;     ///< T / R for viewports and scissors
    VideoCore::ImageId from{};      ///< sampled image to replace (none: 0)
    vk::ImageView to{};             ///< its T-sized replacement, in eGeneral
};
/// After every direct draw while Enabled(). True when the caller must replay the draw; the
/// barriers the replay needs are recorded.
bool AfterDraw(Rasterizer& rasterizer, const Draw& draw, Replay& replay);

struct Display {
    vk::Image image; ///< eGeneral; must be left in eGeneral
    u32 width, height;
};
/// The T-sized version of the display buffer being presented, when this frame has one.
bool DisplayOverride(VAddr address, Display& display);

} // namespace OrderTsr
} // namespace Vulkan
