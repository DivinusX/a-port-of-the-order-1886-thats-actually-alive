// SearchBinaryInfo (gpu/shadps4/video_core/amdgpu/regs_shader.h) finds the same marker as a word-by-word search.
#include "video_core/amdgpu/regs_shader.h"

#include <cassert>
#include <csetjmp>
#include <cstring>
#include <memory>
#include <random>

bool Common::Log::ShouldLog(spdlog::level) {
    return false;
}
void Common::Log::Write(std::string_view, spdlog::level, const char*, int, const char*, std::string&&) {}

static std::jmp_buf not_found;
void assert_fail_impl() {
    std::abort();
}
[[noreturn]] void unreachable_impl() {
    std::longjmp(not_found, 1);
}

static constexpr u32 Limit = 0x4000;

static const AmdGpu::BinaryInfo* Reference(const u32* code) {
    for (u32 i = 0; i < Limit; ++i) {
        const auto* info = reinterpret_cast<const AmdGpu::BinaryInfo*>(code + i);
        if (info->Valid()) {
            return info;
        }
    }
    return nullptr;
}

static const AmdGpu::BinaryInfo* Search(const u32* code) {
    return setjmp(not_found) ? nullptr : &AmdGpu::SearchBinaryInfo(code);
}

int main() {
    struct alignas(256) Code {
        u32 dw[Limit + 256];
    };
    const auto code = std::make_unique<Code>();
    auto* dw = code->dw;
    const auto mark = [&](u32 at) {
        std::memcpy(dw + at, AmdGpu::BinaryInfo::signature_ref.data(), 7);
    };
    std::mt19937 rng(1886);
    const auto fill = [&](u32 near_miss) { // "OrbS" without "hdr"
        for (u32& x : code->dw) {
            x = rng() % near_miss ? rng() | 0x80000000u : 0x5362724Fu;
        }
    };
    // Every position in a block, at both ends of the range; two markers: the first one counts.
    fill(40);
    for (u32 at : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, Limit - 5, Limit - 4, Limit - 3, Limit - 2, Limit - 1}) {
        Code saved = *code;
        mark(at);
        assert(Search(dw) == Reference(dw));
        assert(Search(dw) == reinterpret_cast<const AmdGpu::BinaryInfo*>(dw + at));
        mark(at + 2 + at % 7);
        assert(Search(dw) == reinterpret_cast<const AmdGpu::BinaryInfo*>(dw + at));
        *code = saved;
    }
    // Outside the limit, and none at all.
    mark(Limit);
    assert(!Reference(dw) && !Search(dw));
    for (int i = 0; i < 2000; ++i) {
        fill(2 + rng() % 60);
        mark(rng() % Limit);
        assert(Search(dw) == Reference(dw));
    }
    // The header's own offset wins over an earlier marker; a wrong offset falls back to the search.
    fill(40);
    dw[0] = 0xBEEB03FFu;
    dw[1] = 49;
    mark(100);
    mark(60);
    assert(Search(dw) == reinterpret_cast<const AmdGpu::BinaryInfo*>(dw + 100));
    dw[1] = 59;
    assert(Search(dw) == reinterpret_cast<const AmdGpu::BinaryInfo*>(dw + 60));
}
