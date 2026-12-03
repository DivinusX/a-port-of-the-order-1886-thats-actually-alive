// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "common/assert.h"
#include "video_core/renderer_vulkan/vk_breadcrumbs.h"
#include "video_core/renderer_vulkan/vk_instance.h"

namespace Vulkan {

bool Breadcrumbs::Wanted() {
    static const bool wanted = [] {
        const char* env = std::getenv("ORDER1886_GPU_BREADCRUMBS");
        return env && env[0] == '1';
    }();
    return wanted;
}

void Breadcrumbs::Init(const Instance& instance) {
    if (!Wanted() || instance_ptr) {
        return;
    }
    if (!instance.IsBufferMarkerSupported()) {
        std::printf("GPU breadcrumbs: off (VK_AMD_buffer_marker unavailable)\n");
        return;
    }
    instance_ptr = new Breadcrumbs(instance);
    std::printf("GPU breadcrumbs: on (%zu captured shaders)\n",
                instance_ptr->capture_shaders.size());
    std::fflush(stdout);
}

Breadcrumbs::Breadcrumbs(const Instance& instance)
    : buffer{instance, 0, 64, VideoCore::MemoryType::HostCached, "GPU breadcrumbs"},
      captures{instance, 0, u64(CaptureSlots) * CaptureBuffers * CaptureBytes,
               VideoCore::MemoryType::HostCached, "GPU breadcrumb captures"} {
    ASSERT(!buffer.mapped_data.empty() && !captures.mapped_data.empty());
    std::memset(buffer.mapped_data.data(), 0, 64);
    buffer.Flush(0, 64);
    for (const char* p = std::getenv("ORDER1886_GPU_BREADCRUMBS_CAPTURE"); p && *p;) {
        char* end = nullptr;
        const u64 value = std::strtoull(p, &end, 16);
        if (end == p) {
            break;
        }
        capture_shaders.push_back(value);
        p = *end == ',' ? end + 1 : end;
    }
}

u32 Breadcrumbs::Note(const char* kind, u64 shader0, u64 shader1, u32 a, u32 b, u32 c) {
    const u32 id = next.fetch_add(1, std::memory_order_relaxed);
    ring[id % RingSize] = {kind, shader0, shader1, a, b, c, 0};
    return id;
}

void Breadcrumbs::Started(vk::CommandBuffer cmdbuf, u32 id) const {
    cmdbuf.writeBufferMarkerAMD(vk::PipelineStageFlagBits::eTopOfPipe, buffer.Handle(), 0, id);
}

void Breadcrumbs::Completed(vk::CommandBuffer cmdbuf, u32 id) const {
    cmdbuf.writeBufferMarkerAMD(vk::PipelineStageFlagBits::eBottomOfPipe, buffer.Handle(), 4, id);
}

bool Breadcrumbs::Captures(u64 shader) const {
    return std::ranges::find(capture_shaders, shader) != capture_shaders.end();
}

void Breadcrumbs::Capture(vk::CommandBuffer cmdbuf, u32 id,
                          std::span<const vk::DescriptorBufferInfo> buffers) {
    // What earlier work wrote must be in the copies: the barrier a dispatch would need anyway.
    const vk::MemoryBarrier2 before = {
        .srcStageMask = vk::PipelineStageFlagBits2::eAllCommands,
        .srcAccessMask = vk::AccessFlagBits2::eMemoryWrite,
        .dstStageMask = vk::PipelineStageFlagBits2::eCopy,
        .dstAccessMask = vk::AccessFlagBits2::eTransferRead,
    };
    cmdbuf.pipelineBarrier2({.memoryBarrierCount = 1, .pMemoryBarriers = &before});
    const u64 slot = u64(id % CaptureSlots) * CaptureBuffers * CaptureBytes;
    u32 count = 0;
    for (const auto& info : buffers) {
        if (count == CaptureBuffers) {
            break;
        }
        if (info.buffer) {
            const u64 size = info.range == VK_WHOLE_SIZE ? CaptureBytes
                                                         : std::min<u64>(info.range, CaptureBytes);
            if (size) {
                const vk::BufferCopy copy{info.offset, slot + u64(count) * CaptureBytes, size};
                cmdbuf.copyBuffer(info.buffer, captures.Handle(), copy);
            }
        }
        ++count;
    }
    const vk::MemoryBarrier2 after = {
        .srcStageMask = vk::PipelineStageFlagBits2::eCopy,
        .srcAccessMask = vk::AccessFlagBits2::eTransferWrite | vk::AccessFlagBits2::eTransferRead,
        .dstStageMask = vk::PipelineStageFlagBits2::eAllCommands,
        .dstAccessMask = vk::AccessFlagBits2::eMemoryRead | vk::AccessFlagBits2::eMemoryWrite,
    };
    cmdbuf.pipelineBarrier2({.memoryBarrierCount = 1, .pMemoryBarriers = &after});
    ring[id % RingSize].captured = count;
    slot_owner[id % CaptureSlots] = id;
}

void Breadcrumbs::ReportDeviceLost() {
    if (!instance_ptr) {
        return;
    }
    // The first thread to see the lost device prints; the others (each about to assert and end
    // the process) wait until it is done.
    static std::atomic<int> state{0};
    int expected = 0;
    if (state.compare_exchange_strong(expected, 1)) {
        instance_ptr->Report();
        state.store(2);
        return;
    }
    while (state.load() != 2) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void Breadcrumbs::CaptureGuest(u32 id, u32 index, VAddr address, bool gpu_modified,
                                const u8* bytes) {
    if (index >= CaptureBuffers) {
        return;
    }
    auto& entry = guest[(id % CaptureSlots) * CaptureBuffers + index];
    entry.address = address;
    entry.gpu_modified = gpu_modified;
    entry.valid = bytes != nullptr;
    if (bytes) {
        std::memcpy(entry.bytes.data(), bytes, CaptureBytes);
    }
    guest_owner[id % CaptureSlots] = id;
}

static void PrintWords(const char* label, u32 id, u32 index, const u8* bytes, VAddr address,
                       int gpu_modified) {
    // One write per line: other threads assert on the lost device meanwhile.
    char line[96 + 256 / sizeof(u32) * 9];
    int at = std::snprintf(line, sizeof(line), "GPU breadcrumbs: #%u %s %u", id, label, index);
    if (gpu_modified >= 0) {
        at += std::snprintf(line + at, sizeof(line) - at, " at %#llx gpu_modified %d",
                            static_cast<unsigned long long>(address), gpu_modified);
    }
    at += std::snprintf(line + at, sizeof(line) - at, ":");
    for (u32 w = 0; w < 256 / sizeof(u32) && at < int(sizeof(line)) - 10; ++w) {
        u32 word;
        std::memcpy(&word, bytes + w * sizeof(u32), sizeof(word));
        at += std::snprintf(line + at, sizeof(line) - at, " %08x", word);
    }
    std::printf("%s\n", line);
    std::fflush(stdout);
}

void Breadcrumbs::PrintCapture(u32 id) {
    const u32 count = ring[id % RingSize].captured;
    const u64 slot = u64(id % CaptureSlots) * CaptureBuffers * CaptureBytes;
    captures.Invalidate(slot, u64(CaptureBuffers) * CaptureBytes);
    const bool have_guest = guest_owner[id % CaptureSlots] == id;
    for (u32 i = 0; i < count; ++i) {
        PrintWords("buffer", id, i, captures.mapped_data.data() + slot + u64(i) * CaptureBytes,
                   0, -1);
        const auto& g = guest[(id % CaptureSlots) * CaptureBuffers + i];
        if (have_guest && g.valid) {
            PrintWords("guest", id, i, g.bytes.data(), g.address, g.gpu_modified);
        }
    }
}

void Breadcrumbs::Report() {
    buffer.Invalidate(0, 64);
    u32 started = 0, completed = 0;
    std::memcpy(&started, buffer.mapped_data.data(), sizeof(started));
    std::memcpy(&completed, buffer.mapped_data.data() + 4, sizeof(completed));
    const u32 noted = next.load(std::memory_order_relaxed) - 1;
    std::printf("GPU breadcrumbs: device lost; last started #%u, last completed #%u, last "
                "recorded #%u\n",
                started, completed, noted);
    std::fflush(stdout);
    // The unfinished commands' captured buffers first (the process is about to abort), then
    // the last completed one's for comparison.
    for (u32 id = started; id + 1 > completed && id > 0; --id) {
        const auto& entry = ring[id % RingSize];
        if (entry.captured && slot_owner[id % CaptureSlots] == id) {
            std::printf("GPU breadcrumbs: #%u %s %s %016llx\n", id,
                        id <= completed ? "completed" : "STARTED", entry.kind,
                        static_cast<unsigned long long>(entry.shader0));
            PrintCapture(id);
        }
    }
    // The commands around the hang: a few completed ones, everything started but not completed,
    // and a few that were recorded but never reached.
    const u32 first = completed > 4 ? completed - 4 : 1;
    const u32 last = std::min(noted, std::max(started, completed) + 4);
    for (u32 id = first; id <= last && last - first < RingSize; ++id) {
        const auto& entry = ring[id % RingSize];
        const char* state = id <= completed ? "completed" : id <= started ? "STARTED" : "pending";
        std::printf("GPU breadcrumbs: #%u %-9s %s %016llx %016llx %u %u %u\n", id, state,
                    entry.kind ? entry.kind : "?", static_cast<unsigned long long>(entry.shader0),
                    static_cast<unsigned long long>(entry.shader1), entry.a, entry.b, entry.c);
    }
    std::fflush(stdout);
}

} // namespace Vulkan
