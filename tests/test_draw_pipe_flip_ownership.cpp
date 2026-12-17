// SPDX-License-Identifier: GPL-2.0-or-later
// PKG-2 R-1 regression: flip-path frame maintenance (Presenter::PrepareBlankFrame(false) /
// PrepareFrame -> TextureCache::RunGarbageCollector + Runtime::TickFrame, i.e. the staging
// pool's TrimRing/TrimLarge) must never run while the draw recording thread (stage B) is
// inside a packet that uses the same caches (StagingBufferPool::Request from BufferCache).
//
// Production paths (PROP-01 R-1 concurrency audit, research/amm-v0279 history):
//   CPU flip  sceVideoOutSubmitFlip (guest thread) -> VideoOutDriver::SubmitFlip ->
//             Liverpool::SendCommand (always queues) -> Liverpool::ProcessCommands on the GPU
//             command thread (stage A), which drains the draw pipe (ReasonCommands) before
//             running any queued command -> SubmitFlipInternal -> PrepareBlankFrame(false).
//   EOP flip  PM4 PatchedFlip NOP -> Rasterizer::RunInOrder(SignalFlip) -> a Task packet on
//             stage B (or, with no pipe, inline on stage A after a drain) -> IrqC::Signal runs
//             the GfxFlip handler synchronously -> SubmitFlip(..., eop=true) ->
//             SubmitFlipInternal on stage B, the pipe's own consumer.
//
// This drives the real DrawPipe with packet handlers that model the pool's two sides with a
// detector (a packet-in-progress count and a non-atomic container both sides mutate). It does
// not run Vulkan, Liverpool or the presenter: that ProcessCommands drains before callbacks
// and that SendCommand never runs inline is read from the source and cited in the audit.
// Synchronisation is by atomic handshakes only (no sleeps): every verdict is deterministic.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "video_core/renderer_vulkan/vk_draw_pipe.h"

#ifdef _WIN32
// Windows links the real runtime (src/runtime*.c); these two live in the loader (probe.c).
// Mods cheats only: no guest image here, as in tests/test_gpu_runtime_stubs.cpp.
extern "C" int runtime_guest_peek(uint64_t, unsigned char*, size_t) {
    return -2;
}
extern "C" int runtime_guest_patch(uint64_t, const unsigned char*, const unsigned char*, size_t) {
    return -2;
}
#endif

namespace {

// Mutation check (evidence only, never built by build.sh): -DR1_MUTATE_NO_DRAIN makes the
// production case skip ProcessCommands' drain, i.e. the unsafe order. The test must then fail.
#ifdef R1_MUTATE_NO_DRAIN
constexpr bool MutateNoDrain = true;
#else
constexpr bool MutateNoDrain = false;
#endif

enum Kind : u32 { KindDraw = 1, KindFlipTask = 2 };

struct Packet {
    u32 kind;
    u32 gated; ///< draw waits for the gate (holds stage B inside the packet)
};

void Spin(const std::atomic<bool>& flag) {
    for (u32 spins = 0; !flag.load(std::memory_order_acquire); ++spins) {
        if (spins < 4096) {
            __builtin_ia32_pause();
        } else {
            std::this_thread::yield();
        }
    }
}

/// Stands in for StagingBufferPool: blocks Request() appends (stage B, inside a draw packet),
/// TickFrame() trims (flip maintenance). `in_request` detects overlap.
struct PoolModel {
    std::atomic<int> in_request{0};
    std::vector<int> blocks; ///< deliberately unsynchronised, like Ring::blocks
    u64 requests = 0;
    u64 trims = 0;
    u64 overlapped_trims = 0;

    void Request() {
        blocks.push_back(static_cast<int>(requests++));
    }
    void TickFrame() {
        ++trims;
        if (in_request.load(std::memory_order_acquire) != 0) {
            ++overlapped_trims; // the R-1 race: trim while a request is in progress
        }
        if (!blocks.empty()) {
            blocks.erase(blocks.begin());
        }
    }
};

struct State {
    PoolModel pool;
    std::atomic<bool> entered{false};   ///< stage B is inside a gated draw
    std::atomic<bool> gate{false};      ///< releases the gated draw
    std::atomic<bool> draw2_committed{false};
    std::atomic<u64> draws_done{0};
    // EOP observations (written on stage B)
    std::atomic<bool> flip_ran{false};
    std::atomic<bool> flip_on_stage_b{false};
    std::atomic<int> flip_saw_in_request{-1};
    std::atomic<u64> flip_saw_draws_done{0};
};

void RunPacket(void* context, const u8* data, u32 size) {
    auto& s = *static_cast<State*>(context);
    if (size != sizeof(Packet)) {
        std::fprintf(stderr, "flip ownership: packet of %u bytes\n", size);
        std::abort();
    }
    Packet p;
    std::memcpy(&p, data, sizeof(p));
    if (p.kind == KindDraw) {
        s.pool.in_request.fetch_add(1, std::memory_order_acq_rel);
        s.pool.Request();
        if (p.gated) {
            s.entered.store(true, std::memory_order_release);
            Spin(s.gate);
        }
        s.pool.in_request.fetch_sub(1, std::memory_order_acq_rel);
        s.draws_done.fetch_add(1, std::memory_order_acq_rel);
        return;
    }
    if (p.kind == KindFlipTask) {
        // RunInOrder(SignalFlip): the GfxFlip IRQ handler runs SubmitFlipInternal here.
        // Wait until stage A has committed the next draw, so it is queued during this flip.
        Spin(s.draw2_committed);
        s.flip_on_stage_b.store(Vulkan::DrawPipe::OnStageB(), std::memory_order_release);
        s.flip_saw_in_request.store(s.pool.in_request.load(std::memory_order_acquire),
                                    std::memory_order_release);
        s.flip_saw_draws_done.store(s.draws_done.load(std::memory_order_acquire),
                                    std::memory_order_release);
        s.pool.TickFrame(); // PrepareBlankFrame(false) maintenance
        s.flip_ran.store(true, std::memory_order_release);
        return;
    }
    std::abort();
}

void Commit(Vulkan::DrawPipe& pipe, Packet p) {
    std::memcpy(pipe.Begin(sizeof(p)), &p, sizeof(p));
    pipe.Commit(sizeof(p));
}

/// Liverpool's command queue: guest threads only enqueue (SendCommand), stage A runs.
struct CommandQueue {
    std::mutex m;
    std::deque<std::function<void()>> q;
    std::atomic<u32> queued{0};
    void Send(std::function<void()> f) {
        std::scoped_lock lk{m};
        q.push_back(std::move(f));
        queued.fetch_add(1, std::memory_order_release);
    }
    /// Liverpool::ProcessCommands: drain first ("No command may run before the drain").
    void Process(Vulkan::DrawPipe* pipe_to_drain) {
        if (queued.load(std::memory_order_acquire) == 0) {
            return;
        }
        if (pipe_to_drain) {
            pipe_to_drain->Drain(Vulkan::DrawPipe::ReasonCommands);
        }
        std::deque<std::function<void()>> run;
        {
            std::scoped_lock lk{m};
            run.swap(q);
            queued.store(0, std::memory_order_release);
        }
        for (auto& f : run) {
            f();
        }
    }
};

bool Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    return ok;
}

/// CPU flip. `drain` = production ProcessCommands; !drain = negative control.
/// Returns the number of trims that overlapped a request.
u64 CpuFlip(bool drain, bool& head_stable) {
    State s;
    CommandQueue commands;
    u64 overlapped = 0;
    {
        Vulkan::DrawPipe pipe{&RunPacket, &s};
        // Stage A records a draw; stage B is now inside it (pool Request in progress).
        Commit(pipe, {KindDraw, 1});
        Spin(s.entered);

        // Guest thread: sceVideoOutSubmitFlip(index -1) -> SendCommand(SubmitFlipInternal).
        std::atomic<bool> sent{false};
        u64 head_at_flip = 0, head_after_flip = 0;
        std::thread guest([&] {
            commands.Send([&] {
                head_at_flip = pipe.Head();
                s.pool.TickFrame(); // PrepareBlankFrame(false) maintenance
                head_after_flip = pipe.Head();
            });
            sent.store(true, std::memory_order_release);
        });
        Spin(sent);
        guest.join();

        // Releases stage B once stage A is about to process commands. With the drain, the
        // flip waits for the release; without it, the flip runs while stage B is held.
        std::thread releaser;
        if (drain) {
            releaser = std::thread([&] { s.gate.store(true, std::memory_order_release); });
            commands.Process(&pipe);
        } else {
            commands.Process(nullptr);
            s.gate.store(true, std::memory_order_release);
        }
        if (releaser.joinable()) {
            releaser.join();
        }
        pipe.Drain();
        overlapped = s.pool.overlapped_trims;
        head_stable = head_at_flip == head_after_flip;
    }
    return overlapped;
}

} // namespace

int main() {
    bool ok = true;

    // 1. CPU flip through the production order: drain, then the queued command.
    bool head_stable = false;
    const u64 prod = CpuFlip(!MutateNoDrain, head_stable);
    ok &= Check(prod == 0, "CPU flip after ProcessCommands' drain never overlaps a stage-B request");
    ok &= Check(head_stable, "no packet can be committed while the flip command runs (single producer)");

    // 2. Negative control: the same flip without the drain overlaps the held request.
    bool head_stable_nc = false;
    const u64 control = CpuFlip(false, head_stable_nc);
    ok &= Check(control == 1, "negative control: without the drain the trim overlaps the request");

    // 3. EOP flip: a Task packet between two draws runs on stage B with no draw in progress,
    //    even though stage A has already committed the next draw.
    {
        State s;
        s.gate.store(true, std::memory_order_release);
        {
            Vulkan::DrawPipe pipe{&RunPacket, &s};
            Commit(pipe, {KindDraw, 0});
            Commit(pipe, {KindFlipTask, 0});
            Commit(pipe, {KindDraw, 0});
            s.draw2_committed.store(true, std::memory_order_release);
            pipe.Drain();
        }
        ok &= Check(s.flip_ran.load(), "EOP flip task ran");
        ok &= Check(s.flip_on_stage_b.load(), "EOP flip maintenance runs on stage B (the pipe's consumer)");
        ok &= Check(s.flip_saw_in_request.load() == 0, "EOP flip saw no request in progress");
        ok &= Check(s.flip_saw_draws_done.load() == 1,
                    "EOP flip ran after the earlier draw and before the queued one");
        ok &= Check(s.pool.overlapped_trims == 0 && s.draws_done.load() == 2,
                    "EOP flip: no overlap, both draws ran");
    }

    std::puts(ok ? "draw pipe flip ownership: ok" : "draw pipe flip ownership: FAILED");
    return ok ? 0 : 1;
}
