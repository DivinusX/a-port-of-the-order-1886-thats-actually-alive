// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ps4_toggles.h"
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/alignment.h"
#include "common/assert.h"
#include "common/types.h"
#include "core/devtools/widget/gpu_memory.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_staging_buffer_pool.h"
#include "video_core/renderer_vulkan/vk_amm_trace.h"

namespace Vulkan {

using VideoCore::MemoryType;

namespace {

// staging memory is populated (allocated and cleared) by the kernel on first CPU access,
// ~2 ms per 16 MiB block. Streaming bursts a few seconds apart re-created the blocks trimmed
// in between and copies into them ran at 0.3 GB/s (stutter). PROP-02 (AMM-3): retention is a
// per-type, pressure-tiered policy (staging_pool_policy.h): blocks used within the excess-idle
// window are never trimmed, and the upload ring keeps its 8-block prewarm floor in Normal.
constexpr u64 PREWARM_BLOCKS = 8;
constexpr u64 LARGE_MIN_GRANULARITY = 64_KB;
constexpr u64 BLOCK_SIZE = 16_MB;

static_assert(u32(MemoryType::DeviceLocal) == size_t(StagingMemoryKind::DeviceLocal));
static_assert(u32(MemoryType::HostUncached) == size_t(StagingMemoryKind::HostUncached));
static_assert(u32(MemoryType::HostCached) == size_t(StagingMemoryKind::HostCached));

u64 RoundAllocationSize(u64 size) {
    const u64 step = std::max(std::bit_floor(size) / 4, LARGE_MIN_GRANULARITY);
    return Common::AlignUp(size, step);
}

// ORDER1886_STAGING_LOG=<path> (AMM diagnostics, opt-in): one CSV line per large-buffer create /
// reuse / trim and ring-block create / trim, written on the pool's owning thread and flushed once
// per trim step (the runtime exits without destructors). Columns: event, frame, type, request
// bytes, buffer bytes, idle frames (reuse/trim) or size-compatible entries busy/held (create).
std::FILE* StagingLog() {
    static std::FILE* const file = [] {
        const char* path = std::getenv("ORDER1886_STAGING_LOG");
        std::FILE* f = path ? std::fopen(path, "w") : nullptr;
        if (f) {
            std::fputs("event,frame,type,request,bytes,aux\n", f);
        }
        return f;
    }();
    return file;
}

void LogStaging(char event, u64 frame, size_t type, u64 request, u64 bytes, u64 aux) {
    if (std::FILE* f = StagingLog()) {
        std::fprintf(f, "%c,%llu,%zu,%llu,%llu,%llu\n", event, (unsigned long long)frame, type,
                     (unsigned long long)request, (unsigned long long)bytes,
                     (unsigned long long)aux);
    }
}

} // Anonymous namespace

StagingBufferPool::StagingBufferPool(const Instance& instance_, Scheduler& scheduler_)
    : instance{instance_}, scheduler{scheduler_} {
    if (const char* env = std::getenv("ORDER1886_STAGING_KEEP_MB")) {
        keep_blocks_override = static_cast<size_t>(std::strtoull(env, nullptr, 10) * 1_MB / BLOCK_SIZE);
    }
    if (const char* env = std::getenv("ORDER1886_GC_BUDGET_MB")) {
        forced_budget_bytes = std::strtoull(env, nullptr, 10) << 20;
    }
    // Rollback: ORDER1886_STAGING_ADAPTIVE=0 restores PROP-01 retention (no tiers, no caps).
    if (const char* env = std::getenv("ORDER1886_STAGING_ADAPTIVE")) {
        adaptive = std::strcmp(env, "0") != 0;
    }
    const u64 prewarm_blocks =
        std::min<u64>(PREWARM_BLOCKS, keep_blocks_override.value_or(PREWARM_BLOCKS));
    Ring& ring = rings[u32(MemoryType::HostUncached)];
    for (u64 i = 0; i < prewarm_blocks; ++i) {
        auto& block = ring.blocks.emplace_back(Block{
            .buffer = std::make_unique<VideoCore::StreamBuffer>(
                instance, scheduler, MemoryType::HostUncached, BLOCK_SIZE),
            .last_used_frame = frame,
        });
        AmmTrace::Add(AmmTrace::Get().stg_bytes[u32(MemoryType::HostUncached)], BLOCK_SIZE);
        if (!block.buffer->mapped_data.empty()) {
            std::memset(block.buffer->mapped_data.data(), 0, block.buffer->mapped_data.size());
        }
    }
}

StagingBufferPool::~StagingBufferPool() = default;

StagingBufferRef StagingBufferPool::Request(u64 size, MemoryType type, u64 alignment,
                                            bool deferred) {
    Ring& ring = rings[u32(type)];
    if (deferred || size > BLOCK_SIZE) {
        return RequestLarge(size, type, deferred);
    }
    return RequestFromRing(ring, size, alignment, type);
}

StagingBufferRef StagingBufferPool::RequestFromRing(Ring& ring, u64 size, u64 alignment,
                                                    MemoryType type) {
    Block* best{};
    u64 best_offset{};
    for (size_t i = 0; i < ring.blocks.size(); ++i) {
        const size_t index = (ring.current + i) % ring.blocks.size();
        Block* block = &ring.blocks[index];
        if (const auto offset = block->buffer->Reserve(size, alignment, false)) {
            ring.current = index;
            best = block;
            best_offset = *offset;
            break;
        }
    }

    if (!best) {
        best = &ring.blocks.emplace_back(Block{
            .buffer =
                std::make_unique<VideoCore::StreamBuffer>(instance, scheduler, type, BLOCK_SIZE),
            .last_used_frame = frame,
        });
        AmmTrace::Add(AmmTrace::Get().stg_bytes[u32(type)], BLOCK_SIZE);
        LogStaging('B', frame, u32(type), size, BLOCK_SIZE, 0);
        ring.current = ring.blocks.size() - 1;
        best_offset = *best->buffer->Reserve(size, alignment, false);
    }

    auto& buffer = *best->buffer;
    best->last_used_frame = frame;

    StagingBufferRef ref{
        .buffer = &buffer,
        .offset = best_offset,
        .size = size,
        .type = type,
    };
    if (!buffer.mapped_data.empty()) {
        ref.mapped = buffer.mapped_data.data() + best_offset;
    }
    return ref;
}

StagingBufferRef StagingBufferPool::RequestLarge(u64 size, MemoryType type, bool deferred) {
    const u64 rc_start = AmmTrace::NowNs();
    auto& cache = large_caches[u32(type)];
    const u64 max_size = std::max(size + size / 4, RoundAllocationSize(size));

    LargeBuffer* best{};
    u64 unavailable = 0; ///< size-compatible entries still held or in flight (diagnostics)
    for (LargeBuffer& entry : cache) {
        const u64 entry_size = entry.buffer->SizeBytes();
        if (entry_size < size || entry_size > max_size) {
            continue;
        }
        if (entry.held || !scheduler.IsFree(entry.tick)) {
            ++unavailable;
            continue;
        }
        if (!best || entry_size < best->buffer->SizeBytes()) {
            best = &entry;
        }
    }

    if (!best) {
        best = &cache.emplace_back(LargeBuffer{
            .buffer = std::make_unique<VideoCore::Buffer>(instance, 0, RoundAllocationSize(size),
                                                          type, "StagingBufferPool:Dedicated"),
            .tick = 0,
            .last_used_frame = frame,
            .held = false,
        });
        AmmTrace::Add(AmmTrace::Get().stg_bytes[u32(type)], best->buffer->SizeBytes());
        LogStaging('C', frame, u32(type), size, best->buffer->SizeBytes(), unavailable);
    } else {
        LogStaging('R', frame, u32(type), size, best->buffer->SizeBytes(),
                   frame - best->last_used_frame);
    }

    best->tick = scheduler.CurrentTick();
    best->last_used_frame = frame;
    best->held = deferred;

    VideoCore::Buffer& buffer = *best->buffer;
    StagingBufferRef ref{
        .buffer = &buffer,
        .offset = 0,
        .size = size,
        .type = type,
    };
    if (!buffer.mapped_data.empty()) {
        ref.mapped = buffer.mapped_data.data();
    }
    AmmTrace::Add(AmmTrace::Get().rc_req_calls, 1);
    AmmTrace::Add(AmmTrace::Get().rc_req_examined, cache.size());
    AmmTrace::AddElapsed(AmmTrace::Get().rc_req_ns, rc_start);
    return ref;
}

void StagingBufferPool::FreeDeferred(const StagingBufferRef& ref) {
    auto& cache = large_caches[u32(ref.type)];
    const auto it = std::ranges::find_if(
        cache, [&](const LargeBuffer& entry) { return entry.buffer.get() == ref.buffer; });
    ASSERT_MSG(it != cache.end() && it->held, "FreeDeferred on an allocation that is not held");
    it->held = false;
    it->tick = scheduler.CurrentTick();
    it->last_used_frame = frame;
}

void StagingBufferPool::TickFrame() {
    const u64 gpu_frame = Ps4Stats::gpu_frames.load(std::memory_order_relaxed);
    if (!trim_cadence.Step(gpu_frame)) {
        return;
    }
    // Idle TTLs count real guest flips (PROP-01), including flips that happened between sparse
    // OnSubmit calls on idle Title/pause screens.
    VideoCore::AdvanceFrameClock(frame, last_gpu_frame, gpu_frame);
    const u64 rc_start = AmmTrace::NowNs();
    const auto rc_done = [rc_start] {
        AmmTrace::Add(AmmTrace::Get().rc_stg_calls, 1);
        AmmTrace::AddElapsed(AmmTrace::Get().rc_stg_ns, rc_start, &AmmTrace::Get().rc_stg_max_ns);
    };
    if (!adaptive) {
        const auto legacy = LegacyStagingPolicy(keep_blocks_override.value_or(512_MB / BLOCK_SIZE));
        for (size_t t = 0; t < NUM_TYPES; ++t) {
            TrimRing(rings[t], legacy);
            TrimLarge(large_caches[t], legacy);
        }
        PublishStats();
        if (std::FILE* log = StagingLog()) {
            std::fflush(log);
        }
        rc_done();
        return;
    }

    u64 dev_staging_bytes = 0;
    for (const Block& block : rings[u32(MemoryType::DeviceLocal)].blocks) {
        dev_staging_bytes += block.buffer->SizeBytes();
    }
    for (const LargeBuffer& entry : large_caches[u32(MemoryType::DeviceLocal)]) {
        dev_staging_bytes += entry.buffer->SizeBytes();
    }
    StagingBudgetInput budget_input{
        .total_memory_budget = instance.GetTotalMemoryBudget(),
        .dev_staging_bytes = dev_staging_bytes,
        .forced_budget = forced_budget_bytes,
        .can_report_memory_usage = instance.CanReportMemoryUsage(),
        .is_integrated = instance.IsIntegrated(),
    };
    if (budget_input.can_report_memory_usage) {
        const u64 budget_start = AmmTrace::NowNs();
        const auto status = instance.GetDeviceMemoryUsageAndBudget();
        AmmTrace::AddElapsed(AmmTrace::Get().rc_stg_budget_ns, budget_start);
        budget_input.dev_usage = status.usage;
        budget_input.dev_budget = status.budget;
    }
    const StagingPressureLevel pressure = pressure_tracker.Update(budget_input, frame);
    for (size_t t = 0; t < NUM_TYPES; ++t) {
        const auto policy = GetStagingTypePolicy(static_cast<StagingMemoryKind>(t), pressure,
                                                 keep_blocks_override);
        TrimRing(rings[t], policy);
        TrimLarge(large_caches[t], policy);
    }
    PublishStats();
    if (std::FILE* log = StagingLog()) {
        std::fflush(log);
    }
    rc_done();
}

void StagingBufferPool::TrimRing(Ring& ring, const StagingTypePolicy& policy) {
    auto& blocks = ring.blocks;
    const u64 scan_start = AmmTrace::NowNs();
    std::vector<StagingEntryState> state(blocks.size());
    for (size_t i = 0; i < blocks.size(); ++i) {
        state[i] = {.last_used_frame = blocks[i].last_used_frame,
                    .bytes = blocks[i].buffer->SizeBytes(),
                    .gpu_free = scheduler.IsFree(blocks[i].buffer->LastTick())};
    }
    const auto trim = SelectRingTrims(state, frame, policy);
    AmmTrace::AddElapsed(AmmTrace::Get().rc_stg_scan_ns, scan_start);
    AmmTrace::Add(AmmTrace::Get().rc_stg_examined, blocks.size());
    const u64 destroy_start = AmmTrace::NowNs();
    for (size_t i = blocks.size(); i-- > 0;) {
        if (!trim[i]) {
            continue;
        }
        if (AmmTrace::Enabled()) {
            AmmTrace::Sub(AmmTrace::Get().stg_bytes[&ring - rings.data()], state[i].bytes);
            AmmTrace::Add(AmmTrace::Get().stg_ring_trims, 1);
        }
        LogStaging('b', frame, &ring - rings.data(), 0, state[i].bytes,
                   StagingIdleFrames(frame, state[i].last_used_frame));
        blocks.erase(blocks.begin() + i);
        if (i < ring.current) {
            --ring.current;
        } else if (i == ring.current) {
            ring.current = 0;
        }
    }
    if (ring.current >= blocks.size()) {
        ring.current = 0;
    }
    AmmTrace::AddElapsed(AmmTrace::Get().rc_stg_destroy_ns, destroy_start);
}

void StagingBufferPool::TrimLarge(std::vector<LargeBuffer>& cache, const StagingTypePolicy& policy) {
    const auto type = &cache - large_caches.data();
    const u64 scan_start = AmmTrace::NowNs();
    std::vector<StagingEntryState> state(cache.size());
    for (size_t i = 0; i < cache.size(); ++i) {
        state[i] = {.last_used_frame = cache[i].last_used_frame,
                    .bytes = cache[i].buffer->SizeBytes(),
                    .held = cache[i].held,
                    .gpu_free = scheduler.IsFree(cache[i].tick)};
    }
    const auto trim = SelectLargeTrims(state, frame, policy);
    AmmTrace::AddElapsed(AmmTrace::Get().rc_stg_scan_ns, scan_start);
    AmmTrace::Add(AmmTrace::Get().rc_stg_examined, cache.size());
    const u64 destroy_start = AmmTrace::NowNs();
    for (size_t i = cache.size(); i-- > 0;) {
        if (!trim[i]) {
            continue;
        }
        if (AmmTrace::Enabled()) {
            AmmTrace::Sub(AmmTrace::Get().stg_bytes[type], state[i].bytes);
            AmmTrace::Add(AmmTrace::Get().stg_large_trims, 1);
        }
        LogStaging('T', frame, type, 0, state[i].bytes,
                   StagingIdleFrames(frame, state[i].last_used_frame));
        cache.erase(cache.begin() + i);
    }
    AmmTrace::AddElapsed(AmmTrace::Get().rc_stg_destroy_ns, destroy_start);
}

void StagingBufferPool::PublishStats() const {
    using namespace Core::Devtools::Widget;
    if (!GpuMemoryViewer::IsEnabled()) {
        return;
    }
    static constexpr std::array<const char*, NUM_TYPES> names = {"DeviceLocal", "HostUncached",
                                                                 "HostCached"};
    GpuMemoryGroup group{.name = "Staging"};
    for (size_t i = 0; i < NUM_TYPES; ++i) {
        u64 bytes = 0;
        for (const Block& block : rings[i].blocks) {
            bytes += block.buffer->SizeBytes();
        }
        for (const LargeBuffer& entry : large_caches[i]) {
            bytes += entry.buffer->SizeBytes();
        }
        if (bytes != 0) {
            group.rows.push_back({.name = names[i], .bytes = bytes});
        }
    }
    GpuMemoryViewer::Publish(std::move(group));
}

} // namespace Vulkan
