// SPDX-License-Identifier: GPL-2.0-or-later
// See vk_order_tsr.h.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

#include "order_tsr_math.h"
#include "ps4_render_size.h"
#include "ps4_settings.h"
#include "video_core/renderer_vulkan/vk_gpu_profiler.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_order_hdr.h"
#include "video_core/renderer_vulkan/vk_order_resolve.h"
#include "video_core/renderer_vulkan/vk_order_tsr.h"
#include "video_core/renderer_vulkan/vk_platform.h"
#include "video_core/renderer_vulkan/vk_rasterizer.h"
#include "video_core/renderer_vulkan/vk_runtime.h"
#include "video_core/texture_cache/texture_cache.h"

#include <vulkan/vulkan_format_traits.hpp>

namespace Vulkan::OrderTsr {

namespace {

/// The game's own anti-aliasing of the tonemapped image (docs/order1886-frame-map.md, #122).
constexpr u64 FxaaPsHash = 0x2b1826e7;
constexpr auto General = vk::ImageLayout::eGeneral;

/// A T-sized host image, always in eGeneral once used.
struct OwnImage {
    std::optional<VideoCore::UniqueImage> image;
    std::vector<std::pair<vk::Format, vk::UniqueImageView>> views;
    vk::Format format{};
    Extent size{};

    /// True when the image was (re)created.
    bool Ensure(const Instance& instance, Scheduler& scheduler, vk::Format f, Extent wanted,
                vk::ImageUsageFlags usage) {
        if (image && format == f && size.width == wanted.width && size.height == wanted.height) {
            return false;
        }
        if (image) {
            // Commands in flight may still use it.
            scheduler.DeferOperation([old = std::move(*image), old_views = std::move(views)]() mutable {
                old_views.clear();
            });
            views.clear();
        }
        image.emplace(instance.GetDevice(), instance.GetAllocator());
        const bool depth = bool(usage & vk::ImageUsageFlagBits::eDepthStencilAttachment);
        image->Create(vk::ImageCreateInfo{
            .flags = depth ? vk::ImageCreateFlags{} : vk::ImageCreateFlagBits::eMutableFormat,
            .imageType = vk::ImageType::e2D,
            .format = f,
            .extent = {wanted.width, wanted.height, 1},
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = vk::SampleCountFlagBits::e1,
            .usage = usage,
            .initialLayout = vk::ImageLayout::eUndefined,
        });
        format = f;
        size = wanted;
        return true;
    }

    /// The caller has waited for the GPU.
    void Release() {
        views.clear();
        image.reset();
    }

    vk::ImageView View(const Instance& instance, vk::Format f, vk::ImageAspectFlags aspect) {
        for (const auto& [view_format, view] : views) {
            if (view_format == f) {
                return *view;
            }
        }
        views.emplace_back(f, Check(instance.GetDevice().createImageViewUnique({
                                  .image = *image,
                                  .viewType = vk::ImageViewType::e2D,
                                  .format = f,
                                  .subresourceRange = {aspect, 0, 1, 0, 1},
                              })));
        return *views.back().second;
    }
};

enum class Phase { Idle, Scene, Done };
/// Where the frame's composition into the T-sized images stands.
enum class Stage { None, Toned, Scene, Display };

struct State {
    // Jitter
    Phase phase = Phase::Idle;
    VideoCore::ImageId jittered_depth{}; ///< this frame's jittered depth target, if any
    VideoCore::ImageId known_depth{};    ///< the scene's depth target when the frame started
    u64 frame = 0;
    std::array<float, 2> last_jitter{};

    // Composition
    Stage stage = Stage::None;
    Extent guest{};                 ///< the scene at R
    VideoCore::ImageId tone_id{}, ldr_id{}, display_id{};
    OwnImage tone, ldr, display;
    std::array<OwnImage, 2> depth;  ///< HUD masks: over the scene, over the display buffer
    std::array<VideoCore::ImageId, 2> depth_of{}; ///< the game's mask buffer each one follows
    VAddr display_address = 0;
    bool display_valid = false;
    bool flipped = false;           ///< the display image was presented since it was drawn
    u64 composed = 0;
    u32 notes = 0;

    void Note(const char* what) {
        if (notes < 8) {
            ++notes;
            std::printf("TSR: %s\n", what);
            std::fflush(stdout);
        }
    }
};

State& S() {
    static State state;
    return state;
}

/// ORDER1886_TSR_NO_JITTER=1 (diagnostics) draws without jitter.
std::array<float, 2> CurrentJitter(const ProviderScene& scene) {
    static const bool off = std::getenv("ORDER1886_TSR_NO_JITTER") != nullptr;
    if (off) {
        return {};
    }
    return OrderTsrMath::Jitter(S().frame,
                                OrderTsrMath::PhaseCount(scene.width, scene.output_width));
}

/// Everything written so far is visible to what follows; `fresh` starts over (old contents gone),
/// a depth image is also cleared to far / stencil 0.
void Barrier(Scheduler& scheduler, vk::Image fresh = {}, vk::ImageAspectFlags aspect = {}) {
    scheduler.EndRendering();
    scheduler.Record([fresh, aspect](vk::CommandBuffer cmdbuf) {
        const auto all = vk::PipelineStageFlagBits2::eAllCommands;
        const auto access = vk::AccessFlagBits2::eMemoryRead | vk::AccessFlagBits2::eMemoryWrite;
        const vk::MemoryBarrier2 memory{.srcStageMask = all,
                                        .srcAccessMask = vk::AccessFlagBits2::eMemoryWrite,
                                        .dstStageMask = all,
                                        .dstAccessMask = access};
        const vk::ImageMemoryBarrier2 image{.srcStageMask = all,
                                            .srcAccessMask = vk::AccessFlagBits2::eMemoryWrite,
                                            .dstStageMask = all,
                                            .dstAccessMask = access,
                                            .oldLayout = vk::ImageLayout::eUndefined,
                                            .newLayout = General,
                                            .image = fresh,
                                            .subresourceRange = {aspect, 0, 1, 0, 1}};
        cmdbuf.pipelineBarrier2({.memoryBarrierCount = 1,
                                 .pMemoryBarriers = &memory,
                                 .imageMemoryBarrierCount = fresh ? 1u : 0u,
                                 .pImageMemoryBarriers = &image});
        if (fresh && !(aspect & vk::ImageAspectFlagBits::eColor)) {
            const vk::ClearDepthStencilValue far_plane{0.0f, 0};
            const vk::ImageSubresourceRange range{aspect, 0, 1, 0, 1};
            cmdbuf.clearDepthStencilImage(fresh, General, far_plane, range);
            cmdbuf.pipelineBarrier2({.memoryBarrierCount = 1, .pMemoryBarriers = &memory});
        }
    });
}

/// The tonemapped image as the game's FXAA pass would hand it on (same colour, other format),
/// without its filtering: the provider already removed the edges.
void CopyToned(Scheduler& scheduler, State& s) {
    Barrier(scheduler, *s.ldr.image, vk::ImageAspectFlagBits::eColor);
    scheduler.Record([from = vk::Image{*s.tone.image}, to = vk::Image{*s.ldr.image},
                      size = s.ldr.size](vk::CommandBuffer cmdbuf) {
        const vk::ImageSubresourceLayers layers{vk::ImageAspectFlagBits::eColor, 0, 0, 1};
        const vk::Offset3D end{s32(size.width), s32(size.height), 1};
        const vk::ImageBlit region{.srcSubresource = layers,
                                   .srcOffsets = {{vk::Offset3D{}, end}},
                                   .dstSubresource = layers,
                                   .dstOffsets = {{vk::Offset3D{}, end}}};
        cmdbuf.blitImage(from, General, to, General, region, vk::Filter::eNearest);
    });
}

bool Contains(std::span<const VideoCore::ImageId> images, VideoCore::ImageId id) {
    return id && std::ranges::find(images, id) != images.end();
}

/// The game's attachment format on this device.
vk::Format HostFormat(const Instance& instance, const VideoCore::Image& image, vk::Format format) {
    return instance.GetSupportedFormat(format, image.format_features);
}

} // namespace

u32 OutputWidth() {
    return u32(Ps4Settings::Get().running_tsr.load(std::memory_order_relaxed));
}

void Switch(Rasterizer& rasterizer, int upscaler, u32 output_width) {
    rasterizer.DrainDrawPipe();
    rasterizer.GetRuntime().GetScheduler().Finish();
    ReleaseProvider();
    OrderHdr::ReleaseRetired();
    auto& s = S();
    for (OwnImage* image : {&s.tone, &s.ldr, &s.display, &s.depth[0], &s.depth[1]}) {
        image->Release();
    }
    s.phase = Phase::Idle;
    s.jittered_depth = s.known_depth = {};
    s.last_jitter = {};
    s.stage = Stage::None;
    s.tone_id = s.ldr_id = s.display_id = {};
    s.depth_of = {};
    s.display_address = 0;
    s.display_valid = s.flipped = false;
    s.composed = 0;
    auto& settings = Ps4Settings::Get();
    settings.running_upscaler = upscaler;
    settings.running_tsr = int(output_width);
    settings.upscaler_failed = false;
    std::printf("Upscaler: running %s, output width %u (0: no super resolution)\n",
                Ps4Settings::UpscalerName(upscaler), output_width);
    std::fflush(stdout);
}

Extent FrameExtent(u32 w, u32 h) {
    const int width = Ps4RenderSize::Current();
    if (width == 0 || width >= Ps4RenderSize::Capacity() || w != u32(Ps4RenderSize::Capacity())) {
        return {w, h};
    }
    return {u32(width), std::min(h, u32(Ps4RenderSize::HeightFor(width)))};
}

Extent OutputExtent(u32 w, u32 h) {
    if (OutputWidth() <= w) {
        return {w, h}; // native AA
    }
    const auto [ow, oh] = OrderTsrMath::Output(w, h, OutputWidth());
    return {ow, oh};
}

Jittered DrawJitter(VideoCore::TextureCache& texture_cache, const SceneDraw& draw) {
    auto& s = S();
    const auto scene = GetProviderScene();
    if (!scene.running || s.phase == Phase::Done) {
        return {};
    }
    if (s.phase == Phase::Idle) {
        // The frame's scene starts with the first draw that uses the scene's depth target.
        if (!draw.depth || draw.depth != scene.depth) {
            return {};
        }
        if (scene.depth != s.known_depth) {
            s.phase = Phase::Done; // it changed inside the frame: earlier draws had no jitter
            return {};
        }
        s.phase = Phase::Scene;
        s.jittered_depth = scene.depth;
    }
    if (draw.num_indices <= 6 && draw.num_instances <= 1 && !draw.depth_tested) {
        return {}; // a full-screen pass: its inputs are jittered already
    }
    const auto target = draw.depth ? draw.depth : draw.color;
    if (!target) {
        return {};
    }
    const auto& size = texture_cache.GetImage(target).info.size;
    float scale = 1.0f;
    if (size.width == scene.width / 2 && size.height == scene.height / 2) {
        scale = 0.5f; // half-resolution particles
    } else if (size.width != scene.width || size.height != scene.height) {
        return {}; // shadow maps and other views
    }
    const auto jitter = CurrentJitter(scene);
    static const float extra_bias = [] {
        const char* env = std::getenv("ORDER1886_TSR_LOD_BIAS"); // diagnostics
        return env && env[0] ? float(std::atof(env)) : 0.0f;
    }();
    return {{jitter[0] * scale, jitter[1] * scale},
            scale == 1.0f && draw.depth
                ? OrderTsrMath::LodBias(scene.width, scene.output_width) + extra_bias
                : 0.0f};
}

std::array<float, 2> FrameJitter(VideoCore::ImageId scene_depth) {
    const auto& s = S();
    const auto scene = GetProviderScene();
    if (!Enabled() || s.phase != Phase::Scene || s.jittered_depth != scene_depth) {
        return {};
    }
    return CurrentJitter(scene);
}

std::array<float, 2> LastJitter() {
    return S().last_jitter;
}

void EndScene() {
    auto& s = S();
    if (s.phase == Phase::Scene) {
        s.phase = Phase::Done;
    }
}

bool AfterDraw(Rasterizer& rasterizer, const Draw& draw, Replay& replay) {
    auto& s = S();
    const bool tonemap = draw.ps_hash == OrderHdr::TonemapPsHash;
    const bool letterbox = draw.ps_hash == OrderHdr::LetterboxPsHash && draw.display_address;
    if (s.flipped && draw.display_address == s.display_address && draw.display_address) {
        s.display_valid = s.flipped = false; // drawn into again: the T image is of an old frame
    }
    if (s.stage == Stage::None && !tonemap) {
        return false;
    }
    auto& runtime = rasterizer.GetRuntime();
    auto& scheduler = runtime.GetScheduler();
    const auto& instance = runtime.GetInstance();
    auto& texture_cache = rasterizer.GetTextureCache();
    const auto color_usage =
        vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled;
    const auto color_aspect = vk::ImageAspectFlagBits::eColor;

    replay.state = *draw.state;
    replay.from = {};
    replay.to = vk::ImageView{};
    const auto target = [&](OwnImage& image, vk::Format format) {
        auto& attachment = replay.state.color_attachments[0];
        attachment.image_view = image.View(instance, format, color_aspect);
        attachment.image_layout = General;
        replay.state.width = u16(image.size.width);
        replay.state.height = u16(image.size.height);
    };

    if (tonemap) {
        // One tonemap per frame: the next scene starts after it, with the next jitter.
        s.stage = Stage::None;
        VideoCore::ImageId scene_id{};
        const auto& size = texture_cache.GetImage(draw.color).info.size;
        for (const auto id : draw.images) {
            const auto& image = texture_cache.GetImage(id);
            if (image.info.pixel_format == vk::Format::eR16G16B16A16Sfloat &&
                image.info.num_samples == 1 && image.info.size.width == size.width &&
                image.info.size.height == size.height) {
                scene_id = id;
            }
        }
        UpscaledScene upscaled;
        const bool ready = scene_id && draw.color &&
                           UpscaleSceneForTonemap(rasterizer, scene_id, upscaled);
        s.last_jitter = s.jittered_depth ? CurrentJitter(GetProviderScene()) : std::array<float, 2>{};
        s.phase = Phase::Idle;
        s.jittered_depth = {};
        s.known_depth = GetProviderScene().depth;
        ++s.frame;
        if (!ready) {
            return false;
        }
        s.guest = {size.width, size.height};
        const auto format = HostFormat(instance, texture_cache.GetImage(draw.color),
                                       draw.color_view->format);
        s.tone.Ensure(instance, scheduler, format, {upscaled.width, upscaled.height},
                      color_usage | vk::ImageUsageFlagBits::eTransferSrc);
        Barrier(scheduler, *s.tone.image, color_aspect);
        target(s.tone, format);
        replay.scale = {float(upscaled.width) / float(size.width),
                        float(upscaled.height) / float(size.height)};
        replay.from = scene_id;
        replay.to = upscaled.view;
        s.tone_id = draw.color;
        s.stage = Stage::Toned;
        return true;
    }

    if (s.stage == Stage::Toned) {
        if (draw.ps_hash == FxaaPsHash && draw.color && Contains(draw.images, s.tone_id)) {
            const auto format = HostFormat(instance, texture_cache.GetImage(draw.color),
                                           draw.color_view->format);
            s.ldr.Ensure(instance, scheduler, format, s.tone.size,
                         color_usage | vk::ImageUsageFlagBits::eTransferDst);
            CopyToned(scheduler, s);
            s.ldr_id = draw.color;
            s.depth_of = {};
            s.stage = Stage::Scene;
        }
        return false;
    }

    // HUD draws over the scene, the letterbox, and HUD draws over the display buffer.
    const bool on_display = letterbox || s.stage == Stage::Display;
    if (letterbox) {
        if (s.stage != Stage::Scene || !Contains(draw.images, s.ldr_id)) {
            s.Note("the letterbox reads another image; the game's own image is shown");
            s.stage = Stage::None;
            return false;
        }
        const auto& image = texture_cache.GetImage(draw.color);
        if (vk::blockSize(image.info.pixel_format) != 4) {
            s.Note("the display buffer is not a 32-bit colour format");
            s.stage = Stage::None;
            return false;
        }
        // One format for every 32-bit display buffer (views reinterpret it): buffers that differ in
        // format alone must not make it a new image every frame (vk_order_hdr.cpp, #66).
        const auto size = FrameExtent(image.info.size.width, image.info.size.height);
        s.display.Ensure(instance, scheduler, vk::Format::eR8G8B8A8Unorm,
                         OutputExtent(size.width, size.height),
                         color_usage | vk::ImageUsageFlagBits::eTransferSrc);
        Barrier(scheduler, *s.display.image, color_aspect);
        target(s.display, HostFormat(instance, image, draw.color_view->format));
        replay.scale = {float(s.display.size.width) / float(size.width),
                        float(s.display.size.height) / float(size.height)};
        replay.from = s.ldr_id;
        replay.to = s.ldr.View(instance, s.ldr.format, color_aspect);
        s.display_id = draw.color;
        s.display_address = draw.display_address;
        s.display_valid = true;
        s.flipped = false;
        s.stage = Stage::Display;
        if (const u64 count = ++s.composed; count == 1 || count % 1800 == 0) {
            std::printf("TSR: %llu frames shown at %ux%u (scene %ux%u -> %ux%u)\n",
                        static_cast<unsigned long long>(count), s.display.size.width,
                        s.display.size.height, s.guest.width, s.guest.height, s.ldr.size.width,
                        s.ldr.size.height);
            std::fflush(stdout);
        }
        return true;
    }

    const auto base = on_display ? s.display_id : s.ldr_id;
    auto& own = on_display ? s.display : s.ldr;
    const auto& base_image = texture_cache.GetImage(base).info.size;
    const auto base_size = on_display ? FrameExtent(base_image.width, base_image.height)
                                      : Extent{base_image.width, base_image.height};
    const bool draws_color = bool(draw.color);
    if (draws_color ? draw.color != base : !draw.depth) {
        return false; // an off-screen HUD layer keeps the game's size
    }
    for (u32 i = 1; i < draw.state->num_color_attachments; ++i) {
        if (draw.state->color_attachments[i].image_view) {
            return false;
        }
    }
    if (draw.depth) {
        // The masks (stencil) of HUD movies are drawn right before what they clip.
        const auto& image = texture_cache.GetImage(draw.depth);
        const auto& size = image.info.size;
        const bool same = (size.width == base_size.width && size.height == base_size.height) ||
                          (size.width == base_image.width && size.height == base_image.height);
        if (!same || image.info.num_samples != 1) {
            return false;
        }
        const auto format = HostFormat(instance, image, image.info.pixel_format);
        vk::ImageAspectFlags aspect = image.aspect_mask & (vk::ImageAspectFlagBits::eDepth |
                                                           vk::ImageAspectFlagBits::eStencil);
        auto& depth = s.depth[on_display];
        const bool created = depth.Ensure(instance, scheduler, format, own.size,
                                          vk::ImageUsageFlagBits::eDepthStencilAttachment |
                                              vk::ImageUsageFlagBits::eTransferDst);
        const bool other = std::exchange(s.depth_of[on_display], draw.depth) != draw.depth;
        Barrier(scheduler, created || other ? vk::Image{*depth.image} : vk::Image{}, aspect);
        auto& attachment = replay.state.depth_stencil_attachment;
        attachment.image_view = depth.View(instance, format, aspect);
        attachment.image_layout = General;
        replay.state.width = u16(own.size.width);
        replay.state.height = u16(own.size.height);
    } else {
        Barrier(scheduler);
    }
    if (draws_color) {
        target(own, HostFormat(instance, texture_cache.GetImage(draw.color),
                               draw.color_view->format));
    }
    replay.scale = {float(own.size.width) / float(base_size.width),
                    float(own.size.height) / float(base_size.height)};
    return true;
}

bool DisplayOverride(VAddr address, Display& display) {
    if (!Enabled()) {
        return false;
    }
    auto& s = S();
    s.stage = Stage::None;
    if (address != s.display_address) {
        // Another buffer after ours was shown (movies, loading): ours is an old frame by now.
        s.display_valid = s.display_valid && !s.flipped;
        return false;
    }
    s.flipped = true;
    if (!s.display_valid || !GetProviderScene().running) {
        return false;
    }
    display = {vk::Image{*s.display.image}, s.display.size.width, s.display.size.height};
    return true;
}

} // namespace Vulkan::OrderTsr
