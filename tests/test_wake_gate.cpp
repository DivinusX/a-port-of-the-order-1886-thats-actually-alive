// SPDX-License-Identifier: GPL-2.0-or-later
// Ps4Threads::Gate and the copy pool with wake-ups on (default here) and off (ORDER1886_WAKE=0):
// no lost wake-up, no hang, order and memory visibility kept. A lost wake-up costs one Gate::Recheck
// and is counted, so it fails here instead of hanging.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <vector>

#include "ps4_copy.h"
#include "ps4_wait.h"

extern "C" std::uint64_t runtime_disabled_optimizations; // the runtime's, for ps4_toggles.h
std::uint64_t runtime_disabled_optimizations = 0;
namespace Common {
void SetCurrentThreadName(const char*) {} // names only; the real one needs more of the runtime
} // namespace Common

using namespace Ps4Threads;
using Clock = std::chrono::steady_clock;

static unsigned g_random = 1;
static void Jitter(unsigned& random) {
    random = random * 1664525u + 1013904223u;
    for (unsigned n = (random >> 20) % 200; n; --n) {
        __builtin_ia32_pause();
    }
}

/// Fills the store buffer with writes to cold lines, so the next store becomes visible late: a
/// notifier without its fence then reads `waiters` first and misses the waiter.
static void DelayNextStore(std::vector<char>& cold, unsigned& random) {
    for (unsigned i = 0; i < 40; ++i) {
        random = random * 1664525u + 1013904223u;
        cold[(random >> 6) % cold.size()] = char(i);
    }
}

/// Two threads hand a plain value back and forth; every wait blocks at once (no spins).
static void PingPong(unsigned rounds) {
    Progress asked, answered;
    unsigned plain = 0; // guarded by the handshake only: a race or a stale read shows
    std::vector<char> cold(64 << 20); // before the thread: filling it takes longer than Recheck
    std::thread worker{[&] {
        unsigned random = 7;
        for (unsigned i = 1; i <= rounds; ++i) {
            asked.WaitFor(i, [] {}, SpinLimit);
            assert(plain == 2 * i - 1);
            ++plain;
            Jitter(random);
            if (i % 2) {
                DelayNextStore(cold, random);
            }
            answered.Reach(i);
        }
    }};
    for (unsigned i = 1; i <= rounds; ++i) {
        ++plain;
        asked.Add();
        Jitter(g_random);
        answered.WaitFor(i, [] {}, SpinLimit);
        assert(plain == 2 * i);
    }
    worker.join();
}

/// Several waiters on one gate, each for its own value of one counter.
static void ManyWaiters() {
    Gate gate;
    std::atomic<unsigned> value{0};
    constexpr unsigned Last = 20000;
    std::vector<std::thread> waiters;
    for (unsigned t = 0; t < 4; ++t) {
        waiters.emplace_back([&, t] {
            for (unsigned want = 1 + t; want <= Last; want += 1 + t) {
                for (unsigned spins = SpinLimit; value.load(std::memory_order_acquire) < want;) {
                    gate.Poll(spins, [&] { return value.load(std::memory_order_acquire) >= want; });
                }
            }
        });
    }
    for (unsigned i = 0; i < Last; ++i) {
        value.fetch_add(1, std::memory_order_release);
        gate.Notify();
        Jitter(g_random);
    }
    for (auto& thread : waiters) {
        thread.join();
    }
}

/// Four threads blocked on the same event all wake.
static void SameEvent() {
    Progress event, arrived;
    constexpr unsigned Rounds = 200;
    std::vector<std::thread> waiters;
    for (unsigned t = 0; t < 4; ++t) {
        waiters.emplace_back([&] {
            for (unsigned i = 1; i <= Rounds; ++i) {
                arrived.Add();
                event.WaitFor(i, [] {}, SpinLimit);
            }
        });
    }
    for (unsigned i = 1; i <= Rounds; ++i) {
        arrived.WaitFor(4 * i, [] {});
        const auto until = Clock::now() + std::chrono::microseconds(200); // let them block
        while (Clock::now() < until) {
        }
        event.Reach(i);
    }
    for (auto& thread : waiters) {
        thread.join();
    }
}

/// Stage B, the recorder and the copy threads as Scheduler wires them: numbered copies done on a
/// recorder thread, fences signalled from AfterCopies(), and a wait for either.
static void SchedulerWaits(unsigned rounds) {
    Progress copies;
    const auto fences = std::make_shared<Progress>();
    std::atomic<unsigned> queued{0};
    std::vector<unsigned> label(rounds + 1);
    std::thread recorder{[&] {
        unsigned random = 3;
        for (unsigned i = 1; i <= rounds; ++i) {
            while (queued.load(std::memory_order_acquire) < i) {
                __builtin_ia32_pause();
            }
            if (i % 8 == 0) { // past the waiter's spins
                // Not sleep_for(): Windows makes 15 ms of it, longer than Gate::Recheck.
                const auto until = Clock::now() + std::chrono::microseconds(200);
                while (Clock::now() < until) {
                }
            }
            Jitter(random);
            label[i] = 1;
            copies.Reach(i);
            Ps4Copy::Async([&label, i] { label[i] += 1; });
            Ps4Copy::AfterCopies([&label, i, fences] {
                label[i] += 1;
                fences->Add();
            });
        }
    }};
    for (unsigned i = 1; i <= rounds; ++i) {
        queued.store(i, std::memory_order_release);
        if (i % 2) {
            copies.WaitFor(i, [] {});
            assert(copies.Reached(i));
        }
        fences->WaitFor(i, [] { Ps4Copy::WaitAsync(); });
        assert(label[i] == 3); // the copy came before its fence, both before the wait returned
    }
    recorder.join();
}

/// Copies, ordered callbacks and WaitAsync() from two threads at once, as stages A and B do.
static void Pool() {
    std::atomic<unsigned> copies{0}, next_callback{0};
    std::atomic<bool> stop{false};
    std::thread other{[&] {
        while (!stop.load()) {
            Ps4Copy::WaitAsync();
            std::this_thread::yield();
        }
    }};
    unsigned callback = 0;
    for (unsigned round = 1; round <= 4000; ++round) {
        for (unsigned i = 0; i < 6; ++i) {
            Ps4Copy::Async([&, spin = (round * 31 + i * 7) % 400] {
                for (unsigned n = spin; n; --n) {
                    __builtin_ia32_pause();
                }
                copies.fetch_add(1);
            });
            if (i % 3 == 2) {
                const unsigned want = round * 6 - 5 + i;
                Ps4Copy::AfterCopies([&, want, order = callback++] {
                    assert(copies.load() >= want);
                    assert(next_callback.fetch_add(1) == order);
                });
            }
        }
        Ps4Copy::WaitAsync();
        assert(copies.load() == round * 6 && next_callback.load() == callback);
    }
    stop = true;
    other.join();
    // A copy thread already has the only copy: the waiter cannot help, so it blocks every round.
    for (unsigned round = 0; round < 100; ++round) {
        std::atomic<bool> started{false};
        Ps4Copy::Async([&] {
            started = true;
            const auto until = Clock::now() + std::chrono::microseconds(900);
            while (Clock::now() < until) {
            }
        });
        while (!started.load()) {
            __builtin_ia32_pause();
        }
        Ps4Copy::WaitAsync();
    }
    // The caller runs out of items while a copy thread still has one: it has to wait for it.
    const auto caller = std::this_thread::get_id();
    for (unsigned round = 0; round < 300; ++round) {
        std::atomic<unsigned> finished{0};
        Ps4Copy::ParallelFor(3, [&](std::size_t) {
            const auto until = Clock::now() + std::chrono::microseconds(
                                                  std::this_thread::get_id() == caller ? 60 : 900);
            while (Clock::now() < until) {
            }
            finished.fetch_add(1);
        });
        assert(finished.load() == 3);
    }
    std::vector<unsigned> done(64);
    for (unsigned round = 0; round < 2000; ++round) {
        Ps4Copy::ParallelFor(done.size(), [&](std::size_t i) { ++done[i]; });
    }
    for (const auto n : done) {
        assert(n == 2000);
    }
}

int main() {
    static_assert(!WakeAllowed(11) && WakeAllowed(12), "wake-ups are for 12 or more hardware threads");
    // Set before the first use of either: both are read once.
#ifdef _WIN32
    _putenv_s("ORDER1886_COPY_THREADS", "2");
    if (!std::getenv("ORDER1886_WAKE")) {
        _putenv_s("ORDER1886_WAKE", "1");
    }
#else
    setenv("ORDER1886_COPY_THREADS", "2", 1);
    setenv("ORDER1886_WAKE", "1", 0);
#endif
    assert(WakeUps() == (std::getenv("ORDER1886_WAKE")[0] == '1'));
    if (!WakeUps()) { // the default: the same waits on timed sleeps, and nothing ever blocks
        SchedulerWaits(300);
        Pool();
        assert(Gate::blocked.load() == 0 && Gate::missed.load() == 0);
        std::puts("wake-gate-test: OK with wake-ups off");
        return 0;
    }
    const auto start = Clock::now();
    PingPong(200000);
    const auto ping = Clock::now();
    ManyWaiters();
    SameEvent();
    SchedulerWaits(6000);
    Pool();

    // Wakes soon after the work is done.
    Gate gate;
    std::atomic<bool> done{false};
    Clock::time_point finished;
    std::thread finisher{[&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(305));
        finished = Clock::now();
        done.store(true, std::memory_order_release);
        gate.Notify();
    }};
    for (unsigned spins = 0; !done.load(std::memory_order_acquire);) {
        gate.Poll(spins, [&] { return done.load(std::memory_order_acquire); });
    }
    const auto woke = Clock::now();
    finisher.join();
    const double latency = std::chrono::duration<double, std::micro>(woke - finished).count();

    const auto blocked = Gate::blocked.load(), missed = Gate::missed.load();
    std::printf("wake-gate-test: %llu blocked, %llu missed, ping-pong %.1f us, wake %.0f us\n",
                (unsigned long long)blocked, (unsigned long long)missed,
                std::chrono::duration<double, std::micro>(ping - start).count() / 200000, latency);
    std::fflush(stdout); // an assert below would lose it when piped
    assert(blocked > 100000);
    // A small or loaded machine can hold a notifier back past a recheck (seen: 41 on one core); a real
    // loss counts at least 100.
    assert(missed <= 50);
    assert(latency < 5000);
    std::puts("wake-gate-test: OK");
}
