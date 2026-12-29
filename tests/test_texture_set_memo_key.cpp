// Targeted correctness tests for FR-CP-004C TextureSetMemo hashing & invalidation invariants.
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

// Mirrors Vulkan::ImageDescHash (vk_draw_prep.h:52) and TextureSetMemo slot validation.
uint64_t ImageDescHash(const std::array<uint64_t, 4>& sharp_words, bool is_written, bool is_depth,
                       bool is_array) {
    const uint32_t flags = uint32_t(is_written) | (uint32_t(is_depth) << 1) | (uint32_t(is_array) << 2);
    uint64_t hash = flags * 0x9E3779B97F4A7C15ull;
    for (const uint64_t word : sharp_words) {
        hash = (hash ^ word) * 0xFF51AFD7ED558CCDull;
        hash ^= hash >> 32;
    }
    return hash;
}

struct MockSet {
    uint64_t key = 0;
    const void* stage = nullptr;
    uint64_t generation = ~0ull;
    uint64_t scene_generation = 0;
    uint32_t count = 0;
    std::array<uint64_t, 16> hashes{};

    bool Matches(uint64_t k, const void* st, uint32_t n, uint64_t gen, uint64_t sgen,
                 const uint64_t* h) const {
        return key == k && stage == st && count == n && generation == gen &&
               scene_generation == sgen && std::equal(hashes.begin(), hashes.begin() + n, h);
    }
};

} // namespace

int main() {
    const std::array<uint64_t, 4> sharp_a{0x1040000000ull, 0x0001020304050607ull,
                                          0x8000000011223344ull, 0x0000000055667788ull};
    auto sharp_b = sharp_a;
    sharp_b[0] ^= 0x1000ull; // different base address

    // 1. Flag sensitivity: same T# bytes with different resource flags must hash differently.
    const uint64_t h_tex = ImageDescHash(sharp_a, false, false, false);
    const uint64_t h_depth = ImageDescHash(sharp_a, false, true, false);
    const uint64_t h_array = ImageDescHash(sharp_a, false, false, true);
    const uint64_t h_written = ImageDescHash(sharp_a, true, false, false);
    assert(h_tex != h_depth && h_tex != h_array && h_tex != h_written && h_depth != h_array);

    // 2. Sharp mutation sensitivity.
    const uint64_t h_b = ImageDescHash(sharp_b, false, false, false);
    assert(h_tex != h_b);

    // 3. Slot validation: generation, scene_generation, stage pointer, and hash equality.
    const int stage1 = 1, stage2 = 2;
    MockSet slot{};
    const std::array<uint64_t, 2> hs1{h_tex, h_b};
    slot.key = 12345 | 1;
    slot.stage = &stage1;
    slot.generation = 42;
    slot.scene_generation = 7;
    slot.count = 2;
    std::copy_n(hs1.begin(), 2, slot.hashes.begin());

    assert(slot.Matches(12345 | 1, &stage1, 2, 42, 7, hs1.data()));
    assert(!slot.Matches(12345 | 1, &stage2, 2, 42, 7, hs1.data())); // different stage
    assert(!slot.Matches(12345 | 1, &stage1, 2, 43, 7, hs1.data())); // registry gen bumped
    assert(!slot.Matches(12345 | 1, &stage1, 2, 42, 8, hs1.data())); // scene gen bumped
    const std::array<uint64_t, 2> hs2{h_tex, h_depth};
    assert(!slot.Matches(12345 | 1, &stage1, 2, 42, 7, hs2.data())); // descriptor changed

    std::printf("texture-set-memo-key-test: OK\n");
    return 0;
}
