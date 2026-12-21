// SPDX-FileCopyrightText: Copyright 2024 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <atomic>
#include <cstdlib>

#include "common/logging/classes.h"
#include "shader_recompiler/backend/spirv/emit_spirv_instructions.h"
#include "shader_recompiler/backend/spirv/spirv_emit_context.h"

namespace Shader::Backend::SPIRV {

namespace {

// PROJECT CLARITY — Native by Necessity (Phase I)
// Both VS 0x1077f760 (CLARITY-01A: Atrium black-frame/shadow flicker) and
// VS 0x5c48f680 (CLARITY-01B: Chapter IV chromatic/rainbow geometry artifacts)
// contain GCN waterfall loops (ReadFirstLane/ReadLane) whose cross-lane
// divergence on host GPUs without maximal reconvergence corrupts SSBO loads.
// Lowering ReadFirstLane/ReadLane to per-invocation identity is exact for
// these vertex shaders and defaults ON with independent =0 rollback switches.
constexpr u64 kClarity01AVsHash = 0x1077f760ULL;
constexpr u64 kClarity01BVsHash = 0x5c48f680ULL;

bool ParseEnvDefaultOn(const char* name) noexcept {
    const char* s = std::getenv(name);
    if (!s || s[0] == '\0') {
        return true;
    }
    return !(s[0] == '0' || s[0] == 'n' || s[0] == 'N' || s[0] == 'f' || s[0] == 'F');
}

bool Vs1077PerInvocationEnabled() noexcept {
    static const bool enabled = ParseEnvDefaultOn("ORDER1886_VS1077_PER_INVOCATION");
    return enabled;
}

bool Vs5C48PerInvocationEnabled() noexcept {
    static const bool enabled = ParseEnvDefaultOn("ORDER1886_VS5C48_PER_INVOCATION");
    return enabled;
}

bool ShouldUsePerInvocationWarp(const EmitContext& ctx) noexcept {
    if (ctx.sw_stage != SwStage::Vertex) {
        return false;
    }
    if (Vs1077PerInvocationEnabled() && ctx.info.pgm_hash == kClarity01AVsHash) {
        static std::atomic<u32> logged_1077{0};
        if (logged_1077.fetch_add(1, std::memory_order_relaxed) < 8) {
            LOG_INFO(Render_Recompiler,
                     "CLARITY-01A (NbN): per-invocation lowering active for VS {:#x}",
                     ctx.info.pgm_hash);
        }
        return true;
    }
    if (Vs5C48PerInvocationEnabled() && ctx.info.pgm_hash == kClarity01BVsHash) {
        static std::atomic<u32> logged_5c48{0};
        if (logged_5c48.fetch_add(1, std::memory_order_relaxed) < 8) {
            LOG_INFO(Render_Recompiler,
                     "CLARITY-01B (NbN): per-invocation lowering active for VS {:#x}",
                     ctx.info.pgm_hash);
        }
        return true;
    }
    return false;
}

} // namespace

Id SubgroupScope(EmitContext& ctx) {
    return ctx.ConstU32(static_cast<u32>(spv::Scope::Subgroup));
}

Id EmitWarpId(EmitContext& ctx) {
    UNREACHABLE();
}

Id EmitLaneId(EmitContext& ctx) {
    return ctx.OpLoad(ctx.U32[1], ctx.subgroup_local_invocation_id);
}

Id EmitQuadBroadcast(EmitContext& ctx, Id value, Id index) {
    return ctx.OpGroupNonUniformQuadBroadcast(ctx.U32[1], SubgroupScope(ctx), value, index);
}

Id EmitReadFirstLane(EmitContext& ctx, Id value) {
    if (ShouldUsePerInvocationWarp(ctx)) {
        return value;
    }
    return ctx.OpGroupNonUniformBroadcastFirst(ctx.U32[1], SubgroupScope(ctx), value);
}

Id EmitShuffle(EmitContext& ctx, Id value, Id index) {
    return ctx.OpGroupNonUniformShuffle(ctx.U32[1], SubgroupScope(ctx), value, index);
}

Id EmitShuffleXor(EmitContext& ctx, Id value, Id mask) {
    return ctx.OpGroupNonUniformShuffleXor(ctx.U32[1], SubgroupScope(ctx), value, mask);
}

Id EmitReadLane(EmitContext& ctx, Id value, Id lane) {
    if (ShouldUsePerInvocationWarp(ctx)) {
        return value;
    }
    return ctx.OpGroupNonUniformBroadcast(ctx.U32[1], SubgroupScope(ctx), value, lane);
}

Id EmitWriteLane(EmitContext& ctx, Id value, Id write_value, u32 lane) {
    return ctx.u32_zero_value;
}

Id EmitBallot(EmitContext& ctx, Id bit) {
    const Id ballot{ctx.OpGroupNonUniformBallot(ctx.U32[4], SubgroupScope(ctx), bit)};
    return ctx.OpBitcast(ctx.U64, ctx.OpVectorShuffle(ctx.U32[2], ballot, ballot, 0, 1));
}

Id EmitBallotFindLsb(EmitContext& ctx, Id mask) {
    const Id value{ctx.OpCompositeConstruct(ctx.U32[4], ctx.OpBitcast(ctx.U32[2], mask),
                                            ctx.u32_zero_value, ctx.u32_zero_value)};
    return ctx.OpGroupNonUniformBallotFindLSB(ctx.U32[1], SubgroupScope(ctx), value);
}

Id EmitInverseBallot(EmitContext& ctx, Id mask) {
    const Id value{ctx.OpCompositeConstruct(ctx.U32[4], ctx.OpBitcast(ctx.U32[2], mask),
                                            ctx.u32_zero_value, ctx.u32_zero_value)};
    return ctx.OpGroupNonUniformInverseBallot(ctx.U1[1], SubgroupScope(ctx), value);
}

Id EmitGroupAny(EmitContext& ctx, Id bit) {
    return ctx.OpGroupNonUniformAny(ctx.U1[1], SubgroupScope(ctx), bit);
}

} // namespace Shader::Backend::SPIRV
