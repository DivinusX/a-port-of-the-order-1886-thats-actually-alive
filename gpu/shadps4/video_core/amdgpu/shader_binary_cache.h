// SPDX-License-Identifier: GPL-2.0-or-later
// FR-CP-004: Experimental FORGE II renderer switches (OFF by default) and thread-local
// ShaderBinaryCache for O(1) validated BinaryInfo lookup.

#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstdlib>

namespace AmdGpu {

/// Primary experimental switch for PROJECT FORGE II Phase 1+ optimizations (OFF by default).
inline bool ForgeRendererEnabled() noexcept {
    static const bool enabled = [] {
        const char* env = std::getenv("ORDER1886_FORGE_RENDERER");
        return env && env[0] == '1';
    }();
    return enabled;
}

/// Sub-switch helper: explicit 0/1 overrides ORDER1886_FORGE_RENDERER, otherwise inherits it.
inline bool ForgeSubSwitch(const char* name) noexcept {
    if (const char* env = std::getenv(name); env && env[0]) {
        return env[0] == '1';
    }
    return ForgeRendererEnabled();
}

inline bool ForgeBinaryCacheEnabled() noexcept {
    static const bool enabled = ForgeSubSwitch("ORDER1886_FORGE_BINARY_CACHE");
    return enabled;
}

inline bool ForgeRegDirtyEnabled() noexcept {
    static const bool enabled = ForgeSubSwitch("ORDER1886_FORGE_REGDIRTY");
    return enabled;
}

inline bool ForgeTexSetEnabled() noexcept {
    static const bool enabled = ForgeSubSwitch("ORDER1886_FORGE_TEXSET");
    return enabled;
}

/// FR-CP-007A: Per-region-epoch validated read-only arena buffer binding memo (OFF by default).
inline bool ForgeRoBufMemoEnabled() noexcept {
    static const bool enabled = [] {
        const char* env = std::getenv("ORDER1886_FORGE_RO_BUF_MEMO");
        return env && env[0] == '1';
    }();
    return enabled;
}

/// Thread-local direct-mapped offset cache for AmdGpu::SearchBinaryInfo.
/// Never trusts a matching pointer alone: every hit validates the live BinaryInfo header
/// (OrbShdr signature, shader_hash, length, crc32), offset bounds (< SearchLimit), boundary
/// code words (first and last dword before BinaryInfo), and the global memory-unmap generation.
struct ShaderBinaryCache {
    static constexpr uint32_t TableSize = 4096;
    static constexpr uint32_t TableMask = TableSize - 1;
    static constexpr uint32_t SearchLimit = 0x4000;

    struct Entry {
        const uint32_t* code = nullptr;
        uint64_t generation = 0;
        uint64_t shader_hash = 0;
        uint32_t offset_words = 0;
        uint32_t length = 0;
        uint32_t crc32 = 0;
        uint32_t first_word = 0;
        uint32_t second_word = 0;
        uint32_t last_word = 0;
    };

    std::array<Entry, TableSize> entries{};
    uint64_t hits = 0;
    uint64_t misses = 0;

    static inline std::atomic<uint64_t> global_generation{1};

    /// Called on ForgetMemory / UnmapMemory so cached pointers into unmapped VMAs are never
    /// dereferenced before re-validation.
    static void InvalidateAll() noexcept {
        global_generation.fetch_add(1, std::memory_order_release);
    }

    static size_t Slot(const uint32_t* code) noexcept {
        uintptr_t p = reinterpret_cast<uintptr_t>(code);
        p ^= p >> 16;
        p *= 0x9E3779B97F4A7C15ull;
        return static_cast<size_t>((p >> 20) & TableMask);
    }

    template <typename BinaryInfoT, typename FallbackFn>
    const BinaryInfoT& Lookup(const uint32_t* code, FallbackFn&& fallback) {
        // token_mov_vcchi (0xBEEB03FF) already resolves in O(1) inside SearchBinaryInfo and
        // encodes the exact offset in code[1]; bypassing the cache prevents stale hits when a
        // shorter shader overwrites a longer one in-place.
        constexpr uint32_t token_mov_vcchi = 0xBEEB03FFu;
        if (code[0] == token_mov_vcchi) {
            return fallback(code);
        }
        const uint64_t gen = global_generation.load(std::memory_order_acquire);
        Entry& e = entries[Slot(code)];
        if (e.code == code && e.generation == gen && e.offset_words < SearchLimit) {
            const uint32_t last_idx = e.offset_words > 0 ? e.offset_words - 1 : 0;
            const auto* info = std::bit_cast<const BinaryInfoT*>(code + e.offset_words);
            if (code[0] == e.first_word && code[1] == e.second_word && code[last_idx] == e.last_word &&
                info->Valid() && info->shader_hash == e.shader_hash && info->length == e.length &&
                info->crc32 == e.crc32) {
                ++hits;
                return *info;
            }
        }
        ++misses;
        const BinaryInfoT& found = fallback(code);
        const auto diff = reinterpret_cast<const uint32_t*>(&found) - code;
        if (diff >= 0 && diff < static_cast<ptrdiff_t>(SearchLimit)) {
            const uint32_t off = static_cast<uint32_t>(diff);
            const uint32_t last_idx = off > 0 ? off - 1 : 0;
            e = Entry{
                .code = code,
                .generation = gen,
                .shader_hash = found.shader_hash,
                .offset_words = off,
                .length = found.length,
                .crc32 = found.crc32,
                .first_word = code[0],
                .second_word = code[1],
                .last_word = code[last_idx],
            };
        } else {
            e.code = nullptr;
        }
        return found;
    }

    static ShaderBinaryCache& ThreadLocal() noexcept {
        thread_local ShaderBinaryCache cache;
        return cache;
    }
};

} // namespace AmdGpu
