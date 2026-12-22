// SPDX-License-Identifier: GPL-2.0-or-later
// CLARITY-02 candidate N1: UnpackUnorm4x8 as byte * 0x3b808081, emitted by the real backend.
//   unorm-decode-test            the emitted instructions, default and =0 rollback (no device)
//   unorm-decode-test <dir>      also writes the four modules for spirv-val
//   unorm-decode-test --gpu      runs every byte value in every component on the discrete GPU
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <spirv/unified1/GLSL.std.450.h>
#include "shader_recompiler/backend/spirv/emit_spirv_instructions.h"
#include "shader_recompiler/backend/spirv/spirv_emit_context.h"
#include "video_core/renderer_vulkan/vk_common.h"

using namespace Shader;
using namespace Shader::Backend::SPIRV;

namespace {

constexpr u32 Scale = 0x3b808081; // 1/255 to nearest
constexpr u32 Words = 8192;

void Require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// On is the shipped default (variable unset), off is the documented rollback.
void Select(bool on) {
#ifdef _WIN32
    _putenv_s("ORDER1886_UNORM8_DECODE_N1", on ? "" : "0");
#else
    on ? unsetenv("ORDER1886_UNORM8_DECODE_N1") : setenv("ORDER1886_UNORM8_DECODE_N1", "0", 1);
#endif
}

// A compute shader around the real EmitUnpackUnorm4x8. `half` adds half floats, their float controls
// and a half-float use of the result, like the character redraw shaders. That alone does not bring
// out the driver's second constant; the real vertex shaders are needed for that (CL-FACE-E22).
std::vector<u32> Emit(bool candidate, bool half) {
    Select(candidate);
    Profile profile{};
    profile.supported_spirv = 0x00010600;
    Info info{};
    info.hw_stage = HwStage::Compute;
    info.sw_stage = SwStage::Compute;
    info.uses_fp16 = half;
    RuntimeInfo runtime{};
    runtime.Initialize(info.hw_stage, info.sw_stage);
    Backend::Bindings bindings{};
    EmitContext ctx{profile, runtime, info, bindings};

    const Id array = ctx.TypeRuntimeArray(ctx.U32[1]);
    ctx.Decorate(array, spv::Decoration::ArrayStride, 4u);
    const Id block = ctx.TypeStruct(array);
    ctx.Decorate(block, spv::Decoration::Block);
    ctx.MemberDecorate(block, 0u, spv::Decoration::Offset, 0u);
    std::array<Id, 3> buffers; // packed words, decoded components, their half-float round trip
    for (u32 i = 0; i < buffers.size(); ++i) {
        buffers[i] = ctx.DefineVariable(block, std::nullopt, spv::StorageClass::StorageBuffer);
        ctx.Decorate(buffers[i], spv::Decoration::DescriptorSet, 0u);
        ctx.Decorate(buffers[i], spv::Decoration::Binding, i);
    }
    const Id invocation = ctx.DefineVariable(ctx.U32[3], spv::BuiltIn::GlobalInvocationId,
                                             spv::StorageClass::Input);
    const Id element = ctx.TypePointer(spv::StorageClass::StorageBuffer, ctx.U32[1]);
    const Id main = ctx.OpFunction(ctx.void_id, spv::FunctionControlMask::MaskNone,
                                   ctx.TypeFunction(ctx.void_id));
    ctx.AddCapability(spv::Capability::Int8);
    ctx.AddCapability(spv::Capability::Int16);
    ctx.AddCapability(spv::Capability::Int64);
    ctx.AddCapability(spv::Capability::SignedZeroInfNanPreserve);
    ctx.AddExtension("SPV_KHR_float_controls");
    ctx.AddExecutionMode(main, spv::ExecutionMode::LocalSize, 1u, 1u, 1u);
    ctx.AddExecutionMode(main, spv::ExecutionMode::SignedZeroInfNanPreserve, 32u);
    if (half) {
        ctx.AddCapability(spv::Capability::Float16);
        ctx.AddCapability(spv::Capability::DenormPreserve);
        ctx.AddExecutionMode(main, spv::ExecutionMode::DenormPreserve, 16u);
        ctx.AddExecutionMode(main, spv::ExecutionMode::SignedZeroInfNanPreserve, 16u);
    }
    ctx.AddLabel();
    const Id index = ctx.OpCompositeExtract(ctx.U32[1], ctx.OpLoad(ctx.U32[3], invocation), 0u);
    const Id word = ctx.OpLoad(
        ctx.U32[1], ctx.OpAccessChain(element, buffers[0], ctx.u32_zero_value, index));
    const Id decoded = EmitUnpackUnorm4x8(ctx, word);
    for (u32 i = 0; i < 4; ++i) {
        const Id value = ctx.OpCompositeExtract(ctx.F32[1], decoded, i);
        const Id at =
            ctx.OpIAdd(ctx.U32[1], ctx.OpIMul(ctx.U32[1], index, ctx.ConstU32(4u)), ctx.ConstU32(i));
        const auto store = [&](Id buffer, Id bits) {
            ctx.OpStore(ctx.OpAccessChain(element, buffer, ctx.u32_zero_value, at),
                        ctx.OpBitcast(ctx.U32[1], bits));
        };
        store(buffers[1], value);
        if (half) {
            store(buffers[2],
                  ctx.OpFConvert(ctx.F32[1], ctx.OpFConvert(ctx.F16[1], value)));
        }
    }
    ctx.OpReturn();
    ctx.OpFunctionEnd();
    ctx.AddEntryPoint(spv::ExecutionModel::GLCompute, main, "main", ctx.interfaces);
    return ctx.Assemble();
}

std::vector<std::span<const u32>> Decode(const std::vector<u32>& code) {
    std::vector<std::span<const u32>> out;
    for (size_t at = 5; at < code.size(); at += code[at] >> 16) {
        out.push_back(std::span(code).subspan(at, code[at] >> 16));
    }
    return out;
}

void CheckInstructions(bool half) {
    const auto count = [](const std::vector<u32>& code) {
        std::array<u32, 3> n{}; // packed instruction, multiply, conversion
        for (const auto i : Decode(code)) {
            const auto op = spv::Op(i[0] & 0xffff);
            n[0] += op == spv::Op::OpExtInst && i[4] == GLSLstd450UnpackUnorm4x8;
            n[1] += op == spv::Op::OpFMul;
            n[2] += op == spv::Op::OpConvertUToF;
        }
        return n;
    };
    Require(count(Emit(false, half)) == std::array<u32, 3>{1, 0, 0},
            "the rollback must keep the packed instruction");
    const auto code = Emit(true, half);
    Require(count(code) == std::array<u32, 3>{0, 1, 1},
            "the default must convert the bytes and multiply once");
    u32 product{}, scale{}, component{};
    bool exact{};
    const auto instructions = Decode(code);
    for (const auto i : instructions) {
        if (spv::Op(i[0] & 0xffff) == spv::Op::OpFMul) {
            product = i[2];
            scale = i[4];
        }
    }
    for (const auto i : instructions) {
        const auto op = spv::Op(i[0] & 0xffff);
        exact |= op == spv::Op::OpDecorate && i[1] == product &&
                 spv::Decoration(i[2]) == spv::Decoration::NoContraction;
        if (op == spv::Op::OpConstantComposite && i[2] == scale) {
            component = i[3];
            Require(i.size() == 7 && i[4] == i[3] && i[5] == i[3] && i[6] == i[3],
                    "all four components must use one factor");
        }
    }
    Require(exact, "the multiply must be NoContraction");
    for (const auto i : instructions) {
        if (spv::Op(i[0] & 0xffff) == spv::Op::OpConstant && i[2] == component) {
            Require(i[3] == Scale, "wrong normalization constant");
            return;
        }
    }
    throw std::runtime_error("normalization constant not found");
}

template <typename T>
T Get(vk::ResultValue<T> result) {
    Require(result.result == vk::Result::eSuccess, "Vulkan: " + vk::to_string(result.result));
    return std::move(result.value);
}

struct Gpu {
    vk::UniqueInstance instance;
    vk::PhysicalDevice physical;
    vk::UniqueDevice device;

    Gpu() {
        static const vk::detail::DynamicLoader loader;
        VULKAN_HPP_DEFAULT_DISPATCHER.init(loader);
        const vk::ApplicationInfo app{.apiVersion = VK_API_VERSION_1_3};
        instance = Get(vk::createInstanceUnique({.pApplicationInfo = &app}));
        VULKAN_HPP_DEFAULT_DISPATCHER.init(*instance);
        for (const auto p : Get(instance->enumeratePhysicalDevices())) {
            if (!physical || p.getProperties().deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
                physical = p;
            }
        }
        const auto properties =
            physical.getProperties2<vk::PhysicalDeviceProperties2, vk::PhysicalDeviceVulkan12Properties>();
        const auto& vk12 = properties.get<vk::PhysicalDeviceVulkan12Properties>();
        std::printf("%s, driver %s, shaderRoundingModeRTEFloat32 %u\n",
                    properties.get().properties.deviceName.data(), vk12.driverInfo.data(),
                    vk12.shaderRoundingModeRTEFloat32);
        const float priority = 1.f;
        const vk::DeviceQueueCreateInfo queue{
            .queueFamilyIndex = 0, .queueCount = 1, .pQueuePriorities = &priority};
        const vk::StructureChain chain{
            vk::DeviceCreateInfo{.queueCreateInfoCount = 1, .pQueueCreateInfos = &queue},
            vk::PhysicalDeviceFeatures2{.features = {.shaderInt64 = true, .shaderInt16 = true}},
            vk::PhysicalDeviceVulkan12Features{.shaderFloat16 = true, .shaderInt8 = true},
            vk::PhysicalDeviceVulkan13Features{.maintenance4 = true}};
        device = Get(physical.createDeviceUnique(chain.get()));
        VULKAN_HPP_DEFAULT_DISPATCHER.init(*device);
    }

    std::vector<u32> Run(const std::vector<u32>& code, const std::vector<u32>& words) {
        const u64 size = words.size() * 16;
        const auto buffer = Get(device->createBufferUnique(
            {.size = size * 3, .usage = vk::BufferUsageFlagBits::eStorageBuffer}));
        const auto need = device->getBufferMemoryRequirements(*buffer);
        const auto types = physical.getMemoryProperties();
        constexpr auto Visible =
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent;
        u32 type = 0;
        while (!(need.memoryTypeBits >> type & 1) ||
               (types.memoryTypes[type].propertyFlags & Visible) != Visible) {
            Require(++type < types.memoryTypeCount, "no host-visible memory");
        }
        const auto memory =
            Get(device->allocateMemoryUnique({.allocationSize = need.size, .memoryTypeIndex = type}));
        Require(device->bindBufferMemory(*buffer, *memory, 0) == vk::Result::eSuccess, "bind");
        auto* mapped = static_cast<u32*>(Get(device->mapMemory(*memory, 0, VK_WHOLE_SIZE)));
        std::ranges::copy(words, mapped);

        std::array<vk::DescriptorSetLayoutBinding, 3> bindings;
        std::array<vk::DescriptorBufferInfo, 3> ranges;
        for (u32 i = 0; i < 3; ++i) {
            bindings[i] = {.binding = i,
                           .descriptorType = vk::DescriptorType::eStorageBuffer,
                           .descriptorCount = 1,
                           .stageFlags = vk::ShaderStageFlagBits::eCompute};
            ranges[i] = {.buffer = *buffer, .offset = size * i, .range = size};
        }
        const auto set_layout = Get(device->createDescriptorSetLayoutUnique(
            {.bindingCount = 3, .pBindings = bindings.data()}));
        const auto layout = Get(device->createPipelineLayoutUnique(
            {.setLayoutCount = 1, .pSetLayouts = &*set_layout}));
        const vk::DescriptorPoolSize pool_size{vk::DescriptorType::eStorageBuffer, 3};
        const auto pool = Get(device->createDescriptorPoolUnique(
            {.maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &pool_size}));
        const auto set = Get(device->allocateDescriptorSets(
            {.descriptorPool = *pool, .descriptorSetCount = 1, .pSetLayouts = &*set_layout}))[0];
        device->updateDescriptorSets(
            vk::WriteDescriptorSet{.dstSet = set,
                                   .descriptorCount = 3,
                                   .descriptorType = vk::DescriptorType::eStorageBuffer,
                                   .pBufferInfo = ranges.data()},
            {});
        const auto module_ = Get(device->createShaderModuleUnique(
            {.codeSize = code.size() * 4, .pCode = code.data()}));
        const auto pipeline = Get(device->createComputePipelineUnique(
            {}, {.stage = {.stage = vk::ShaderStageFlagBits::eCompute, .module = *module_, .pName = "main"},
                 .layout = *layout}));
        const auto commands = Get(device->createCommandPoolUnique({.queueFamilyIndex = 0}));
        const auto list = Get(device->allocateCommandBuffersUnique(
            {.commandPool = *commands, .commandBufferCount = 1}));
        Require(list[0]->begin(vk::CommandBufferBeginInfo{}) == vk::Result::eSuccess, "begin");
        list[0]->bindPipeline(vk::PipelineBindPoint::eCompute, *pipeline);
        list[0]->bindDescriptorSets(vk::PipelineBindPoint::eCompute, *layout, 0, set, {});
        list[0]->dispatch(u32(words.size()), 1, 1);
        const vk::MemoryBarrier barrier{.srcAccessMask = vk::AccessFlagBits::eShaderWrite,
                                        .dstAccessMask = vk::AccessFlagBits::eHostRead};
        list[0]->pipelineBarrier(vk::PipelineStageFlagBits::eComputeShader,
                                 vk::PipelineStageFlagBits::eHost, {}, barrier, {}, {});
        Require(list[0]->end() == vk::Result::eSuccess, "end");
        const auto queue = device->getQueue(0, 0);
        Require(queue.submit(vk::SubmitInfo{.commandBufferCount = 1, .pCommandBuffers = &*list[0]}) ==
                    vk::Result::eSuccess, "submit");
        Require(queue.waitIdle() == vk::Result::eSuccess, "wait");
        return {mapped + size / 4, mapped + size / 4 * 2};
    }
};

void CheckGpu() {
    // Every value in every component beside three unrelated bytes, then random words.
    std::vector<u32> words;
    for (u32 component = 0; component < 4; ++component) {
        for (u32 value = 0; value < 256; ++value) {
            const u32 others = (value * 0x9e3779b1u + component) & ~(0xffu << (component * 8));
            words.push_back(others | value << (component * 8));
        }
    }
    words.push_back(0);
    words.push_back(~0u);
    std::mt19937 random{22};
    while (words.size() < Words) {
        words.push_back(random());
    }
    Gpu gpu;
    for (const bool half : {false, true}) {
        for (const bool candidate : {false, true}) {
            const auto got = gpu.Run(Emit(candidate, half), words);
            u32 nearest = 0, below = 0, quotient = 0;
            for (u32 i = 0; i < got.size(); ++i) {
                const u32 byte = words[i / 4] >> (i % 4 * 8) & 0xff;
                const auto is = [&](float expected) { return got[i] == std::bit_cast<u32>(expected); };
                nearest += is(float(byte) * std::bit_cast<float>(Scale));
                below += is(float(byte) * std::bit_cast<float>(Scale - 1));
                quotient += is(float(byte) / 255.f);
            }
            std::printf("%s, %s floats: %zu components, equal to byte*0x3b808081 %u, "
                        "byte*0x3b808080 %u, byte/255 rounded %u\n",
                        candidate ? "candidate" : "original ", half ? "half" : "full", got.size(),
                        nearest, below, quotient);
            if (candidate) {
                Require(nearest == got.size(), "candidate decode differs from the reference");
                Require(got[1024 * 4] == 0 && got[1025 * 4] == std::bit_cast<u32>(1.f),
                        "endpoints must be exactly 0 and 1");
            }
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        CheckInstructions(false);
        CheckInstructions(true);
        if (argc > 1 && std::string(argv[1]) == "--gpu") {
            CheckGpu();
        } else if (argc > 1) {
            std::filesystem::create_directories(argv[1]);
            for (const bool half : {false, true}) {
                for (const bool candidate : {false, true}) {
                    const auto code = Emit(candidate, half);
                    const auto name = std::string(half ? "half" : "full") + (candidate ? "-n1.spv" : "-original.spv");
                    std::ofstream out(std::filesystem::path(argv[1]) / name, std::ios::binary);
                    out.write(reinterpret_cast<const char*>(code.data()), code.size() * 4);
                    Require(bool(out), "could not write " + name);
                }
            }
        }
        std::puts("unorm-decode-test: OK");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "unorm-decode-test: %s\n", error.what());
        return 1;
    }
}
