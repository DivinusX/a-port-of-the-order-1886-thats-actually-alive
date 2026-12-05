// SPDX-License-Identifier: GPL-2.0-or-later
// two-stage draw pipeline (docs/parallel_gpu.md, "Two-stage draw pipeline").
//
// The GPU command thread (stage A) decodes PM4, keeps the register file and selects pipelines;
// for a direct draw it writes a packet (the register blocks changed since the previous packet,
// the stages' user data, the draw parameters) into this ring and goes on decoding. The draw
// recording thread (stage B) owns the caches, the barriers and the command recording while
// packets are in flight: it applies each packet to its own copy of the registers and runs the
// rest of the draw. Anything else stage A does on that state waits for stage B to run dry
// (Drain) and then runs on stage A as before.

#pragma once

#include <cstdlib>
#include "ps4_copy.h"
#include "ps4_threads.h"
#include "ps4_toggles.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <memory>
#include <thread>
#include <x86intrin.h>

#include "common/assert.h"
#include "common/thread.h"
#include "common/types.h"

namespace Vulkan {

class DrawPipe {
public:
    /// Runs a packet on stage B.
    using Handler = void (*)(void* context, const u8* packet, u32 size);

    DrawPipe(Handler handler_, void* context_) : handler{handler_}, context{context_} {
        ring = std::make_unique<u8[]>(Capacity);
        thread = std::jthread([this](std::stop_token stop) { Run(stop); });
    }

    ~DrawPipe() {
        Drain();
        thread.request_stop();
        published.fetch_add(0, std::memory_order_seq_cst);
        wake.fetch_add(1, std::memory_order_seq_cst);
        wake.notify_one();
    }

    /// True on the draw recording thread.
    [[nodiscard]] static bool OnStageB() noexcept {
        return on_stage_b;
    }

    [[nodiscard]] u32 StageBThreadId() const noexcept {
        return stage_b_tid.load(std::memory_order_acquire);
    }

    /// Stage A: space for a packet of `size` bytes (8-byte aligned), valid until Commit().
    u8* Begin(u32 size) {
        size = Align(size + sizeof(Header));
        ASSERT(size <= Capacity / 4);
        u64 at = head;
        const u64 offset = at % Capacity;
        if (offset + size > Capacity) {
            // Wrap: the rest of the ring is skipped (a header with zero size marks it).
            WaitForSpace(at, Capacity - offset);
            reinterpret_cast<Header*>(ring.get() + offset)->size = 0;
            at += Capacity - offset;
            head = at;
            published.store(at, std::memory_order_release);
        }
        WaitForSpace(at, size);
        pending_size = size;
        auto* header = reinterpret_cast<Header*>(ring.get() + at % Capacity);
        header->size = size;
        return reinterpret_cast<u8*>(header + 1);
    }

    /// Stage A: hands the packet from Begin() to stage B.
    void Commit(u32 payload_size) {
        reinterpret_cast<Header*>(ring.get() + head % Capacity)->payload = payload_size;
        // Stage B can submit while handling this packet (cache pressure/readback). Publish
        // stage A's earlier uploads before transferring command-buffer ownership, so that
        // stage B's existing WaitHostCopies covers them too. This only enqueues, never waits.
        Ps4Copy::FlushBatch();
        head += pending_size;
        published.store(head, std::memory_order_seq_cst);
        ++packets;
        if (sleeping.load(std::memory_order_seq_cst)) {
            wake.fetch_add(1, std::memory_order_seq_cst);
            wake.notify_one();
        }
    }

    /// Why stage A drained (statistics): a PM4 opcode, or one of these.
    enum Reason : u32 {
        ReasonConstRam = 256,
        ReasonCommands,
        ReasonCompute,
        ReasonSubmissionEnd,
        ReasonDraw,
        ReasonRasterizer,
        NumReasons,
    };
    std::array<u64, NumReasons> drains_by_reason{};
    std::array<u64, NumReasons> cycles_by_reason{};

    /// Stage A: waits until stage B has run every committed packet.
    void Drain(u32 reason = ReasonRasterizer) {
        if (consumed.load(std::memory_order_acquire) == head &&
            (!defer_flush || flushed.load(std::memory_order_acquire) >= head)) {
            return;
        }
        ++drains;
        const u32 slot = reason < NumReasons ? reason : ReasonRasterizer;
        ++drains_by_reason[slot];
        const u64 start = __rdtsc();
        // Ask stage B to hand its copy batch over by the next packet boundary (or before it
        // sleeps): a submission that drains then waits only for its own batch and the pool
        // would otherwise miss copies stage B queued (issue #91). Position handshake only:
        // no cross-thread calls, no new lock order.
        if (defer_flush) {
            flush_target.store(head, std::memory_order_release);
        }
        for (u32 spins = 0; consumed.load(std::memory_order_acquire) != head; ++spins) {
            if (spins < 4096) {
                __builtin_ia32_pause();
            } else {
                std::this_thread::yield();
            }
        }
        if (defer_flush) {
            for (u32 spins = 0; flushed.load(std::memory_order_acquire) < head; ++spins) {
                if (spins < 4096) {
                    __builtin_ia32_pause();
                } else {
                    std::this_thread::yield();
                }
            }
        }
        const u64 waited = __rdtsc() - start;
        drain_cycles += waited;
        cycles_by_reason[slot] += waited;
    }

    /// Stage A: position after the last committed packet; Reached(position) once B ran it.
    [[nodiscard]] u64 Head() const noexcept {
        return head;
    }
    /// Cross-thread-safe positions (guest/trace callers): what B has been shown and has run.
    [[nodiscard]] u64 PublishedPos() const noexcept {
        return published.load(std::memory_order_relaxed);
    }
    [[nodiscard]] u64 ConsumedPos() const noexcept {
        return consumed.load(std::memory_order_relaxed);
    }
    [[nodiscard]] bool Reached(u64 position) const noexcept {
        return consumed.load(std::memory_order_acquire) >= position;
    }

    [[nodiscard]] bool Idle() const noexcept {
        return consumed.load(std::memory_order_acquire) == head;
    }

    /// Statistics (stage A): packets, drains that had to wait, cycles waited, cycles stage B
    /// spent running packets.
    u64 packets = 0, drains = 0, drain_cycles = 0;
    std::atomic<u64> busy_cycles{0};

private:
    struct Header {
        u32 size;    ///< bytes to the next packet (0: wrap to the ring start)
        u32 payload; ///< bytes written by the producer
    };
    static constexpr u64 Capacity = 16ull << 20;

    static constexpr u32 Align(u32 size) {
        return (size + 63) & ~63u;
    }

    void WaitForSpace(u64 at, u64 size) {
        while (at + size - consumed.load(std::memory_order_acquire) > Capacity) {
            __builtin_ia32_pause();
        }
    }

    void Run(std::stop_token stop) {
        Common::SetCurrentThreadName("ps4:DrawRec");
        on_stage_b = true;
        stage_b_tid.store(static_cast<u32>(gettid()), std::memory_order_release);
        u64 at = 0;
        u64 flushed_to = 0; ///< stage B's copy of the flushed position (batch handoff point)
        while (true) {
            // Packets follow each other within microseconds while a frame is decoded: spin,
            // and sleep only after a longer pause (between frames).
            u64 available = published.load(std::memory_order_acquire);
            if (available == at) {
                // With few hardware threads (Steam Deck: 8) a long spin takes time from the
                // game's own threads. ORDER1886_PIPE_SPIN_US overrides.
                static const auto spin_time = std::chrono::microseconds([] {
                    if (const char* env = std::getenv("ORDER1886_PIPE_SPIN_US")) {
                        return std::max(0, std::atoi(env));
                    }
                    return Ps4Threads::Available() >= 12 ? 200 : 50;
                }());
                const auto spin_until = std::chrono::steady_clock::now() + spin_time;
                for (u32 spins = 1; available == at; ++spins) {
                    if (stop.stop_requested()) {
                        return;
                    }
                    __builtin_ia32_pause();
                    if (!(spins & 255) && std::chrono::steady_clock::now() >= spin_until) {
                        if (defer_flush) {
                            // Idle point: hand the batch over so a drain can complete while
                            // this thread sleeps (flushed == consumed == published here).
                            Ps4Copy::FlushBatch();
                            flushed_to = at;
                            flushed.store(at, std::memory_order_release);
                        }
                        const u32 seen = wake.load(std::memory_order_seq_cst);
                        sleeping.store(true, std::memory_order_seq_cst);
                        if (published.load(std::memory_order_seq_cst) == at &&
                            !stop.stop_requested()) {
                            wake.wait(seen, std::memory_order_seq_cst);
                        }
                        sleeping.store(false, std::memory_order_relaxed);
                    }
                    available = published.load(std::memory_order_acquire);
                }
            }
            const auto* header = reinterpret_cast<const Header*>(ring.get() + at % Capacity);
            if (header->size == 0) {
                at += Capacity - at % Capacity;
                consumed.store(at, std::memory_order_release);
                if (!defer_flush || !Ps4Copy::BatchPending()) {
                    flushed_to = at;
                    flushed.store(at, std::memory_order_release);
                }
                continue;
            }
            const u64 start = __rdtsc();
            handler(context, reinterpret_cast<const u8*>(header + 1), header->payload);
            // Guest-to-staging copies the packet queued (Ps4Copy::QueueCopy while the scheduler
            // records directly) sit in this thread's batch. A submission drains the pipe, then
            // waits only for its own thread's batch and the copy pool (Scheduler::WaitHostCopies):
            // hand ours to the pool before the packet counts as run. Left here, a submission
            // copied stale staging bytes into the buffer (issue #91: an allocator's page counts
            // became floats, its compute loop ran for seconds and the GPU was reset).
            // Deferring the handoff to the drain's flush_target (or the batch threshold in
            // QueueCopy) keeps that guarantee while batching the ~66k single-item wakeups per
            // second the per-packet flush caused; ORDER1886_FLUSH_DEFER=0 restores it.
            const u64 next_at = at + header->size;
            if (!defer_flush) {
                Ps4Stats::Timer flush_time{Ps4Stats::t_b_flush};
                Ps4Copy::FlushBatch();
                flushed.store(next_at, std::memory_order_release);
            } else if (!Ps4Copy::BatchPending()) {
                flushed_to = next_at;
                flushed.store(next_at, std::memory_order_release); // nothing left behind
            } else {
                const u64 want = flush_target.load(std::memory_order_acquire);
                if (want > flushed_to && next_at >= want) {
                    Ps4Stats::Timer flush_time{Ps4Stats::t_b_flush};
                    Ps4Copy::FlushBatch();
                    flushed_to = next_at;
                    flushed.store(next_at, std::memory_order_release);
                }
            }
            busy_cycles.fetch_add(__rdtsc() - start, std::memory_order_relaxed);
            at = next_at;
            consumed.store(at, std::memory_order_release);
        }
    }

    static inline thread_local bool on_stage_b = false;
    Handler handler;
    void* context;
    std::unique_ptr<u8[]> ring;
    u64 head = 0; ///< stage A's write position
    u32 pending_size = 0;
    alignas(64) std::atomic<u64> published{0};
    alignas(64) std::atomic<u64> consumed{0};
    /// Ring position up to which stage B handed its copy batch to the pool (deferred flush).
    alignas(64) std::atomic<u64> flushed{0};
    std::atomic<u64> flush_target{0}; ///< stage A: hand the batch over by this position
    /// ORDER1886_FLUSH_DEFER=0 restores the per-packet FlushBatch handoff.
    static inline const bool defer_flush = [] {
        const char* e = std::getenv("ORDER1886_FLUSH_DEFER");
        return !(e && e[0] == '0');
    }();
    alignas(64) std::atomic<u32> wake{0};
    std::atomic<bool> sleeping{false};
    std::atomic<u32> stage_b_tid{0};
    std::jthread thread;
};

} // namespace Vulkan
