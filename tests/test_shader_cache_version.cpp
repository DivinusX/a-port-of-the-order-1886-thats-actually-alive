// SPDX-License-Identifier: GPL-2.0-or-later
// Pkg-1C-V1: persisted shader metas written before the Pkg-1C SPIR-V correction (ShaderBinaryVersion
// 17) are refused at replay, the current version replays on every start, and a meta too short for
// its version header is refused instead of aborting the process.
#include <cstring>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/emulator_settings.h"
#include "video_core/renderer_vulkan/vk_pipeline_serialization.h"
#include "video_core/renderer_vulkan/vk_replay_policy.h"

namespace {
using namespace Shader;
using Vulkan::ReplayPolicy::ClassifyMetaHeader;
using Vulkan::ReplayPolicy::MetaHeaderSize;
using Vulkan::ReplayPolicy::Refusal;

void Require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// The pure header policy.
static_assert(MetaHeaderSize == 8);
static_assert(ClassifyMetaHeader(8, 11, 18, 11, 18) == Refusal::None);
static_assert(ClassifyMetaHeader(8, 11, 17, 11, 18) == Refusal::BinaryVersion);
static_assert(ClassifyMetaHeader(8, 11, 49, 11, 50) == Refusal::BinaryVersion);
static_assert(ClassifyMetaHeader(8, 11, 18, 11, 50) == Refusal::BinaryVersion); // AMD path switch
static_assert(ClassifyMetaHeader(8, 10, 18, 11, 18) == Refusal::MetaVersion);
static_assert(ClassifyMetaHeader(7, 11, 18, 11, 18) == Refusal::MetaCorrupt);
static_assert(ClassifyMetaHeader(0, 0, 0, 11, 18) == Refusal::MetaCorrupt);

std::vector<u8> CurrentMeta(HwStage hw, SwStage sw) {
    Profile profile{};
    profile.supported_spirv = 0x00010600;
    Info info{};
    info.hw_stage = hw;
    info.sw_stage = sw;
    RuntimeInfo runtime{};
    runtime.Initialize(hw, sw);
    const StageSpecialization spec{info, runtime, profile, Backend::Bindings{}};
    auto ar = Vulkan::SerializeShaderMeta(info, info, spec.fetch_shader_data, spec, 0x1234, 2);
    return ar.TakeOff();
}

bool Load(std::vector<u8> bytes, size_t* perm_idx_out = nullptr) {
    Serialization::Archive ar{std::move(bytes)};
    Info info{};
    Info effective{};
    std::optional<Gcn::FetchShaderData> fetch;
    StageSpecialization spec{};
    size_t perm_idx = ~size_t{0};
    const bool ok = Vulkan::LoadShaderMeta(ar, info, effective, fetch, spec, perm_idx);
    if (perm_idx_out) {
        *perm_idx_out = perm_idx;
    }
    return ok;
}

void SetWord(std::vector<u8>& bytes, size_t word, u32 value) {
    std::memcpy(bytes.data() + word * sizeof(u32), &value, sizeof(value));
}
} // namespace

int main() {
    try {
        const u32 current = Vulkan::CurrentShaderBinaryVersion();
        // 18 with the shaderext AMD path on, 50 with it off: never a pre-Pkg-1C value.
        Require(current == 18 || current == 50, "binary version is " + std::to_string(current));
        const u32 previous = current - 1; // 17 or 49: what v0.2.74 and Pkg-1C stores carry
        (void)Vulkan::TakeReplayRefusals();

        for (const auto [hw, sw] : {std::pair{HwStage::Fragment, SwStage::Fragment},
                                    std::pair{HwStage::Compute, SwStage::Compute}}) {
            const auto meta = CurrentMeta(hw, sw);
            u32 header[2];
            std::memcpy(header, meta.data(), sizeof(header));
            Require(header[1] == current, "the writer stores the current binary version");

            // Accepted, and again on the next start (the same bytes, no recurring refusal).
            for (int start = 0; start < 3; ++start) {
                size_t perm_idx = 0;
                Require(Load(meta, &perm_idx), "current-version meta refused");
                Require(perm_idx == 2, "permutation index lost");
            }
            Require(Vulkan::TakeReplayRefusals() == "none", "current meta counted as refused");

            // A version-17 meta (same layout, previous version) is refused as a binary mismatch.
            auto old = meta;
            SetWord(old, 1, previous);
            Require(!Load(old), "version-17 meta replayed");
            Require(Vulkan::TakeReplayRefusals() == "binary version 1",
                    "version-17 meta not counted as a binary-version refusal");

            // Another meta scheme is refused before the binary version.
            auto scheme = meta;
            SetWord(scheme, 0, header[0] - 1);
            Require(!Load(scheme), "foreign meta scheme replayed");
            Require(Vulkan::TakeReplayRefusals() == "meta version 1", "meta scheme refusal");

            // Truncated below the header: refused, never read past the end (that aborted).
            for (size_t size = 0; size < MetaHeaderSize; ++size) {
                Require(!Load(std::vector<u8>(meta.begin(), meta.begin() + size)),
                        "short meta replayed");
            }
            Require(Vulkan::TakeReplayRefusals() == "meta corrupt 8", "short metas not refused");
        }
        std::cout << "shader cache version: ok (binary version " << current << ")\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "shader cache version: " << error.what() << '\n';
        return 1;
    }
}
