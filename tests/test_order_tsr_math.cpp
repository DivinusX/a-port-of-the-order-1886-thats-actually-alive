// The arithmetic of temporal super resolution (gpu/shim/order_tsr_math.h).
#include "order_tsr_math.h"

#include <cassert>
#include <cmath>

using namespace OrderTsrMath;

int main() {
    // AMD's phase counts: native 8, Quality 18, Performance 32, Ultra Performance 72.
    assert(PhaseCount(1920, 1920) == 8);
    assert(PhaseCount(2560, 3840) == 18);
    assert(PhaseCount(1920, 3840) == 32);
    assert(PhaseCount(1280, 3840) == 72);
    assert(PhaseCount(3840, 1920) == 8);
    for (const unsigned phases : {8u, 18u, 32u, 72u}) {
        float x = 0, y = 0;
        for (unsigned i = 0; i < phases; ++i) {
            const auto j = Jitter(i, phases);
            // |j| < 0.5: a shifted full-screen edge still covers the first and last pixel centres.
            assert(std::abs(j[0]) < 0.5f && std::abs(j[1]) < 0.5f);
            assert(j == Jitter(i + phases, phases));
            x += j[0];
            y += j[1];
        }
        assert(std::abs(x / phases) < 0.08f && std::abs(y / phases) < 0.08f); // no drift
    }
    assert(LodBias(1920, 3840) == -1.0f);
    assert(LodBias(1920, 1920) == 0.0f && LodBias(3840, 1920) == 0.0f);
    assert((Output(1920, 800, 3840) == std::array<uint32_t, 2>{3840, 1600}));
    assert((Output(1920, 1080, 3840) == std::array<uint32_t, 2>{3840, 2160}));
    // The launcher's widths (tests/test_order1886_super_resolution.py) for each output and mode.
    constexpr int outputs[] = {3840, 2560, 1920};
    constexpr int widths[3][4] = {{2560, 2256, 1920, 1280}, {1712, 1504, 1280, 1280}, {1280, 1280, 1280, 1280}};
    for (int o = 0; o < 3; ++o) {
        for (int mode = 1; mode <= 4; ++mode) {
            assert(OrderTsrMath::RenderWidth(outputs[o], mode) == widths[o][mode - 1]);
        }
    }
}
