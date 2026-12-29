// SPDX-License-Identifier: GPL-2.0-or-later
// A failed assertion ends the game. A thread that only looks at something can go back to its own recovery point instead
// (runtime_fault_recover), as after a read of memory that is gone. It must hold nothing there that needs a destructor.
#pragma once

#include <stdexcept>
#include <utility>

#include "ps4_toggles.h"

#ifdef _WIN32
extern "C" __attribute__((noreturn)) void ps4_longjmp(sigjmp_buf buffer, int value);
#define siglongjmp(buffer, value) ps4_longjmp(buffer, value)
#endif

namespace Ps4AssertRecover {
/// What a failed assertion of this thread calls before it ends the game; null: nothing. It may not return.
inline thread_local void (*instead)() = nullptr;

inline void ToRecoveryPoint() {
    if (runtime_fault_recover) {
        sigjmp_buf* const back = std::exchange(runtime_fault_recover, nullptr);
        siglongjmp(*back, 1);
    }
}

/// For a thread that holds things which need their destructors: whoever began the piece catches this.
[[noreturn]] inline void Throw() {
    throw std::runtime_error("Assertion failed while working ahead");
}

/// RAII guard for runtime_fault_recover so throwing via Ps4AssertRecover::Throw() never leaves
/// a dangling pointer to a destroyed stack frame's sigjmp_buf.
struct ScopedFaultRecover {
    sigjmp_buf* previous;
    explicit ScopedFaultRecover(sigjmp_buf* buf) noexcept : previous(runtime_fault_recover) {
        runtime_fault_recover = buf;
        std::atomic_signal_fence(std::memory_order_seq_cst);
    }
    ~ScopedFaultRecover() noexcept {
        std::atomic_signal_fence(std::memory_order_seq_cst);
        runtime_fault_recover = previous;
    }
    ScopedFaultRecover(const ScopedFaultRecover&) = delete;
    ScopedFaultRecover& operator=(const ScopedFaultRecover&) = delete;
};
} // namespace Ps4AssertRecover
