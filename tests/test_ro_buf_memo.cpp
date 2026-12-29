// SPDX-License-Identifier: GPL-2.0-or-later
// FR-CP-007A: Unit tests for RoBufCpuEpochs and RoBufferMemo.

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <limits>
#include "video_core/buffer_cache/ro_buffer_memo.h"

namespace {
struct DummyBuffer {
    int id;
};
} // namespace

int main() {
    using VideoCore::RoBufCpuEpochs;
    using VideoCore::RoBufferMemo;

    RoBufCpuEpochs epochs;
    RoBufferMemo<const DummyBuffer*> memo;
    DummyBuffer arena1{1}, arena2{2};

    // 1. Zero-size and overflow rejection
    assert(!RoBufCpuEpochs::FitsSingleRegion(0x1000, 0));
    assert(!RoBufCpuEpochs::FitsSingleRegion(std::numeric_limits<uint64_t>::max() - 8, 16));
    assert(!memo.Store(0x1000, 0, &arena1, 0, epochs, 0, 0, 0, 0, 0));
    assert(!memo.Lookup(0x1000, 0, epochs, 0, 0).has_value());

    // 2. Cross-4MiB-boundary rejection
    const uint64_t boundary = (uint64_t{1} << RoBufCpuEpochs::RegionShift);
    assert(!RoBufCpuEpochs::FitsSingleRegion(boundary - 16, 32));
    assert(!memo.Store(boundary - 16, 32, &arena1, 0, epochs, 0, 0, 0, 0, 0));

    // 3. Basic store & hit
    const uint64_t addr_a = 0x1040001000ull;
    const uint64_t addr_b = 0x1040802000ull; // different 4 MiB bucket (+8 MiB)
    assert(RoBufCpuEpochs::BucketIndex(addr_a) != RoBufCpuEpochs::BucketIndex(addr_b));
    const uint64_t cpu_a = epochs.Load(addr_a);
    const uint64_t cpu_b = epochs.Load(addr_b);
    assert(memo.Store(addr_a, 4096, &arena1, 0x1000, epochs, cpu_a, 1, 1, 2, 2));
    assert(memo.Store(addr_b, 4096, &arena1, 0x2000, epochs, cpu_b, 1, 1, 2, 2));
    auto hit_a = memo.Lookup(addr_a, 4096, epochs, 1, 2);
    assert(hit_a.has_value() && hit_a->first == &arena1 && hit_a->second == 0x1000);

    // 4. Per-region isolation: bumping addr_a's region invalidates addr_a but NOT addr_b
    epochs.BumpRange(addr_a, 4096);
    assert(!memo.Lookup(addr_a, 4096, epochs, 1, 2).has_value());
    auto hit_b = memo.Lookup(addr_b, 4096, epochs, 1, 2);
    assert(hit_b.has_value() && hit_b->first == &arena1 && hit_b->second == 0x2000);

    // 5. Arena migration epoch invalidates all entries
    assert(!memo.Lookup(addr_b, 4096, epochs, 2, 2).has_value());

    // 6. Readback epoch invalidates all entries
    assert(!memo.Lookup(addr_b, 4096, epochs, 1, 3).has_value());

    // 7. Concurrent epoch change during miss refuses store
    const uint64_t stale_cpu = epochs.Load(addr_a);
    epochs.BumpRange(addr_a, 64);
    assert(!memo.Store(addr_a, 4096, &arena2, 0x3000, epochs, stale_cpu, 1, 1, 2, 2));
    assert(!memo.Store(addr_a, 4096, &arena2, 0x3000, epochs, epochs.Load(addr_a), 1, 2, 2, 2));
    assert(!memo.Store(addr_a, 4096, &arena2, 0x3000, epochs, epochs.Load(addr_a), 1, 1, 2, 3));

    // 8. Multi-region bump covers spanning ranges (e.g. MapMemory / ExtendWriteFault)
    const uint64_t fresh_a = epochs.Load(addr_a);
    assert(memo.Store(addr_a, 4096, &arena2, 0x3000, epochs, fresh_a, 2, 2, 3, 3));
    epochs.BumpRange(addr_a - 0x200000, 0xC00000); // spans both addr_a and addr_b regions
    assert(!memo.Lookup(addr_a, 4096, epochs, 2, 3).has_value());
    assert(!memo.Lookup(addr_b, 4096, epochs, 1, 2).has_value());

    // 9. Huge range bump (>= NumBuckets regions) bumps every bucket safely without looping forever
    const uint64_t cur_b = epochs.Load(addr_b);
    epochs.BumpRange(0, uint64_t{RoBufCpuEpochs::NumBuckets + 10} << RoBufCpuEpochs::RegionShift);
    assert(epochs.Load(addr_b) == cur_b + 1);

    std::printf("test_ro_buf_memo: OK (hits=%llu misses=%llu)\n",
                static_cast<unsigned long long>(memo.Hits()),
                static_cast<unsigned long long>(memo.Misses()));
    return 0;
}
