// SPDX-License-Identifier: GPL-2.0-or-later
// speculative draw preparation on worker threads (see vk_draw_prep.h).

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ps4_assert_recover.h"
#include "ps4_threads.h"
#include "ps4_toggles.h"
#include "common/thread.h"
#include "core/memory.h"
#include "video_core/amdgpu/liverpool.h"
#include "video_core/amdgpu/pm4_cmds.h"
#include "video_core/page_manager.h"
#include "video_core/renderer_vulkan/vk_draw_prep.h"
#include "video_core/renderer_vulkan/liverpool_to_vk.h"
#include <xxhash.h>

namespace Vulkan {

namespace {

bool IsDirectDraw(AmdGpu::PM4ItOpcode opcode) {
    using AmdGpu::PM4ItOpcode;
    return opcode == PM4ItOpcode::DrawIndex2 || opcode == PM4ItOpcode::DrawIndexOffset2 ||
           opcode == PM4ItOpcode::DrawIndexAuto;
}

/// Walks the type-3 packets of a command buffer (type-2 padding skipped).
template <typename Func>
void ForEachPacket(std::span<const u32> commands, Func&& func) {
    for (size_t at = 0; at < commands.size();) {
        const auto* header = reinterpret_cast<const AmdGpu::PM4Header*>(commands.data() + at);
        if (header->type == 2) {
            ++at;
            continue;
        }
        if (header->type != 3) {
            return;
        }
        const size_t words = header->type3.NumWords() + 1;
        if (at + words > commands.size()) {
            return;
        }
        func(header);
        at += words;
    }
}

u32 DefaultWorkerCount() {
    // Low-core protection (commit 730899a2): keep background prep workers off below 12 threads
    // (covers 6-core / 8-thread affinity configs).
    if (Ps4Threads::Available() < Ps4Threads::WakeMinThreads) {
        return 0;
    }
    if (const char* env = std::getenv("ORDER1886_PREP_WORKERS")) {
        return static_cast<u32>(std::clamp(std::atoi(env), 0, 16));
    }
    // OFF by default until qualified and authorized.
    return 0;
}

/// Async-signal-safe RAII guard preventing speculative worker faults from triggering ReadMemory /
/// IsMapped locks/allocations or AB-BA deadlocks in GuestFaultSignalHandler.
struct ScopedRefusePageFaults {
    bool prev;
    ScopedRefusePageFaults() noexcept : prev(VideoCore::refuse_page_faults_quiet) {
        VideoCore::refuse_page_faults_quiet = true;
    }
    ~ScopedRefusePageFaults() noexcept {
        VideoCore::refuse_page_faults_quiet = prev;
    }
};

/// Matches Rasterizer::BuildsPipeline: skip resolves, fast-clear eliminates, and null primitives
/// so speculative workers never read stale shader pointers on non-pipeline draws.
bool RegsBuildPipeline(const AmdGpu::Regs& regs) noexcept {
    using Mode = AmdGpu::ColorControl::OperationMode;
    if (regs.color_control.mode == Mode::EliminateFastClear ||
        regs.color_control.mode == Mode::FmaskDecompress ||
        regs.color_control.mode == Mode::Resolve ||
        regs.primitive_type == AmdGpu::PrimitiveType::None) {
        return false;
    }
    if (regs.color_control.mode == Mode::Disable) {
        const bool depth_copy =
            regs.depth_render_override.force_z_dirty && regs.depth_render_override.force_z_valid &&
            regs.depth_buffer.DepthValid() && regs.depth_buffer.DepthWriteValid() &&
            regs.depth_buffer.DepthAddress() != regs.depth_buffer.DepthWriteAddress();
        const bool stencil_copy =
            regs.depth_render_override.force_stencil_dirty &&
            regs.depth_render_override.force_stencil_valid && regs.depth_buffer.StencilValid() &&
            regs.depth_buffer.StencilWriteValid() &&
            regs.depth_buffer.StencilAddress() != regs.depth_buffer.StencilWriteAddress();
        if (depth_copy || stencil_copy) {
            return false;
        }
    }
    return true;
}

/// Lock-free speculative guest-memory read of VS vertex sharps + fetch shader code hash.
/// Never siglongjmps over non-trivial C++ objects or locks.
bool TryReadVertexInputsSpeculative(const Shader::Info& vs,
                                    const Shader::Gcn::FetchShaderData& fetch,
                                    std::array<AmdGpu::Buffer, 32>& out_buffers,
                                    u32& out_count, const u32*& out_fetch_addr,
                                    u32& out_fetch_size, u64& out_fetch_hash) {
    if (fetch.attributes.size() > out_buffers.size()) {
        return false;
    }
    sigjmp_buf recover;
    sigjmp_buf* const before = runtime_fault_recover;
    if (sigsetjmp(recover, 1)) {
        runtime_fault_recover = before;
        return false;
    }
    Ps4AssertRecover::ScopedFaultRecover guard(&recover);
    const u32* code =
        vs.has_fetch_shader ? Shader::Gcn::GetFetchShaderCode(vs, vs.fetch_shader_sgpr_base)
                            : nullptr;
    const u32 code_size = code ? fetch.size : 0u;
    const u64 code_hash = (code && code_size) ? XXH3_64bits(code, code_size) : 0ull;
    const u32 count = static_cast<u32>(fetch.attributes.size());
    for (u32 i = 0; i < count; ++i) {
        out_buffers[i] = fetch.attributes[i].GetSharp(vs);
    }
    out_count = count;
    out_fetch_addr = code;
    out_fetch_size = code_size;
    out_fetch_hash = code_hash;
    return true;
}

/// Reads the stage's resource sharps from the worker's flattened user data, so the GPU thread
/// only binds them (the sharp fetches and texture-description hashing were ~7% of it).
void PrepareResources(const Shader::Info& info, PreparedStage& stage,
                      DrawPreparation::FlatArena& arena) {
    thread_local std::vector<AmdGpu::Image> images;
    thread_local std::vector<u64> hashes;
    thread_local std::vector<AmdGpu::Sampler> samplers;
    thread_local std::vector<AmdGpu::Buffer> buffers;
    images.clear();
    hashes.clear();
    samplers.clear();
    buffers.clear();
    for (const auto& res : info.images) {
        images.push_back(res.GetSharp(info));
        hashes.push_back(ImageDescHash(images.back(), res));
    }
    for (const auto& res : info.samplers) {
        samplers.push_back(res.GetSharp(info));
    }
    for (const auto& res : info.buffers) {
        buffers.push_back(res.IsSpecial() ? AmdGpu::Buffer::Null() : res.GetSharp(info));
    }
    stage.image_sharps = arena.AppendArray(images.data(), images.size());
    stage.image_hashes = arena.AppendArray(hashes.data(), hashes.size());
    stage.sampler_sharps = arena.AppendArray(samplers.data(), samplers.size());
    stage.buffer_sharps = arena.AppendArray(buffers.data(), buffers.size());
    stage.num_images = static_cast<u32>(images.size());
    stage.num_samplers = static_cast<u32>(samplers.size());
    stage.num_buffers = static_cast<u32>(buffers.size());
}

/// Rasterizer::BindVertexBuffers' pure part (GraphicsPipeline::GetVertexInputs for the dynamic
/// vertex input path, and the merge of the stream memory into ranges).
void PrepareVertexInputs(const Shader::Info& vs, const Shader::Gcn::FetchShaderData& fetch,
                         const AmdGpu::Regs& regs, PreparedVertexInputs& out,
                         DrawPreparation::FlatArena& arena) {
    using InstanceIdType = Shader::Gcn::VertexAttribute::InstanceIdType;
    std::array<AmdGpu::Buffer, 32> raw_buffers{};
    u32 raw_count = 0;
    const u32* fetch_addr = nullptr;
    u32 fetch_size = 0;
    u64 fetch_hash = 0;
    if (!TryReadVertexInputsSpeculative(vs, fetch, raw_buffers, raw_count, fetch_addr, fetch_size,
                                        fetch_hash)) {
        out.valid = false;
        return;
    }
    thread_local std::vector<vk::VertexInputAttributeDescription2EXT> attributes;
    thread_local std::vector<vk::VertexInputBindingDescription2EXT> bindings;
    thread_local std::vector<AmdGpu::Buffer> buffers;
    thread_local std::vector<PreparedVertexInputs::Range> ranges, merged;
    thread_local std::vector<u8> range_index;
    attributes.clear();
    bindings.clear();
    buffers.clear();
    ranges.clear();
    merged.clear();
    range_index.clear();
    for (u32 idx = 0; idx < raw_count; ++idx) {
        const auto& attrib = fetch.attributes[idx];
        const auto step_rate = attrib.GetStepRate();
        const auto buffer = raw_buffers[idx];
        // The V# may come from user data the guest is still writing: an unknown format leaves
        // the inputs to the GPU thread, which reads them once the draw is submitted (the
        // assertion in SurfaceFormat stopped the process here).
        const vk::Format format =
            LiverpoolToVK::TrySurfaceFormat(buffer.GetDataFmt(), buffer.GetNumberFmt());
        if (format == vk::Format::eUndefined &&
            buffer.GetDataFmt() != AmdGpu::DataFormat::FormatInvalid) {
            out.valid = false;
            return;
        }
        attributes.push_back({
            .location = attrib.semantic,
            .binding = attrib.semantic,
            .format = format,
            .offset = 0,
        });
        bindings.push_back({
            .binding = attrib.semantic,
            .stride = buffer.GetStride(),
            .inputRate = step_rate == InstanceIdType::None ? vk::VertexInputRate::eVertex
                                                           : vk::VertexInputRate::eInstance,
            .divisor = step_rate == InstanceIdType::OverStepRate0 ? regs.vgt_instance_step_rate_0
                       : step_rate == InstanceIdType::OverStepRate1
                           ? regs.vgt_instance_step_rate_1
                           : 1u,
        });
        buffers.push_back(buffer);
        if (buffer.base_address != 0 && buffer.GetSize() > 0) {
            ranges.push_back({buffer.base_address, buffer.base_address + buffer.GetSize()});
        }
    }
    std::ranges::sort(ranges, {}, &PreparedVertexInputs::Range::base);
    for (const auto& range : ranges) {
        if (merged.empty() || merged.back().end < range.base) {
            merged.push_back(range);
        } else {
            merged.back().end = std::max(merged.back().end, range.end);
        }
    }
    for (const auto& buffer : buffers) {
        if (buffer.base_address != 0 && buffer.GetSize() > 0) {
            const auto it = std::ranges::find_if(merged, [&](const auto& range) {
                return buffer.base_address >= range.base && buffer.base_address < range.end;
            });
            range_index.push_back(static_cast<u8>(it - merged.begin()));
        }
    }
    out.attributes = arena.AppendArray(attributes.data(), attributes.size());
    out.bindings = arena.AppendArray(bindings.data(), bindings.size());
    out.buffers = arena.AppendArray(buffers.data(), buffers.size());
    out.range_index = arena.AppendArray(range_index.data(), range_index.size());
    out.ranges = arena.AppendArray(merged.data(), merged.size());
    out.count = static_cast<u32>(attributes.size());
    out.num_ranges = static_cast<u32>(merged.size());
    out.buffers_hash =
        buffers.empty() ? 0 : XXH3_64bits(buffers.data(), buffers.size() * sizeof(AmdGpu::Buffer));
    out.fetch_code_addr = fetch_addr;
    out.fetch_code_size = fetch_size;
    out.fetch_code_hash = fetch_hash;
    out.valid = true;
}

} // namespace

DrawPreparation::DrawPreparation(PipelineCache& pipeline_cache_,
                                 const std::atomic<u64>* mapping_gen_)
    : pipeline_cache{pipeline_cache_}, mapping_gen{mapping_gen_} {
    worker_count = DefaultWorkerCount();
    if (worker_count) {
        scanner = std::jthread([this](std::stop_token stop) { ScannerLoop(stop); });
    }
    for (u32 i = 0; i < worker_count; ++i) {
        workers.emplace_back([this, i](std::stop_token stop) { WorkerLoop(stop, i); });
    }
    std::printf("GPU: draw preparation workers: %u (+1 scanner, %u hardware threads)\n",
                worker_count, Ps4Threads::Available());
}

DrawPreparation::~DrawPreparation() {
    for (auto& worker : workers) {
        worker.request_stop();
    }
    if (scanner.joinable()) {
        scanner.request_stop();
    }
    cv.notify_all();
    workers.clear();
    scanner = {};
}

std::shared_ptr<DrawPreparation::Submission> DrawPreparation::Build(
    std::span<const u32> commands) {
    if (!Enabled()) {
        return {};
    }
    auto submission = std::make_shared<Submission>();
    submission->commands.assign(commands.begin(), commands.end());
    ForEachPacket(submission->commands, [&](const AmdGpu::PM4Header* header) {
        submission->num_draws += IsDirectDraw(header->type3.opcode);
    });
    submission->draws = std::make_unique<PreparedDraw[]>(submission->num_draws);
    return submission;
}

void DrawPreparation::Enqueue(u64 seq, std::shared_ptr<Submission> submission) {
    if (!submission) {
        return;
    }
    submission->seq = seq;
    {
        std::scoped_lock lk{mutex};
        submissions.push_back(std::move(submission));
    }
    cv.notify_all();
}

void DrawPreparation::BeginSubmission(u64 seq, const AmdGpu::Regs& regs, u64 reg_checksum) {
    current_draw = 0;
    current.reset();
    begin_checksum = reg_checksum;
    if (!Enabled()) {
        return;
    }
    gpu_seq.store(seq, std::memory_order_release);
    std::scoped_lock lk{mutex};
    if (!baseline_ready) {
        initial_regs = std::make_unique<AmdGpu::Regs>(regs);
        tail_regs = std::make_unique<AmdGpu::Regs>(regs);
        initial_checksum = tail_checksum = reg_checksum;
        baseline_seq = tail_seq = seq;
        baseline_ready = true;
        cv.notify_all();
    }
    // Idle helpers can starve on a busy CPU. Rather than queueing without bound, restart
    // them from the GPU thread's own state (one register copy) once the scanner lags.
    constexpr u64 MaxScanLag = 64;
    if (!submissions.empty() && seq > tail_seq + MaxScanLag &&
        submissions.front()->seq < seq && !submissions.front()->scanned.load()) {
        RebaseLocked(regs, seq, reg_checksum);
        ++rebases;
    }
    if (!submissions.empty() && seq >= submissions.front()->seq &&
        seq - submissions.front()->seq < submissions.size()) {
        current = submissions[seq - submissions.front()->seq];
    }
}

void DrawPreparation::RebaseLocked(const AmdGpu::Regs& regs, u64 new_tail_seq, u64 reg_checksum) {
    *tail_regs = regs;
    tail_seq = new_tail_seq;
    tail_checksum = reg_checksum;
    while (!submissions.empty() && submissions.front()->seq < new_tail_seq) {
        submissions.pop_front();
    }
    // Write-once Submissions: replace every remaining queued submission >= new_tail_seq with a
    // fresh object so in-flight workers keeping an old shared_ptr never race with the scanner,
    // a second worker, or Stage A/B.
    for (auto& sub : submissions) {
        if (sub->seq >= new_tail_seq) {
            auto fresh = std::make_shared<Submission>();
            fresh->seq = sub->seq;
            fresh->commands = sub->commands;
            fresh->num_draws = sub->num_draws;
            fresh->draws = std::make_unique<PreparedDraw[]>(sub->num_draws);
            sub = std::move(fresh);
        }
    }
    ++rebase_generation;
    cv.notify_all();
}

void DrawPreparation::EndSubmission(const AmdGpu::Regs& regs, u64 reg_checksum) {
    if (current) {
        const u64 finished_seq = current->seq;
        const bool was_scanned = current->scanned.load(std::memory_order_acquire);
        const bool checksum_diverged =
            was_scanned &&
            (current->start_checksum != begin_checksum || current->end_checksum != reg_checksum);
        const bool needs_rebase = !was_scanned || checksum_diverged;
        current->gpu_done.store(true, std::memory_order_release);
        current.reset();
        if (needs_rebase) {
            // Rebase immediately on checksum divergence (IndirectBuffer / CondExec / compute
            // SetShReg) or when the scanner lagged behind an already-finished submission.
            std::scoped_lock lk{mutex};
            RebaseLocked(regs, finished_seq + 1, reg_checksum);
            if (checksum_diverged) {
                ++rebases;
            }
        }
    }
    if (Enabled()) {
        Collect();
    }
}

const PreparedDraw* DrawPreparation::NextDraw() {
    if (!current || current_draw >= current->num_draws) {
        return nullptr;
    }
    const PreparedDraw* draw = &current->draws[current_draw++];
    if (Ps4Toggle::Disabled(Ps4Toggle::DrawPreparation)) {
        return nullptr;
    }
    return draw;
}

void DrawPreparation::Collect() {
    std::scoped_lock lk{mutex};
    while (!submissions.empty()) {
        const auto& front = submissions.front();
        if (!baseline_ready || !front->gpu_done.load(std::memory_order_acquire)) {
            break;
        }
        if (front->seq >= baseline_seq) {
            // Its delta moves the restart state to the start of the next buffer.
            if (!front->scanned.load(std::memory_order_acquire)) {
                break;
            }
            front->delta.Apply(*tail_regs);
            tail_seq = front->seq + 1;
            tail_checksum = front->end_checksum;
        }
        submissions.pop_front();
    }
}

void DrawPreparation::ScannerLoop(std::stop_token stop) {
    Common::SetCurrentThreadName("ps4:DrawScan");
    Ps4Threads::MakeBackground();
    std::unique_ptr<AmdGpu::Regs> regs;
    u64 checksum = 0;
    u64 next_seq = 0;
    u64 seen_rebase = 0;
    {
        std::unique_lock lk{mutex};
        cv.wait(lk, stop, [&] { return baseline_ready; });
        if (stop.stop_requested()) {
            return;
        }
        regs = std::make_unique<AmdGpu::Regs>(*initial_regs);
        checksum = initial_checksum;
        next_seq = baseline_seq;
        seen_rebase = rebase_generation;
    }
    AmdGpu::RegDirty dirty;
    while (!stop.stop_requested()) {
        std::shared_ptr<Submission> submission;
        u64 scan_rebase = 0;
        {
            std::unique_lock lk{mutex};
            cv.wait(lk, stop, [&] {
                return seen_rebase != rebase_generation || next_seq < tail_seq ||
                       (!submissions.empty() && submissions.back()->seq >= next_seq);
            });
            if (stop.stop_requested()) {
                return;
            }
            if (seen_rebase != rebase_generation || next_seq < tail_seq) {
                // Rebased by the GPU thread: continue from its state.
                *regs = *tail_regs;
                checksum = tail_checksum;
                next_seq = tail_seq;
                seen_rebase = rebase_generation;
                continue;
            }
            // Unscanned buffers are only collected by a rebase, so `next_seq` is still queued.
            submission = submissions[next_seq - submissions.front()->seq];
            scan_rebase = seen_rebase;
        }
        submission->start_checksum = checksum;
        dirty.Clear();
        ForEachPacket(submission->commands, [&](const AmdGpu::PM4Header* header) {
            AmdGpu::Liverpool::ApplyGraphicsRegisterPacket(*regs, header, checksum, &dirty);
        });
        submission->delta.Capture(*regs, dirty);
        submission->end_checksum = checksum;
        {
            std::scoped_lock lk{mutex};
            if (scan_rebase != rebase_generation) {
                continue; // rebased while scanning; discard stale result
            }
            submission->scanned.store(true, std::memory_order_release);
        }
        ++next_seq;
        cv.notify_all();
    }
}

void DrawPreparation::WorkerLoop(std::stop_token stop, u32 index) {
    Common::SetCurrentThreadName(("ps4:DrawPrep" + std::to_string(index)).c_str());
    Ps4Threads::MakeBackground();
    Ps4AssertRecover::instead = Ps4AssertRecover::Throw;
    auto regs = std::make_unique<AmdGpu::Regs>();
    constexpr u64 NoPosition = ~0ull;
    u64 position = NoPosition; ///< `regs` holds the state at the start of this buffer
    u64 seen_rebase = 0;
    PipelineSelection sel{};
    sel.regs = regs.get();
    PrepWorker prep_worker{};
    sel.worker = &prep_worker;
    std::vector<std::shared_ptr<Submission>> path;

    // Prefer a scanned buffer strictly ahead of Stage A; fall back to `seq == gpu` only if needed.
    const auto claimable = [&]() -> std::shared_ptr<Submission> {
        const u64 gpu = gpu_seq.load(std::memory_order_acquire);
        std::shared_ptr<Submission> current_gpu_sub;
        for (const auto& submission : submissions) {
            if (submission->seq >= gpu && submission->seq >= tail_seq &&
                submission->scanned.load(std::memory_order_acquire) &&
                !submission->claimed.load(std::memory_order_relaxed)) {
                if (submission->seq > gpu) {
                    return submission;
                }
                if (!current_gpu_sub) {
                    current_gpu_sub = submission;
                }
            }
        }
        return current_gpu_sub;
    };

    while (!stop.stop_requested()) {
        std::shared_ptr<Submission> target;
        {
            std::unique_lock lk{mutex};
            // gpu_seq moves without the lock: keep the candidate the predicate found.
            cv.wait(lk, stop, [&] {
                target = baseline_ready ? claimable() : nullptr;
                return target != nullptr;
            });
            if (stop.stop_requested() || !target) {
                return;
            }
            target->claimed.store(true, std::memory_order_relaxed);
            // Buffers between this worker's state and the target: their deltas. A position
            // already collected (or invalidated by a rebase) restarts from the queue's tail state.
            if (seen_rebase != rebase_generation || position == NoPosition ||
                position < tail_seq || position > target->seq) {
                *regs = *tail_regs;
                position = tail_seq;
                seen_rebase = rebase_generation;
            }
            const u64 front = submissions.front()->seq;
            path.clear();
            for (u64 seq = position; seq < target->seq; ++seq) {
                path.push_back(submissions[seq - front]);
            }
        }
        for (const auto& step : path) {
            step->delta.Apply(*regs);
        }
        path.clear();
        u64 checksum = target->start_checksum;
        u32 ordinal = 0;
        auto& arena = target->flat_arena;
        ForEachPacket(target->commands, [&](const AmdGpu::PM4Header* header) {
            if (stop.stop_requested()) {
                return;
            }
            AmdGpu::Liverpool::ApplyGraphicsRegisterPacket(*regs, header, checksum);
            if (!IsDirectDraw(header->type3.opcode)) {
                return;
            }
            // Past the GPU thread the draws are no longer worth preparing.
            if (ordinal < target->num_draws &&
                target->seq >= gpu_seq.load(std::memory_order_acquire)) {
                auto& draw = target->draws[ordinal];
                if (!RegsBuildPipeline(*regs)) {
                    draw.state.store(PreparedDraw::Unavailable, std::memory_order_release);
                    ++ordinal;
                    return;
                }
                try {
                    ScopedRefusePageFaults refuse_faults;
                    auto* memory = Core::Memory::Instance();
                    const u64 vm_gen = memory->MappingGeneration();
                    const u64 map_gen =
                        mapping_gen ? mapping_gen->load(std::memory_order_acquire) : 0ull;
                    if ((vm_gen & 1ull) != 0ull) {
                        draw.state.store(PreparedDraw::Unavailable, std::memory_order_release);
                        ++ordinal;
                        return;
                    }
                    prep_worker.stages.clear();
                    prep_worker.failed = false;
                    sel.draw_indirect_params = {};
                    if (pipeline_cache.PrepareGraphicsPipeline(sel)) {
                        draw.reg_checksum = checksum;
                        draw.mapping_gen = map_gen;
                        draw.vm_gen = vm_gen;
                        draw.key = sel.graphics_key;
                        draw.num_stages = static_cast<u32>(prep_worker.stages.size());
                        for (u32 i = 0; i < draw.num_stages; ++i) {
                            const auto& stage = prep_worker.stages[i];
                            draw.stages[i] = {
                                .program = stage.program,
                                .info = stage.info,
                                .hash = stage.hash,
                                .hw_stage = stage.hw_stage,
                                .pgm_base = stage.pgm_base,
                                .flat = arena.Append(*stage.flat),
                                .flat_size = static_cast<u32>(stage.flat->size()),
                            };
                            PrepareResources(prep_worker.infos.at(stage.info), draw.stages[i],
                                             arena);
                        }
                        draw.vertex.valid = false;
                        const auto* vs = sel.infos[static_cast<u32>(Shader::SwStage::Vertex)];
                        if (vs && sel.fetch_shader) {
                            PrepareVertexInputs(*vs, *sel.fetch_shader, *regs, draw.vertex, arena);
                        }
                        const bool map_unchanged =
                            (!mapping_gen ||
                             mapping_gen->load(std::memory_order_acquire) == map_gen) &&
                            memory->MappingGeneration() == vm_gen;
                        draw.state.store(map_unchanged ? PreparedDraw::Ready
                                                       : PreparedDraw::Unavailable,
                                         std::memory_order_release);
                    } else {
                        draw.state.store(PreparedDraw::Unavailable, std::memory_order_release);
                    }
                } catch (...) {
                    runtime_fault_recover = nullptr;
                    draw.state.store(PreparedDraw::Unavailable, std::memory_order_release);
                }
            }
            ++ordinal;
        });
        position = target->seq + 1;
    }
}

void DrawPreparation::Count(bool was_used) {
    ++(was_used ? used : unused);
    static const bool stats = std::getenv("ORDER1886_FRAME_STATS") != nullptr;
    // The clock is read every 1024 draws: per draw it was 8% of the GPU thread.
    if (!stats || ((used + unused) & 1023) != 0) {
        return;
    }
    static auto window = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    if (now - window < std::chrono::seconds(5)) {
        return;
    }
    window = now;
    std::printf("Draw preparation: %llu prepared pipelines used, %llu not (%u workers, "
                "%llu scanner rebases)\n",
                static_cast<unsigned long long>(used), static_cast<unsigned long long>(unused),
                worker_count, static_cast<unsigned long long>(rebases));
    used = unused = 0;
}

} // namespace Vulkan
