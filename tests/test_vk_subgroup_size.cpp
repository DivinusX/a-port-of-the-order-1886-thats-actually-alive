// SPDX-License-Identifier: GPL-2.0-or-later
// G3-F02 (Pkg-1C): a stage requires the guest subgroup size only where the device allows it.
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "video_core/renderer_vulkan/vk_subgroup_size.h"

namespace {
using Vulkan::SubgroupSize::CanRequire;

// VkShaderStageFlagBits
constexpr std::uint32_t Vertex = 0x1, TessControl = 0x2, TessEval = 0x4, Geometry = 0x8,
                        Fragment = 0x10, Compute = 0x20, Task = 0x40, Mesh = 0x80;
constexpr std::uint32_t AllGraphics = Vertex | TessControl | TessEval | Geometry | Fragment;

int failures = 0;
void Check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "vk subgroup size: FAILED %s\n", what);
        ++failures;
    }
}

struct Device {
    bool control;
    std::uint32_t min, max, stages;
    bool Can(std::uint32_t stage, std::uint32_t size = 64) const {
        return CanRequire(control, min, max, stages, stage, size);
    }
};
} // namespace

int main() {
    // RADV on RDNA (measured: Mesa 26.3.1, RX 9070 XT): 32..64, FRAGMENT|COMPUTE|TASK|MESH.
    const Device radv{true, 32, 64, Fragment | Compute | Task | Mesh};
    Check(!radv.Can(Vertex), "RADV vertex must not require 64 (02755)");
    Check(!radv.Can(TessControl) && !radv.Can(TessEval) && !radv.Can(Geometry),
          "RADV tessellation/geometry must not require 64");
    Check(radv.Can(Fragment), "RADV fragment keeps 64");
    Check(radv.Can(Compute), "RADV compute keeps 64");

    // A device that lists every graphics stage keeps the request everywhere.
    const Device all{true, 32, 64, AllGraphics | Compute};
    Check(all.Can(Vertex) && all.Can(Geometry) && all.Can(Fragment), "listed stages keep 64");

    // Without subgroupSizeControl nothing is requested.
    const Device none{false, 32, 64, AllGraphics | Compute};
    Check(!none.Can(Fragment) && !none.Can(Compute) && !none.Can(Vertex), "no control, no request");

    // 64 outside the supported range (32-lane and 8..32-lane devices) is never requested.
    const Device lanes32{true, 32, 32, Compute};
    Check(!lanes32.Can(Compute) && !lanes32.Can(Fragment), "max 32: no 64 request");
    const Device lanes8_32{true, 8, 32, Compute | Fragment};
    Check(!lanes8_32.Can(Fragment), "max 32 with fragment listed: no 64 request");
    const Device lanes128{true, 128, 128, AllGraphics | Compute};
    Check(!lanes128.Can(Fragment), "min above 64: no 64 request");

    // Sizes must be powers of two inside the range; a stage must be a single listed bit.
    Check(!radv.Can(Fragment, 48), "48 is not a power of two");
    Check(radv.Can(Fragment, 32), "32 is within RADV's range");
    Check(!radv.Can(0), "no stage");
    Check(!radv.Can(Vertex | Fragment), "a mask with an unlisted stage");

    static_assert(Vulkan::SubgroupSize::Guest == 64);
    if (failures == 0) {
        std::puts("vk subgroup size: ok");
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
