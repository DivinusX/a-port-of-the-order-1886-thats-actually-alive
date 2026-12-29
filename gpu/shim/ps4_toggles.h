// optimizations that can be switched off while the game runs (ORDER1886_TOGGLE_FILE,
// see runtime_memory.c), to find which one changes rendering without restarting.
#pragma once
#include <atomic>
#include <csetjmp>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#ifdef _WIN32
// Windows: no signals. The loader's exception handler resumes the faulting thread
// in ps4_longjmp (src/compat_win.c: no unwinding through the faulting frames).
typedef unsigned long long sigjmp_buf[32];
extern "C" __attribute__((returns_twice)) int ps4_setjmp(sigjmp_buf buffer);
#define sigsetjmp(buffer, save) ps4_setjmp(buffer)
#endif

extern "C" std::uint64_t runtime_disabled_optimizations;
/// Recovery point for speculative guest memory reads on this thread (runtime_memory.c).
extern "C" __thread sigjmp_buf* runtime_fault_recover;

namespace Ps4Toggle {
enum : std::uint64_t {
    RegionCache = 1,
    FetchShaderCache = 2,
    PageTrackingEarlyExit = 4,
    PendingPollLimit = 8,
    ThreadedRecording = 16,
    ImageDescCache = 32,
    LockFreeUploadCheck = 64,
    FindImageCache = 128,
    DeferredUploads = 256,
    AccessMemo = 512,
    TextureBindingMemo = 1024,
    CoarseReadTracking = 2048,
    PreparedResources = 4096,
    DrawPreparation = 8192,
    DeferredStreamCopies = 16384,
    HotPages = 32768,
    FaultWindow = 65536,
    ParallelCopies = 131072,
    AsyncFences = 262144,
    PoolSmallCopies = 524288,
    RecordPrefetch = 1ull << 32,
    TextureViewMemo = 1ull << 33,
    TextureBindHelper = 1ull << 34,
    EarlyDrawInputs = 1ull << 35,
    ConstantRing = 1ull << 36,
    DrawPipeline = 1ull << 37,
    PipelinedTasks = 1ull << 38,
    PendingFenceWaits = 1ull << 39,
    PipelinedDispatch = 1ull << 40,
    RecorderFences = 1ull << 41,
    PipelinedMemoryWrites = 1ull << 42,
    MultiCopyShader = 1ull << 43,
    RenderStateMemo = 1ull << 44,
    TextureSetMemo = 1ull << 45,
    PipelinedIndirectDraws = 1ull << 46,
    SceneAttachmentsOnly = 1ull << 47,
    SampleSceneProxies = 1ull << 48,
    OrderedGuestWrites = 1ull << 49,
    SceneHalfRes = 1ull << 50, ///< live scaling also reduces the 960x540 post targets
    UpdateImageFastPath = 1u << 30,
    // TAA A/B in one run: optional techniques, off by default (no measured gain, 2026-10-02).
    TaaTonemapBlend = 1ull << 51,
    TaaClip = 1ull << 52,
    TaaVariance = 1ull << 53,
    TaaFilter = 1ull << 54,
    // On by default (bit set: off): history of a thin feature this jitter phase missed is kept
    // when nothing moves. Static-camera flicker of railings/window bars p99.9 -45% (2026-10-03).
    TaaKeepNearerHistory = 1ull << 55,
    /// index counts of indexed indirect draws bounded by the bound index buffer (A/B only)
    IndirectIndexClamp = 1ull << 56,
    SceneMipBias = 1ull << 57, ///< negative LOD bias of G-buffer samplers at reduced scene sizes
    DeferredReadbacks = 1ull << 58, ///< CPU writes beside GPU-written bytes skip the GPU wait
    ComputePipe = 1ull << 59,       ///< only with ORDER1886_COMPUTE_PIPE (off by default)
    LockFreeConstantCopies = 1ull << 60, ///< also LOCK_FREE_BACKING_READS in src/runtime_memory.c
    // Bits 20-29 are used as raw debug toggles by the camera/object motion and the upscaler.
};
inline bool Disabled(std::uint64_t bit) {
    return (__atomic_load_n(&runtime_disabled_optimizations, __ATOMIC_RELAXED) & bit) != 0;
}
} // namespace Ps4Toggle

namespace Ps4Stats {
/// Guest writes caught by page protection, and pages currently left unprotected as hot.
inline std::atomic<std::uint64_t> tracker_faults{0};
inline std::atomic<std::int64_t> hot_pages{0};
/// Stall diagnostics (ORDER1886_FRAME_STATS): per-frame deltas printed for frames over 40 ms.
inline std::atomic<std::uint64_t> images_registered{0};
inline std::atomic<std::uint64_t> image_upload_bytes{0};
inline std::atomic<std::uint64_t> buffer_upload_bytes{0};
inline std::atomic<int> gpu_thread_clock{-1}; ///< clockid_t of the GPU command thread
inline std::atomic<unsigned long> gpu_thread_id{0}; ///< Windows thread id of the GPU command thread
inline std::atomic<std::uint64_t> draws{0}, dispatches{0}, submissions{0};
/// Frames the GPU command thread has started (display pass), for per-frame diagnostics.
inline std::atomic<std::uint64_t> gpu_frames{0};
/// Wall time spent in operations suspected of stalls (ns, all threads).
inline std::atomic<std::uint64_t> t_resident{0}, t_protect{0}, t_image_create{0}, t_refresh{0},
    t_staging{0}, t_host_wait{0}, t_copy{0}, copy_bytes{0}, t_read_faults{0}, read_faults{0},
    t_write_faults{0}, t_copy_cpu{0}, copy_sys_us{0}, copy_minflt{0}, t_gc{0}, t_readback_wait{0};
/// Diagnostics are collected only with ORDER1886_FRAME_STATS=1.
inline const bool enabled = [] {
    const char* env = std::getenv("ORDER1886_FRAME_STATS");
    return env && env[0] == '1';
}();
struct Timer {
    std::atomic<std::uint64_t>& total;
    std::chrono::steady_clock::time_point start =
        enabled ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    ~Timer() {
        if (!enabled) {
            return;
        }
        total.fetch_add(std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - start)
                            .count(),
                        std::memory_order_relaxed);
    }
};
/// Wall time the GPU command thread waited for guest submissions (ns).
inline std::atomic<std::uint64_t> gpu_idle_ns{0};
/// Draws recorded into the reduced scene targets, and draws after the scene started.
inline std::atomic<std::uint64_t> reduced_draws{0}, scene_draws{0};
/// Wall time spent blocked in the scheduler (ns): waiting for the recording thread to drain,
/// for host copies before a submission or fence, and for GPU ticks.
inline std::atomic<std::uint64_t> sync_recording_ns{0}, host_copies_wait_ns{0}, tick_wait_ns{0},
    copy_threads_wait_ns{0}, host_copy_waits{0};
struct WaitTimer {
    std::atomic<std::uint64_t>& total;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    ~WaitTimer() {
        total.fetch_add(std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - start).count(),
                        std::memory_order_relaxed);
    }
};
/// GPU thread CPU time per submission; switches/faults require Linux rusage.
inline std::atomic<std::uint64_t> gpu_sys_us{0}, gpu_user_us{0}, gpu_invol_switches{0},
    gpu_vol_switches{0}, gpu_minor_faults{0};
/// Protection faults (signals) taken by the GPU thread itself.
inline std::atomic<std::uint64_t> gpu_signal_faults{0};
/// Protection changes: calls and pages, those removing write access (TLB shootdowns) apart.
inline std::atomic<std::uint64_t> protect_calls{0}, protect_pages{0}, protect_revoke_calls{0},
    protect_revoke_pages{0};
/// Sun-upload guard (4ed32f7): per-call accounting, only with ORDER1886_FRAME_STATS=1.
/// calls = SynchronizeMemory ranges examined; hits = ranges split around delivered items;
/// pieces = resulting upload fragments; kept/scan = bytes left on the GPU / bytes compared.
/// The t_* counters are wall nanoseconds, the *_lock_ns ones time the synchronized_mutex waits.
inline std::atomic<std::uint64_t> sun_guard_calls{0}, sun_guard_hits{0}, sun_guard_pieces{0},
    sun_guard_kept{0}, sun_guard_scan{0}, sun_deliver_calls{0},
    sun_deliver_bytes{0}, sun_records{0}, sun_record_skips{0};
inline std::atomic<std::uint64_t> t_sun_guard{0}, t_sun_guard_lock{0}, t_sun_deliver{0},
    t_sun_deliver_lock{0}, t_sun_page_lock{0}, t_sun_record{0}, t_sun_record_lock{0};
/// Stage-B draw attribution (ORDER1886_FRAME_STATS): wall ns per DrawRecord() section.
/// The driver calls themselves run on the recording thread (Scheduler::Record defers), so
/// these sections are stage B's cache work: render state prep, texture/buffer binding,
/// BeginRendering, vertex/index resolve+emit, barrier flush, descriptor writes, dynamic
/// state/pass, and the record enqueue.
inline std::atomic<std::uint64_t> t_b_draw{0}, t_b_prep{0}, t_b_bind{0}, t_b_rt{0}, t_b_vb{0},
    t_b_bar{0}, t_b_desc{0}, t_b_state{0}, t_b_enq{0}, b_draws{0};
/// vkCmd bindPipeline+draw time on the recording thread (ns, per draw closure).
inline std::atomic<std::uint64_t> t_drv_draw{0};
/// Round 2: stage-B packet-loop costs outside DrawRecord — the register/stage preamble,
/// compute dispatch records, special (FilterDraw) packets, indirect draws, ring stamps.
inline std::atomic<std::uint64_t> t_b_pre{0}, t_b_disp{0}, t_b_spec{0}, t_b_ind{0}, t_b_stamp{0},
    b_dispatches{0};
/// Round 3: inside DispatchRecord — poll, the two WatchWrittenBuffers passes, binding,
/// descriptor writes (ns; per dispatch).
inline std::atomic<std::uint64_t> t_d_watch{0}, t_d_bind{0}, t_d_desc{0}, t_d_poll{0};
/// Walks over every resident range before a draw whose shaders read memory by address.
inline std::atomic<std::uint64_t> t_dma_walk{0}, dma_walks{0};
/// Round 4: the per-packet Ps4Copy::FlushBatch() that closes every stage-B packet.
inline std::atomic<std::uint64_t> t_b_flush{0};
/// Round 5: how often that flush was non-empty and how many copies it handed over.
inline std::atomic<std::uint64_t> b_flushes{0}, b_flush_items{0};
/// Round 6: BindResources split — buffer binding, texture binding, user-data push.
inline std::atomic<std::uint64_t> t_b_buf{0}, t_b_tex{0}, t_b_ud{0};
/// Round 7: inside BindTextures — sharp fetch + contract, desc-entry lookup, FindImage
/// (miss path), the second pass (views/layouts/proxy), descriptor writes, samplers.
/// x_images counts resolved image bindings, x_memo_hit the generation-memo hits.
inline std::atomic<std::uint64_t> t_x_sharp{0}, t_x_entry{0}, t_x_find{0}, t_x_pass2{0},
    t_x_descw{0}, t_x_samp{0}, x_images{0}, x_memo_hit{0};
/// Round 7b: split the sharp read from the ImageDesc contract build (the memo-hit path
/// rebuilds the contract before the entry lookup even needs it).
inline std::atomic<std::uint64_t> t_x_contract{0};
/// Round 8: inside BindBuffers — sharp fetch, per-buffer checks (sync registration,
/// clamp, motion hooks), ObtainBuffer/stream path, descriptor emit. x_buffers counts.
inline std::atomic<std::uint64_t> t_xb_sharp{0}, t_xb_check{0}, t_xb_obtain{0}, t_xb_emit{0},
    x_buffers{0};
/// Round 8b: split `obtain` — clamp/size math, the ObtainBuffer call, the unaligned-stream
/// dedupe, the write-side InvalidateMemoryFromGPU and the barrier hazard probe; inside
/// ObtainBuffer: resolve+htile prelude, the stream path and the arena path, with per-path counts.
inline std::atomic<std::uint64_t> t_xb_pre{0}, t_xb_call{0}, t_xb_unal{0}, t_xb_inval{0},
    t_xb_hazard{0}, t_o_pre{0}, t_o_stream{0}, t_o_arena{0}, x_o_stream{0}, x_o_arena{0},
    x_ob_calls{0};
/// Round 9: inside Pipeline::BindResources — the push-descriptor chunk staging versus the
/// updateDescriptorSets path versus the inline (non-deferred) push; writes staged per draw.
inline std::atomic<std::uint64_t> t_br_push{0}, t_br_update{0}, t_br_inline{0},
    br_calls{0}, br_writes{0};
/// Upload-burst instrumentation (live-session evidence: 130-650 ms renderer-side stalls
/// co-timed with 112-166 MB/5s upload windows). All FRAME_STATS-gated. Per-frame accumulators
/// (cur_*) are finalized by OnGuestFlip into window max/histogram/burst counts; reasons split
/// first-use vs CPU-write vs repeat-within-120-frames vs verified-skip; staging requests and
/// detile dispatches counted separately from bytes (volume vs CPU work).
inline std::atomic<std::uint64_t> u_refresh_new{0}, u_refresh_dirty{0}, u_refresh_repeat{0},
    u_refresh_skip{0}, u_refresh_mipskip{0}, u_staging_n{0}, u_staging_big{0}, u_detile_n{0},
    u_upload_frames{0}, u_burst_frames{0}, u_frame_max_bytes{0}, u_cur_img{0}, u_cur_buf{0},
    u_hist1{0}, u_hist3{0}, u_hist10{0}, u_hist30{0}, u_histbig{0};
/// ns spent in the CPU stages of an image upload: hash checks, staging issue, detile, record.
inline std::atomic<std::uint64_t> t_u_hash{0}, t_u_issue{0}, t_u_detile{0}, t_u_record{0};
/// Direct-mapped repeat detector state (relaxed; approximate counts are fine for attribution).
inline std::atomic<std::uint64_t> u_last_frame_addr[1024]{};
/// Actual flip counter (OnGuestFlip) so the repeat detector can separate same-frame
/// redundancy (uploaded twice in one frame with no guest write between = dedup candidate)
/// from per-frame streaming rewrites (legitimate).
inline std::atomic<std::uint64_t> u_flip_seq{0};
inline std::atomic<std::uint64_t> u_rep_same_frame{0}, u_rep_recent{0};
/// Same detector keyed on ImageId instead of address: address-keyed same-frame repeats that
/// do NOT appear here are two aliased images over one guest range (staging coalescing
/// candidate); matching counts mean the guest genuinely rewrote the texture twice.
inline std::atomic<std::uint64_t> u_last_frame_id[1024]{};
inline std::atomic<std::uint64_t> u_idrep_same_frame{0};
/// Manual elapsed timing for regions a scoped Timer cannot close cleanly (multiple returns,
/// results used later). Zero cost unless ORDER1886_FRAME_STATS=1.
inline auto StatNow() {
    return enabled ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
}
inline void StatAdd(std::atomic<std::uint64_t>& total,
                    const std::chrono::steady_clock::time_point& since) {
    if (enabled) {
        total.fetch_add(std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - since).count(),
                        std::memory_order_relaxed);
    }
}
} // namespace Ps4Stats
