// SPDX-FileCopyrightText: Copyright 2024-2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <limits>
#include "common/assert.h"
#include "common/logging/log.h"
#include "core/emulator_settings.h"
#include "ps4_graphics.h"
#include "ps4_settings.h"
#include "imgui/renderer/imgui_core.h"
#include "sdl_window.h"
#include "video_core/renderer_vulkan/vk_acquire_lifecycle.h"
#include "video_core/renderer_vulkan/vk_breadcrumbs.h"
#include "video_core/renderer_vulkan/vk_device_loss.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_order_hdr.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_swapchain.h"

namespace Vulkan {

static constexpr vk::SurfaceFormatKHR SURFACE_FORMAT_HDR = {
    .format = vk::Format::eA2B10G10R10UnormPack32,
    .colorSpace = vk::ColorSpaceKHR::eHdr10St2084EXT,
};

Swapchain::Swapchain(const Instance& instance_, const Frontend::WindowSDL& window_)
    : instance{instance_}, window{window_}, surface{CreateSurface(instance.GetInstance(), window)} {
    FindPresentFormat();
    FindPresentMode();
    // HDR (#66): The Order never asks for HDR itself. When the player turned it on and the display
    // offers HDR10, the swapchain is HDR10 from the start, so the frames, the post-process pass
    // and the overlay are all created for that format.
    OrderHdr::ConfigureSurface(supports_hdr);
    if (supports_hdr && OrderHdr::Hdr10()) {
        needs_hdr = true;
        pinned_hdr = true;
    }

    Create(window.GetWidth(), window.GetHeight());
    ImGui::Core::Initialize(instance, window, image_count, GetSurfaceFormat().format);
}

Swapchain::~Swapchain() {
    Destroy();
    instance.GetInstance().destroySurfaceKHR(surface);
}

void Swapchain::Create(u32 width_, u32 height_) {
    width = width_;
    height = height_;
    needs_recreation = false;

    Destroy();

    SetSurfaceProperties();

    const std::array queue_family_indices = {
        instance.GetGraphicsQueueFamilyIndex(),
        instance.GetPresentQueueFamilyIndex(),
    };

    const bool exclusive = queue_family_indices[0] == queue_family_indices[1];
    const u32 queue_family_indices_count = exclusive ? 1u : 2u;
    const vk::SharingMode sharing_mode =
        exclusive ? vk::SharingMode::eExclusive : vk::SharingMode::eConcurrent;
    const auto format = needs_hdr ? SURFACE_FORMAT_HDR : surface_format;
    const vk::SwapchainCreateInfoKHR swapchain_info = {
        .surface = surface,
        .minImageCount = image_count,
        .imageFormat = format.format,
        .imageColorSpace = format.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        .imageUsage = vk::ImageUsageFlagBits::eColorAttachment |
                      vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst,
        .imageSharingMode = sharing_mode,
        .queueFamilyIndexCount = queue_family_indices_count,
        .pQueueFamilyIndices = queue_family_indices.data(),
        .preTransform = transform,
        .compositeAlpha = composite_alpha,
        .presentMode = present_mode,
        .clipped = true,
        .oldSwapchain = nullptr,
    };

    // Windowed and Borderless forbid exclusive full-screen; Fullscreen leaves it to the driver.
    fullscreen = Ps4Settings::Get().display_mode == Ps4Graphics::Fullscreen;
    auto [swapchain_result, chain] = CreateSwapchain(
        instance.GetDevice(), swapchain_info, instance.IsFullScreenExclusiveSupported() && !fullscreen);
    ASSERT_MSG(swapchain_result == vk::Result::eSuccess, "Failed to create swapchain: {}",
               vk::to_string(swapchain_result));
    swapchain = chain;
    if (const char* trace = std::getenv("ORDER1886_MENU_TRACE"); trace && *trace) {
        std::printf("Swapchain: drawable=%ux%u extent=%ux%u\n", width, height, extent.width, extent.height);
        std::fflush(stdout);
    }

    SetupImages();
    // The new swapchain may have fewer images than the old one.
    frame_index = 0;
    RefreshSemaphores();
}

void Swapchain::Recreate(u32 width_, u32 height_) {
    LOG_DEBUG(Render_Vulkan, "Recreate the swapchain: width={} height={} HDR={}", width_, height_,
              needs_hdr);
    Create(width_, height_);
}

void Swapchain::SetHDR(bool hdr) {
    if (pinned_hdr || needs_hdr == hdr) {
        return;
    }

    // G6-F02: the device wait and the recreation need every queue externally synchronized, as
    // in UpdateVsync. The ImGui format change below stays outside the lock.
    DeviceLoss::RecreateUnderSubmitLock(Scheduler::submit_mutex, [&] {
        auto result = instance.GetDevice().waitIdle();
        if (result != vk::Result::eSuccess) {
            LOG_WARNING(ImGui, "Failed to wait for Vulkan device idle on mode change: {}",
                        vk::to_string(result));
        }

        needs_hdr = hdr;
        Recreate(width, height);
    });
    ImGui::Core::OnSurfaceFormatChange(needs_hdr ? SURFACE_FORMAT_HDR.format
                                                 : surface_format.format);
}

bool Swapchain::AcquireNextImage() {
    // PKG2W-FU-01: a swapchain already known to need recreation is recreated before anything is
    // acquired from it; acquiring first would only hold an image the caller throws away.
    if (needs_recreation) {
        return false;
    }
    vk::Device device = instance.GetDevice();
    const vk::Fence acq_fence =
        frame_index < acquire_fences.size() ? acquire_fences[frame_index] : vk::Fence{};

    // SV-04: the acquire fence is waited for and reset after every result that acquires an image
    // (VK_SUCCESS and VK_SUBOPTIMAL_KHR), so SyncVal and the presentation engine see the image
    // released before it is rendered again, and the fence is never reused or destroyed with its
    // signal pending. Results that acquire nothing never wait. See vk_acquire_lifecycle.h.
    const auto step = AcquireLifecycle::Run(
        static_cast<bool>(acq_fence),
        [&] {
            return device.acquireNextImageKHR(swapchain, std::numeric_limits<u64>::max(),
                                              image_acquired[frame_index], acq_fence,
                                              &image_index);
        },
        [&] { return device.waitForFences(acq_fence, vk::True, std::numeric_limits<u64>::max()); },
        [&] { return device.resetFences(acq_fence); });

    switch (step.action) {
    case AcquireLifecycle::AcquireAction::Use:
        return true;
    case AcquireLifecycle::AcquireAction::Recreate:
        // SUBOPTIMAL keeps the existing policy: recreate, then acquire again. Its image is held
        // until that recreation destroys the swapchain, with the fence already settled.
        needs_recreation = true;
        NoteRecreateCause(false, step.acquire_result);
        return false;
    case AcquireLifecycle::AcquireAction::DeviceLost:
        Breadcrumbs::ReportDeviceLost();
        UNREACHABLE_MSG("{} (acquire {}, fence {})", step.failure,
                        vk::to_string(step.acquire_result), vk::to_string(step.fence_result));
        break;
    case AcquireLifecycle::AcquireAction::Fatal:
        LOG_CRITICAL(Render_Vulkan, "{} (acquire {}, fence {})", step.failure,
                     vk::to_string(step.acquire_result), vk::to_string(step.fence_result));
        UNREACHABLE();
        break;
    }
    return false;
}

bool Swapchain::Present() {
    const vk::PresentInfoKHR present_info = {
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &present_ready[image_index],
        .swapchainCount = 1,
        .pSwapchains = &swapchain,
        .pImageIndices = &image_index,
    };

    auto result = instance.GetPresentQueue().presentKHR(present_info);
    // G6-F07: out of date and suboptimal recreate as before; a lost device reports breadcrumbs
    // before the stop, so it is never counted as presented or recreated in a loop.
    const auto outcome = DeviceLoss::ClassifyPresent(result);
    if (outcome == DeviceLoss::SwapchainOutcome::Recreate) {
        needs_recreation = true;
        NoteRecreateCause(true, result);
    } else {
        if (outcome == DeviceLoss::SwapchainOutcome::DeviceLost) {
            Breadcrumbs::ReportDeviceLost();
        }
        ASSERT_MSG(outcome == DeviceLoss::SwapchainOutcome::Ok, "Swapchain presentation failed: {}",
                   vk::to_string(result));
    }

    frame_index = (frame_index + 1) % image_count;

    return !needs_recreation;
}

void Swapchain::NoteRecreateCause(bool present, vk::Result result) {
    const int kind = result == vk::Result::eSuboptimalKHR      ? 0
                     : result == vk::Result::eErrorOutOfDateKHR ? 1
                                                                : 2;
    const u32 n = ++recreate_causes[present ? 1 : 0][kind];
    if (n > 8 && (n & (n - 1)) != 0) {
        return;
    }
    const auto& a = recreate_causes[0];
    const auto& p = recreate_causes[1];
    std::printf("Swapchain: %s returned %s, recreating #%u (acquire suboptimal %u, out-of-date %u, "
                "other %u; present suboptimal %u, out-of-date %u)\n",
                present ? "present" : "acquire", vk::to_string(result).c_str(), n, a[0], a[1], a[2],
                p[0], p[1]);
    std::fflush(stdout);
}

void Swapchain::FindPresentFormat() {
    const auto [formats_result, formats] =
        instance.GetPhysicalDevice().getSurfaceFormatsKHR(surface);
    ASSERT_MSG(formats_result == vk::Result::eSuccess, "Failed to query surface formats: {}",
               vk::to_string(formats_result));

    // Check if the device supports HDR formats. Here we care of Rec.2020 PQ only as it is expected
    // game output. Other variants as e.g. linear Rec.2020 will require additional color space
    // rotation
    supports_hdr =
        std::find_if(formats.begin(), formats.end(), [](const vk::SurfaceFormatKHR& format) {
            return format == SURFACE_FORMAT_HDR;
        }) != formats.end();
    // Also make sure that user allowed us to use HDR
    supports_hdr &= EmulatorSettings.IsHdrAllowed();

    // If there is a single undefined surface format, the device doesn't care, so we'll just use
    // RGBA sRGB.
    if (formats[0].format == vk::Format::eUndefined) {
        surface_format.format = vk::Format::eR8G8B8A8Unorm;
        surface_format.colorSpace = vk::ColorSpaceKHR::eSrgbNonlinear;
        return;
    }

    // Try to find a suitable format.
    for (const vk::SurfaceFormatKHR& sformat : formats) {
        vk::Format format = sformat.format;
        if (format != vk::Format::eR8G8B8A8Unorm && format != vk::Format::eB8G8R8A8Unorm) {
            continue;
        }

        surface_format.format = format;
        surface_format.colorSpace = sformat.colorSpace;
        return;
    }

    UNREACHABLE_MSG("Unable to find required swapchain format!");
}

void Swapchain::FindPresentMode() {
    const auto [modes_result, modes] =
        instance.GetPhysicalDevice().getSurfacePresentModesKHR(surface);
    if (modes_result != vk::Result::eSuccess) {
        LOG_ERROR(Render, "Failed to query available present modes, falling back to Fifo as "
                          "guaranteed supported option.");
        present_mode = vk::PresentModeKHR::eFifo;
        return;
    }

    // VSync on is Fifo (no tearing, waits for the display); off is Mailbox when the
    // driver has it, else Immediate (tearing allowed), else Fifo.
    vsync = Ps4Settings::Get().vsync;
    const auto has = [&](vk::PresentModeKHR mode) { return std::ranges::find(modes, mode) != modes.cend(); };
    present_mode = vsync ? vk::PresentModeKHR::eFifo
                   : has(vk::PresentModeKHR::eMailbox) ? vk::PresentModeKHR::eMailbox
                   : has(vk::PresentModeKHR::eImmediate) ? vk::PresentModeKHR::eImmediate
                                                         : vk::PresentModeKHR::eFifo;
    std::printf("Swapchain: VSync %s (%s)\n", vsync ? "on" : "off", vk::to_string(present_mode).c_str());
}

void Swapchain::UpdateVsync() {
    if (Ps4Settings::Get().vsync == vsync &&
        (Ps4Settings::Get().display_mode == Ps4Graphics::Fullscreen) == fullscreen) {
        return;
    }
    // vkDeviceWaitIdle (here and in Destroy) needs every queue externally synchronized, and the
    // command thread submits under this lock. Presenter::Present recreates under it too.
    std::scoped_lock submit_lock{Scheduler::submit_mutex};
    if (const auto result = instance.GetDevice().waitIdle(); result != vk::Result::eSuccess) {
        LOG_WARNING(Render_Vulkan, "Failed to wait for the device before a present change: {}",
                    vk::to_string(result));
    }
    FindPresentMode();
    Recreate(width, height);
}

void Swapchain::SetSurfaceProperties() {
    const auto [capabilities_result, capabilities] =
        instance.GetPhysicalDevice().getSurfaceCapabilitiesKHR(surface);
    ASSERT_MSG(capabilities_result == vk::Result::eSuccess,
               "Failed to query surface capabilities: {}", vk::to_string(capabilities_result));

    extent = capabilities.currentExtent;
    if (capabilities.currentExtent.width == std::numeric_limits<u32>::max()) {
        extent.width = std::max(capabilities.minImageExtent.width,
                                std::min(capabilities.maxImageExtent.width, width));
        extent.height = std::max(capabilities.minImageExtent.height,
                                 std::min(capabilities.maxImageExtent.height, height));
    }

    // Select number of images in swap chain, we prefer one buffer in the background to work on
    image_count = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0) {
        image_count = std::min(image_count, capabilities.maxImageCount);
    }

    // Prefer identity transform if possible
    transform = vk::SurfaceTransformFlagBitsKHR::eIdentity;
    if (!(capabilities.supportedTransforms & transform)) {
        transform = capabilities.currentTransform;
    }

    // Opaque is not supported everywhere.
    composite_alpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
    if (!(capabilities.supportedCompositeAlpha & vk::CompositeAlphaFlagBitsKHR::eOpaque)) {
        composite_alpha = vk::CompositeAlphaFlagBitsKHR::eInherit;
    }
}

void Swapchain::Destroy() {
    vk::Device device = instance.GetDevice();
    const auto wait_result = device.waitIdle();
    // G6-F07: recreation on a lost device would fail later in vkCreateSwapchainKHR without
    // breadcrumbs; stop here with them (exit 23). Other failures keep the old warning.
    if (DeviceLoss::ClassifyWait(wait_result) == DeviceLoss::WaitOutcome::DeviceLost) {
        Breadcrumbs::ReportDeviceLost();
        UNREACHABLE_MSG("Device lost while destroying the swapchain");
    }
    if (wait_result != vk::Result::eSuccess) {
        LOG_WARNING(Render_Vulkan, "Failed to wait for device to become idle: {}",
                    vk::to_string(wait_result));
    }

    for (auto& image_view : images_view) {
        device.destroyImageView(image_view);
    }
    images_view.clear();

    if (swapchain) {
        device.destroySwapchainKHR(swapchain);
    }

    for (const auto& sem : image_acquired) {
        device.destroySemaphore(sem);
    }
    for (const auto& sem : present_ready) {
        device.destroySemaphore(sem);
    }

    image_acquired.clear();
    present_ready.clear();
    for (const auto& fence : acquire_fences) {
        device.destroyFence(fence);
    }
    acquire_fences.clear();
}

void Swapchain::RefreshSemaphores() {
    const vk::Device device = instance.GetDevice();
    image_acquired.resize(image_count);
    present_ready.resize(image_count);
    acquire_fences.resize(image_count);
    for (vk::Fence& fence : acquire_fences) {
        auto [fence_res, f] = device.createFence({});
        ASSERT_MSG(fence_res == vk::Result::eSuccess, "Failed to create acquire fence: {}",
                   vk::to_string(fence_res));
        fence = f;
    }

    for (vk::Semaphore& semaphore : image_acquired) {
        auto [semaphore_result, sem] = device.createSemaphore({});
        ASSERT_MSG(semaphore_result == vk::Result::eSuccess,
                   "Failed to create image acquired semaphore: {}",
                   vk::to_string(semaphore_result));
        semaphore = sem;
    }
    for (vk::Semaphore& semaphore : present_ready) {
        auto [semaphore_result, sem] = device.createSemaphore({});
        ASSERT_MSG(semaphore_result == vk::Result::eSuccess,
                   "Failed to create present ready semaphore: {}", vk::to_string(semaphore_result));
        semaphore = sem;
    }

    for (u32 i = 0; i < image_count; ++i) {
        SetObjectName(device, image_acquired[i], "Swapchain Semaphore: image_acquired {}", i);
        SetObjectName(device, present_ready[i], "Swapchain Semaphore: present_ready {}", i);
    }
}

void Swapchain::SetupImages() {
    vk::Device device = instance.GetDevice();
    auto [images_result, imgs] = device.getSwapchainImagesKHR(swapchain);
    ASSERT_MSG(images_result == vk::Result::eSuccess, "Failed to create swapchain images: {}",
               vk::to_string(images_result));
    images = std::move(imgs);
    image_count = static_cast<u32>(images.size());
    images_view.resize(image_count);
    for (u32 i = 0; i < image_count; ++i) {
        if (images_view[i]) {
            device.destroyImageView(images_view[i]);
        }
        auto [im_view_result, im_view] = device.createImageView(vk::ImageViewCreateInfo{
            .image = images[i],
            .viewType = vk::ImageViewType::e2D,
            .format = needs_hdr ? SURFACE_FORMAT_HDR.format : surface_format.format,
            .subresourceRange =
                {
                    .aspectMask = vk::ImageAspectFlagBits::eColor,
                    .levelCount = 1,
                    .layerCount = 1,
                },
        });
        ASSERT_MSG(im_view_result == vk::Result::eSuccess, "Failed to create image view: {}",
                   vk::to_string(im_view_result));
        images_view[i] = im_view;
    }

    for (u32 i = 0; i < image_count; ++i) {
        SetObjectName(device, images[i], "Swapchain Image {}", i);
        SetObjectName(device, images_view[i], "Swapchain ImageView {}", i);
    }
}

} // namespace Vulkan
