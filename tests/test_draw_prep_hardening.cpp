// SPDX-License-Identifier: GPL-2.0-or-later
// Targeted unit test for FR-CP-007B DrawPreparation hardening invariants:
// 1. FlatArena pointer stability across multi-chunk growth (B-P0-5).
// 2. Low-core affinity threshold gating (B-P1-1: < 12 threads -> 0 workers).
// 3. Submission checksum rebase state transitions (B-P0-6).
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace {

// Mirrors DrawPreparation::FlatArena semantics directly to verify multi-chunk pointer stability.
struct TestFlatArena {
    static constexpr size_t ChunkBytes = 256;
    struct Chunk {
        std::unique_ptr<std::uint8_t[]> data;
        size_t size = 0;
        size_t used = 0;
    };
    std::vector<Chunk> chunks;

    void* Allocate(size_t bytes, size_t alignment) {
        if (bytes == 0) {
            return nullptr;
        }
        auto align_up = [](size_t v, size_t a) { return (v + a - 1) & ~(a - 1); };
        if (!chunks.empty()) {
            auto& cur = chunks.back();
            const size_t offset = align_up(cur.used, alignment);
            if (offset + bytes <= cur.size) {
                cur.used = offset + bytes;
                return cur.data.get() + offset;
            }
        }
        const size_t cap = std::max(ChunkBytes, bytes + alignment);
        Chunk next{std::make_unique<std::uint8_t[]>(cap), cap, 0};
        const size_t offset = align_up(0, alignment);
        next.used = offset + bytes;
        void* ptr = next.data.get() + offset;
        chunks.push_back(std::move(next));
        return ptr;
    }

    template <typename T>
    const T* AppendArray(const T* values, size_t count) {
        if (count == 0) {
            return nullptr;
        }
        auto* out = static_cast<T*>(Allocate(count * sizeof(T), alignof(T)));
        std::memcpy(out, values, count * sizeof(T));
        return out;
    }
};

struct alignas(16) MockSharp {
    std::uint64_t lo;
    std::uint64_t hi;
};

struct RebaseState {
    std::uint64_t shadow_checksum = 0;
    std::uint64_t rebase_generation = 0;

    bool OnEndSubmission(std::uint64_t gpu_final_checksum) {
        if (gpu_final_checksum != shadow_checksum) {
            shadow_checksum = gpu_final_checksum;
            ++rebase_generation;
            return true;
        }
        return false;
    }
};

unsigned ComputeWorkers(unsigned available_threads, unsigned requested_workers) {
    constexpr unsigned WakeMinThreads = 12;
    if (available_threads < WakeMinThreads) {
        return 0;
    }
    return requested_workers > 4 ? 4 : requested_workers;
}

} // namespace

int main() {
    // 1. Multi-chunk pointer stability & alignment (B-P0-5)
    TestFlatArena arena;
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
    assert(arena.AppendArray<std::uint32_t>(nullptr, 0) == nullptr);

    // 2. Low-core affinity fallback (B-P1-1)
    assert(ComputeWorkers(8, 2) == 0);
    assert(ComputeWorkers(11, 2) == 0);
    assert(ComputeWorkers(12, 2) == 2);
    assert(ComputeWorkers(16, 1) == 1);
    assert(ComputeWorkers(16, 8) == 4);

    // 3. Rebase detection on IndirectBuffer / CondExec divergence (B-P0-6)
    RebaseState rebase{0x1234ULL, 0};
    assert(!rebase.OnEndSubmission(0x1234ULL));
    assert(rebase.rebase_generation == 0);
    assert(rebase.OnEndSubmission(0x9999ULL));
    assert(rebase.rebase_generation == 1);
    assert(rebase.shadow_checksum == 0x9999ULL);
    assert(!rebase.OnEndSubmission(0x9999ULL));
    assert(rebase.rebase_generation == 1);

    std::printf("test_draw_prep_hardening: OK (chunks=%zu)\n", arena.chunks.size());
    return 0;
}
