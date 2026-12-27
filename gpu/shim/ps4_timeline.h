// SPDX-License-Identifier: GPL-2.0-or-later
// Private measurement aids (NPO-CP-021). Both are off unless their variable is set.
//
// ORDER1886_TIMELINE=<new file>: binary spans of the frame's threads and of the GPU on one clock
// (steady_clock ns), for the full-frame critical path. Read by scripts/order1886_timeline.py.
//
// ORDER1886_AB=<block ms>:<kind>:<amount>[:<seed>]: alternates condition A (nothing) and B inside
// one run, in random AB/BA pairs, switched at a guest flip. The frame trace (or the timeline) gets
// an "ab_phase" event per switch. Kinds:
//   none            A/A check: B changes nothing
//   stage_a, stage_b, recorder   B spins <amount> ns per packet / per packet / per chunk
//   gpu             B adds <amount> serialized 16 MiB buffer fills to the display submission
//   move            A spins <amount> ns per packet on stage B; B spends the same time on the recorder
//                   when it reaches the chunk: what moving that much work there would do
//   sleep           B lengthens every timed sleep of Ps4Threads::Backoff by <amount> ns
//   toggle          B disables the optimization mask <amount> (ps4_toggles.h)
//   wait            B uses wait mode <amount> (Ps4Threads::WaitMode); A the one of ORDER1886_WAKE
// Kinds none, toggle and wait log the CPU time the process used in the block as "injected".
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <thread>
#include <x86intrin.h>

namespace Ps4Timeline {

/// Keep in step with KINDS in scripts/order1886_timeline.py.
enum Kind : std::uint32_t {
    Role = 1,      ///< arg: 1 stage A, 2 stage B, 3 recorder; names the thread
    GuestIdle,     ///< stage A waits for a guest submission
    ADrain,        ///< stage A waits for stage B; arg: DrawPipe::Reason
    VoLabel,       ///< stage A waits for a display buffer label
    AStall,        ///< stage A backs off: no queue advances
    BIdle,         ///< stage B has no packet; arg: ns of shorter idles since the last one
    BEmit,         ///< per flip: arg = ns of draw emission (vertex bind to draw record)
    BDraws,        ///< per flip: arg = draws
    RecBusy,       ///< the recorder runs one chunk
    Submit,        ///< SubmitExecution after the pipe drain; arg: scheduler id << 48 | tick
    SyncRec,       ///< waits for the recorder to run dry
    HostCopies,    ///< waits for guest memory copies
    QueueSubmit,   ///< vkQueueSubmit
    TickWait,      ///< blocked on a GPU timeline value; arg: scheduler semaphore id << 48 | tick
    FrameWait,     ///< waits for a free presentation frame
    Flip,          ///< guest flip processed; arg: frame number
    GuestSubmit,   ///< guest submits a command buffer
    Present,       ///< vkQueuePresentKHR
    GpuBuffer,     ///< GPU: first to last timestamp of a command buffer (raw ticks); arg as Submit
    Calibration,   ///< start: CPU ns, end: GPU ticks at that moment; arg: max deviation ns
    AbPhase,       ///< arg: 0 A, 1 B; end - start: ns injected on the CPU in the block that ended
    SignalWait,    ///< waits until the recorder has issued the deferred fences
    TimedSleep,    ///< one timed sleep of Ps4Threads::Backoff, inside another wait
    WakeLatency,   ///< from the awaited work's end to its waiter noticing; arg: Ps4Threads::Wait
};

struct Event {
    std::atomic<std::uint32_t> ready; ///< generation of the slot, written last
    std::uint32_t kind;
    std::uint32_t tid, pad;
    std::uint64_t start, end, arg;
};
static_assert(sizeof(Event) == 40);

inline std::uint64_t Now() noexcept {
    return std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count());
}

inline std::uint32_t ThreadIndex() noexcept {
    static std::atomic<std::uint32_t> next{1};
    thread_local const std::uint32_t index = next.fetch_add(1, std::memory_order_relaxed);
    return index;
}

class Log {
public:
    static Log* Get() noexcept {
        static Log* const log = [] () -> Log* {
            const char* path = std::getenv("ORDER1886_TIMELINE");
            if (!path || !*path) {
                return nullptr;
            }
            std::FILE* file = std::fopen(path, "wbx"); // evidence files are never overwritten
            if (!file) {
                std::fprintf(stderr, "Timeline: cannot create %s\n", path);
                return nullptr;
            }
            return new Log(file); // lives until the process ends
        }();
        return log;
    }

    void Add(Kind kind, std::uint64_t start, std::uint64_t end, std::uint64_t arg = 0) noexcept {
        const std::uint64_t at = head.fetch_add(1, std::memory_order_relaxed);
        if (at - tail.load(std::memory_order_acquire) >= Capacity) {
            dropped.fetch_add(1, std::memory_order_relaxed);
        }
        Event& e = ring[at % Capacity];
        e.kind = kind;
        e.tid = ThreadIndex();
        e.start = start;
        e.end = end;
        e.arg = arg;
        e.ready.store(std::uint32_t(at / Capacity + 1), std::memory_order_release);
    }

    /// Runs about every 100 ms on the writer thread (GPU clock calibration).
    std::atomic<void (*)()> tick{nullptr};

private:
    static constexpr std::uint64_t Capacity = 1ull << 20;

    explicit Log(std::FILE* file_) : file{file_}, ring{new Event[Capacity]()} {
        std::thread([this] { Write(); }).detach();
    }

    void Write() {
        std::uint64_t at = 0;
        std::uint64_t reported = 0;
        while (true) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (auto* fn = tick.load(std::memory_order_acquire)) {
                fn();
            }
            while (true) {
                Event& e = ring[at % Capacity];
                if (e.ready.load(std::memory_order_acquire) != std::uint32_t(at / Capacity + 1)) {
                    break;
                }
                std::fwrite(&e, sizeof(Event), 1, file);
                tail.store(++at, std::memory_order_release);
            }
            std::fflush(file);
            if (const auto lost = dropped.load(std::memory_order_relaxed); lost != reported) {
                reported = lost;
                std::fprintf(stderr, "Timeline: ring overrun, log incomplete from here (%llu events)\n",
                             static_cast<unsigned long long>(lost));
            }
        }
    }

    std::FILE* file;
    std::unique_ptr<Event[]> ring;
    alignas(64) std::atomic<std::uint64_t> head{0};
    alignas(64) std::atomic<std::uint64_t> tail{0};
    std::atomic<std::uint64_t> dropped{0};
};

/// One span from construction to destruction; nothing when the timeline is off.
struct Span {
    Log* const log = Log::Get();
    const Kind kind;
    const std::uint64_t arg;
    const std::uint64_t start = log ? Now() : 0;
    const std::uint64_t shortest; ///< ns; shorter spans are not logged
    explicit Span(Kind kind_, std::uint64_t arg_ = 0, std::uint64_t shortest_ = 0) noexcept
        : kind{kind_}, arg{arg_}, shortest{shortest_} {}
    ~Span() {
        if (log) {
            if (const auto end = Now(); end - start >= shortest) {
                log->Add(kind, start, end, arg);
            }
        }
    }
    Span(const Span&) = delete;
    Span& operator=(const Span&) = delete;
};

inline void Mark(Kind kind, std::uint64_t arg = 0) noexcept {
    if (auto* log = Log::Get()) {
        const auto now = Now();
        log->Add(kind, now, now, arg);
    }
}

/// Draw emission time since start. Written by the draw recording thread, read at guest flips,
/// which run on another thread.
struct Emission {
    static inline std::atomic<std::uint64_t> cycles{0}, draws{0};
    const bool on = Log::Get() != nullptr;
    const std::uint64_t start = on ? __rdtsc() : 0;
    ~Emission() {
        if (on) {
            cycles.fetch_add(__rdtsc() - start, std::memory_order_relaxed);
            draws.fetch_add(1, std::memory_order_relaxed);
        }
    }
};

inline double NsPerCycle() noexcept {
    static const double value = [] {
        const auto t0 = Now();
        const auto c0 = __rdtsc();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        return double(Now() - t0) / double(__rdtsc() - c0);
    }();
    return value;
}

// ---- A/B inside one run -------------------------------------------------------------------

enum class Inject : std::uint32_t { None, StageA, StageB, Recorder, Gpu, Toggle, Move, Sleep, Wait };

struct Ab {
    bool on = false;
    Inject kind = Inject::None;
    std::uint64_t block_ns = 0, amount = 0;
    std::uint64_t spin_cycles = 0; ///< amount as TSC cycles, for the CPU kinds
    std::uint64_t random = 1;
    std::uint64_t next_switch = 0;
    std::uint32_t block = 0, first = 0;
    std::atomic<std::uint32_t> phase{0};
    std::atomic<std::uint64_t> injected{0}; ///< TSC cycles spun in this block
    std::atomic<std::uint64_t> owed{0};     ///< kind move: cycles the recorder still has to spend

    Ab() {
        const char* env = std::getenv("ORDER1886_AB");
        if (!env || !*env) {
            return;
        }
        char name[16]{};
        unsigned long long ms = 0, value = 0, seed = 1;
        const int fields = std::sscanf(env, "%llu:%15[a-z_]:%llu:%llu", &ms, name, &value, &seed);
        static constexpr const char* names[] = {"none", "stage_a", "stage_b", "recorder", "gpu",
                                                "toggle", "move", "sleep", "wait"};
        for (std::uint32_t i = 0; fields >= 3 && ms >= 100 && i < 9; ++i) {
            if (std::strcmp(name, names[i]) == 0) {
                on = true;
                kind = Inject(i);
            }
        }
        if (!on) {
            std::fprintf(stderr, "ORDER1886_AB: cannot read '%s'; off\n", env);
            return;
        }
        block_ns = ms * 1'000'000;
        amount = value;
        spin_cycles = std::uint64_t(double(value) / NsPerCycle());
        random = seed * 0x9E3779B97F4A7C15ull | 1;
        std::printf("A/B in one run: %s\n", env);
    }

    static Ab& Get() noexcept {
        static Ab ab;
        return ab;
    }

    /// At a guest flip (one thread at a time). Returns true when the condition changed block.
    bool OnFlip(std::uint64_t now) noexcept {
        if (!on || now < next_switch) {
            return false;
        }
        next_switch = now + block_ns;
        if (block % 2 == 0) { // a new pair: draw its order
            random ^= random << 13;
            random ^= random >> 7;
            random ^= random << 17;
            first = std::uint32_t(random >> 40) & 1;
        }
        const std::uint32_t next = block % 2 == 0 ? first : 1 - first;
        ++block;
        phase.store(next, std::memory_order_release);
        return true;
    }

    [[nodiscard]] bool Active(Inject wanted) const noexcept {
        return on && kind == wanted && phase.load(std::memory_order_relaxed) != 0;
    }

    /// Kind toggle: sets (B) or clears (A) only the chosen bits; ORDER1886_TOGGLE_FILE keeps the rest.
    void ApplyToggle(std::uint64_t& mask) const noexcept {
        if (phase.load(std::memory_order_relaxed)) {
            __atomic_fetch_or(&mask, amount, __ATOMIC_RELEASE);
        } else {
            __atomic_fetch_and(&mask, ~amount, __ATOMIC_RELEASE);
        }
    }

    void Spin(Inject wanted) noexcept {
        if (!on) [[likely]] {
            return;
        }
        std::uint64_t cycles = spin_cycles;
        if (kind == Inject::Move) {
            if (wanted == Inject::Recorder) {
                cycles = owed.exchange(0, std::memory_order_relaxed);
            } else if (wanted != Inject::StageB) {
                return;
            } else if (phase.load(std::memory_order_relaxed) != 0) {
                owed.fetch_add(cycles, std::memory_order_relaxed);
                return;
            }
            if (cycles == 0) {
                return;
            }
        } else if (!Active(wanted)) {
            return;
        }
        const std::uint64_t start = __rdtsc();
        while (__rdtsc() - start < cycles) {
            __builtin_ia32_pause();
        }
        injected.fetch_add(__rdtsc() - start, std::memory_order_relaxed);
    }
};

} // namespace Ps4Timeline
