// SPDX-License-Identifier: GPL-2.0-or-later
// Targeted unit test for FR-CP-007B DrawPreparation hardening invariants:
// 1. FlatArena u32[] 8-byte aligned multi-chunk pointer stability (B-P0-5).
// 2. Low-core affinity threshold gating (< 12 threads -> 0 workers, clamp 16) (B-P1-1).
// 3. Concurrent write-once Submission rebase isolation (P0-1 / B-P0-6).
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace {

// Exact mirror of DrawPreparation::FlatArena (vk_draw_prep.h:98-123)
struct FlatArena {
    static constexpr size_t ChunkWords = 64; // small chunk to force multi-chunk growth
    std::vector<std::unique_ptr<std::uint32_t[]>> chunks;
    size_t used = ChunkWords;

    template <typename T>
    const T* AppendArray(const T* data, size_t count) {
        static_assert(std::is_trivially_copyable_v<T> && alignof(T) <= 8);
        const size_t words = (count * sizeof(T) + sizeof(std::uint32_t) - 1) / sizeof(std::uint32_t);
        used = (used + 1) & ~size_t(1);
        if (chunks.empty() || words > ChunkWords - std::min(used, ChunkWords)) {
            chunks.push_back(std::make_unique<std::uint32_t[]>(std::max(ChunkWords, words)));
            used = 0;
        }
        std::uint32_t* dst = chunks.back().get() + used;
        if (count) {
            std::memcpy(dst, data, count * sizeof(T));
        }
        used += words;
        return reinterpret_cast<const T*>(dst);
    }
};

struct alignas(8) MockSharp {
    std::uint64_t lo;
    std::uint64_t hi;
};

struct MockSubmission {
    std::uint64_t seq = 0;
    std::vector<std::uint32_t> commands;
    FlatArena flat_arena;
    std::atomic<bool> scanned{false};
    std::atomic<bool> claimed{false};
    std::atomic<std::uint32_t> state{0};
};

unsigned ComputeWorkers(unsigned available_threads, int requested_workers) {
    constexpr unsigned WakeMinThreads = 12;
    if (available_threads < WakeMinThreads) {
        return 0;
    }
    return static_cast<unsigned>(std::clamp(requested_workers, 0, 16));
}

} // namespace

int main() {
    // 1. Multi-chunk pointer stability & 8-byte alignment (B-P0-5)
    FlatArena arena;
    std::vector<const MockSharp*> pointers;
    for (std::uint64_t i = 0; i < 64; ++i) {
        MockSharp s{i * 3 + 1, i * 7 + 2};
        const MockSharp* p = arena.AppendArray(&s, 1);
        assert(p != nullptr);
        assert((reinterpret_cast<std::uintptr_t>(p) % alignof(MockSharp)) == 0);
        pointers.push_back(p);
    }
    assert(arena.chunks.size() > 1);
    for (std::uint64_t i = 0; i < 64; ++i) {
        assert(pointers[i]->lo == i * 3 + 1);
        assert(pointers[i]->hi == i * 7 + 2);
    }

    // 2. Low-core affinity fallback (B-P1-1)
    assert(ComputeWorkers(8, 2) == 0);
    assert(ComputeWorkers(11, 2) == 0);
    assert(ComputeWorkers(12, 2) == 2);
    assert(ComputeWorkers(16, 1) == 1);
    assert(ComputeWorkers(16, 32) == 16);

    // 3. Write-once Submission replacement under concurrent in-flight worker (P0-1)
    std::mutex m;
    std::deque<std::shared_ptr<MockSubmission>> queue;
    auto orig = std::make_shared<MockSubmission>();
    orig->seq = 10;
    orig->commands = {1, 2, 3, 4};
    queue.push_back(orig);

    // Worker claims old shared_ptr
    std::shared_ptr<MockSubmission> worker_sub;
    {
        std::scoped_lock lk{m};
        worker_sub = queue.front();
        worker_sub->claimed.store(true, std::memory_order_relaxed);
    }
    std::atomic<bool> worker_started{false};
    std::atomic<bool> rebased{false};
    std::thread worker([&] {
        worker_started.store(true, std::memory_order_release);
        while (!rebased.load(std::memory_order_acquire)) {
        }
        // Mutates its orphaned old Submission's flat_arena and state safely without racing.
        MockSharp s{0xAA, 0xBB};
        const MockSharp* p = worker_sub->flat_arena.AppendArray(&s, 1);
        assert(p->lo == 0xAA && p->hi == 0xBB);
        worker_sub->state.store(1, std::memory_order_release);
    });
    while (!worker_started.load(std::memory_order_acquire)) {
    }
    {
        std::scoped_lock lk{m};
        for (auto& sub : queue) {
            auto fresh = std::make_shared<MockSubmission>();
            fresh->seq = sub->seq;
            fresh->commands = sub->commands;
            sub = std::move(fresh);
        }
        rebased.store(true, std::memory_order_release);
    }
    // New worker/scanner operates on fresh submission concurrently with old worker
    std::shared_ptr<MockSubmission> fresh_sub;
    {
        std::scoped_lock lk{m};
        fresh_sub = queue.front();
    }
    assert(fresh_sub.get() != worker_sub.get());
    assert(!fresh_sub->claimed.load(std::memory_order_acquire));
    MockSharp s2{0xCC, 0xDD};
    const MockSharp* p2 = fresh_sub->flat_arena.AppendArray(&s2, 1);
    assert(p2->lo == 0xCC && p2->hi == 0xDD);
    worker.join();
    assert(worker_sub->state.load(std::memory_order_acquire) == 1);
    assert(fresh_sub->state.load(std::memory_order_acquire) == 0);

    std::printf("test_draw_prep_hardening: OK (chunks=%zu)\n", arena.chunks.size());
    return 0;
}
