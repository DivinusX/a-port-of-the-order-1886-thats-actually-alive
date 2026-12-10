// SPDX-FileCopyrightText: Copyright 2026 The Order 1886 port contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// One swapchain image acquisition and its acquire fence (SV-04, PKG2W-FU-01). VK_SUCCESS and
// VK_SUBOPTIMAL_KHR both acquire an image, so both leave the acquire semaphore and fence signal
// operations pending; every other result acquires nothing and signals nothing. The fence is
// waited for and reset after every acquiring result, so it is unsignaled and free of pending
// work when it is reused or destroyed, and it is never waited for when nothing will signal it.
// Kept free of device calls so tests/test_vk_acquire_lifecycle.cpp can drive every result.
#pragma once

#include <concepts>
#include "video_core/renderer_vulkan/vk_device_loss.h"

namespace Vulkan::AcquireLifecycle {

/// What the caller does with the acquisition.
enum class AcquireAction {
    Use,        ///< VK_SUCCESS: render into the image and present it.
    Recreate,   ///< Recreate the swapchain first (any acquired image is released by it).
    DeviceLost, ///< Terminal: report breadcrumbs, then stop.
    Fatal,      ///< Terminal: any other result or a fence that could not be settled.
};

struct AcquireStep {
    AcquireAction action;
    vk::Result acquire_result;
    vk::Result fence_result = vk::Result::eSuccess; ///< The wait or reset result that failed.
    bool image_acquired = false; ///< The presentation engine handed out an image.
    bool fence_settled = false;  ///< The fence was waited for and reset.
    const char* failure = nullptr; ///< What stopped, for DeviceLost and Fatal.
};

/// Whether vkAcquireNextImageKHR acquired an image (and submitted its signal operations).
[[nodiscard]] constexpr bool AcquiredImage(vk::Result result) noexcept {
    return result == vk::Result::eSuccess || result == vk::Result::eSuboptimalKHR;
}

/// Runs one acquisition. `acquire` is vkAcquireNextImageKHR, `wait` one blocking
/// vkWaitForFences on the acquire fence and `reset` vkResetFences on it; `has_fence` is false
/// when no fence was passed to the acquire.
template <std::invocable Acquire, std::invocable Wait, std::invocable Reset>
[[nodiscard]] AcquireStep Run(bool has_fence, Acquire&& acquire, Wait&& wait, Reset&& reset) {
    AcquireStep step{.action = AcquireAction::Fatal, .acquire_result = acquire()};
    step.image_acquired = AcquiredImage(step.acquire_result);

    switch (DeviceLoss::ClassifyAcquire(step.acquire_result)) {
    case DeviceLoss::SwapchainOutcome::DeviceLost:
        step.action = AcquireAction::DeviceLost;
        step.failure = "Device lost during swapchain image acquisition";
        return step;
    case DeviceLoss::SwapchainOutcome::Fatal:
        step.failure = "Swapchain acquire returned an unexpected result";
        return step;
    case DeviceLoss::SwapchainOutcome::Ok:
    case DeviceLoss::SwapchainOutcome::Recreate:
        break;
    }

    if (step.image_acquired && has_fence) {
        const auto waited = DeviceLoss::WaitUntilSettled(wait);
        if (waited.outcome != DeviceLoss::WaitOutcome::Complete) {
            step.fence_result = waited.result;
            const bool lost = waited.outcome == DeviceLoss::WaitOutcome::DeviceLost;
            step.action = lost ? AcquireAction::DeviceLost : AcquireAction::Fatal;
            step.failure = lost ? "Device lost while waiting for swapchain acquire fence"
                                : "Failed to wait for swapchain acquire fence";
            return step;
        }
        const vk::Result reset_result = reset();
        if (reset_result != vk::Result::eSuccess) {
            step.fence_result = reset_result;
            const bool lost = reset_result == vk::Result::eErrorDeviceLost;
            step.action = lost ? AcquireAction::DeviceLost : AcquireAction::Fatal;
            step.failure = lost ? "Device lost while resetting swapchain acquire fence"
                                : "Failed to reset swapchain acquire fence";
            return step;
        }
        step.fence_settled = true;
    }

    step.action = step.acquire_result == vk::Result::eSuccess ? AcquireAction::Use
                                                              : AcquireAction::Recreate;
    return step;
}

} // namespace Vulkan::AcquireLifecycle
