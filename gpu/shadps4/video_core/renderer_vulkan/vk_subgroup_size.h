// SPDX-License-Identifier: GPL-2.0-or-later
// G3-F02 (Pkg-1C): when a pipeline stage may carry VkPipelineShaderStageRequiredSubgroupSizeCreateInfo.
// Header-only so the decision is testable without a device (tests/test_vk_subgroup_size.cpp).
#pragma once

#include <cstdint>

namespace Vulkan::SubgroupSize {

/// The guest's wave width, requested wherever the device allows a stage to be pinned to it.
inline constexpr std::uint32_t Guest = 64;

/// True when `stage` (one VkShaderStageFlagBits value) may require `size` lanes:
/// subgroupSizeControl is enabled and the stage is in requiredSubgroupSizeStages
/// (VUID-VkPipelineShaderStageCreateInfo-pNext-02755), and size is a power of two within
/// [minSubgroupSize, maxSubgroupSize] (VUID-VkPipelineShaderStageRequiredSubgroupSizeCreateInfo-
/// requiredSubgroupSize-02760/02761/02762).
constexpr bool CanRequire(bool control_enabled, std::uint32_t min_size, std::uint32_t max_size,
                          std::uint32_t required_stages, std::uint32_t stage,
                          std::uint32_t size = Guest) {
    const bool power_of_two = size != 0 && (size & (size - 1)) == 0;
    return control_enabled && stage != 0 && (required_stages & stage) == stage && power_of_two &&
           min_size <= size && size <= max_size;
}

} // namespace Vulkan::SubgroupSize
