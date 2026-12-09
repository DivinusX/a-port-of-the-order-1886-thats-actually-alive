// SPDX-FileCopyrightText: Copyright 2026 The Order 1886 port contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

// Which persisted shader stages a new process may replay, and why the others did not (issue #79).
// A refused stage is not a cache miss: its pipeline is translated and built again on the draw that
// needs it, in every session, however long the store has held it.
namespace Vulkan::ReplayPolicy {

enum class Refusal : std::uint8_t {
    None,
    MetaMissing,   ///< the key names a stage whose meta is not in the store
    MetaVersion,   ///< meta written by another serialization scheme
    BinaryVersion, ///< SPIR-V written by another recompiler or AMD-path setting
    MetaCorrupt,   ///< the meta does not deserialize
    SrtFallback,   ///< extended-userdata flattening failed when the stage was compiled
    MotionVertex,  ///< motion-vector vertex shader: embeds session-local buffer addresses
    SpvMissing,    ///< the meta names a SPIR-V blob that is not in the store
    Count,
};

/// Bytes before a meta's body: ShaderMetaVersion, then the shader binary version (u32 each).
inline constexpr std::size_t MetaHeaderSize = 2 * sizeof(std::uint32_t);

/// The policy for a meta's header, checked before anything else is read (Pkg-1C-V1). A meta too
/// short for both words is corrupt: the archive reader would assert on it and end the process.
/// Any other scheme or binary version is refused, so stale SPIR-V (for example version-17 vertex
/// shaders with Flat inputs) is compiled again and overwritten instead of replayed.
constexpr Refusal ClassifyMetaHeader(std::size_t size, std::uint32_t meta_version,
                                     std::uint32_t binary_version, std::uint32_t expected_meta,
                                     std::uint32_t expected_binary) {
    if (size < MetaHeaderSize) {
        return Refusal::MetaCorrupt;
    }
    if (meta_version != expected_meta) {
        return Refusal::MetaVersion;
    }
    if (binary_version != expected_binary) {
        return Refusal::BinaryVersion;
    }
    return Refusal::None;
}

/// The policy for a meta that deserialized. Motion-vector vertex shaders never replay. SRT
/// fallback variants are refused unless the opt-in replay switch is set
/// (ORDER1886_REPLAY_SRT_FALLBACK=1): since ShaderBinaryVersion 17 their unflattened reads go
/// through the page table, whose buffers are part of the persisted Info, but the world-prompt
/// glyph that the refusal protects has not been re-checked with a replayed variant yet.
constexpr Refusal Classify(bool srt_offset_fallback, bool motion_vertex, bool replay_srt_fallback) {
    if (motion_vertex) {
        return Refusal::MotionVertex;
    }
    if (srt_offset_fallback && !replay_srt_fallback) {
        return Refusal::SrtFallback;
    }
    return Refusal::None;
}

constexpr const char* Name(Refusal refusal) {
    switch (refusal) {
    case Refusal::None:
        return "none";
    case Refusal::MetaMissing:
        return "meta missing";
    case Refusal::MetaVersion:
        return "meta version";
    case Refusal::BinaryVersion:
        return "binary version";
    case Refusal::MetaCorrupt:
        return "meta corrupt";
    case Refusal::SrtFallback:
        return "SRT fallback";
    case Refusal::MotionVertex:
        return "motion VS";
    case Refusal::SpvMissing:
        return "SPIR-V missing";
    case Refusal::Count:
        break;
    }
    return "?";
}

/// Refused stage loads since the last Take(). Thread-safe: the background warm-up reads metas on
/// pool threads.
class Counters {
public:
    void Count(Refusal refusal) {
        if (refusal != Refusal::None && refusal != Refusal::Count) {
            counts[std::size_t(refusal)].fetch_add(1, std::memory_order_relaxed);
        }
    }

    /// "SRT fallback 620, motion VS 3" (only nonzero reasons), or "none"; resets the counters.
    std::string Take() {
        std::string out;
        for (std::size_t i = 1; i < counts.size(); ++i) {
            const auto n = counts[i].exchange(0, std::memory_order_relaxed);
            if (n) {
                out += out.empty() ? "" : ", ";
                out += Name(Refusal(i));
                out += ' ';
                out += std::to_string(n);
            }
        }
        return out.empty() ? "none" : out;
    }

private:
    std::array<std::atomic<std::uint32_t>, std::size_t(Refusal::Count)> counts{};
};

} // namespace Vulkan::ReplayPolicy
