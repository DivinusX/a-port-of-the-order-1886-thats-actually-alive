// SPDX-FileCopyrightText: Copyright 2026 The Order 1886 port contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// How the timeline-semaphore wait, swapchain acquire and swapchain present classify their
// Vulkan results (audit G6-F01, G6-F07), and the lock swapchain recreation runs under (G6-F02).
// A lost device is terminal on every path: the caller runs Breadcrumbs::ReportDeviceLost() and
// then asserts, which the GPU library turns into exit 23 (gpu/shim/common/assert.cpp). That is
// the policy the queue submit, sparse bind and present-fence waits already follow. Kept free of
// device calls so tests/test_vk_device_loss.cpp can drive it with scripted results.
#pragma once

#include <concepts>
#include <mutex>
#include <utility>
#include "video_core/renderer_vulkan/vk_common.h"

namespace Vulkan::DeviceLoss {

enum class WaitOutcome {
    Complete,   ///< The tick was reached.
    Retry,      ///< The wait timed out; waiting again is safe.
    DeviceLost, ///< Terminal: report breadcrumbs, then stop.
    Fatal,      ///< Terminal: any other error (out of memory, unknown).
};

[[nodiscard]] constexpr WaitOutcome ClassifyWait(vk::Result result) noexcept {
    switch (result) {
    case vk::Result::eSuccess:
        return WaitOutcome::Complete;
    case vk::Result::eTimeout:
        return WaitOutcome::Retry;
    case vk::Result::eErrorDeviceLost:
        return WaitOutcome::DeviceLost;
    default:
        return WaitOutcome::Fatal;
    }
}

struct WaitResult {
    WaitOutcome outcome;
    vk::Result result; ///< The last result the wait returned.
};

/// Repeats `wait` (one blocking vkWaitSemaphores) while it times out. Returns on completion or on
/// the first terminal error, so a lost device can never be retried forever or read as done.
template <std::invocable Wait>
[[nodiscard]] WaitResult WaitUntilSettled(Wait&& wait) {
    for (;;) {
        const vk::Result result = wait();
        const WaitOutcome outcome = ClassifyWait(result);
        if (outcome != WaitOutcome::Retry) {
            return {outcome, result};
        }
    }
}

enum class SwapchainOutcome {
    Ok,         ///< Acquired or presented.
    Recreate,   ///< Recoverable: the swapchain must be recreated.
    DeviceLost, ///< Terminal: report breadcrumbs, then stop.
    Fatal,      ///< Terminal: any other result.
};

/// vkAcquireNextImageKHR. The recoverable set is the one the acquire path has always recreated
/// on; only the lost device leaves the former catch-all.
[[nodiscard]] constexpr SwapchainOutcome ClassifyAcquire(vk::Result result) noexcept {
    switch (result) {
    case vk::Result::eSuccess:
        return SwapchainOutcome::Ok;
    case vk::Result::eSuboptimalKHR:
    case vk::Result::eErrorSurfaceLostKHR:
    case vk::Result::eErrorOutOfDateKHR:
    case vk::Result::eErrorUnknown:
        return SwapchainOutcome::Recreate;
    case vk::Result::eErrorDeviceLost:
        return SwapchainOutcome::DeviceLost;
    default:
        return SwapchainOutcome::Fatal;
    }
}

/// vkQueuePresentKHR. Out-of-date and suboptimal recreate, as before.
[[nodiscard]] constexpr SwapchainOutcome ClassifyPresent(vk::Result result) noexcept {
    switch (result) {
    case vk::Result::eSuccess:
        return SwapchainOutcome::Ok;
    case vk::Result::eErrorOutOfDateKHR:
    case vk::Result::eSuboptimalKHR:
        return SwapchainOutcome::Recreate;
    case vk::Result::eErrorDeviceLost:
        return SwapchainOutcome::DeviceLost;
    default:
        return SwapchainOutcome::Fatal;
    }
}

/// Runs a swapchain recreation under the queue-submission lock. Recreation calls
/// vkDeviceWaitIdle (Swapchain::Destroy), which needs every queue of the device externally
/// synchronized; every queue user (graphics submit with its sparse binds, present, overlay
/// uploads) holds Scheduler::submit_mutex. The mutex is not recursive: the caller must not hold
/// it, and `recreate` must not take it.
template <typename Mutex, std::invocable Recreate>
void RecreateUnderSubmitLock(Mutex& submit_mutex, Recreate&& recreate) {
    std::scoped_lock lock{submit_mutex};
    std::forward<Recreate>(recreate)();
}

} // namespace Vulkan::DeviceLoss
