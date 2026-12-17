// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// PROJECT AMM-1 opt-in memory trace (ORDER1886_AMM_TRACE=<new csv path>). Observation only: nothing here
// changes allocation, GC, staging or submission behaviour. Unset, empty or "0" disables it completely: the
// enable flag is a constant read once at static initialisation, counter helpers return before touching an
// atomic, and no sampler, thread or file exists. Design notes: docs/amm/AMM1_INSTRUMENTATION.md.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <stop_token>
#include <string>
#include <stdexcept>
#include <thread>
#include <vector>

#include "common/types.h"

struct VmaAllocator_T;

namespace Vulkan::AmmTrace {

inline bool ParseEnabled(const char* value) {
    return value && value[0] != '\0' && !(value[0] == '0' && value[1] == '\0');
}

// Copied at static initialisation: the runtime later edits its environment (putenv/setenv). On Windows the
// value is in the ANSI code page; keep trace paths ASCII.
// AMM-CP-003B-W2 root-cause fix: never cache the flag in a SECOND inline variable. Dynamic
// initialisation of inline variables is unordered across translation units; the former
// `inline const bool kEnabled = !kTracePath.empty();` could initialise before kTracePath, read the
// still-empty string and latch tracing OFF for the whole process even with the variable set — the
// live C2-R1-BINS-on failure (no banner, no file; reproduced by test_amm_trace_subprocess.cpp under
// LTO, which reorders the ctor entries). Derive the flag from kTracePath at each use: with a single
// inline variable there is no second unordered initializer, and every consumer is runtime-invoked
// (after static init), so the captured value is the one every reader sees.
inline const std::string kTracePath = [] {
    const char* value = std::getenv("ORDER1886_AMM_TRACE");
    return ParseEnabled(value) ? std::string(value) : std::string();
}();

inline bool Enabled() {
    return !kTracePath.empty();
}

/// Engine-side attribution, updated only while tracing. Byte values are VMA allocation sizes
/// (VmaAllocationInfo::size) unless the name says otherwise.
struct Counters {
    std::atomic<u64> buf_bytes{0};     ///< live UniqueBuffer VMA allocations (includes staging blocks)
    std::atomic<u64> buf_count{0};
    std::atomic<u64> img_bytes{0};     ///< live UniqueImage VMA allocations (texture cache + FSR/HDR/resolve/probe images)
    std::atomic<u64> img_count{0};
    /// Staging pool buffers per MemoryType, requested sizes (≈ subset of buf_bytes, which uses VMA sizes).
    /// Not decremented by the pool destructor at shutdown.
    std::atomic<u64> stg_bytes[3]{};
    std::atomic<u64> stg_ring_trims{0};
    std::atomic<u64> stg_large_trims{0};
    std::atomic<u64> sparse_bytes{0};  ///< raw vkAllocateMemory outside VMA (sparse arenas)
    std::atomic<u64> sparse_calls{0};
    std::atomic<u64> buf_oom_retries{0};
    std::atomic<u64> img_oom_retries{0};
    std::atomic<u64> gc_steps{0};      ///< texture GC frame steps (mirrors gc_tick increments)
    std::atomic<u64> gc_evictions{0};
    std::atomic<u64> gc_pinned_tiled_skips{0};      ///< tiled+downloadable images skipped (cumulative)
    std::atomic<u64> gc_pinned_tiled_skip_bytes{0}; ///< guest (logical) bytes summed per skip event, not live bytes
    // AMM-4 reclamation cost, steady_clock ns. `gc` = TextureCache::RunGarbageCollector passes that do
    // work (images + samplers); `stg` = StagingBufferPool::TickFrame passes past its cadence gate.
    // *_max_ns is the largest single pass since the previous trace row (reset by the sampler).
    std::atomic<u64> rc_gc_calls{0};
    std::atomic<u64> rc_gc_ns{0};
    std::atomic<u64> rc_gc_max_ns{0};
    std::atomic<u64> rc_gc_budget_ns{0}; ///< device memory budget queries inside the GC pass
    std::atomic<u64> rc_gc_lock_ns{0};   ///< waiting for the texture cache mutex inside the GC pass
    std::atomic<u64> rc_stg_calls{0};
    std::atomic<u64> rc_stg_ns{0};
    std::atomic<u64> rc_stg_max_ns{0};
    std::atomic<u64> rc_stg_budget_ns{0};  ///< device memory budget query (pressure tracker)
    std::atomic<u64> rc_stg_scan_ns{0};    ///< building trim state: per-entry IsFree (may refresh the timeline)
    std::atomic<u64> rc_stg_examined{0};   ///< ring blocks + large buffers examined
    std::atomic<u64> rc_stg_destroy_ns{0}; ///< erasing (destroying) trimmed buffers
    std::atomic<u64> rc_req_calls{0};      ///< StagingBufferPool::RequestLarge calls
    std::atomic<u64> rc_req_ns{0};         ///< RequestLarge total (cache scan + any create)
    std::atomic<u64> rc_req_examined{0};   ///< large-cache entries scanned by RequestLarge
};

inline Counters g_counters;

inline Counters& Get() {
    return g_counters;
}

inline void Add(std::atomic<u64>& counter, u64 value) {
    if (Enabled()) {
        counter.fetch_add(value, std::memory_order_relaxed);
    }
}

inline void Sub(std::atomic<u64>& counter, u64 value) {
    if (Enabled()) {
        counter.fetch_sub(value, std::memory_order_relaxed);
    }
}

/// steady_clock ns while tracing, else 0 (callers pass it back to AddElapsed, which ignores it).
inline u64 NowNs() {
    if (!Enabled()) {
        return 0;
    }
    return u64(std::chrono::duration_cast<std::chrono::nanoseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
                   .count());
}

/// Adds the time since `start` (from NowNs) to `total`; raises `max` when given. Returns the elapsed ns.
inline u64 AddElapsed(std::atomic<u64>& total, u64 start, std::atomic<u64>* max = nullptr) {
    if (!Enabled()) {
        return 0;
    }
    const u64 elapsed = NowNs() - start;
    total.fetch_add(elapsed, std::memory_order_relaxed);
    if (max) {
        u64 seen = max->load(std::memory_order_relaxed);
        while (elapsed > seen && !max->compare_exchange_weak(seen, elapsed, std::memory_order_relaxed)) {
        }
    }
    return elapsed;
}

/// Fires at the first call, then once per period of monotonic time; counts whole periods skipped.
struct RateGate {
    u64 period_ns;
    u64 next_ns = 0;
    bool started = false;
    u64 missed = 0;

    bool Due(u64 now_ns) {
        if (!started) {
            started = true;
            next_ns = now_ns + period_ns;
            return true;
        }
        if (now_ns < next_ns) {
            return false;
        }
        const u64 late = (now_ns - next_ns) / period_ns;
        missed += late;
        next_ns += (late + 1) * period_ns;
        return true;
    }
};

/// One CSV row; a metric that cannot be read is written as NA, never as 0.
struct Row {
    struct Field {
        const char* name;
        int kind; // 0 unsigned, 1 float, 2 unavailable
        u64 u;
        double f;
    };
    std::vector<Field> fields;

    void U(const char* name, u64 value) {
        fields.push_back({name, 0, value, 0.0});
    }
    void F(const char* name, double value) {
        fields.push_back({name, 1, 0, value});
    }
    void NA(const char* name) {
        fields.push_back({name, 2, 0, 0.0});
    }
};

inline std::string FormatHeader(const Row& row) {
    std::string out;
    for (const auto& field : row.fields) {
        if (!out.empty()) {
            out += ',';
        }
        out += field.name;
    }
    return out;
}

inline std::string FormatRow(const Row& row) {
    std::string out;
    char buffer[32];
    for (size_t i = 0; i < row.fields.size(); ++i) {
        const auto& field = row.fields[i];
        if (i != 0) {
            out += ',';
        }
        if (field.kind == 0) {
            std::snprintf(buffer, sizeof(buffer), "%llu", static_cast<unsigned long long>(field.u));
            out += buffer;
        } else if (field.kind == 1) {
            std::snprintf(buffer, sizeof(buffer), "%.3f", field.f);
            out += buffer;
        } else {
            out += "NA";
        }
    }
    return out;
}

inline std::filesystem::path Utf8Path(const std::string& path) {
    return std::filesystem::path(
        std::u8string(reinterpret_cast<const char8_t*>(path.data()), path.size()));
}

/// Opens a new file; never truncates existing evidence.
inline std::FILE* OpenNew(const std::string& path) {
#ifdef _WIN32
    try {
        return _wfopen(Utf8Path(path).c_str(), L"wx");
    } catch (const std::exception&) {
        return nullptr;
    }
#else
    return std::fopen(path.c_str(), "wx");
#endif
}

/// Samples on its own thread (never a render or present thread). The light reader must only read
/// atomics and thread-safe queries; the deep reader runs only when the owner creates the marker file.
class Sampler {
public:
    using Reader = std::function<void(Row&)>;
    using DeepReader = std::function<bool(const std::string& label, unsigned index)>;

    Sampler(std::string path_, u64 period_ns_, Reader light_, DeepReader deep_, std::string mark_path_)
        : path{std::move(path_)}, period_ns{period_ns_}, light{std::move(light_)},
          deep{std::move(deep_)}, mark_path{std::move(mark_path_)} {}
    ~Sampler() {
        Stop();
    }
    Sampler(const Sampler&) = delete;
    Sampler& operator=(const Sampler&) = delete;

    bool Start() {
        if (path.empty()) {
            return false;
        }
        std::FILE* opened = OpenNew(path);
        if (!opened) {
            std::fprintf(stderr, "AMM trace: cannot create new trace file %s\n", path.c_str());
            return false;
        }
        return StartWithFile(opened);
    }

    /// Takes ownership of an open stream (also used by the unit test to exercise write failures).
    bool StartWithFile(std::FILE* opened) {
        if (!opened || worker.joinable()) {
            if (opened) {
                std::fclose(opened);
            }
            return false;
        }
        file = opened;
        try {
            worker = std::jthread([this](std::stop_token stop) { Run(stop); });
        } catch (const std::exception&) {
            std::fclose(file);
            file = nullptr;
            std::fprintf(stderr, "AMM trace: cannot start sampler thread\n");
            return false;
        }
        return true;
    }

    void Stop() {
        if (worker.joinable()) {
            worker.request_stop();
            wake.notify_all();
            worker.join();
        }
        if (file) {
            if (std::fflush(file) != 0 || std::fclose(file) != 0) {
                write_errors.fetch_add(1, std::memory_order_relaxed);
            }
            file = nullptr;
            if (write_errors.load() != 0 || dropped.load() != 0) {
                std::fprintf(stderr, "AMM trace: %llu write errors, %llu dropped samples\n",
                             static_cast<unsigned long long>(write_errors.load()),
                             static_cast<unsigned long long>(dropped.load()));
            }
        }
    }

    std::atomic<u64> rows{0};
    std::atomic<u64> write_errors{0};
    std::atomic<u64> missed{0};
    std::atomic<u64> dropped{0}; ///< samples lost to an exception while reading or formatting

private:
    static u64 NowNs() {
        return u64(std::chrono::duration_cast<std::chrono::nanoseconds>(
                       std::chrono::steady_clock::now().time_since_epoch())
                       .count());
    }

    bool TakeMark(std::string& label) {
        if (mark_path.empty()) {
            return false;
        }
        std::error_code ec;
        const auto mark = Utf8Path(mark_path);
        if (!std::filesystem::exists(mark, ec)) {
            return false;
        }
        std::string raw;
        {
            std::ifstream in(mark);
            std::getline(in, raw);
        }
        std::filesystem::remove(mark, ec);
        for (char c : raw) {
            if (label.size() == 32) {
                break;
            }
            if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                c == '-' || c == '_') {
                label += c;
            } else if (c == ' ') {
                label += '_';
            }
        }
        while (!label.empty() && label.back() == '_') {
            label.pop_back();
        }
        if (label.empty()) {
            label = "mark";
        }
        return true;
    }

    /// One row: optional deep snapshot, light read, format, write, flush. Flushed per row because the runtime
    /// usually ends with std::_Exit, which skips Stop(); at 1 Hz on this thread the flush costs nothing.
    void SampleOnce(u64 missed_now, bool& header_written, u64& prev_write_ns, unsigned& deep_index) {
        const u64 t_ns = NowNs();
        const auto unix_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::system_clock::now().time_since_epoch())
                                 .count();
        std::string label;
        const bool marked = TakeMark(label);
        long long deep_ns = -1;
        if (marked && deep) {
            const u64 d0 = NowNs();
            const bool ok = deep(label, deep_index++);
            deep_ns = static_cast<long long>(NowNs() - d0);
            if (!ok) {
                write_errors.fetch_add(1, std::memory_order_relaxed);
            }
        }
        Row row;
        const u64 r0 = NowNs();
        if (light) {
            light(row);
        }
        const u64 read_ns = NowNs() - r0;

        const u64 w0 = NowNs();
        std::string out;
        if (!header_written) {
            out = "t_ns,unix_ms,tag,read_ns,prev_write_ns,deep_ns,missed,dropped,write_errors";
            const std::string names = FormatHeader(row);
            if (!names.empty()) {
                out += ',' + names;
            }
            out += '\n';
        }
        char prefix[320];
        char deep_text[24] = "NA";
        if (deep_ns >= 0) {
            std::snprintf(deep_text, sizeof(deep_text), "%lld", deep_ns);
        }
        std::snprintf(prefix, sizeof(prefix), "%llu,%lld,%s%s,%llu,%llu,%s,%llu,%llu,%llu",
                      static_cast<unsigned long long>(t_ns), static_cast<long long>(unix_ms),
                      marked ? "mark:" : "sample", marked ? label.c_str() : "",
                      static_cast<unsigned long long>(read_ns),
                      static_cast<unsigned long long>(prev_write_ns), deep_text,
                      static_cast<unsigned long long>(missed_now),
                      static_cast<unsigned long long>(dropped.load()),
                      static_cast<unsigned long long>(write_errors.load()));
        out += prefix;
        const std::string values = FormatRow(row);
        if (!values.empty()) {
            out += ',' + values;
        }
        out += '\n';
        if (std::fputs(out.c_str(), file) == EOF || std::fflush(file) != 0) {
            write_errors.fetch_add(1, std::memory_order_relaxed);
        }
        header_written = true;
        rows.fetch_add(1, std::memory_order_relaxed);
        prev_write_ns = NowNs() - w0;
    }

    void Run(std::stop_token stop) {
        RateGate gate{period_ns};
        bool header_written = false;
        u64 prev_write_ns = 0;
        unsigned deep_index = 0;
        while (!stop.stop_requested()) {
            if (gate.Due(NowNs())) {
                missed.store(gate.missed, std::memory_order_relaxed);
                try {
                    SampleOnce(gate.missed, header_written, prev_write_ns, deep_index);
                } catch (const std::exception&) {
                    dropped.fetch_add(1, std::memory_order_relaxed);
                }
            }
            std::unique_lock lock{wake_mutex};
            const u64 now = NowNs();
            const u64 wait_ns = gate.next_ns > now ? gate.next_ns - now : 0;
            wake.wait_for(lock, stop, std::chrono::nanoseconds(wait_ns), [] { return false; });
        }
    }
    std::string path;
    u64 period_ns;
    Reader light;
    DeepReader deep;
    std::string mark_path;
    std::FILE* file = nullptr;
    std::mutex wake_mutex;
    std::condition_variable_any wake;
    std::jthread worker;
};

/// Production entry point (vk_amm_trace.cpp): nullptr unless tracing is enabled and the file was created.
std::unique_ptr<Sampler> StartSampler(VmaAllocator_T* allocator);

} // namespace Vulkan::AmmTrace
