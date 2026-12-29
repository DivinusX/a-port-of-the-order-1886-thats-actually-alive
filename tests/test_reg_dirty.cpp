// Targeted correctness tests for FR-CP-004B RegDirty word-bitmask scan.
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

// Mirrors AmdGpu::RegDirty word-bitmask logic (NumRegs=0xD000, BlockWords=32 -> 1664 blocks = 26 u64 words).
struct TestRegDirty {
    static constexpr uint32_t NumRegs = 0xD000;
    static constexpr uint32_t BlockWords = 32;
    static constexpr uint32_t NumBlocks = NumRegs / BlockWords;
    static constexpr uint32_t NumWords = (NumBlocks + 63) / 64;
    std::array<uint64_t, NumWords> words{};
    bool reset = false;

    void Mark(uint32_t word, uint32_t count) {
        if (count == 0 || word >= NumRegs) return;
        const uint32_t last = std::min(word + count, NumRegs) - 1;
        for (uint32_t block = word / BlockWords; block <= last / BlockWords; ++block) {
            words[block >> 6] |= uint64_t{1} << (block & 63);
        }
    }
    bool Test(uint32_t block) const noexcept {
        return (words[block >> 6] & (uint64_t{1} << (block & 63))) != 0;
    }
    template <typename Func>
    void ForEachBlock(Func&& func) const {
        for (uint32_t wi = 0; wi < NumWords; ++wi) {
            uint64_t w = words[wi];
            while (w) {
                const uint32_t bit = static_cast<uint32_t>(std::countr_zero(w));
                func((wi << 6) + bit);
                w &= w - 1;
            }
        }
    }
    void Clear() {
        words.fill(0);
        reset = false;
    }
};

void VerifyEquivalence(const TestRegDirty& d) {
    std::vector<uint32_t> fast, naive;
    d.ForEachBlock([&](uint32_t b) { fast.push_back(b); });
    for (uint32_t b = 0; b < TestRegDirty::NumBlocks; ++b) {
        if (d.Test(b)) naive.push_back(b);
    }
    assert(fast == naive);
}

} // namespace

int main() {
    static_assert(TestRegDirty::NumBlocks == 1664);
    static_assert(TestRegDirty::NumWords == 26);

    TestRegDirty d;
    VerifyEquivalence(d);

    // Single words, word-boundary crossings (blocks 63/64), and tail block (1663).
    d.Mark(0, 1);
    d.Mark(31, 2);                // crosses block 0 -> 1
    d.Mark(63 * 32, 64);          // crosses 64-bit word boundary (blocks 63, 64)
    d.Mark(0xCFFE, 100);          // clamps cleanly to NumRegs (block 1663)
    d.Mark(0xD000, 10);           // out of range: no-op
    d.Mark(100, 0);               // zero count: no-op
    VerifyEquivalence(d);

    std::vector<uint32_t> got;
    d.ForEachBlock([&](uint32_t b) { got.push_back(b); });
    assert((got == std::vector<uint32_t>{0, 1, 63, 64, 1663}));

    d.reset = true;
    d.Clear();
    assert(!d.reset);
    VerifyEquivalence(d);
    got.clear();
    d.ForEachBlock([&](uint32_t b) { got.push_back(b); });
    assert(got.empty());

    std::printf("reg-dirty-test: OK\n");
    return 0;
}
