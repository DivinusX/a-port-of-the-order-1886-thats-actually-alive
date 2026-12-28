// SPDX-License-Identifier: GPL-2.0-or-later
// See vk_order_tsr.h.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

#include "order_tsr_math.h"
#include "ps4_settings.h"
#include "video_core/host_shaders/order_tsr_copy_comp.h"
#include "video_core/renderer_vulkan/vk_gpu_profiler.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_order_hdr.h"
#include "video_core/renderer_vulkan/vk_order_resolve.h"
#include "video_core/renderer_vulkan/vk_order_tsr.h"
#include "video_core/renderer_vulkan/vk_platform.h"
#include "video_core/renderer_vulkan/vk_rasterizer.h"
#include "video_core/renderer_vulkan/vk_runtime.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"
#include "video_core/texture_cache/texture_cache.h"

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
    void Ensure(const Instance& instance, vk::Format f, Extent wanted, vk::ImageUsageFlags usage) {
        if (image && format == f && size.width == wanted.width && size.height == wanted.height) {
            return;
        }
        if (image) {
            // Commands in flight may still use it; sizes change at most a few times per session.
            static std::vector<std::pair<VideoCore::UniqueImage,
                                         std::vector<std::pair<vk::Format, vk::UniqueImageView>>>>
                retired;
            retired.emplace_back(std::move(*image), std::move(views));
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
    VideoCore::ImageId jittered_depth{};
    u64 frame = 0;
    std::array<float, 2> last_jitter{};

    // Composition
    Stage stage = Stage::None;
    Extent guest{};                 ///< the scene at R
    VideoCore::ImageId tone_id{}, ldr_id{}, display_id{};
    OwnImage tone, ldr, display;
    std::array<OwnImage, 2> depth;  ///< HUD masks: over the scene, over the display buffer
    std::array<bool, 2> depth_used{};
    VAddr display_address = 0;
    bool display_valid = false;
    bool flipped = false;           ///< the display image was presented since it was drawn
    u64 composed = 0;
    u32 notes = 0;

    vk::UniqueDescriptorSetLayout set_layout;
    vk::UniquePipelineLayout layout;
    vk::UniquePipeline copy;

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

void CreateCopy(const Instance& instance, State& s) {
    const vk::Device device = instance.GetDevice();
    std::array<vk::DescriptorSetLayoutBinding, 2> bindings{};
    for (u32 i = 0; i < 2; ++i) {
        bindings[i] = {.binding = i,
                       .descriptorType = i ? vk::DescriptorType::eStorageImage
                                           : vk::DescriptorType::eSampledImage,
                       .descriptorCount = 1,
                       .stageFlags = vk::ShaderStageFlagBits::eCompute};
    }
    s.set_layout = Check(device.createDescriptorSetLayoutUnique({
        .flags = vk::DescriptorSetLayoutCreateFlagBits::ePushDescriptorKHR,
        .bindingCount = 2,
        .pBindings = bindings.data(),
    }));
    s.layout = Check(device.createPipelineLayoutUnique({
        .setLayoutCount = 1,
        .pSetLayouts = &*s.set_layout,
    }));
    const auto module = CompileSPV(ORDER_TSR_COPY_COMP, device);
    s.copy = Check(device.createComputePipelineUnique(
        {}, vk::ComputePipelineCreateInfo{
                .stage = {.stage = vk::ShaderStageFlagBits::eCompute,
                          .module = module,
                          .pName = "main"},
                .layout = *s.layout,
            }));
    device.destroyShaderModule(module);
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

/// The tonemapped image as the game's FXAA pass would hand it on, without its filtering.
void CopyToned(Scheduler& scheduler, const Instance& instance, State& s) {
    if (!s.copy) {
        CreateCopy(instance, s);
    }
    Barrier(scheduler, *s.ldr.image, vk::ImageAspectFlagBits::eColor);
    const auto from = s.tone.View(instance, s.tone.format, vk::ImageAspectFlagBits::eColor);
    const auto to = s.ldr.View(instance, s.ldr.format, vk::ImageAspectFlagBits::eColor);
    scheduler.Record([from, to, pipeline = *s.copy, layout = *s.layout,
                      size = s.ldr.size](vk::CommandBuffer cmdbuf) {
        const std::array<vk::DescriptorImageInfo, 2> infos{{{{}, from, General}, {{}, to, General}}};
        std::array<vk::WriteDescriptorSet, 2> writes{};
        for (u32 i = 0; i < 2; ++i) {
            writes[i] = {.dstBinding = i,
                         .descriptorCount = 1,
                         .descriptorType = i ? vk::DescriptorType::eStorageImage
                                             : vk::DescriptorType::eSampledImage,
                         .pImageInfo = &infos[i]};
        }
        cmdbuf.bindPipeline(vk::PipelineBindPoint::eCompute, pipeline);
        cmdbuf.pushDescriptorSetKHR(vk::PipelineBindPoint::eCompute, layout, 0, writes);
        cmdbuf.dispatch((size.width + 7) / 8, (size.height + 7) / 8, 1);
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
    static const u32 width = [] {
        const auto& settings = Ps4Settings::Get();
        const int wanted = settings.tsr;
        if (wanted <= 0 || settings.startup_requested_upscaler == Ps4Settings::UpscalerOff) {
            return 0u;
        }
        std::printf("TSR: on, output width %d (experimental)\n", wanted);
        return u32(wanted);
    }();
    return width;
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
        s.last_jitter = s.phase == Phase::Idle ? std::array<float, 2>{} : CurrentJitter(GetProviderScene());
        s.phase = Phase::Idle;
        ++s.frame;
        if (!ready) {
            return false;
        }
        s.guest = {size.width, size.height};
        const auto format = HostFormat(instance, texture_cache.GetImage(draw.color),
                                       draw.color_view->format);
        s.tone.Ensure(instance, format, {upscaled.width, upscaled.height}, color_usage);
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
            if (format != vk::Format::eA2B10G10R10UnormPack32) {
                s.Note("unexpected format after the tonemap; the game's own image is shown");
                s.stage = Stage::None;
                return false;
            }
            s.ldr.Ensure(instance, format, s.tone.size,
                         color_usage | vk::ImageUsageFlagBits::eStorage);
            CopyToned(scheduler, instance, s);
            s.ldr_id = draw.color;
            s.depth_used = {};
            s.stage = Stage::Scene;
        }
        return false;
    }

    // HUD draws over the scene, the letterbox, and HUD draws over the display buffer.
    const bool on_display = letterbox || s.stage == Stage::Display;
    if (letterbox) {
        if (s.stage != Stage::Scene || !Contains(draw.images, s.ldr_id)) {
            s.stage = Stage::None;
            return false;
        }
        const auto& image = texture_cache.GetImage(draw.color);
        const auto format = HostFormat(instance, image, image.info.pixel_format);
        s.display.Ensure(instance, format,
                         OutputExtent(image.info.size.width, image.info.size.height),
                         color_usage | vk::ImageUsageFlagBits::eTransferSrc);
        Barrier(scheduler, *s.display.image, color_aspect);
        target(s.display, HostFormat(instance, image, draw.color_view->format));
        const auto& size = image.info.size;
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
    const auto& base_size = texture_cache.GetImage(base).info.size;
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
        if (image.info.size.width != base_size.width || image.info.size.height != base_size.height ||
            image.info.num_samples != 1) {
            return false;
        }
        const auto format = HostFormat(instance, image, image.info.pixel_format);
        vk::ImageAspectFlags aspect = image.aspect_mask & (vk::ImageAspectFlagBits::eDepth |
                                                           vk::ImageAspectFlagBits::eStencil);
        auto& depth = s.depth[on_display];
        depth.Ensure(instance, format, own.size,
                     vk::ImageUsageFlagBits::eDepthStencilAttachment |
                         vk::ImageUsageFlagBits::eTransferDst);
        Barrier(scheduler, s.depth_used[on_display] ? vk::Image{} : vk::Image{*depth.image}, aspect);
        s.depth_used[on_display] = true;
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
    s.flipped = true;
    if (!s.display_valid || address != s.display_address || !GetProviderScene().running) {
        return false;
    }
    display = {vk::Image{*s.display.image}, s.display.size.width, s.display.size.height};
    return true;
}

} // namespace Vulkan::OrderTsr
