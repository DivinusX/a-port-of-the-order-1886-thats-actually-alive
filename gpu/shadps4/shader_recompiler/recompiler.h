// SPDX-FileCopyrightText: Copyright 2024 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <functional>
#include <memory>
#include "common/object_pool.h"
#include "shader_recompiler/ir/basic_block.h"
#include "shader_recompiler/ir/program.h"

namespace Shader {

struct Profile;
struct RuntimeInfo;

struct Pools {
    static constexpr u32 InstPoolSize = 8192;
    static constexpr u32 BlockPoolSize = 32;

    Common::ObjectPool<IR::Inst> inst_pool;
    Common::ObjectPool<IR::Block> block_pool;

    explicit Pools() : inst_pool{InstPoolSize}, block_pool{BlockPoolSize} {}

    void ReleaseContents() {
        block_pool.ReleaseContents();
        inst_pool.ReleaseContents();
    }
};

/// The first half of a translation: everything before it first reads the tables of a draw. For a pixel shader it depends
/// on the code, `runtime_info` and `profile` only and reads no guest memory; other stages may read it (fetch shader).
/// It changes `info` and `runtime_info`, and keeps pointing at them, `pools` and itself.
struct Analysis;
struct AnalysisDeleter {
    void operator()(Analysis* analysis) const;
};
using AnalysisPtr = std::unique_ptr<Analysis, AnalysisDeleter>;
[[nodiscard]] AnalysisPtr AnalyseProgram(const std::span<const u32>& code, Pools& pools, Info& info,
                                         RuntimeInfo& runtime_info, const Profile& profile);
/// The second half. The caller has read the tables of the draw before: info.RefreshFlatBuf().
[[nodiscard]] IR::Program FinishProgram(AnalysisPtr analysis, Pools& pools, RuntimeInfo& runtime_info,
                                        const Profile& profile);

/// Both halves. guest_reads_done runs once translation has read everything it needs from guest memory (the
/// fetch shader and the SRT walk); the passes after it only use the Info's own copies.
[[nodiscard]] IR::Program TranslateProgram(const std::span<const u32>& code, Pools& pools,
                                           Info& info, RuntimeInfo& runtime_info,
                                           const Profile& profile,
                                           const std::function<void()>& guest_reads_done = {});

} // namespace Shader
