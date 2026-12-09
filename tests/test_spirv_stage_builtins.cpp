// SPDX-License-Identifier: GPL-2.0-or-later
// G3-F01 (Pkg-1C): the subgroup input built-ins carry the Flat decoration where SPIR-V for Vulkan
// requires it (fragment, VUID-StandaloneSpirv-Flat-04744), never in a vertex shader
// (VUID-StandaloneSpirv-Flat-06202), and unchanged in every other stage. With a directory argument
// the modules are written there for spirv-val --target-env vulkan1.3.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/emulator_settings.h"
#include "shader_recompiler/backend/spirv/spirv_emit_context.h"

namespace {
using namespace Shader;
using namespace Shader::Backend::SPIRV;

void Require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

struct Built {
    std::vector<u32> code;
    u32 lane_id;
    u32 lt_mask;
};

Built Build(HwStage hw, SwStage sw, spv::ExecutionModel model) {
    Profile profile{};
    profile.supported_spirv = 0x00010600;
    Info info{};
    info.hw_stage = hw;
    info.sw_stage = sw;
    info.uses_lane_id = true;
    info.loads.Set(IR::Attribute::SubgroupLtMask);
    RuntimeInfo runtime{};
    runtime.Initialize(hw, sw);
    Backend::Bindings bindings{};
    EmitContext ctx{profile, runtime, info, bindings};
    // EmitContext always declares these scalar types (as test_order1886_spirv.cpp's fixture adds).
    for (const auto capability : {spv::Capability::Int8, spv::Capability::Int16, spv::Capability::Int64,
                                  spv::Capability::Float16, spv::Capability::Float64}) {
        ctx.AddCapability(capability);
    }
    ctx.AddCapability(spv::Capability::GroupNonUniform);
    ctx.AddCapability(spv::Capability::GroupNonUniformBallot);
    const auto main = ctx.OpFunction(ctx.void_id, spv::FunctionControlMask::MaskNone,
                                     ctx.TypeFunction(ctx.void_id));
    ctx.AddLabel();
    // Load both, as a shader that uses them does (Flat-04744 only checks variables in use).
    ctx.OpLoad(ctx.U32[1], ctx.subgroup_local_invocation_id);
    ctx.OpLoad(ctx.U32[4], ctx.subgroup_lt_mask);
    ctx.OpReturn();
    ctx.OpFunctionEnd();
    ctx.AddEntryPoint(model, main, "main", ctx.interfaces);
    if (model == spv::ExecutionModel::Fragment) {
        ctx.AddExecutionMode(main, spv::ExecutionMode::OriginUpperLeft);
    } else if (model == spv::ExecutionModel::GLCompute) {
        ctx.AddExecutionMode(main, spv::ExecutionMode::LocalSize, 64u, 1u, 1u);
    }
    const u32 lane = ctx.subgroup_local_invocation_id.value;
    const u32 lt = ctx.subgroup_lt_mask.value;
    return {ctx.Assemble(), lane, lt};
}

bool HasFlat(const std::vector<u32>& code, u32 id) {
    for (size_t offset = 5; offset < code.size();) {
        const u32 count = code[offset] >> 16;
        Require(count != 0 && offset + count <= code.size(), "invalid SPIR-V");
        const auto op = spv::Op(code[offset] & 0xffff);
        if (op == spv::Op::OpDecorate && code[offset + 1] == id &&
            spv::Decoration(code[offset + 2]) == spv::Decoration::Flat) {
            return true;
        }
        offset += count;
    }
    return false;
}

bool HasBuiltIn(const std::vector<u32>& code, u32 id, spv::BuiltIn builtin) {
    for (size_t offset = 5; offset < code.size();) {
        const u32 count = code[offset] >> 16;
        if (spv::Op(code[offset] & 0xffff) == spv::Op::OpDecorate && count >= 4 &&
            code[offset + 1] == id && spv::Decoration(code[offset + 2]) == spv::Decoration::BuiltIn &&
            spv::BuiltIn(code[offset + 3]) == builtin) {
            return true;
        }
        offset += count;
    }
    return false;
}
} // namespace

int main(int argc, char** argv) {
    try {
        struct Case {
            const char* name;
            HwStage hw;
            SwStage sw;
            spv::ExecutionModel model;
            bool flat;
        };
        const Case cases[] = {
            {"vertex", HwStage::Vertex, SwStage::Vertex, spv::ExecutionModel::Vertex, false},
            {"fragment", HwStage::Fragment, SwStage::Fragment, spv::ExecutionModel::Fragment, true},
            {"compute", HwStage::Compute, SwStage::Compute, spv::ExecutionModel::GLCompute, true},
        };
        for (const Case& c : cases) {
            const Built built = Build(c.hw, c.sw, c.model);
            Require(HasBuiltIn(built.code, built.lane_id, spv::BuiltIn::SubgroupLocalInvocationId),
                    std::string(c.name) + ": lane id built-in missing");
            Require(HasBuiltIn(built.code, built.lt_mask, spv::BuiltIn::SubgroupLtMask),
                    std::string(c.name) + ": lt mask built-in missing");
            Require(HasFlat(built.code, built.lane_id) == c.flat,
                    std::string(c.name) + ": wrong Flat on SubgroupLocalInvocationId");
            Require(HasFlat(built.code, built.lt_mask) == c.flat,
                    std::string(c.name) + ": wrong Flat on SubgroupLtMask");
            if (argc > 1) {
                std::filesystem::create_directories(argv[1]);
                std::ofstream out(std::filesystem::path(argv[1]) / (std::string(c.name) + ".spv"),
                                  std::ios::binary);
                out.write(reinterpret_cast<const char*>(built.code.data()),
                          std::streamsize(built.code.size() * sizeof(u32)));
                Require(bool(out), "could not write module");
            }
        }
        std::cout << "spirv stage builtins: ok\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "spirv stage builtins: " << error.what() << '\n';
        return 1;
    }
}
