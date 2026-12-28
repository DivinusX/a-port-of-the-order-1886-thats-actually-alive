// SPDX-License-Identifier: GPL-2.0-or-later
// Direct wake-ups for waits inside the runtime (NPO-CP-022), off unless ORDER1886_WAKE=1 and the
// machine has enough hardware threads (Ps4Threads::WakeUps).
//
// Ps4Threads::Backoff sleeps between polls. On Windows its 100 us sleep lasts about 550 us, so a
// waiter often sleeps on after the work is done. Where the runtime itself finishes that work, a
// Gate blocks the waiter and the finishing thread wakes it. The spins before it stay the same, and
// a blocked waiter uses no CPU (#134). The command processor's wait for a guest value (WaitRegMem)
// stays on Backoff: the runtime writes some of those values, the guest others, unannounced.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>

#include "ps4_threads.h"

namespace Ps4Threads {

class Gate {
public:
    /// A blocked waiter also looks by itself this often: a notification lost to a bug costs one
    /// such pause (and shows in `missed`), not a hang. `missed` is an upper bound: libc++ also says
    /// timeout for a wait that was notified after it had run past Recheck.
    static constexpr std::chrono::milliseconds Recheck{10};
    static inline std::atomic<std::uint64_t> blocked{0}, missed{0};

    /// The thread that made the condition true, after it did.
    void Notify() {
        if (!WakeUps()) [[likely]] {
            return;
        }
        // Pairs with the fence in Block(): either this load sees the waiter, or the waiter sees
        // the condition. Without it both can miss each other.
        std::atomic_thread_fence(std::memory_order_seq_cst);
        if (waiters.load(std::memory_order_relaxed) == 0) {
            return;
        }
        {
            // The waiter is either before its check of the condition or already waiting on cv.
            std::scoped_lock lk{mutex};
        }
        cv.notify_all();
    }

    /// One failed poll: Backoff's spins first, then blocks until `done()` (wake mode) or one
    /// timed sleep.
    template <typename Done>
    void Poll(unsigned& spins, Done&& done) {
        if (spins < SpinLimit || !WakeUps()) {
            Backoff(spins);
        } else {
            Block(done);
        }
    }

private:
    template <typename Done>
    void Block(Done&& done) {
        blocked.fetch_add(1, std::memory_order_relaxed);
        waiters.fetch_add(1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_seq_cst);
        {
            std::unique_lock lk{mutex};
            while (!done()) {
                if (cv.wait_for(lk, Recheck) == std::cv_status::timeout && done()) {
                    missed.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
        waiters.fetch_sub(1, std::memory_order_relaxed);
    }

    std::mutex mutex;
    std::condition_variable cv;
    std::atomic<unsigned> waiters{0};
};

/// Numbered work finished by another thread, and the wait for it.
class Progress {
public:
    /// Everything up to `value` is done (one finishing thread, in order).
    void Reach(std::uint64_t value) {
        done.store(value, std::memory_order_release);
        gate.Notify();
    }
    /// One more is done (any thread).
    void Add() {
        done.fetch_add(1, std::memory_order_release);
        gate.Notify();
    }
    [[nodiscard]] bool Reached(std::uint64_t target) const {
        return done.load(std::memory_order_acquire) >= target;
    }
    /// `help` runs before every poll. `spins` past 0 is for the test: block at once.
    template <typename Help>
    void WaitFor(std::uint64_t target, Help&& help, unsigned spins = 0) {
        while (!Reached(target)) {
            help();
            gate.Poll(spins, [&] { return Reached(target); });
        }
    }

private:
    std::atomic<std::uint64_t> done{0};
    Gate gate;
};

} // namespace Ps4Threads
