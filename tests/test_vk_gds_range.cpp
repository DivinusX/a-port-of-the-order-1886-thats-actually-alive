// GAP-17: command-processor GDS ranges are limited to the emulated GDS before they reach
// vkCmdFillBuffer / vkCmdCopyBuffer. Drives the same header vk_rasterizer.cpp uses
// (video_core/buffer_cache/gds_range.h) with the requests the game issued at 2880, 3200 and
// 3840 render width, and shows that the unlimited range of d63a68b fails the same checks.
#undef NDEBUG
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <limits>
#include "video_core/buffer_cache/gds_range.h"

using namespace VideoCore;

namespace {

constexpr std::uint64_t kGds = 64 * 1024; // GDS_BUFFER_SIZE in buffer_cache.cpp

/// The fill size the game asks for: one dword per 16x16 tile of the render target.
constexpr std::uint64_t TileClearBytes(std::uint64_t w, std::uint64_t h) {
    return ((w + 15) / 16) * ((h + 15) / 16) * 4;
}

int checks = 0;
void Check(bool ok, const char* what) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
    }
    assert(ok);
}

/// The fill range the rasterizer gives Vulkan: a request is either issued clipped and valid,
/// or not issued at all.
bool FillIssuedValid(std::uint64_t offset, std::uint64_t size) {
    const GdsSpan span = ClipGdsSpan(offset, size, kGds);
    if (span.size == 0) {
        return true; // nothing is recorded
    }
    return GdsSpanValid(span.offset, span.size, kGds, true);
}

void TestTileFormula() {
    // The historical requests (PKG2A_3840_DEVICE_LOSS_AUDIT.md): 96,000 is the exact
    // VUID-vkCmdFillBuffer-size-00027 value logged at 3840.
    Check(TileClearBytes(1920, 800) == 24000, "native 1920x800 tile clear");
    Check(TileClearBytes(2880, 1200) == 54000, "2880x1200 tile clear");
    Check(TileClearBytes(3200, 1334) == 67200, "3200x1334 tile clear");
    Check(TileClearBytes(3840, 1600) == 96000, "3840x1600 tile clear");
}

void TestFill() {
    // In bounds: unchanged.
    const std::uint64_t in_bounds[] = {4, 24000, 54000, kGds};
    for (const std::uint64_t size : in_bounds) {
        const GdsSpan s = ClipGdsSpan(0, size, kGds);
        Check(s.offset == 0 && s.size == size && !s.clipped, "in-bounds fill is unchanged");
        Check(FillIssuedValid(0, size), "in-bounds fill is valid");
    }
    // Ends exactly at the boundary.
    {
        const GdsSpan s = ClipGdsSpan(kGds - 16, 16, kGds);
        Check(s.size == 16 && !s.clipped, "fill ending at the boundary is not clipped");
    }
    // The failing requests: kept part is the whole GDS, reported as clipped.
    const std::uint64_t oversized[] = {67200, 96000};
    for (const std::uint64_t size : oversized) {
        const GdsSpan s = ClipGdsSpan(0, size, kGds);
        Check(s.size == kGds && s.clipped && s.requested == size, "oversized fill keeps 64 KiB");
        Check(FillIssuedValid(0, size), "oversized fill is issued valid");
    }
    // Non-zero offset crossing the end.
    {
        const GdsSpan s = ClipGdsSpan(60000, 96000, kGds);
        Check(s.offset == 60000 && s.size == kGds - 60000 && s.clipped, "crossing fill");
        Check(GdsSpanValid(s.offset, s.size, kGds, true), "crossing fill stays 4-aligned");
    }
    // Offsets at and beyond the end: nothing issued, still reported.
    const std::uint64_t outside[] = {kGds, kGds + 4, 0xFFFFFFFC};
    for (const std::uint64_t offset : outside) {
        const GdsSpan s = ClipGdsSpan(offset, 64, kGds);
        Check(s.size == 0 && s.clipped, "fill outside the GDS issues nothing");
        Check(FillIssuedValid(offset, 64), "fill outside the GDS is not issued");
    }
    // Zero length: nothing issued, not reported.
    {
        const GdsSpan s = ClipGdsSpan(128, 0, kGds);
        Check(s.size == 0 && !s.clipped, "zero-length fill is a no-op");
        const GdsSpan t = ClipGdsSpan(kGds, 0, kGds);
        Check(t.size == 0 && !t.clipped, "zero-length fill at the end is a no-op");
    }
    // 32-bit overflow boundary: offset + size would wrap a u32.
    {
        const std::uint64_t off = 0xFFFFFFF0ull, size = 0x20ull;
        const GdsSpan s = ClipGdsSpan(off, size, kGds);
        Check(s.size == 0 && s.clipped, "u32-wrapping range is outside, not wrapped inside");
        const GdsSpan m = ClipGdsSpan(8, std::numeric_limits<std::uint64_t>::max(), kGds);
        Check(m.size == kGds - 8 && m.clipped, "maximum size keeps the room only");
    }
}

void TestCopy() {
    // memory -> GDS (dst_gds) and GDS -> memory (src_gds), each side against its own offset.
    Check(ClipGdsCopy(0, 0x1000, 256, true, false, kGds) == 256, "in-bounds copy to GDS");
    Check(ClipGdsCopy(kGds - 64, 0x1000, 256, true, false, kGds) == 64, "copy to GDS clipped");
    Check(ClipGdsCopy(0x1000, kGds - 8, 256, false, true, kGds) == 8, "copy from GDS clipped");
    Check(ClipGdsCopy(0x1000, kGds, 16, false, true, kGds) == 0, "copy from GDS end is empty");
    // The non-GDS side is not limited: a high guest address is fine.
    Check(ClipGdsCopy(0x10'0000'0000ull, 0, 96000, false, true, kGds) == kGds,
          "guest side is not clipped");
    // Both sides GDS: the smaller remaining room wins.
    Check(ClipGdsCopy(kGds - 100, kGds - 40, 400, true, true, kGds) == 40, "GDS to GDS");
    // EOP GdsMemStore: 16-bit index plus num_dw dwords, as liverpool.cpp passes it.
    Check(ClipGdsCopy(0x2000, 0xFFF0, 0xFFFF * 4, false, true, kGds) == 16, "EOP store clipped");
    Check(ClipGdsCopy(0x2000, 0, 0, false, true, kGds) == 0, "zero-length copy");
}

void TestDword() {
    Check(GdsDwordReadable(0, kGds), "first dword");
    Check(GdsDwordReadable(kGds - 4, kGds), "last dword");
    Check(!GdsDwordReadable(kGds - 3, kGds), "dword crossing the end");
    Check(!GdsDwordReadable(0xFFFF, kGds), "16-bit index at the end");
    Check(!GdsDwordReadable(kGds, kGds), "dword at the end");
}

/// Negative control: the range d63a68b handed to Vulkan was the guest request unchanged.
/// The same validity check must reject it for the failing resolutions and accept it below.
void TestNegativeControl() {
    const auto legacy_valid = [](std::uint64_t offset, std::uint64_t size) {
        return GdsSpanValid(offset, size, kGds, true); // no clipping
    };
    Check(legacy_valid(0, TileClearBytes(2880, 1200)), "legacy 2880 range was valid");
    Check(!legacy_valid(0, TileClearBytes(3200, 1334)), "legacy 3200 range is detected");
    Check(!legacy_valid(0, TileClearBytes(3840, 1600)), "legacy 3840 range is detected");
    Check(!legacy_valid(60000, 96000), "legacy crossing range is detected");
}

static_assert(ClipGdsSpan(0, 96000, kGds).size == kGds, "usable in constant expressions");

} // namespace

int main() {
    TestTileFormula();
    TestFill();
    TestCopy();
    TestDword();
    TestNegativeControl();
    std::printf("vk-gds-range: OK (%d checks)\n", checks);
    return 0;
}
