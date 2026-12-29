// SPDX-FileCopyrightText: Copyright 2024 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <deque>
#include <optional>
#include <atomic>

#include <condition_variable>

#include "core/libraries/videoout/buffer.h"
#include "video_core/renderer_vulkan/host_passes/fsr_pass.h"
#include "video_core/renderer_vulkan/host_passes/pp_pass.h"
#include "video_core/renderer_vulkan/vk_order_hdr.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_runtime.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_swapchain.h"
#include "video_core/texture_cache/texture_cache.h"

namespace Frontend {
class WindowSDL;
}

namespace AmdGpu {
struct Liverpool;
}

namespace Vulkan {

struct Frame {
    u32 width;
    u32 height;
    VmaAllocation allocation;
    vk::Image image;
    vk::ImageView image_view;
    vk::Fence present_done;
    vk::Semaphore ready_semaphore;
    u64 ready_tick;
    bool is_hdr{false};
    u8 id{};
    vk::Format format{}; ///< of `image` (screenshots)
    bool held{};         ///< not shown: the previous picture stays (Ps4RenderSize::HoldFlip)
};

enum SchedulerType {
    Draw,
    Present,
    CpuFlip,
};

class Rasterizer;

class Presenter {
public:
    Presenter(Frontend::WindowSDL& window, AmdGpu::Liverpool* liverpool);
    ~Presenter();

    HostPasses::PostProcessingPass::Settings& GetPPSettingsRef() {
        return pp_settings;
    }

    /// Host-proven GPU completion: the count of present fences the presenter has waited on.
    /// All command-buffer work submitted before those presents (the temporal resolve included)
    /// finished, so providers may retire history slots up to this watermark (ABI 2).
    static u64 CompletedPresentations() {
        return completed_presentations.load(std::memory_order_acquire);
    }

    HostPasses::FsrPass::Settings& GetFsrSettingsRef() {
        return fsr_settings;
    }

    Frontend::WindowSDL& GetWindow() const {
        return window;
    }

    Rasterizer& GetRasterizer() const {
        return *rasterizer.get();
    }

    bool IsHDRSupported() const {
        return swapchain.HasHDR();
    }

    void SetHDR(bool enable) {
        // HDR (#66): the session's HDR10 swapchain stays, whatever the game asks for each flip.
        if (!IsHDRSupported() || OrderHdr::Hdr10()) {
            return;
        }
        swapchain.SetHDR(enable);
        pp_settings.hdr = enable ? 1 : 0;
    }

    VideoCore::Image& RegisterVideoOutSurface(
        const Libraries::VideoOut::BufferAttributeGroup& attribute, VAddr cpu_address) {
        vo_buffers_addr.emplace_back(cpu_address);
        auto desc = VideoCore::TextureCache::ImageDesc{attribute, cpu_address};
        const auto image_id = texture_cache.FindImage(desc);
        auto& image = texture_cache.GetImage(image_id);
        image.usage.vo_surface = 1u;
        return image;
    }

    bool IsVideoOutSurface(const AmdGpu::ColorBuffer& color_buffer) const;

    Frame* PrepareFrame(const Libraries::VideoOut::BufferAttributeGroup& attribute,
                        VAddr cpu_address);

    Frame* PrepareBlankFrame(bool present_thread);

    /// The process ends next: block all new submissions/presents and wait for GPU idle.
    /// `stage_out`: 1=acquiring submit_mutex, 2=vkDeviceWaitIdle, 3=idle confirmed, 4=wait error.
    bool FinishForExit(std::atomic<u32>* stage_out = nullptr, bool take_submit_lock = true) {
        Scheduler::shutting_down.store(true, std::memory_order_release);
        if (stage_out) {
            stage_out->store(1, std::memory_order_release);
        }
        // Release submit_mutex on scope exit (avoiding C++ UB of exiting a thread owning a mutex);
        // Scheduler::shutting_down == true permanently blocks new submissions and presents.
        std::unique_lock<std::mutex> lock(Scheduler::submit_mutex, std::defer_lock);
        if (take_submit_lock) {
            lock.lock();
        }
        if (stage_out) {
            stage_out->store(2, std::memory_order_release);
        }
        const vk::Result res = instance.GetDevice().waitIdle();
        if (stage_out) {
            stage_out->store(res == vk::Result::eSuccess ? 3u : 4u, std::memory_order_release);
        }
        return res == vk::Result::eSuccess;
    }

    void Present(Frame* frame, bool is_reusing_frame = false, bool is_game_frame = true);
    /// a black frame with the loading screen (Ps4Overlay::SetLoading) only.
    void PresentLoadingFrame();
    Frame* PrepareLastFrame();

private:
    Frame* GetRenderFrame();

    /// Copies the `part` of the display buffer the game drew into cropped_frame and returns a view
    /// of it for this frame.
    vk::ImageView CropFrame(vk::CommandBuffer cmdbuf, VideoCore::Image& image, vk::Extent2D part,
                            const VideoCore::ImageViewInfo& view_info);

    /// Recreates the swapchain at the window size under Scheduler::submit_mutex (G6-F02). The
    /// caller must not hold that mutex.
    void RecreateSwapchain();

    void RecreateFrame(Frame* frame, u32 width, u32 height);

    void SetExpectedGameSize(s32 width, s32 height);

    /// Written by the presenter thread in PrepareLastFrame, read by temporal providers.
    static inline std::atomic<u64> completed_presentations{0};

private:
    float expected_ratio{1920.0 / 1080.0f};
    u32 expected_frame_width{1920};
    u32 expected_frame_height{1080};

    Frontend::WindowSDL& window;
    Instance instance;
    HostPasses::FsrPass fsr_pass;
    HostPasses::FsrPass::Settings fsr_settings{};
    HostPasses::PostProcessingPass::Settings pp_settings{};
    HostPasses::PostProcessingPass pp_pass;
    AmdGpu::Liverpool* liverpool;
    Scheduler draw_scheduler;
    std::deque<u64> recent_frame_ticks; ///< ORDER1886_FRAMES_AHEAD bound (PrepareFrame)
    Scheduler present_scheduler;
    Scheduler flip_scheduler;
    Swapchain swapchain;
    Runtime runtime;
    std::unique_ptr<Rasterizer> rasterizer;
    VideoCore::TextureCache& texture_cache;
    std::optional<VideoCore::UniqueImage> cropped_frame; ///< see CropFrame
    vk::Extent2D cropped_size{};
    vk::Format cropped_format{};
    vk::UniqueCommandPool command_pool;
    std::vector<Frame> present_frames;
    std::queue<Frame*> free_queue;
    Frame* last_submit_frame;
    std::mutex free_mutex;
    std::condition_variable free_cv;
    std::condition_variable_any frame_cv;
    std::vector<VAddr> vo_buffers_addr;
};

} // namespace Vulkan
