// Targeted correctness tests for FR-CP-004A ShaderBinaryCache:
// address reuse, in-place shader mutation, header corruption, bounds, and invalidation.
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

#include "video_core/amdgpu/shader_binary_cache.h"

namespace {

struct FakeBinaryInfo {
    static constexpr std::array<uint8_t, 7> signature_ref = {0x4f, 0x72, 0x62, 0x53,
                                                             0x68, 0x64, 0x72};
    std::array<uint8_t, 7> signature{};
    uint8_t version = 1;
    uint32_t length = 0;
    uint64_t shader_hash = 0;
    uint32_t crc32 = 0;

    bool Valid() const { return signature == signature_ref; }
};

const FakeBinaryInfo& LinearSearch(const uint32_t* code) {
    for (uint32_t i = 0; i < AmdGpu::ShaderBinaryCache::SearchLimit; ++i) {
        const auto* info = reinterpret_cast<const FakeBinaryInfo*>(code + i);
        if (info->Valid()) return *info;
    }
    std::fprintf(stderr, "LinearSearch failed\n");
    std::abort();
}

void PlaceShader(std::vector<uint32_t>& buf, uint32_t offset_words, uint32_t body_word,
                 uint64_t hash, uint32_t crc) {
    std::fill(buf.begin(), buf.end(), body_word);
    FakeBinaryInfo info{};
    info.signature = FakeBinaryInfo::signature_ref;
    info.length = offset_words * sizeof(uint32_t);
    info.shader_hash = hash;
    info.crc32 = crc;
    std::memcpy(buf.data() + offset_words, &info, sizeof(info));
}

} // namespace

int main() {
    AmdGpu::ShaderBinaryCache cache;
    std::vector<uint32_t> buf(512, 0);

    // 1. Cold miss then warm hit.
    PlaceShader(buf, 64, 0x11111111u, 0xAAAA0001ull, 0x1234u);
    const auto& r1 = cache.Lookup<FakeBinaryInfo>(buf.data(), LinearSearch);
    assert(r1.shader_hash == 0xAAAA0001ull && cache.misses == 1 && cache.hits == 0);

    const auto& r2 = cache.Lookup<FakeBinaryInfo>(buf.data(), LinearSearch);
    assert(r2.shader_hash == 0xAAAA0001ull && cache.misses == 1 && cache.hits == 1);

    // 2. Address reuse: overwrite same buffer with a different shader at a new offset.
    PlaceShader(buf, 128, 0x22222222u, 0xBBBB0002ull, 0x5678u);
    const auto& r3 = cache.Lookup<FakeBinaryInfo>(buf.data(), LinearSearch);
    assert(r3.shader_hash == 0xBBBB0002ull && r3.length == 128 * 4 && cache.misses == 2);

    // 3. In-place shader mutation (same BinaryInfo offset/hash, mutated first code word).
    buf[0] ^= 0xFFu;
    const auto& r4 = cache.Lookup<FakeBinaryInfo>(buf.data(), LinearSearch);
    assert(r4.shader_hash == 0xBBBB0002ull && cache.misses == 3);
    // Subsequent lookup with mutated word now hits.
    const auto& r4b = cache.Lookup<FakeBinaryInfo>(buf.data(), LinearSearch);
    assert(r4b.shader_hash == 0xBBBB0002ull && cache.hits == 2);

    // 4. In-place shader mutation of last dword before BinaryInfo.
    buf[127] ^= 0xAAu;
    const auto& r5 = cache.Lookup<FakeBinaryInfo>(buf.data(), LinearSearch);
    assert(r5.shader_hash == 0xBBBB0002ull && cache.misses == 4);

    // 5. Corrupted header at cached offset + new valid header later.
    buf[128] = 0; // clobber "OrbShdr"
    FakeBinaryInfo moved{};
    moved.signature = FakeBinaryInfo::signature_ref;
    moved.length = 200 * 4;
    moved.shader_hash = 0xCCCC0003ull;
    moved.crc32 = 0x9999u;
    std::memcpy(buf.data() + 200, &moved, sizeof(moved));
    const auto& r6 = cache.Lookup<FakeBinaryInfo>(buf.data(), LinearSearch);
    assert(r6.shader_hash == 0xCCCC0003ull && r6.length == 200 * 4 && cache.misses == 5);

    // 6. Explicit InvalidateAll() forces miss even when bytes unchanged.
    const uint64_t misses_before = cache.misses;
    AmdGpu::ShaderBinaryCache::InvalidateAll();
    const auto& r7 = cache.Lookup<FakeBinaryInfo>(buf.data(), LinearSearch);
    assert(r7.shader_hash == 0xCCCC0003ull && cache.misses == misses_before + 1);

    // 7. token_mov_vcchi (0xBEEB03FF) shorter-shader overwrite bypasses cache cleanly.
    std::vector<uint32_t> vcchi(256, 0x44444444u);
    PlaceShader(vcchi, 100, 0x44444444u, 0xEEEE0005ull, 0x1111u);
    vcchi[0] = 0xBEEB03FFu;
    vcchi[1] = 49; // (49 + 1) * 2 = 100
    const auto& v1 = cache.Lookup<FakeBinaryInfo>(vcchi.data(), LinearSearch);
    assert(v1.shader_hash == 0xEEEE0005ull);
    // Overwrite with shorter shader leaving old BinaryInfo at offset 100 intact.
    FakeBinaryInfo short_info{};
    short_info.signature = FakeBinaryInfo::signature_ref;
    short_info.length = 40 * 4;
    short_info.shader_hash = 0xFFFF0006ull;
    std::memcpy(vcchi.data() + 40, &short_info, sizeof(short_info));
    vcchi[1] = 19; // (19 + 1) * 2 = 40
    const auto& v2 = cache.Lookup<FakeBinaryInfo>(vcchi.data(), LinearSearch);
    assert(v2.shader_hash == 0xFFFF0006ull && v2.length == 40 * 4);

    // 8. Out-of-bounds offset (>= SearchLimit) is never cached.
    std::vector<uint32_t> huge(AmdGpu::ShaderBinaryCache::SearchLimit + 64, 0x33333333u);
    FakeBinaryInfo far_info{};
    far_info.signature = FakeBinaryInfo::signature_ref;
    far_info.length = (AmdGpu::ShaderBinaryCache::SearchLimit + 8) * 4;
    far_info.shader_hash = 0xDDDD0004ull;
    std::memcpy(huge.data() + AmdGpu::ShaderBinaryCache::SearchLimit + 8, &far_info, sizeof(far_info));
    const auto far_fallback = [&](const uint32_t* p) -> const FakeBinaryInfo& {
        return *reinterpret_cast<const FakeBinaryInfo*>(p + AmdGpu::ShaderBinaryCache::SearchLimit + 8);
    };
    const uint64_t m_far = cache.misses;
    (void)cache.Lookup<FakeBinaryInfo>(huge.data(), far_fallback);
    (void)cache.Lookup<FakeBinaryInfo>(huge.data(), far_fallback);
    assert(cache.misses == m_far + 2);

    std::printf("shader-binary-cache-test: OK (hits=%llu misses=%llu)\n",
                static_cast<unsigned long long>(cache.hits),
                static_cast<unsigned long long>(cache.misses));
    return 0;
}
