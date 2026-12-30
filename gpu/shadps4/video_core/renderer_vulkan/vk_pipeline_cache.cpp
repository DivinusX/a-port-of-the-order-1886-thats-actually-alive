// SPDX-FileCopyrightText: Copyright 2024-2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_set>
#include <xxhash.h>
#include "ps4_assert_recover.h"
#include "ps4_threads.h"

#include "common/hash.h"
#include "common/thread.h"
#include "common/io_file.h"
#include "common/path_util.h"
#include "core/debug_state.h"
#include "core/emulator_settings.h"
#include "core/memory.h"
#include "shader_recompiler/backend/spirv/emit_spirv.h"
#include "shader_recompiler/frontend/fetch_shader.h"
#include "shader_recompiler/info.h"
#include "shader_recompiler/recompiler.h"
#include "shader_recompiler/runtime_info.h"
#include "ps4_settings.h"
#include "video_core/amdgpu/liverpool.h"
#include "video_core/cache_storage.h"
#include "video_core/page_manager.h"
#include "video_core/renderer_vulkan/vk_shader_lookahead.h"
#include "video_core/renderer_vulkan/liverpool_to_vk.h"
#include "video_core/renderer_vulkan/vk_depth_stencil_state.h"
#include "video_core/renderer_vulkan/motion_history.h"
#include "video_core/renderer_vulkan/vk_draw_prep.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_pipeline_serialization.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"

namespace Vulkan {

using Shader::HwStage;
using Shader::Output;
using Shader::SwStage;

struct TableCheck {
    enum State : u32 { Waiting, Read, Unreadable, Watched };
    std::array<u32, Shader::NUM_USER_DATA_REGS> user_data{};
    std::vector<u32> flat;
    Shader::PFN_SrtWalker walker = nullptr;
    std::atomic<u32> state{Waiting};
};

struct AsyncShaderCompilation {
    AsyncJob<std::shared_ptr<AsyncShaderCompilation>> job;
    Shader::Info info;
    Shader::RuntimeInfo runtime{}, asked{};
    std::vector<u32> code, user_data, geometry_code, binary;
    std::unique_ptr<Shader::Pools> pools;
    CompilerPool<Shader::Pools>* pool_cache{};
    Shader::AnalysisPtr analysis;
    std::optional<Shader::IR::Program> ir;
    TableCheck tables;
    Shader::Info::MappingAnswers mapping;
    Shader::StageSpecialization spec;
    Shader::Gcn::FetchShaderSnapshot fetch;
    Shader::Backend::Bindings binding;
    vk::Device device;
    vk::ShaderModule module{};
    u64 analysis_ns = 0;
    u64 walker_patches = 0;
    size_t permutation{};
    bool initial{};
    ~AsyncShaderCompilation() {
        analysis.reset();
        ir.reset();
        if (pools) {
            pool_cache->Recycle(std::move(pools));
        }
        if (module) {
            device.destroyShaderModule(module);
        }
    }
};

struct AsyncGraphicsCompilation {
    AsyncJob<std::shared_ptr<AsyncGraphicsCompilation>> job;
    PipelineSelection selection;
    std::array<std::unique_ptr<Shader::Info>, MaxShaderStages> infos;
    std::array<std::vector<u32>, MaxShaderStages> user_data;
    std::array<Shader::Gcn::FetchShaderSnapshot, MaxShaderStages> fetch;
    std::array<const Shader::Info*, MaxShaderStages> live_infos;
    GraphicsPipeline::SerializationSupport data;
    std::unique_ptr<GraphicsPipeline> pipeline;
    bool failure_logged = false;
};

constexpr static auto SpirvVersion1_6 = 0x00010600U;

constexpr static std::array DescriptorHeapSizes = {
    vk::DescriptorPoolSize{vk::DescriptorType::eUniformBuffer, 512},
    vk::DescriptorPoolSize{vk::DescriptorType::eStorageBuffer, 8192},
    vk::DescriptorPoolSize{vk::DescriptorType::eSampledImage, 8192},
    vk::DescriptorPoolSize{vk::DescriptorType::eStorageImage, 1024},
    vk::DescriptorPoolSize{vk::DescriptorType::eSampler, 1024},
};

static u32 MapOutputs(std::span<Shader::OutputMap, 3> outputs, const AmdGpu::VsOutputControl& ctl) {
    u32 num_outputs = 0;

    if (ctl.vs_out_misc_enable) {
        auto& misc_vec = outputs[num_outputs++];
        misc_vec[0] = ctl.use_vtx_point_size ? Output::PointSize : Output::None;
        misc_vec[1] = ctl.use_vtx_edge_flag
                          ? Output::EdgeFlag
                          : (ctl.use_vtx_gs_cut_flag ? Output::GsCutFlag : Output::None);
        misc_vec[2] =
            ctl.use_vtx_kill_flag
                ? Output::KillFlag
                : (ctl.use_vtx_render_target_idx ? Output::RenderTargetIndex : Output::None);
        misc_vec[3] = ctl.use_vtx_viewport_idx ? Output::ViewportIndex : Output::None;
    }

    if (ctl.vs_out_ccdist0_enable) {
        auto& ccdist0 = outputs[num_outputs++];
        ccdist0[0] = ctl.IsClipDistEnabled(0)
                         ? Output::ClipDist0
                         : (ctl.IsCullDistEnabled(0) ? Output::CullDist0 : Output::None);
        ccdist0[1] = ctl.IsClipDistEnabled(1)
                         ? Output::ClipDist1
                         : (ctl.IsCullDistEnabled(1) ? Output::CullDist1 : Output::None);
        ccdist0[2] = ctl.IsClipDistEnabled(2)
                         ? Output::ClipDist2
                         : (ctl.IsCullDistEnabled(2) ? Output::CullDist2 : Output::None);
        ccdist0[3] = ctl.IsClipDistEnabled(3)
                         ? Output::ClipDist3
                         : (ctl.IsCullDistEnabled(3) ? Output::CullDist3 : Output::None);
    }

    if (ctl.vs_out_ccdist1_enable) {
        auto& ccdist1 = outputs[num_outputs++];
        ccdist1[0] = ctl.IsClipDistEnabled(4)
                         ? Output::ClipDist4
                         : (ctl.IsCullDistEnabled(4) ? Output::CullDist4 : Output::None);
        ccdist1[1] = ctl.IsClipDistEnabled(5)
                         ? Output::ClipDist5
                         : (ctl.IsCullDistEnabled(5) ? Output::CullDist5 : Output::None);
        ccdist1[2] = ctl.IsClipDistEnabled(6)
                         ? Output::ClipDist6
                         : (ctl.IsCullDistEnabled(6) ? Output::CullDist6 : Output::None);
        ccdist1[3] = ctl.IsClipDistEnabled(7)
                         ? Output::ClipDist7
                         : (ctl.IsCullDistEnabled(7) ? Output::CullDist7 : Output::None);
    }

    return num_outputs;
}

const Shader::RuntimeInfo& PipelineCache::BuildRuntimeInfo(PipelineSelection& sel, HwStage stage,
                                                             SwStage l_stage) {
    auto& info = sel.runtime_infos[u32(l_stage)];
    const auto& regs = (*sel.regs);
    const auto BuildCommon = [&](const auto& program) {
        info.props.num_user_data = program.settings.num_user_regs;
        info.props.num_input_vgprs = program.settings.vgpr_comp_cnt;
        info.props.num_allocated_vgprs = program.NumVgprs();
        info.props.fp_denorm_mode32 = program.settings.fp_denorm_mode32;
        info.props.fp_denorm_mode16_64 = program.settings.fp_denorm_mode64;
        info.props.fp_round_mode32 = program.settings.fp_round_mode32;
        info.props.fp_round_mode16_64 = program.settings.fp_round_mode64;
    };
    info.Initialize(stage, l_stage);
    switch (stage) {
    case HwStage::Local: {
        BuildCommon(regs.ls_program);
        Shader::TessellationDataConstantBuffer tess_constants{};
        const auto* hull_info = sel.infos[u32(SwStage::TessellationControl)];
        hull_info->ReadTessConstantBuffer(tess_constants);
        info.hw.ls.ls_stride = tess_constants.ls_stride;
        break;
    }
    case HwStage::Hull:
        BuildCommon(regs.hs_program);
        break;
    case HwStage::Export:
        BuildCommon(regs.es_program);
        info.hw.es.vertex_data_size = regs.vgt_esgs_ring_itemsize;
        break;
    case HwStage::Geometry: {
        BuildCommon(regs.gs_program);
        info.hw.gs.num_outputs = MapOutputs(info.hw.gs.outputs, regs.vs_output_control);
        info.hw.gs.output_vertices = regs.vgt_gs_max_vert_out;
        info.hw.gs.num_invocations =
            regs.vgt_gs_instance_cnt.IsEnabled() ? regs.vgt_gs_instance_cnt.count : 1;
        if (regs.stage_enable.raw == AmdGpu::ShaderStageEnable::LsHsEsGs) {
            info.hw.gs.in_primitive = [&]() {
                switch (regs.tess_config.topology) {
                case AmdGpu::TessellationTopology::Point:
                    return AmdGpu::PrimitiveType::PointList;
                case AmdGpu::TessellationTopology::Line:
                    return AmdGpu::PrimitiveType::LineList;
                case AmdGpu::TessellationTopology::TriangleCw:
                case AmdGpu::TessellationTopology::TriangleCcw:
                    return AmdGpu::PrimitiveType::TriangleList;
                default:
                    UNREACHABLE();
                }
            }();
        } else {
            info.hw.gs.in_primitive = regs.primitive_type;
        }
        for (u32 stream_id = 0; stream_id < Shader::GsMaxOutputStreams; ++stream_id) {
            info.hw.gs.out_primitive[stream_id] =
                regs.vgt_gs_out_prim_type.GetPrimitiveType(stream_id);
        }
        info.hw.gs.in_vertex_data_size = regs.vgt_esgs_ring_itemsize;
        info.hw.gs.out_vertex_data_size = regs.vgt_gs_vert_itemsize[0];
        info.hw.gs.mode = regs.vgt_gs_mode.mode;
        const auto params_vc = AmdGpu::GetParams(regs.vs_program);
        info.hw.gs.vs_copy = params_vc.code;
        info.hw.gs.vs_copy_hash = params_vc.hash;
        DumpShader(info.hw.gs.vs_copy, info.hw.gs.vs_copy_hash, Shader::HwStage::Vertex, 0,
                   "copy.bin");
        break;
    }
    case HwStage::Vertex: {
        BuildCommon(regs.vs_program);
        info.hw.vs.user_clip_plane_mask = regs.clipper_control.user_clip_plane_enable;
        info.hw.vs.num_outputs = MapOutputs(info.hw.vs.outputs, regs.vs_output_control);
        info.hw.vs.emulate_depth_negative_one_to_one =
            !instance.IsDepthClipControlSupported() &&
            regs.clipper_control.clip_space == AmdGpu::ClipSpace::MinusWToW;
        info.hw.vs.clip_disable = regs.IsClipDisabled();
        info.hw.vs.motion_vectors = sel.motion;
        break;
    }
    case HwStage::Fragment: {
        BuildCommon(regs.ps_program);
        info.hw.fs.en_flags = regs.ps_input_ena;
        info.hw.fs.addr_flags = regs.ps_input_addr;
        info.hw.fs.num_inputs = regs.num_interp;
        info.hw.fs.front_face_all_bits = regs.barycentric_control.front_face_all_bits;
        info.hw.fs.num_samples =
            regs.ps_input_addr.sample_coverage_ena && regs.ps_input_ena.sample_coverage_ena
                ? regs.aa_config.NumSamples()
                : 1;
        info.hw.fs.z_export_format = regs.z_export_format;
        info.hw.fs.motion_vectors = sel.motion;
        u8 stencil_ref_export_enable = regs.depth_shader_control.stencil_op_val_export_enable |
                                       regs.depth_shader_control.stencil_test_val_export_enable;
        info.hw.fs.mrtz_mask = regs.depth_shader_control.z_export_enable |
                               (stencil_ref_export_enable << 1) |
                               (regs.depth_shader_control.mask_export_enable << 2) |
                               (regs.depth_shader_control.coverage_to_mask_enable << 3);
        const auto& cb0_blend = regs.blend_control[0];
        if (cb0_blend.enable) {
            info.hw.fs.dual_source_blending =
                LiverpoolToVK::IsDualSourceBlendFactor(cb0_blend.color_dst_factor) ||
                LiverpoolToVK::IsDualSourceBlendFactor(cb0_blend.color_src_factor);
            if (cb0_blend.separate_alpha_blend) {
                info.hw.fs.dual_source_blending |=
                    LiverpoolToVK::IsDualSourceBlendFactor(cb0_blend.alpha_dst_factor) ||
                    LiverpoolToVK::IsDualSourceBlendFactor(cb0_blend.alpha_src_factor);
            }
        } else {
            info.hw.fs.dual_source_blending = false;
        }
        const auto& ps_inputs = regs.ps_inputs;
        for (u32 i = 0; i < regs.num_interp; i++) {
            info.hw.fs.inputs[i] = {
                .param_index = u8(ps_inputs[i].input_offset),
                .is_default = bool(ps_inputs[i].use_default),
                .is_flat = bool(ps_inputs[i].flat_shade),
                .default_value = u8(ps_inputs[i].default_value),
            };
        }
        for (u32 i = 0; i < Shader::MaxColorBuffers; i++) {
            info.hw.fs.color_buffers[i] = sel.graphics_key.color_buffers[i];
        }
        // Lowered user clip planes ride the same emulation path as guest-exported distances, so
        // the fragment side arms whenever the hardware vertex stage lowers them, keeping its input
        // locations in sync with the shifted vertex outputs.
        const bool lowers_user_clip_planes =
            regs.clipper_control.user_clip_plane_enable &&
            !regs.stage_enable.IsStageEnabled(static_cast<u32>(HwStage::Geometry));
        info.hw.fs.clip_distance_emulation =
            ((regs.vs_output_control.clip_distance_enable &&
              !regs.stage_enable.IsStageEnabled(static_cast<u32>(HwStage::Local))) ||
             lowers_user_clip_planes) &&
            profile.needs_clip_distance_emulation;
        break;
    }
    case HwStage::Compute: {
        const auto& cs_pgm = liverpool->GetCsRegs();
        info.props.num_user_data = cs_pgm.settings.num_user_regs;
        info.props.num_allocated_vgprs = cs_pgm.settings.num_vgprs * 4;
        info.props.fp_denorm_mode32 = cs_pgm.settings.fp_denorm_mode32;
        info.props.fp_denorm_mode16_64 = cs_pgm.settings.fp_denorm_mode64;
        info.props.fp_round_mode32 = cs_pgm.settings.fp_round_mode32;
        info.props.fp_round_mode16_64 = cs_pgm.settings.fp_round_mode64;
        info.hw.cs.workgroup_size = {cs_pgm.num_thread_x.full, cs_pgm.num_thread_y.full,
                                     cs_pgm.num_thread_z.full};
        info.hw.cs.tgid_enable = {cs_pgm.IsTgidEnabled(0), cs_pgm.IsTgidEnabled(1),
                                  cs_pgm.IsTgidEnabled(2)};
        info.hw.cs.shared_memory_size = cs_pgm.SharedMemSize();
        break;
    }
    default:
        break;
    }
    switch (l_stage) {
    case SwStage::Vertex:
        info.sw.vs.step_rate_0 = regs.vgt_instance_step_rate_0;
        info.sw.vs.step_rate_1 = regs.vgt_instance_step_rate_1;
        info.sw.vs.vertex_sgpr_offset = sel.draw_indirect_params.vertex_sgpr_offset;
        info.sw.vs.instance_sgpr_offset = sel.draw_indirect_params.instance_sgpr_offset;
        info.sw.vs.tess_emulated_primitive =
            regs.primitive_type == AmdGpu::PrimitiveType::RectList ||
            regs.primitive_type == AmdGpu::PrimitiveType::QuadList;
        break;
    case SwStage::TessellationControl: {
        info.sw.tcs.num_input_control_points = regs.ls_hs_config.hs_input_control_points;
        info.sw.tcs.num_threads = regs.ls_hs_config.hs_output_control_points;
        info.sw.tcs.tess_type = regs.tess_config.type;
        info.sw.tcs.offchip_lds_enable = regs.hs_program.settings.oc_lds_en;
        break;
    }
    case SwStage::TessellationEval: {
        info.sw.tes.tess_type = regs.tess_config.type;
        info.sw.tes.tess_topology = regs.tess_config.topology;
        info.sw.tes.tess_partitioning = regs.tess_config.partitioning;
        break;
    }
    default:
        break;
    }
    return info;
}

PipelineCache::PipelineCache(const Instance& instance_, Scheduler& scheduler_,
                             AmdGpu::Liverpool* liverpool_, u32 sparse_page_shift)
    : instance{instance_}, scheduler{scheduler_}, liverpool{liverpool_},
      desc_heap{instance, scheduler.GetWorkSemaphore(), DescriptorHeapSizes} {
    sel.regs = &liverpool->regs;
    const auto& vk12_props = instance.GetVk12Properties();
    profile = Shader::Profile{
        .max_viewport_width = instance.GetMaxViewportWidth(),
        .max_viewport_height = instance.GetMaxViewportHeight(),
        .max_shared_memory_size = instance.MaxComputeSharedMemorySize(),
        .supported_spirv = SpirvVersion1_6,
        .subgroup_size = instance.SubgroupSize(),
        .sparse_page_shift = sparse_page_shift,
        .support_int8 = instance.IsShaderInt8Supported(),
        .support_int16 = instance.IsShaderInt16Supported(),
        .support_int64 = instance.IsShaderInt64Supported(),
        .support_float16 = instance.IsShaderFloat16Supported(),
        .support_float64 = instance.IsShaderFloat64Supported(),
        .supports_denorm_behavior_independence =
            vk12_props.denormBehaviorIndependence != vk::ShaderFloatControlsIndependence::eNone,
        .supports_rounding_mode_independence =
            vk12_props.roundingModeIndependence != vk::ShaderFloatControlsIndependence::eNone,
        .support_fp16_denorm_preserve = bool(vk12_props.shaderDenormPreserveFloat16),
        .support_fp16_denorm_flush = bool(vk12_props.shaderDenormFlushToZeroFloat16),
        .support_fp16_round_to_zero = bool(vk12_props.shaderRoundingModeRTZFloat16),
        .support_fp32_denorm_preserve = bool(vk12_props.shaderDenormPreserveFloat32),
        .support_fp32_denorm_flush = bool(vk12_props.shaderDenormFlushToZeroFloat32),
        .support_fp32_round_to_zero = bool(vk12_props.shaderRoundingModeRTZFloat32),
        .support_fp64_denorm_preserve = bool(vk12_props.shaderDenormPreserveFloat64),
        .support_fp64_denorm_flush = bool(vk12_props.shaderDenormFlushToZeroFloat64),
        .support_fp64_round_to_zero = bool(vk12_props.shaderRoundingModeRTZFloat64),
        .support_fp16_signed_zero_inf_nan_preserve =
            bool(vk12_props.shaderSignedZeroInfNanPreserveFloat16),
        .support_fp32_signed_zero_inf_nan_preserve =
            bool(vk12_props.shaderSignedZeroInfNanPreserveFloat32),
        .support_fp64_signed_zero_inf_nan_preserve =
            bool(vk12_props.shaderSignedZeroInfNanPreserveFloat64),
        .supports_image_load_store_lod = instance_.IsImageLoadStoreLodSupported(),
        .supports_native_cube_calc = instance_.IsAmdGcnShaderSupported(),
        .supports_trinary_minmax = instance_.IsAmdShaderTrinaryMinMaxSupported(),
        .supports_buffer_fp32_atomic_min_max =
            instance_.IsShaderAtomicFloatBuffer32MinMaxSupported(),
        .supports_image_fp32_atomic_min_max = instance_.IsShaderAtomicFloatImage32MinMaxSupported(),
        .supports_buffer_int64_atomics = instance_.IsBufferInt64AtomicsSupported(),
        .supports_shared_int64_atomics = instance_.IsSharedInt64AtomicsSupported(),
        .supports_workgroup_explicit_memory_layout =
            instance_.IsWorkgroupMemoryExplicitLayoutSupported(),
        .supports_amd_shader_explicit_vertex_parameter =
            instance_.IsAmdShaderExplicitVertexParameterSupported(),
        .supports_fragment_shader_barycentric = instance_.IsFragmentShaderBarycentricSupported(),
        .supports_shader_subgroup_clock = instance_.IsShaderSubgroupClockSupported(),
        // NVIDIA does not interpolate three equal corner values exactly; AMD does, and The
        // Order packs integers into smooth varyings. With corners available (KHR natively, or
        // emulated by the barycentric GS on GTX 10, issue #26) interpolate by hand there.
        // ORDER1886_PERF_DIAG=...manualinterp exercises the NVIDIA path on any GPU that has
        // the corners (e.g. nobary,manualinterp on AMD behaves like a GTX 10).
        .needs_manual_interpolation = [&] {
            const bool has_corners = !instance.IsAmdShaderExplicitVertexParameterSupported();
            const char* diag = std::getenv("ORDER1886_PERF_DIAG");
            if (diag && std::strstr(diag, "manualinterp")) {
                return has_corners;
            }
            return has_corners && instance.GetDriverID() == vk::DriverId::eNvidiaProprietary;
        }(),
        // Only when nothing else gives exact values; ORDER1886_INTERP_INT_FIX=0/1 overrides.
        .needs_integer_interpolation_fix = [&] {
            if (const char* env = std::getenv("ORDER1886_INTERP_INT_FIX")) {
                return env[0] == '1';
            }
            return false;
        }(),
        .needs_lds_barriers = instance.GetDriverID() == vk::DriverId::eNvidiaProprietary ||
                              instance.GetDriverID() == vk::DriverId::eMesaKosmickrisp,
        .needs_buffer_offsets = instance.StorageMinAlignment() > 4,
        .needs_unorm_fixup = instance.GetDriverID() == vk::DriverId::eMesaKosmickrisp,
        .needs_clip_distance_emulation = instance.GetDriverID() == vk::DriverId::eNvidiaProprietary,
        .supports_shader_stencil_export = instance_.IsShaderStencilExportSupported(),
    };

    auto [cache_result, cache] = instance.GetDevice().createPipelineCacheUnique({});
    ASSERT_MSG(cache_result == vk::Result::eSuccess, "Failed to create pipeline cache: {}",
               vk::to_string(cache_result));
    pipeline_cache = std::move(cache);
    // the compiler threads always exist; Ps4Settings::async_shaders (runtime.ini,
    // ORDER1886_ASYNC_SHADERS) chooses the path at start.
    {
        const auto count = std::clamp(Ps4Threads::Available() / 2, 1u, 6u);
        // shader translation workers: one per idle worker is all QueueShader ever submits.
        const auto capture_count = count;
        for (unsigned i = 0; i < count; ++i) {
            auto [result, worker_cache] = instance.GetDevice().createPipelineCacheUnique({});
            ASSERT_MSG(result == vk::Result::eSuccess, "Failed to create compiler pipeline cache");
            worker_pipeline_caches.push_back(std::move(worker_cache));
        }
        capture_compiler = std::make_unique<AsyncCompiler>(capture_count, capture_count, [](unsigned index) {
            Common::SetCurrentThreadName(("ps4:ShaderCapture" + std::to_string(index)).c_str());
            // Normal, not above: above normal, these (half the hardware threads) preempt the GPU
            // command thread and the game's threads whenever shaders compile (#134).
            Common::SetCurrentThreadPriority(Common::ThreadPriority::Normal);
        });
        compiler = std::make_unique<AsyncCompiler>(count, 64, [](unsigned index) {
            Common::SetCurrentThreadName(("ps4:ShaderCompile" + std::to_string(index)).c_str());
            Common::SetCurrentThreadPriority(Common::ThreadPriority::Low);
        });
        LOG_INFO(Render_Vulkan, "ps4: async graphics compilation ready ({} capture, {} compile workers)",
                 capture_count, count);
        StartLookAhead();
    }
}

PipelineCache::~PipelineCache() {
    StopWarmUp();
    FinishCompilations();
}

// shader/pipeline compile time on the GPU thread, reported by ORDER1886_FRAME_STATS.
std::atomic<u64> g_ps4_compile_ns;
std::atomic<u32> g_ps4_compiles;
std::atomic<u64> g_ps4_capture_ns, g_ps4_async_ns, g_ps4_compile_wait_ns;
std::atomic<u64> g_ps4_snapshot_ns, g_ps4_guest_wait_ns;
std::atomic<u32> g_ps4_pool_reuses;
std::atomic<u32> g_ps4_pending_draws;
std::atomic<u32> g_ps4_waited_draws;
namespace {
// Bounded wait for a draw whose shader or pipeline is still compiling (#61). Skipping such a
// draw is what keeps new effects from freezing the game, but in a cutscene cut it drops whole
// materials for as long as their compile takes: faces drawn without their skin lighting come
// out black, characters and shadows appear late. A handheld APU (ROG Ally Z1 Extreme) compiles
// slowly enough that this lasts long enough to see. The GPU thread now waits for the compile,
// paid from a bucket that holds `capacity` ms and refills at a quarter of real time: a cut can
// spend the whole bucket at once, while waiting can never take more than a quarter of the time
// over a longer stretch. What does not finish within the bucket is skipped as before.
// ORDER1886_COMPILE_WAIT_MS sets the bucket (default 33; 0 restores plain skipping).
// Issue #67: a 100 ms bucket spent at one cut is a visible hitch every time a cutscene changes
// camera on a fresh cache (v0.2.56 measured worst frame 745 -> 1773 ms). 33 ms is one 30 FPS
// frame: a cut costs at most about one extra frame, quick compiles still land on the cut frame,
// slower ones are skipped and appear a frame or two later.
class CompileWaitBudget {
public:
    using Clock = std::chrono::steady_clock;
    std::chrono::nanoseconds Available() {
        const auto now = Clock::now();
        if (capacity.count() == 0) {
            return {};
        }
        tokens = std::min(capacity, tokens + (now - last) / 4);
        last = now;
        return tokens;
    }
    void Spend(std::chrono::nanoseconds spent) {
        tokens = std::max(std::chrono::nanoseconds{0}, tokens - spent);
    }
    /// Matches the 1/4 refill rate above when look-ahead saves command-thread blocking.
    void Compensate(std::chrono::nanoseconds saved) {
        tokens = std::min(capacity, Available() + saved / 4);
    }

private:
    static std::chrono::nanoseconds Capacity() {
        const char* env = std::getenv("ORDER1886_COMPILE_WAIT_MS");
        const long ms = env ? std::strtol(env, nullptr, 10) : 33;
        return std::chrono::milliseconds{std::clamp(ms, 0L, 1000L)};
    }
    std::chrono::nanoseconds capacity = Capacity();
    std::chrono::nanoseconds tokens = capacity;
    Clock::time_point last = Clock::now();
};
CompileWaitBudget compile_wait_budget;

/// Waits for `job` from the budget; true when it finished in time.
template <typename Job>
bool WaitWithinBudget(const Job& job) {
    const auto available = compile_wait_budget.Available();
    if (available.count() <= 0) {
        return false;
    }
    const auto start = CompileWaitBudget::Clock::now();
    const bool done = job.WaitFor(available);
    const auto spent = CompileWaitBudget::Clock::now() - start;
    compile_wait_budget.Spend(spent);
    g_ps4_compile_wait_ns += u64(std::chrono::duration_cast<std::chrono::nanoseconds>(spent).count());
    return done;
}

struct PhaseTimer {
    std::atomic<u64>& counter;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    bool active = true;
    void Stop() {
        if (!active) {
            return;
        }
        counter += u64(std::chrono::duration_cast<std::chrono::nanoseconds>(
                           std::chrono::steady_clock::now() - start).count());
        active = false;
    }
    ~PhaseTimer() { Stop(); }
};
struct CompileTimer {
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    ~CompileTimer() {
        g_ps4_compile_ns += u64(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                   std::chrono::steady_clock::now() - start)
                                   .count());
        ++g_ps4_compiles;
    }
};
} // namespace

bool PipelineCache::QueueShader(Program& program, HwStage stage, SwStage l_stage,
                                 const Shader::ShaderParams& params,
                                 Shader::RuntimeInfo runtime_info,
                                 Shader::Backend::Bindings binding, size_t permutation,
                                 bool initial,
                                 std::optional<Shader::StageSpecialization> specialization) {
    const bool look = look_ahead && initial && stage == HwStage::Fragment && !specialization;
    std::shared_ptr<AsyncShaderCompilation> build;
    if (look && whole_ahead) {
        build = TakePrepared(params, runtime_info, binding);
        if (build && build->module) {
            PublishShader(program, *build);
            return true;
        }
    }
    // Waiting behind another translation would block the GPU thread for all of it; the draw
    // is skipped instead and the shader queued on a later draw.
    if (!capture_compiler->HasIdleWorker()) {
        return false;
    }
    PhaseTimer snapshot{g_ps4_snapshot_ns};
    if (!build && look) {
        build = TakePrepared(params, runtime_info, binding);
    }
    const bool prepared = bool(build);
    if (prepared) {
        Rebind(*build, params);
        build->info.RefreshFlatBuf();
        build->binding = binding;
        build->permutation = permutation;
    } else {
        build = std::make_shared<AsyncShaderCompilation>();
        build->device = instance.GetDevice();
        build->code.assign(params.code.begin(), params.code.end());
        build->user_data.assign(params.user_data.begin(), params.user_data.end());
        build->info = Shader::Info(stage, l_stage, params);
        build->info.user_data = build->user_data;
        build->runtime = runtime_info;
        if (stage == HwStage::Geometry && !runtime_info.hw.gs.vs_copy.empty()) {
            build->geometry_code.assign(runtime_info.hw.gs.vs_copy.begin(), runtime_info.hw.gs.vs_copy.end());
            build->runtime.hw.gs.vs_copy = build->geometry_code;
        }
        build->binding = binding;
        build->permutation = permutation;
        build->initial = initial;
        if (specialization) {
            build->spec = *specialization;
        }
        build->pool_cache = &compiler_pools;
    }
    snapshot.Stop();
    auto guest_reads = std::make_shared<std::promise<void>>();
    auto guest_reads_done = guest_reads->get_future();
    const bool queued = build->job.Start(*capture_compiler, [this, build, prepared, guest_reads] {
        Common::SetCurrentThreadPriority(Common::ThreadPriority::High);
        bool released = false;
        const auto release = [&] {
            if (!released) {
                released = true;
                Common::SetCurrentThreadPriority(Common::ThreadPriority::Low);
                guest_reads->set_value();
            }
        };
        struct Guard {
            const decltype(release)& release;
            ~Guard() { release(); }
        } guard{release};
        PhaseTimer capture{g_ps4_capture_ns};
        if (prepared) {
            capture.Stop();
            release();
            build->ir.emplace(Shader::FinishProgram(std::move(build->analysis), *build->pools, build->runtime, profile));
        } else {
            AcquirePools(*build);
            build->ir.emplace(Shader::TranslateProgram(build->code, *build->pools, build->info,
                                                       build->runtime, profile, [&] {
                build->fetch.Capture(build->info);
                capture.Stop();
                release();
            }));
        }
        Emit(*build);
        return build;
    }, true);
    if (!queued) {
        return false;
    }
    if (!prepared) {
        PhaseTimer waiting{g_ps4_guest_wait_ns};
        guest_reads_done.wait();
    }
    program.pending = std::move(build);
    pending_programs.push_back(&program);
    return true;
}

void PipelineCache::Emit(AsyncShaderCompilation& build) {
    PhaseTimer compile{g_ps4_async_ns};
    Shader::Gcn::ScopedFetchShaderSnapshot fetch{build.fetch};
    if (build.initial) {
        build.spec = Shader::StageSpecialization(build.info, build.runtime, profile, build.binding);
    }
    auto spv = Shader::Backend::SPIRV::EmitSPIRV(profile, build.runtime, *build.ir, build.binding);
    DumpShader(build.code, build.info.pgm_hash, build.info.hw_stage, build.permutation, "bin");
    DumpShader(spv, build.info.pgm_hash, build.info.hw_stage, build.permutation, "spv");
    auto patch = GetShaderPatch(build.info.pgm_hash, build.info.hw_stage, build.permutation, "spv");
    build.module = CompileSPV(patch && EmulatorSettings.IsPatchShaders() ? *patch : spv,
                              instance.GetDevice());
    build.binary = std::move(spv);
    build.ir.reset();
    compiler_pools.Recycle(std::move(build.pools));
}

void PipelineCache::PublishShader(Program& program, AsyncShaderCompilation& build) {
    const auto hash = program.info.pgm_hash;
    const auto perm_hash = HashCombine(hash, build.permutation);
    Vulkan::SetObjectName(instance.GetDevice(), build.module,
                         GetShaderName(build.info.hw_stage, hash, build.permutation));
    RegisterShaderBinary(std::move(build.binary), hash, build.permutation);
    {
        std::unique_lock lock{programs_mutex};
        auto effective_info = std::make_unique<Shader::Info>(std::move(build.info));
        effective_info->user_data = {};
        if (build.initial) {
            program.info = *effective_info;
            program.info.user_data = {};
            program.info_template = std::make_unique<Shader::Info>(program.info);
        }
        build.spec.info = &program.info;
        RegisterShaderMeta(program.info, *effective_info, build.spec.fetch_shader_data, build.spec,
                           perm_hash, build.permutation);
        program.AddPermut(build.module, std::move(build.spec), std::move(effective_info));
        build.module = nullptr;
        program.pending.reset();
    }
}

void PipelineCache::PublishShaders(bool wait) {
    for (size_t i = 0; i < pending_programs.size();) {
        auto* program = pending_programs[i];
        const auto hash = program->info.pgm_hash;
        const auto retire = [&] {
            pending_programs[i] = pending_programs.back();
            pending_programs.pop_back();
        };
        auto build = program->pending;
        if (wait) {
            build->job.Wait();
        }
        auto result = build->job.Poll();
        if (!result) {
            if (build->job.Failed()) {
                if (build->initial) {
                    program->compilation_failed = true;
                } else {
                    build->spec.info = &program->info;
                    program->failed_permutations.push_back(std::move(build->spec));
                }
                program->pending.reset();
                LOG_ERROR(Render_Vulkan, "ps4: shader {:#x}/{} compilation failed: {}", hash,
                          build->permutation, build->job.Error());
                retire();
            } else {
                ++i;
            }
            continue;
        }
        PublishShader(*program, *build);
        retire();
    }
}

void PipelineCache::PublishGraphics(bool wait) {
    for (auto it = pending_graphics.begin(); it != pending_graphics.end();) {
        auto build = it.value();
        if (wait) {
            build->job.Wait();
        }
        auto result = build->job.Poll();
        if (!result) {
            if (build->job.Failed() && !build->failure_logged) {
                LOG_ERROR(Render_Vulkan, "ps4: pipeline {:#x} compilation failed: {}",
                          std::hash<GraphicsPipelineKey>{}(it.key()), build->job.Error());
                build->failure_logged = true;
            }
            ++it;
            continue;
        }
        const auto key = it.key();
        if (!build->pipeline || !build->pipeline->Handle()) {
            if (build->pipeline && build->pipeline->OutOfDeviceMemory() && reclaim_device_memory) {
                reclaim_device_memory();
                Shader::Gcn::ScopedFetchShaderSnapshot snapshot{build->fetch[u32(SwStage::Vertex)]};
                auto& s = build->selection;
                build->pipeline = std::make_unique<GraphicsPipeline>(
                    instance, scheduler, desc_heap, profile, s.graphics_key, *pipeline_cache,
                    s.infos, s.runtime_infos, s.fetch_shader, s.modules, build->data, false, false);
            } else {
                LOG_ERROR(Render_Vulkan, "ps4: pipeline {:#x} produced no handle",
                          std::hash<GraphicsPipelineKey>{}(key));
                it = pending_graphics.erase(it);
                continue;
            }
        }
        build->pipeline->PublishStages(build->live_infos);
        RegisterPipelineData(key, std::hash<GraphicsPipelineKey>{}(key), build->data);
        graphics_pipelines.emplace(key, std::move(build->pipeline));
        ++num_new_pipelines;
        it = pending_graphics.erase(it);
    }
}

void PipelineCache::FinishCompilations() {
    if (look_ahead) {
        look_ahead->Stop();
    }
    if (compiler) {
        capture_compiler->Stop();
        compiler->Stop();
        PublishShaders(true);
        PublishGraphics(true);
        std::vector<vk::PipelineCache> sources;
        for (const auto& cache : worker_pipeline_caches) {
            sources.push_back(*cache);
        }
        const auto result = instance.GetDevice().mergePipelineCaches(*pipeline_cache, sources);
        if (result != vk::Result::eSuccess) {
            LOG_ERROR(Render_Vulkan, "ps4: compiler cache merge failed: {}", vk::to_string(result));
        }
    }
}

bool PipelineCache::AsyncCompilation() const {
    return compiler && Ps4Settings::Get().async_shaders.load(std::memory_order_relaxed);
}

void PipelineCache::SeedWorkerCaches() {
    if (!compiler || worker_caches_seeded) {
        return;
    }
    for (const auto& cache : worker_pipeline_caches) {
        const auto result = instance.GetDevice().mergePipelineCaches(*cache, *pipeline_cache);
        ASSERT_MSG(result == vk::Result::eSuccess, "Failed to seed compiler pipeline cache");
    }
    worker_caches_seeded = true;
}

void PipelineCache::ReportCompilerStats() {
    if (compiler) {
        std::printf("Compiler stats: capture queue %zu, compile queue %zu; queue waits: capture "
                    "%.1f ms, compile %.1f ms; pools retained %zu, reused %u\n",
                    capture_compiler->Depth(), compiler->Depth(),
                    capture_compiler->QueueWaitNs() / 1e6, compiler->QueueWaitNs() / 1e6,
                    compiler_pools.Retained(), g_ps4_pool_reuses.exchange(0));
    }
}

namespace {

bool TryGetShaderParamsSpeculative(const AmdGpu::ShaderProgram& pgm,
                                   std::optional<Shader::ShaderParams>& out_params) {
    sigjmp_buf recover;
    sigjmp_buf* const prev = runtime_fault_recover;
    if (sigsetjmp(recover, 1)) {
        runtime_fault_recover = prev;
        return false;
    }
    Ps4AssertRecover::ScopedFaultRecover guard(&recover);
    const auto params = AmdGpu::GetParams(pgm);
    out_params.emplace(params);
    return true;
}

bool TryRunSrtWalkerSpeculative(const Shader::Info& info, u32* flat_dst) {
    if (!info.srt_info.walker_func) {
        return true;
    }
    sigjmp_buf recover;
    sigjmp_buf* const prev = runtime_fault_recover;
    if (sigsetjmp(recover, 1)) {
        runtime_fault_recover = prev;
        return false;
    }
    Ps4AssertRecover::ScopedFaultRecover guard(&recover);
    info.srt_info.walker_func(info.user_data.data(), flat_dst);
    return true;
}

bool TryRefreshFlatBufSpeculative(Shader::Info& info) {
    info.flattened_ud_buf.resize(info.srt_info.flattened_bufsize_dw);
    if (info.user_data.size() > Shader::NUM_USER_DATA_REGS) {
        return false;
    }
    std::memcpy(info.flattened_ud_buf.data(), info.user_data.data(), info.user_data.size_bytes());
    return TryRunSrtWalkerSpeculative(info, info.flattened_ud_buf.data());
}

bool TryCopyFetchShaderWordsSpeculative(const Shader::Info& info, u32* out_words,
                                        size_t max_words, size_t& out_copied) {
    const u32* code = Shader::Gcn::GetFetchShaderCode(info, info.fetch_shader_sgpr_base);
    if (!code) {
        return false;
    }
    sigjmp_buf recover;
    sigjmp_buf* const prev = runtime_fault_recover;
    volatile size_t copied = 0;
    if (sigsetjmp(recover, 1)) {
        runtime_fault_recover = prev;
        out_copied = copied;
        return copied > 0;
    }
    Ps4AssertRecover::ScopedFaultRecover guard(&recover);
    while (copied < max_words) {
        const u32 word = code[copied];
        out_words[copied] = word;
        copied = copied + 1;
        if ((word & 0xFF80FF00u) == 0xBE802000u) {
            break;
        }
    }
    out_copied = copied;
    return copied > 0;
}

bool TryReadFetchSharpsSpeculative(const Shader::Info& info,
                                   const Shader::Gcn::FetchShaderData& fetch,
                                   std::array<AmdGpu::Buffer, 32>& out_buffers) {
    if (fetch.attributes.size() > out_buffers.size()) {
        return false;
    }
    sigjmp_buf recover;
    sigjmp_buf* const prev = runtime_fault_recover;
    if (sigsetjmp(recover, 1)) {
        runtime_fault_recover = prev;
        return false;
    }
    Ps4AssertRecover::ScopedFaultRecover guard(&recover);
    for (size_t i = 0; i < fetch.attributes.size(); ++i) {
        out_buffers[i] = fetch.attributes[i].GetSharp(info);
    }
    return true;
}

} // namespace

bool PipelineCache::PrepareGraphicsPipeline(PipelineSelection& worker_sel) {
    // Tessellation, geometry (EsGs copy shader), and non-dynamic vertex input paths read extra
    // guest memory at selection time: leave them to the GPU thread.
    if (worker_sel.regs->stage_enable.hs_en || worker_sel.regs->stage_enable.gs_en ||
        !instance.IsVertexInputDynamicState()) {
        return false;
    }
    return RefreshGraphicsKey(worker_sel) && !worker_sel.worker->failed;
}

const GraphicsPipeline* PipelineCache::TryPreparedPipeline(const PreparedDraw& prepared) {
    if (prepared.state.load(std::memory_order_acquire) != PreparedDraw::Ready ||
        prepared.reg_checksum != liverpool->gfx_reg_checksum) {
        return nullptr;
    }
    if ((mapping_gen && prepared.mapping_gen != mapping_gen->load(std::memory_order_acquire)) ||
        prepared.vm_gen != Core::Memory::Instance()->MappingGeneration()) {
        return nullptr;
    }
    // Same registers; the stage programs and their flattened user data (which also covers
    // everything read from guest memory for the specialization) must match as well. This is
    // the per-stage work GetProgram does on the regular path.
    const auto& regs = liverpool->regs;
    for (u32 i = 0; i < prepared.num_stages; ++i) {
        const auto& stage = prepared.stages[i];
        const auto* pgm = regs.ProgramForStage(static_cast<u32>(stage.hw_stage));
        if (!pgm || !pgm->Address<u32*>()) {
            return nullptr;
        }
        const auto params = AmdGpu::GetParams(*pgm);
        if (params.hash != stage.hash) {
            return nullptr;
        }
        auto& info = *const_cast<Shader::Info*>(stage.info);
        info.pgm_base = params.Base();
        info.user_data = params.user_data;
        info.RefreshFlatBuf();
        if (info.pgm_base != stage.pgm_base || info.flattened_ud_buf.size() != stage.flat_size ||
            std::memcmp(info.flattened_ud_buf.data(), stage.flat,
                        stage.flat_size * sizeof(u32)) != 0) {
            return nullptr;
        }
    }
    const auto it = graphics_pipelines.find(prepared.key);
    if (it == graphics_pipelines.end()) {
        return nullptr;
    }
    const GraphicsPipeline* pipeline = it->second.get();
    const auto* vs_info = pipeline->GetStages()[u32(Shader::SwStage::Vertex)];
    const auto& fetch = pipeline->GetFetchShader();
    if (vs_info && vs_info->has_fetch_shader) {
        if (!fetch || prepared.vertex.fetch_code_size == 0) {
            return nullptr;
        }
        const u32* live_code =
            Shader::Gcn::GetFetchShaderCode(*vs_info, vs_info->fetch_shader_sgpr_base);
        if (live_code != prepared.vertex.fetch_code_addr ||
            fetch->size != prepared.vertex.fetch_code_size ||
            XXH3_64bits(live_code, fetch->size) != prepared.vertex.fetch_code_hash) {
            return nullptr;
        }
    }
    if (prepared.vertex.valid) {
        if (!vs_info || !fetch || fetch->attributes.size() != prepared.vertex.count) {
            return nullptr;
        }
        for (u32 i = 0; i < prepared.vertex.count; ++i) {
            if (!(fetch->attributes[i].GetSharp(*vs_info) == prepared.vertex.buffers[i])) {
                return nullptr;
            }
        }
    }
    return pipeline;
}

const GraphicsPipeline* PipelineCache::GetGraphicsPipeline(const DrawIndirectParams params,
                                                           const PreparedDraw* prepared) {
    SeedWorkerCaches();
    PublishShaders();
    PublishGraphics();
    PumpWarmUp();
    used_prepared = nullptr;
    if (prepared) {
        if (const auto* pipeline = TryPreparedPipeline(*prepared)) {
            used_prepared = prepared;
            return pipeline;
        }
    }
    sel.draw_indirect_params = params;
    sel.waiting_shaders.clear();
    bool key_ready = RefreshGraphicsKey(sel);
    bool waited = false;
    // Wait for the draw's shader translations from the budget (#61). Stages are looked up one
    // after the other and a new one is queued only on lookup, so a draw with several new
    // shaders takes a few rounds.
    for (int round = 0; !key_ready && sel.compilation_pending && !sel.waiting_shaders.empty() &&
                        round < 4;
         ++round) {
        const auto waiting = std::move(sel.waiting_shaders);
        const bool finished = std::ranges::all_of(
            waiting, [](const auto& build) { return WaitWithinBudget(build->job); });
        if (!finished) {
            break;
        }
        waited = true;
        PublishShaders();
        key_ready = RefreshGraphicsKey(sel);
    }
    if (!key_ready) {
        if (sel.compilation_pending) {
            ++g_ps4_pending_draws;
        }
        return nullptr;
    }
    if (AsyncCompilation() && !sel.regs->stage_enable.hs_en && !EmulatorSettings.IsShaderCollect()) {
        const auto found = graphics_pipelines.find(sel.graphics_key);
        if (found != graphics_pipelines.end()) {
            g_ps4_waited_draws += waited ? 1 : 0;
            return found->second.get();
        }
        if (!pending_graphics.contains(sel.graphics_key) && compiler->HasCapacity()) {
            PhaseTimer capture{g_ps4_snapshot_ns};
            auto build = std::make_shared<AsyncGraphicsCompilation>();
            build->selection = sel;
            build->selection.regs = nullptr;
            build->selection.waiting_shaders.clear();
            build->live_infos = sel.infos;
            for (u32 i = 0; i < MaxShaderStages; ++i) {
                if (sel.infos[i]) {
                    build->infos[i] = std::make_unique<Shader::Info>(*sel.infos[i]);
                    build->user_data[i].assign(sel.infos[i]->user_data.begin(), sel.infos[i]->user_data.end());
                    build->infos[i]->user_data = build->user_data[i];
                    build->selection.infos[i] = build->infos[i].get();
                    build->fetch[i].Capture(*build->infos[i]);
                }
            }
            const bool queued = build->job.Start(*compiler, [this, build] {
                // Only the vertex stage uses fetch-shader guest pointers during pipeline construction.
                Shader::Gcn::ScopedFetchShaderSnapshot snapshot{build->fetch[u32(SwStage::Vertex)]};
                PhaseTimer compile{g_ps4_async_ns};
                auto& s = build->selection;
                build->pipeline = std::make_unique<GraphicsPipeline>(
                    instance, scheduler, desc_heap, profile, s.graphics_key,
                    *worker_pipeline_caches[AsyncCompiler::WorkerIndex()],
                    s.infos, s.runtime_infos, s.fetch_shader, s.modules, build->data, false, true);
                return build;
            });
            if (queued) {
                pending_graphics.emplace(sel.graphics_key, std::move(build));
            }
        }
        // the pipeline compiles on a worker; wait for it from the same budget (#61).
        if (const auto pending = pending_graphics.find(sel.graphics_key);
            pending != pending_graphics.end()) {
            const auto build = pending->second; // PublishGraphics erases the entry
            if (WaitWithinBudget(build->job)) {
                PublishGraphics();
                const auto ready = graphics_pipelines.find(sel.graphics_key);
                if (ready != graphics_pipelines.end()) {
                    ++g_ps4_waited_draws;
                    return ready->second.get();
                }
            }
        }
        ++g_ps4_pending_draws;
        return nullptr;
    }
    const auto [it, is_new] = graphics_pipelines.try_emplace(sel.graphics_key);
    if (is_new) {
        const auto pipeline_hash = std::hash<GraphicsPipelineKey>{}(sel.graphics_key);
        LOG_INFO(Render_Vulkan, "Compiling graphics pipeline {:#x}", pipeline_hash);
        CompileTimer timer;

        GraphicsPipeline::SerializationSupport sdata{};
        const bool allow_oom = static_cast<bool>(reclaim_device_memory);
        it.value() = std::make_unique<GraphicsPipeline>(
            instance, scheduler, desc_heap, profile, sel.graphics_key, *pipeline_cache, sel.infos,
            sel.runtime_infos, sel.fetch_shader, sel.modules, sdata, false, allow_oom);
        if (!it.value()->Handle() && it.value()->OutOfDeviceMemory() && reclaim_device_memory) {
            reclaim_device_memory();
            sdata = {};
            it.value() = std::make_unique<GraphicsPipeline>(
                instance, scheduler, desc_heap, profile, sel.graphics_key, *pipeline_cache,
                sel.infos, sel.runtime_infos, sel.fetch_shader, sel.modules, sdata, false, false);
        }

        RegisterPipelineData(sel.graphics_key, pipeline_hash, sdata);
        ++num_new_pipelines;

        if (EmulatorSettings.IsShaderCollect()) {
            for (auto stage = 0; stage < MaxShaderStages; ++stage) {
                if (sel.infos[stage]) {
                    auto& m = sel.modules[stage];
                    module_related_pipelines[m].emplace_back(sel.graphics_key);
                }
            }
        }
        sel.fetch_shader.reset();
    }
    return it->second.get();
}

const ComputePipeline* PipelineCache::GetComputePipeline() {
    PublishShaders();
    PublishGraphics();
    PumpWarmUp();
    if (!RefreshComputeKey()) {
        return nullptr;
    }
    const auto [it, is_new] = compute_pipelines.try_emplace(compute_key);
    if (is_new) {
        const auto pipeline_hash = std::hash<ComputePipelineKey>{}(compute_key);
        LOG_INFO(Render_Vulkan, "Compiling compute pipeline {:#x}", pipeline_hash);
        CompileTimer timer;

        ComputePipeline::SerializationSupport sdata{};
        const bool allow_oom = static_cast<bool>(reclaim_device_memory);
        it.value() = std::make_unique<ComputePipeline>(instance, scheduler, desc_heap, profile,
                                                       *pipeline_cache, compute_key, *sel.infos[0],
                                                       sel.modules[0], sdata, false, allow_oom);
        if (!it.value()->Handle() && it.value()->OutOfDeviceMemory() && reclaim_device_memory) {
            reclaim_device_memory();
            sdata = {};
            it.value() = std::make_unique<ComputePipeline>(
                instance, scheduler, desc_heap, profile, *pipeline_cache, compute_key,
                *sel.infos[0], sel.modules[0], sdata, false, false);
        }
        RegisterPipelineData(compute_key, sdata);
        ++num_new_pipelines;

        if (EmulatorSettings.IsShaderCollect()) {
            auto& m = sel.modules[0];
            module_related_pipelines[m].emplace_back(compute_key);
        }
    }
    return it->second.get();
}

static void DescribeTargets(const AmdGpu::Regs& regs, GraphicsPipelineKey& key) {
    const bool skip_cb_binding =
        regs.color_control.mode == AmdGpu::ColorControl::OperationMode::Disable;
    for (s32 cb = 0; cb < AmdGpu::NUM_COLOR_BUFFERS && !skip_cb_binding; ++cb) {
        const auto& col_buf = regs.color_buffers[cb];
        if (!col_buf || !regs.color_target_mask.GetMask(cb)) {
            continue;
        }
        auto& color_buffer = key.color_buffers[cb];
        color_buffer.data_format = col_buf.GetDataFmt();
        color_buffer.num_format = col_buf.GetNumberFmt();
        color_buffer.num_conversion = col_buf.GetNumberConversion();
        color_buffer.export_format = regs.color_export_format.GetFormat(cb);
        color_buffer.swizzle = col_buf.Swizzle();
    }
}

bool PipelineCache::RefreshGraphicsKey(PipelineSelection& sel) {
    std::memset(&sel.graphics_key, 0, sizeof(GraphicsPipelineKey));
    const auto& regs = (*sel.regs);
    auto& key = sel.graphics_key;

    // a depth/stencil buffer that cannot affect the draw is not attached: on the PC a
    // smaller one would crop a full-screen pass (eltutz, vk_depth_stencil_state.h).
    const bool db_enabled = GetEffectiveDepthStencilState(regs).needs_attachment;

    key.z_format = db_enabled && regs.depth_buffer.DepthValid()
                       ? regs.depth_buffer.z_info.format
                       : AmdGpu::DepthBuffer::ZFormat::Invalid;
    key.stencil_format = db_enabled && regs.depth_buffer.StencilValid()
                             ? regs.depth_buffer.stencil_info.format
                             : AmdGpu::DepthBuffer::StencilFormat::Invalid;
    key.depth_clamp_enable = !regs.depth_render_override.disable_viewport_clamp;
    key.depth_clip_enable = regs.clipper_control.ZclipEnable();
    key.clip_space = regs.clipper_control.clip_space;
    key.provoking_vtx_last = regs.polygon_control.provoking_vtx_last;
    key.prim_type = regs.primitive_type;
    key.polygon_mode = regs.polygon_control.PolyMode();
    key.patch_control_points =
        regs.stage_enable.hs_en ? regs.ls_hs_config.hs_input_control_points : 0;
    key.logic_op = regs.color_control.rop3;
    key.depth_samples = db_enabled ? regs.depth_buffer.NumSamples() : 1;
    key.num_samples = key.depth_samples;
    key.cb_shader_mask = regs.color_shader_mask;

    const bool skip_cb_binding =
        regs.color_control.mode == AmdGpu::ColorControl::OperationMode::Disable;
    sel.motion = false;

    DescribeTargets(regs, key);

    // Compile and bind shader stages
    if (!RefreshGraphicsStages(sel)) {
        return false;
    }



    // Second pass to mask out render targets not written by shader and fill remaining info
    u8 color_samples = 0;
    bool all_color_samples_same = true;
    for (s32 cb = 0; cb < key.num_color_attachments && !skip_cb_binding; ++cb) {
        const auto& col_buf = regs.color_buffers[cb];
        const u32 target_mask = regs.color_target_mask.GetMask(cb);
        if (!col_buf || !target_mask) {
            continue;
        }
        if ((key.mrt_mask & (1u << cb)) == 0) {
            std::memset(&key.color_buffers[cb], 0, sizeof(Shader::PsColorBuffer));
            continue;
        }

        // Fill color blending information
        if (regs.blend_control[cb].enable && !col_buf.info.blend_bypass) {
            key.blend_controls[cb] = regs.blend_control[cb];
        }

        // Apply swizzle to target mask
        key.write_masks[cb] =
            vk::ColorComponentFlags{key.color_buffers[cb].swizzle.ApplyMask(target_mask)};

        // Fill color samples
        const u8 prev_color_samples = std::exchange(color_samples, col_buf.NumSamples());
        all_color_samples_same &= color_samples == prev_color_samples || prev_color_samples == 0;
        key.color_samples[cb] = color_samples;
        key.num_samples = std::max(key.num_samples, color_samples);
    }

    if (sel.motion) {
        constexpr u32 mv = Shader::MotionVectors::Output;
        key.motion_vectors = 1;
        key.mrt_mask |= 1u << mv;
        key.num_color_attachments = mv + 1;
        auto& color_buffer = key.color_buffers[mv];
        color_buffer.data_format = AmdGpu::DataFormat::Format32_32_32_32;
        color_buffer.num_format = AmdGpu::NumberFormat::Float;
        color_buffer.swizzle = AmdGpu::IdentityMapping;
        key.write_masks[mv] = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                              vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA;
        key.color_samples[mv] = 1;
    }

    // Force mismatched color sample counts to match (VUID-VkRenderingInfo-imageView-09429:
    // VK_AMD_mixed_attachment_samples only allows depth/stencil to differ from color, not color
    // attachments from each other), and force color to match depth when mixed depth is unavailable.
    if (color_samples != 0) {
        const bool depth_mismatch = db_enabled && color_samples != key.depth_samples;
        if (!all_color_samples_same && !instance.IsMixedAnySamplesSupported()) {
            const u8 target_samples = db_enabled ? key.depth_samples : key.num_samples;
            key.color_samples.fill(target_samples);
            key.num_samples = target_samples;
        } else if (all_color_samples_same && depth_mismatch &&
                   !instance.IsMixedDepthSamplesSupported()) {
            key.color_samples.fill(key.depth_samples);
            key.num_samples = key.depth_samples;
        }
    }

    return true;
}

bool PipelineCache::RefreshGraphicsStages(PipelineSelection& sel) {
    const auto& regs = (*sel.regs);
    auto& key = sel.graphics_key;
    sel.fetch_shader = std::nullopt;
    sel.compilation_pending = false;
    sel.waiting_shaders.clear();

    Shader::Backend::Bindings binding{};
    const auto bind_stage = [&](HwStage stage_in, SwStage stage_out) -> bool {
        const auto stage_in_idx = static_cast<u32>(stage_in);
        const auto stage_out_idx = static_cast<u32>(stage_out);
        if (!regs.stage_enable.IsStageEnabled(stage_in_idx)) {
            key.stage_hashes[stage_out_idx] = 0;
            sel.infos[stage_out_idx] = nullptr;
            return false;
        }

        const auto* pgm = regs.ProgramForStage(stage_in_idx);
        if (!pgm || !pgm->Address<u32*>()) {
            key.stage_hashes[stage_out_idx] = 0;
            sel.infos[stage_out_idx] = nullptr;
            return false;
        }

        std::optional<Shader::ShaderParams> params_opt;
        if (sel.worker) {
            if (!TryGetShaderParamsSpeculative(*pgm, params_opt)) {
                sel.worker->failed = true;
                return false;
            }
        } else {
            params_opt.emplace(AmdGpu::GetParams(*pgm));
        }
        const auto& params = *params_opt;
        std::optional<Shader::Gcn::FetchShaderData> fetch_shader_;
        std::tie(sel.infos[stage_out_idx], sel.modules[stage_out_idx], fetch_shader_,
                 key.stage_hashes[stage_out_idx]) =
            GetProgram(sel, stage_in, stage_out, params, binding);
        if (!sel.infos[stage_out_idx]) {
            sel.compilation_pending = true;
            if (!sel.worker) {
                // remember the translation in flight so the draw can wait for it (#61).
                const auto found = program_cache.find(params.hash);
                if (found != program_cache.end() && found->second->pending) {
                    sel.waiting_shaders.push_back(found->second->pending);
                }
            }
            return false;
        }
        if (fetch_shader_) {
            sel.fetch_shader = fetch_shader_;
        }
        return true;
    };

    sel.infos.fill(nullptr);
    sel.modules.fill(nullptr);

    bind_stage(HwStage::Fragment, SwStage::Fragment);
    if (sel.compilation_pending) {
        return false;
    }

    const auto* fs_info = sel.infos[static_cast<u32>(SwStage::Fragment)];
    key.mrt_mask = fs_info ? fs_info->mrt_mask : 0u;
    key.num_color_attachments = std::bit_width(key.mrt_mask);

    switch (regs.stage_enable.raw) {
    case AmdGpu::ShaderStageEnable::VgtStages::EsGs:
        if (!instance.IsGeometryStageSupported()) {
            LOG_WARNING(Render_Vulkan, "Geometry shader stage unsupported, skipping");
            return false;
        }
        if (regs.vgt_gs_mode.onchip || regs.vgt_strmout_config.raw) {
            LOG_WARNING(Render_Vulkan, "Geometry shader features unsupported, skipping");
            return false;
        }
        if (!bind_stage(HwStage::Export, SwStage::Vertex)) {
            return false;
        }
        if (!bind_stage(HwStage::Geometry, SwStage::Geometry)) {
            return false;
        }
        break;
    case AmdGpu::ShaderStageEnable::VgtStages::LsHs:
        if (!instance.IsTessellationSupported()) {
            return false;
        }
        if (!bind_stage(HwStage::Hull, SwStage::TessellationControl)) {
            return false;
        }
        if (!bind_stage(HwStage::Vertex, SwStage::TessellationEval)) {
            return false;
        }
        if (!bind_stage(HwStage::Local, SwStage::Vertex)) {
            return false;
        }
        break;
    case AmdGpu::ShaderStageEnable::VgtStages::LsHsEsGs:
        if (!instance.IsTessellationSupported()) {
            return false;
        }
        if (!instance.IsGeometryStageSupported()) {
            LOG_WARNING(Render_Vulkan, "Geometry shader stage unsupported, skipping");
            return false;
        }
        if (regs.vgt_gs_mode.onchip || regs.vgt_strmout_config.raw) {
            LOG_WARNING(Render_Vulkan, "Geometry shader features unsupported, skipping");
            return false;
        }
        if (!bind_stage(HwStage::Hull, SwStage::TessellationControl)) {
            return false;
        }
        if (!bind_stage(HwStage::Export, SwStage::TessellationEval)) {
            return false;
        }
        if (!bind_stage(HwStage::Local, SwStage::Vertex)) {
            return false;
        }
        if (!bind_stage(HwStage::Geometry, SwStage::Geometry)) {
            return false;
        }
        break;
    case AmdGpu::ShaderStageEnable::VgtStages::Vs:
        bind_stage(HwStage::Vertex, SwStage::Vertex);
        if (sel.compilation_pending) {
            return false;
        }
        break;
    default:
        LOG_WARNING(Render_Vulkan, "unimplemented shader stage {}", (u32)regs.stage_enable.raw);
        return false;
    }

    const auto* vs_info = sel.infos[static_cast<u32>(SwStage::Vertex)];
    if (vs_info && sel.fetch_shader && !instance.IsVertexInputDynamicState()) {
        // Without vertex input dynamic state, the pipeline needs to specialize on format.
        // Stride will still be handled outside the pipeline using dynamic state.
        u32 vertex_binding = 0;
        for (const auto& attrib : sel.fetch_shader->attributes) {
            const auto& buffer = attrib.GetSharp(*vs_info);
            ASSERT_MSG(vertex_binding < MaxVertexBufferCount,
                       "Vertex attribute binding count exceeded limit: {} >= {}", vertex_binding,
                       MaxVertexBufferCount);
            key.vertex_buffer_formats[vertex_binding++] =
                Vulkan::LiverpoolToVK::SurfaceFormat(buffer.GetDataFmt(), buffer.GetNumberFmt());
        }
    }

    return true;
}

bool PipelineCache::RefreshComputeKey() {
    Shader::Backend::Bindings binding{};
    const auto& cs_pgm = liverpool->GetCsRegs();
    const auto cs_params = AmdGpu::GetParams(cs_pgm);
    std::tie(sel.infos[0], sel.modules[0], sel.fetch_shader, compute_key.value) =
        GetProgram(sel, HwStage::Compute, SwStage::Compute, cs_params, binding);
    return sel.infos[0] != nullptr;
}

vk::ShaderModule PipelineCache::CompileModule(Shader::Info& info, Shader::RuntimeInfo& runtime_info,
                                              const std::span<const u32>& code, size_t perm_idx,
                                              Shader::Backend::Bindings& binding) {
    LOG_INFO(Render_Vulkan, "Compiling {} shader {:#x} {}", info.hw_stage, info.pgm_hash,
             perm_idx != 0 ? "(permutation)" : "");
    DumpShader(code, info.pgm_hash, info.hw_stage, perm_idx, "bin");
    CompileTimer timer;

    const auto ir_program = Shader::TranslateProgram(code, pools, info, runtime_info, profile);
    auto spv = Shader::Backend::SPIRV::EmitSPIRV(profile, runtime_info, ir_program, binding);
    DumpShader(spv, info.pgm_hash, info.hw_stage, perm_idx, "spv");

    vk::ShaderModule module;

    auto patch = GetShaderPatch(info.pgm_hash, info.hw_stage, perm_idx, "spv");
    const bool is_patched = patch && EmulatorSettings.IsPatchShaders();
    if (is_patched) {
        LOG_INFO(Loader, "Loaded patch for {} shader {:#x}", info.hw_stage, info.pgm_hash);
        module = CompileSPV(*patch, instance.GetDevice());
    } else {
        module = CompileSPV(spv, instance.GetDevice());
    }

    RegisterShaderBinary(std::move(spv), info.pgm_hash, perm_idx);

    const auto name = GetShaderName(info.hw_stage, info.pgm_hash, perm_idx);
    Vulkan::SetObjectName(instance.GetDevice(), module, name);
    if (EmulatorSettings.IsShaderCollect()) {
        DebugState.CollectShader(name, info.sw_stage, module, spv, code,
                                 patch ? *patch : std::span<const u32>{}, is_patched);
    }
    return module;
}

PipelineCache::Result PipelineCache::GetProgram(PipelineSelection& sel, HwStage hw_stage,
                                                SwStage sw_stage,
                                                const Shader::ShaderParams& params,
                                                Shader::Backend::Bindings& binding) {
    auto runtime_info = BuildRuntimeInfo(sel, hw_stage, sw_stage);
    if (sel.worker) {
        // draw-preparation worker: look up only, with the worker's own Info copy.
        // Guest-memory reads run in POD-only sigsetjmp helpers OUTSIDE programs_mutex so
        // siglongjmp never crosses non-trivial C++ objects or locks and never stalls Stage A.
        auto& worker = *sel.worker;
        const Program* program = nullptr;
        Shader::Info* lookup_info = nullptr;
        bool need_immutable_lookup_walker = false;
        {
            std::shared_lock lk{programs_mutex};
            const auto found_program = program_cache.find(params.hash);
            if (found_program == program_cache.end() || !found_program->second->info_template) {
                worker.failed = true;
                return {};
            }
            program = found_program->second.get();
            auto [it_info, new_info] =
                worker.lookup_infos.try_emplace(program, *program->info_template);
            lookup_info = &it_info->second;
            need_immutable_lookup_walker = new_info && lookup_info->srt_info.walker_func != nullptr;
        }
        auto& info = *lookup_info;
        if (need_immutable_lookup_walker) {
            info.srt_info.walker_func = Shader::GetImmutableSrtWalker(info.srt_info.walker_func);
            if (!info.srt_info.walker_func) {
                worker.lookup_infos.erase(program);
                worker.failed = true;
                return {};
            }
        }
        info.pgm_base = params.Base();
        info.user_data = params.user_data;
        if (!TryRefreshFlatBufSpeculative(info)) {
            worker.failed = true;
            return {};
        }
        Shader::Gcn::FetchShaderSnapshot fetch_snapshot{};
        std::optional<Shader::Gcn::ScopedFetchShaderSnapshot> scoped_fetch;
        if (info.has_fetch_shader) {
            std::array<u32, 512> host_words{};
            size_t copied = 0;
            if (!TryCopyFetchShaderWordsSpeculative(info, host_words.data(), host_words.size(),
                                                    copied)) {
                worker.failed = true;
                return {};
            }
            auto parsed_fetch =
                Shader::Gcn::ParseFetchShaderFromHost({host_words.data(), copied});
            if (!parsed_fetch) {
                worker.failed = true;
                return {};
            }
            std::array<AmdGpu::Buffer, 32> raw_buffers{};
            if (!TryReadFetchSharpsSpeculative(info, *parsed_fetch, raw_buffers)) {
                worker.failed = true;
                return {};
            }
            fetch_snapshot.info = &info;
            fetch_snapshot.buffers.assign(raw_buffers.begin(),
                                          raw_buffers.begin() + parsed_fetch->attributes.size());
            fetch_snapshot.fetch = std::move(parsed_fetch);
            scoped_fetch.emplace(fetch_snapshot);
        }
        const auto spec = Shader::StageSpecialization(info, runtime_info, profile, binding);
        scoped_fetch.reset();

        const Shader::Info* effective_identity = nullptr;
        Shader::Info* effective_info_ptr = nullptr;
        bool need_immutable_effective_walker = false;
        vk::ShaderModule matched_module{};
        std::optional<Shader::Gcn::FetchShaderData> matched_fetch;
        size_t perm_idx = 0;
        {
            std::shared_lock lk{programs_mutex};
            const auto found_program = program_cache.find(params.hash);
            if (found_program == program_cache.end() || found_program->second.get() != program) {
                worker.failed = true;
                return {};
            }
            const auto it = std::ranges::find(program->modules, spec, &Program::Module::spec);
            if (it == program->modules.end()) {
                worker.failed = true;
                return {};
            }
            effective_identity = it->info.get();
            auto [it_effective, new_effective] =
                worker.infos.try_emplace(effective_identity, *it->info_template);
            effective_info_ptr = &it_effective->second;
            need_immutable_effective_walker =
                new_effective && effective_info_ptr->srt_info.walker_func != nullptr;
            matched_module = it->module;
            matched_fetch = it->spec.fetch_shader_data;
            perm_idx = std::distance(program->modules.begin(), it);
        }
        auto& effective_info = *effective_info_ptr;
        if (need_immutable_effective_walker) {
            effective_info.srt_info.walker_func =
                Shader::GetImmutableSrtWalker(effective_info.srt_info.walker_func);
            if (!effective_info.srt_info.walker_func) {
                worker.infos.erase(effective_identity);
                worker.failed = true;
                return {};
            }
        }
        effective_info.pgm_base = params.Base();
        effective_info.user_data = params.user_data;
        if (!TryRefreshFlatBufSpeculative(effective_info)) {
            worker.failed = true;
            return {};
        }
        effective_info.AddBindings(binding);
        worker.stages.push_back(
            {program, effective_identity, params.hash, hw_stage, effective_info.pgm_base,
             &effective_info.flattened_ud_buf});
        return std::make_tuple(&effective_info, matched_module, std::move(matched_fetch),
                               HashCombine(params.hash, perm_idx));
    }

    auto it_pgm = program_cache.find(params.hash); // this thread is the only writer
    const bool compile_async = AsyncCompilation() && hw_stage != HwStage::Compute &&
                               !sel.regs->stage_enable.hs_en &&
                               !EmulatorSettings.IsShaderCollect();
    if (!compile_async && it_pgm != program_cache.end() && it_pgm->second->pending) {
        {
            PhaseTimer waiting{g_ps4_compile_wait_ns};
            it_pgm->second->pending->job.Wait();
        }
        PublishShaders();
    }
    if (!compile_async && it_pgm != program_cache.end() && it_pgm->second->modules.empty() &&
        !it_pgm->second->compilation_failed) {
        std::unique_lock lock{programs_mutex};
        program_cache.erase(it_pgm);
        it_pgm = program_cache.end();
    }
    if (it_pgm == program_cache.end()) {
        auto new_program = std::make_unique<Program>(hw_stage, sw_stage, params);
        if (compile_async) {
            QueueShader(*new_program, hw_stage, sw_stage, params, runtime_info, binding, 0, true);
            std::unique_lock lock{programs_mutex};
            program_cache.emplace(params.hash, std::move(new_program));
            return {};
        }
        auto start = binding;
        const auto module =
            CompileModule(new_program->info, runtime_info, params.code, 0, binding);
        auto spec = Shader::StageSpecialization(new_program->info, runtime_info, profile, start);
        const auto perm_hash = HashCombine(params.hash, 0);

        auto effective_info = std::make_unique<Shader::Info>(new_program->info);
        RegisterShaderMeta(new_program->info, *effective_info, spec.fetch_shader_data, spec, perm_hash, 0);
        new_program->AddPermut(module, std::move(spec), std::move(effective_info));
        new_program->info_template = std::make_unique<Shader::Info>(new_program->info);
        new_program->info_template->user_data = {};
        Program* program = new_program.get();
        {
            std::unique_lock lk{programs_mutex};
            program_cache.emplace(params.hash, std::move(new_program));
        }
        return std::make_tuple(program->modules[0].info.get(), module,
                               program->modules[0].spec.fetch_shader_data,
                               perm_hash);
    }

    auto& program = it_pgm.value();
    if (program->compilation_failed || (program->modules.empty() && program->pending)) {
        return {};
    }
    if (program->modules.empty() && compile_async) {
        QueueShader(*program, hw_stage, sw_stage, params, runtime_info, binding, 0, true);
        return {};
    }
    if (!program->info_template) {
        // Programs loaded by the pipeline cache warm-up get their template on first use.
        std::unique_lock lk{programs_mutex};
        program->info_template = std::make_unique<Shader::Info>(program->info);
        program->info_template->user_data = {};
    }
    auto& info = program->info;
    info.pgm_base = params.Base(); // Needs to be actualized for inline cbuffer address fixup
    info.user_data = params.user_data;
    info.RefreshFlatBuf();
    auto spec = Shader::StageSpecialization(info, runtime_info, profile, binding);

    size_t perm_idx = program->modules.size();
    u64 perm_hash = HashCombine(params.hash, perm_idx);

    vk::ShaderModule module{};

    // consecutive draws of a program almost always use the same permutation.
    auto it = program->last_used < program->modules.size() &&
                      program->modules[program->last_used].spec == spec
                  ? program->modules.begin() + program->last_used
                  : std::ranges::find(program->modules, spec, &Program::Module::spec);
    if (it != program->modules.end()) {
        program->last_used = std::distance(program->modules.begin(), it);
    }
    const bool reuse_module = it != program->modules.end();
    if (!reuse_module) {
        if (program->pending || std::ranges::find(program->failed_permutations, spec) !=
                                    program->failed_permutations.end()) {
            return {};
        }
        if (compile_async) {
            QueueShader(*program, hw_stage, sw_stage, params, runtime_info, binding, perm_idx, false,
                        std::move(spec));
            return {};
        }
        auto new_info = Shader::Info(hw_stage, sw_stage, params);
        module = CompileModule(new_info, runtime_info, params.code, perm_idx, binding);

        auto effective_info = std::make_unique<Shader::Info>(std::move(new_info));
        RegisterShaderMeta(info, *effective_info, spec.fetch_shader_data, spec, perm_hash, perm_idx);
        std::unique_lock lk{programs_mutex};
        program->AddPermut(module, std::move(spec), std::move(effective_info));
    } else {
        module = it->module;
        perm_idx = std::distance(program->modules.begin(), it);
        perm_hash = HashCombine(params.hash, perm_idx);
    }
    auto& effective_info = RefreshPermutationInfo(program->modules[perm_idx], params);
    if (reuse_module) {
        effective_info.AddBindings(binding);
    }
    return std::make_tuple(&effective_info, module,
                           program->modules[perm_idx].spec.fetch_shader_data, perm_hash);
}

std::optional<vk::ShaderModule> PipelineCache::ReplaceShader(vk::ShaderModule module,
                                                             std::span<const u32> spv_code) {
    PublishShaders(true);
    PublishGraphics(true);
    std::optional<vk::ShaderModule> new_module{};
    for (const auto& [_, program] : program_cache) {
        for (auto& m : program->modules) {
            if (m.module == module) {
                const auto& d = instance.GetDevice();
                d.destroyShaderModule(m.module);
                m.module = CompileSPV(spv_code, d);
                new_module = m.module;
            }
        }
    }
    if (module_related_pipelines.contains(module)) {
        auto& pipeline_keys = module_related_pipelines[module];
        for (auto& key : pipeline_keys) {
            if (std::holds_alternative<GraphicsPipelineKey>(key)) {
                auto& graphics_key = std::get<GraphicsPipelineKey>(key);
                graphics_pipelines.erase(graphics_key);
            } else if (std::holds_alternative<ComputePipelineKey>(key)) {
                auto& compute_key = std::get<ComputePipelineKey>(key);
                compute_pipelines.erase(compute_key);
            }
        }
    }
    return new_module;
}

std::string PipelineCache::GetShaderName(Shader::HwStage stage, u64 hash,
                                         std::optional<size_t> perm) {
    if (perm) {
        return fmt::format("{}_{:#018x}_{}", stage, hash, *perm);
    }
    return fmt::format("{}_{:#018x}", stage, hash);
}

void PipelineCache::DumpShader(std::span<const u32> code, u64 hash, Shader::HwStage stage,
                               size_t perm_idx, std::string_view ext) {
    if (!EmulatorSettings.IsDumpShaders()) {
        return;
    }

    using namespace Common::FS;
    const auto dump_dir = GetUserPath(PathType::ShaderDir) / "dumps";
    if (!std::filesystem::exists(dump_dir)) {
        std::filesystem::create_directories(dump_dir);
    }
    const auto filename = fmt::format("{}.{}", GetShaderName(stage, hash, perm_idx), ext);
    const auto file = IOFile{dump_dir / filename, FileAccessMode::Create};
    file.WriteSpan(code);
}

std::optional<std::vector<u32>> PipelineCache::GetShaderPatch(u64 hash, Shader::HwStage stage,
                                                              size_t perm_idx,
                                                              std::string_view ext) {

    using namespace Common::FS;
    const auto patch_dir = GetUserPath(PathType::ShaderDir) / "patch";
    if (!std::filesystem::exists(patch_dir)) {
        std::filesystem::create_directories(patch_dir);
    }
    const auto filename = fmt::format("{}.{}", GetShaderName(stage, hash, perm_idx), ext);
    const auto filepath = patch_dir / filename;
    if (!std::filesystem::exists(filepath)) {
        return {};
    }
    const auto file = IOFile{patch_dir / filename, FileAccessMode::Read};
    std::vector<u32> code(file.GetSize() / sizeof(u32));
    file.Read(code);
    return code;
}
// ---- Native Shader Look-Ahead (vk_shader_lookahead.h) ---------------------------------------------------------------
// Production default: Level 2 enabled, 4 bounded workers, 0.25 compensation factor.
// Rollback override: ORDER1886_SHADER_LOOKAHEAD=0 disables look-ahead (exact v0.2.84 synchronous analysis).

using ShaderTable = ShaderLookAhead<AsyncShaderCompilation>;

void PipelineCache::StartLookAhead() {
    const char* env = std::getenv("ORDER1886_SHADER_LOOKAHEAD");
    const std::string_view setting{env && *env ? env : "2"};
    if (setting == "0") {
        LOG_INFO(Render_Vulkan, "ps4: shader look-ahead disabled (ORDER1886_SHADER_LOOKAHEAD=0)");
        return;
    }
    whole_ahead = setting != "1";
    ShaderTable::Limits limits;
    if (whole_ahead) {
        limits = {.workers = 4,
                  .queued = 512,
                  .prepared = 512,
                  .bytes = 64_MB,
                  .patience = std::chrono::seconds{1},
                  .wait_unbegun = true};
    }
    look_ahead = std::make_unique<ShaderTable>(
        limits,
        ShaderTable::Calls{
            .start = [this](unsigned index) {
                Common::SetCurrentThreadName(("ps4:LookAhead" + std::to_string(index)).c_str());
                Common::SetCurrentThreadPriority(Common::ThreadPriority::Low);
                look_ahead_threads[index] = Common::CurrentThreadId();
                Ps4AssertRecover::instead = Ps4AssertRecover::Throw;
            },
            .prepare = [this](AsyncShaderCompilation& build) { Prepare(build); },
            .after = [this](AsyncShaderCompilation& build) {
                if (!whole_ahead) {
                    ReadTablesAhead(build.tables);
                }
            },
            .priority = [this](unsigned, bool urgent) {
                for (const u32 thread : look_ahead_threads) {
                    if (thread) {
                        Common::SetThreadPriority(thread, urgent ? Common::ThreadPriority::High
                                                                 : Common::ThreadPriority::Low);
                    }
                }
            },
            .size = [](const AsyncShaderCompilation& build) {
                return (build.analysis ? size_t{4_MB} : 0) + sizeof(build) +
                       (build.code.size() + build.binary.size() + build.tables.flat.size() * 2) *
                           sizeof(u32);
            }});
    LOG_INFO(Render_Vulkan, "ps4: shader look-ahead ready (level {}, {} workers, compensation 1/4)",
             whole_ahead ? 2 : 1, limits.workers);
}

bool PipelineCache::LookAheadActive() {
    const bool active = look_ahead && AsyncCompilation() && !EmulatorSettings.IsShaderCollect();
    Shader::srt_messages_after_lock.store(active, std::memory_order_relaxed);
    return active;
}

bool PipelineCache::PrepareShader(u64 hash, std::span<const u32> code, const AmdGpu::Regs& regs) {
    if (look_ahead->Contains(hash) || !look_ahead->HasRoom()) {
        return look_ahead->Contains(hash);
    }
    auto build = std::make_shared<AsyncShaderCompilation>();
    build->device = instance.GetDevice();
    build->code.assign(code.begin(), code.end());
    std::ranges::copy(regs.ps_program.user_data, build->tables.user_data.begin());
    build->info = Shader::Info(
        HwStage::Fragment, SwStage::Fragment,
        Shader::ShaderParams{.user_data = build->tables.user_data, .code = build->code, .hash = hash});
    build->info.pgm_base = regs.ps_program.Address<VAddr>();
    PipelineSelection described;
    described.regs = &regs;
    DescribeTargets(regs, described.graphics_key);
    build->asked = BuildRuntimeInfo(described, HwStage::Fragment, SwStage::Fragment);
    build->runtime = build->asked;
    build->initial = true;
    return look_ahead->Add(hash, std::move(build));
}

void PipelineCache::AcquirePools(AsyncShaderCompilation& build) {
    build.pool_cache = &compiler_pools;
    auto [pools, reused] = compiler_pools.Acquire();
    build.pools = std::move(pools);
    if (reused) {
        ++g_ps4_pool_reuses;
    }
}

void PipelineCache::Prepare(AsyncShaderCompilation& build) {
    const auto before = std::chrono::steady_clock::now();
    build.walker_patches = Shader::SrtWalkerPatches();
    AcquirePools(build);
    build.analysis = Shader::AnalyseProgram(build.code, *build.pools, build.info, build.runtime, profile);
    build.analysis_ns = u64(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                std::chrono::steady_clock::now() - before)
                                .count());
    if (whole_ahead) {
        if (build.info.srt_info.walker_func) {
            build.tables.walker = Shader::GetImmutableSrtWalker(build.info.srt_info.walker_func);
            if (!build.tables.walker) {
                build.tables.state.store(TableCheck::Unreadable, std::memory_order_release);
                return;
            }
        } else {
            build.tables.walker = nullptr;
        }
        build.tables.flat.resize(build.info.srt_info.flattened_bufsize_dw);
    }
    if (!whole_ahead) {
        return;
    }
    ReadTablesAhead(build.tables);
    if (build.tables.state.load(std::memory_order_relaxed) != TableCheck::Read) {
        return;
    }
    build.info.flattened_ud_buf.assign(build.tables.flat.begin(), build.tables.flat.end());
    struct Noting {
        explicit Noting(Shader::Info::MappingAnswers& answers) {
            Shader::Info::mapping_answers = &answers;
        }
        ~Noting() {
            Shader::Info::mapping_answers = nullptr;
        }
    } noting{build.mapping};
    build.ir.emplace(Shader::FinishProgram(std::move(build.analysis), *build.pools, build.runtime, profile));
    Emit(build);
}

void PipelineCache::Rebind(AsyncShaderCompilation& build, const Shader::ShaderParams& params) {
    build.user_data.assign(params.user_data.begin(), params.user_data.end());
    build.info.user_data = build.user_data;
    build.info.pgm_base = params.Base();
}

bool PipelineCache::FitsDraw(AsyncShaderCompilation& build, const Shader::ShaderParams& params) {
    Rebind(build, params);
    build.info.RefreshFlatBuf();
    return build.walker_patches == Shader::SrtWalkerPatches() &&
           std::ranges::equal(build.info.flattened_ud_buf, build.tables.flat) &&
           std::ranges::all_of(build.mapping, [&](const auto& answer) {
               return build.info.IsImageBaseMapped(answer.first) == answer.second;
           });
}

std::shared_ptr<AsyncShaderCompilation> PipelineCache::TakePrepared(
    const Shader::ShaderParams& params, const Shader::RuntimeInfo& runtime_info,
    const Shader::Backend::Bindings& binding) {
    auto taken = look_ahead->Take(params.hash, [&](const AsyncShaderCompilation& build) {
        return std::ranges::equal(build.code, params.code) && build.asked == runtime_info &&
               (!whole_ahead ||
                (build.info.pgm_base == params.Base() && binding == Shader::Backend::Bindings{}));
    });
    if (!taken.work) {
        return {};
    }
    auto& build = *taken.work;
    if (build.walker_patches != Shader::SrtWalkerPatches()) {
        return {};
    }
    if (build.module && !FitsDraw(build, params)) {
        return {};
    }
    const auto saved = std::chrono::nanoseconds{build.analysis_ns} - taken.waited;
    compile_wait_budget.Compensate(std::max(saved, std::chrono::nanoseconds{0}));
    return std::move(taken.work);
}

void PipelineCache::ReadTablesAhead(TableCheck& tables) {
    if (tables.flat.empty()) {
        return;
    }
    std::ranges::copy(tables.user_data, tables.flat.begin());
    u32 state = TableCheck::Read;
    if (tables.walker) {
        sigjmp_buf recover;
        sigjmp_buf* const before = runtime_fault_recover;
        VideoCore::refused_watched_read = false;
        VideoCore::refuse_page_faults = true;
        if (sigsetjmp(recover, 1)) {
            state = VideoCore::refused_watched_read ? TableCheck::Watched : TableCheck::Unreadable;
        } else {
            runtime_fault_recover = &recover;
            std::atomic_signal_fence(std::memory_order_seq_cst);
            tables.walker(tables.user_data.data(), tables.flat.data());
            std::atomic_signal_fence(std::memory_order_seq_cst);
        }
        runtime_fault_recover = before;
        VideoCore::refuse_page_faults = false;
    }
    tables.state.store(state, std::memory_order_release);
}
} // namespace Vulkan
