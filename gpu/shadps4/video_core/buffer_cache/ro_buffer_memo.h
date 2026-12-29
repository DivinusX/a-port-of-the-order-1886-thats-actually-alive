// SPDX-FileCopyrightText: Copyright 2026 PROJECT FORGE II
// SPDX-License-Identifier: GPL-2.0-or-later
// FR-CP-007A: Validated per-region-epoch read-only arena buffer binding memo (OFF by default).

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>

namespace VideoCore {

/// Per-4MiB-region atomic CPU write/mapping epoch table.
/// Writers MUST call BumpRange() with release ordering AFTER setting CPU dirty bits
/// and updating page protections so any reader observing the old epoch cannot miss a fault.
struct RoBufCpuEpochs {
    static constexpr uint32_t RegionShift = 22; // 4 MiB per bucket
    static constexpr uint32_t NumBuckets = 1024;
    static constexpr uint32_t BucketMask = NumBuckets - 1;

    std::array<std::atomic<uint64_t>, NumBuckets> buckets{};

    static constexpr uint32_t BucketIndex(uint64_t addr) noexcept {
        return static_cast<uint32_t>((addr >> RegionShift) & BucketMask);
    }

    static constexpr bool FitsSingleRegion(uint64_t addr, uint64_t size) noexcept {
        if (size == 0 || addr > std::numeric_limits<uint64_t>::max() - size) {
            return false;
        }
        return (addr >> RegionShift) == ((addr + size - 1) >> RegionShift);
    }

    uint64_t Load(uint64_t addr) const noexcept {
        return buckets[BucketIndex(addr)].load(std::memory_order_acquire);
    }

    void BumpRange(uint64_t addr, uint64_t size) noexcept {
        if (size == 0) {
            return;
        }
        const uint64_t last_addr =
            addr <= std::numeric_limits<uint64_t>::max() - size ? (addr + size - 1)
                                                                : std::numeric_limits<uint64_t>::max();
        const uint64_t first_reg = addr >> RegionShift;
        const uint64_t last_reg = last_addr >> RegionShift;
        const uint64_t count = last_reg - first_reg + 1;
        if (count >= NumBuckets) {
            for (auto& b : buckets) {
                b.fetch_add(1, std::memory_order_release);
            }
            return;
        }
        for (uint64_t r = first_reg; r <= last_reg; ++r) {
            buckets[static_cast<uint32_t>(r & BucketMask)].fetch_add(1, std::memory_order_release);
        }
    }
};

/// Direct-mapped read-only arena binding memo owned by the buffer-cache executing thread
/// (serialized between Stage A and Stage B by DrawPipe::Drain/Commit).
template <typename BufferPtr>
class RoBufferMemo {
public:
    static constexpr uint32_t TableSize = 2048;
    static constexpr uint32_t TableMask = TableSize - 1;

    struct Entry {
        uint64_t addr = 0;
        uint32_t size = 0;
        BufferPtr arena = nullptr;
        uint64_t offset = 0;
        uint64_t cpu_epoch = 0;
        uint64_t arena_epoch = 0;
        uint64_t readback_epoch = 0;
    };

    static size_t Slot(uint64_t addr, uint32_t size) noexcept {
        uint64_t h = addr ^ (static_cast<uint64_t>(size) * 0x9E3779B97F4A7C15ull);
        h ^= h >> 23;
        h *= 0xFF51AFD7ED558CCDull;
        return static_cast<size_t>((h >> 21) & TableMask);
    }

    std::optional<std::pair<BufferPtr, uint64_t>> Lookup(uint64_t addr, uint32_t size,
                                                         const RoBufCpuEpochs& cpu_epochs,
                                                         uint64_t arena_epoch,
                                                         uint64_t readback_epoch) noexcept {
        if (!RoBufCpuEpochs::FitsSingleRegion(addr, size)) {
            ++misses;
            return std::nullopt;
        }
        const Entry& e = entries[Slot(addr, size)];
        if (e.arena != nullptr && e.addr == addr && e.size == size &&
            e.arena_epoch == arena_epoch && e.readback_epoch == readback_epoch &&
            e.cpu_epoch == cpu_epochs.Load(addr)) {
            ++hits;
            return std::make_pair(e.arena, e.offset);
        }
        ++misses;
        return std::nullopt;
    }

    bool Store(uint64_t addr, uint32_t size, BufferPtr arena, uint64_t offset,
               const RoBufCpuEpochs& cpu_epochs, uint64_t cpu_epoch_before,
               uint64_t arena_epoch_before, uint64_t arena_epoch_after,
               uint64_t readback_epoch_before, uint64_t readback_epoch_after) noexcept {
        if (!arena || !RoBufCpuEpochs::FitsSingleRegion(addr, size)) {
            return false;
        }
        if (arena_epoch_before != arena_epoch_after ||
            readback_epoch_before != readback_epoch_after ||
            cpu_epochs.Load(addr) != cpu_epoch_before) {
            return false;
        }
        entries[Slot(addr, size)] = Entry{
            .addr = addr,
            .size = size,
            .arena = arena,
            .offset = offset,
            .cpu_epoch = cpu_epoch_before,
            .arena_epoch = arena_epoch_before,
            .readback_epoch = readback_epoch_before,
        };
        return true;
    }

    void Clear() noexcept {
        entries.fill({});
    }

    uint64_t Hits() const noexcept {
        return hits;
    }
    uint64_t Misses() const noexcept {
        return misses;
    }

private:
    std::array<Entry, TableSize> entries{};
    uint64_t hits = 0;
    uint64_t misses = 0;
};

} // namespace VideoCore
