// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// PROJECT AMM-1: production readers for the opt-in memory trace (see vk_amm_trace.h). Runs only on the
// sampler thread; reads atomics, vmaGetHeapBudgets and OS process counters. vmaGetHeapBudgets returns
// cached counters under a read lock, but when >= 30 allocator operations happened since the last driver
// budget fetch it refetches first (write lock + vkGetPhysicalDeviceMemoryProperties2). The cache expiry is
// operation-counted, so sampling adds at most one budget query per second and never makes the budget
// seen by WITHIN_BUDGET allocations older (accepted observer effect, docs/amm/DECISIONS.md). The deep reader (vmaBuildStatsString, walks every block under VMA's locks) runs only
// when the owner creates "<trace>.mark".

#include <array>
#include <memory>
#include <string>

#include "ps4_toggles.h"
#include "video_core/renderer_vulkan/vk_amm_trace.h"
#include <vk_mem_alloc.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <unistd.h>
#endif

namespace Vulkan::AmmTrace {
namespace {

constexpr const char* kHeapFieldSuffix[] = {"usage",      "budget",      "block_bytes",
                                            "alloc_bytes", "block_count", "alloc_count",
                                            "device_local"};
constexpr size_t kHeapFields = std::size(kHeapFieldSuffix);

const char* HeapFieldName(u32 heap, size_t field) {
    static const auto names = [] {
        std::array<std::array<std::string, kHeapFields>, VK_MAX_MEMORY_HEAPS> n{};
        for (u32 h = 0; h < VK_MAX_MEMORY_HEAPS; ++h) {
            for (size_t f = 0; f < kHeapFields; ++f) {
                n[h][f] = "heap" + std::to_string(h) + "_" + kHeapFieldSuffix[f];
            }
        }
        return n;
    }();
    return names[heap][field].c_str();
}

void ReadProcessCounters(Row& row) {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc),
                                sizeof(pmc))) {
        row.U("proc_working_set", pmc.WorkingSetSize);
        row.U("proc_private_bytes", pmc.PrivateUsage);
    } else {
        row.NA("proc_working_set");
        row.NA("proc_private_bytes");
    }
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) {
        row.U("sys_commit_used", status.ullTotalPageFile - status.ullAvailPageFile);
        row.U("sys_commit_limit", status.ullTotalPageFile);
    } else {
        row.NA("sys_commit_used");
        row.NA("sys_commit_limit");
    }
#else
    unsigned long long size = 0, resident = 0;
    std::FILE* statm = std::fopen("/proc/self/statm", "r");
    const bool ok = statm && std::fscanf(statm, "%llu %llu", &size, &resident) == 2;
    if (statm) {
        std::fclose(statm);
    }
    if (ok) {
        row.U("proc_working_set", resident * u64(sysconf(_SC_PAGESIZE)));
    } else {
        row.NA("proc_working_set");
    }
    row.NA("proc_private_bytes");
    row.NA("sys_commit_used");
    row.NA("sys_commit_limit");
#endif
}

} // Anonymous namespace

std::unique_ptr<Sampler> StartSampler(VmaAllocator_T* allocator) {
    if (!Enabled() || !allocator) {
        return nullptr;
    }
    const std::string path = kTracePath;
    auto light = [allocator](Row& row) {
        const VkPhysicalDeviceMemoryProperties* props = nullptr;
        vmaGetMemoryProperties(allocator, &props);
        const u32 heaps = props ? props->memoryHeapCount : 0;
        std::array<VmaBudget, VK_MAX_MEMORY_HEAPS> budgets{};
        vmaGetHeapBudgets(allocator, budgets.data());
        u64 vma_alloc_total = 0;
        for (u32 h = 0; h < heaps; ++h) {
            const VmaBudget& b = budgets[h];
            row.U(HeapFieldName(h, 0), b.usage);
            row.U(HeapFieldName(h, 1), b.budget);
            row.U(HeapFieldName(h, 2), b.statistics.blockBytes);
            row.U(HeapFieldName(h, 3), b.statistics.allocationBytes);
            row.U(HeapFieldName(h, 4), b.statistics.blockCount);
            row.U(HeapFieldName(h, 5), b.statistics.allocationCount);
            row.U(HeapFieldName(h, 6),
                  (props->memoryHeaps[h].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) ? 1 : 0);
            vma_alloc_total += b.statistics.allocationBytes;
        }
        const Counters& c = Get();
        const auto load = [](const std::atomic<u64>& v) { return v.load(std::memory_order_relaxed); };
        const u64 buf = load(c.buf_bytes);
        const u64 img = load(c.img_bytes);
        row.U("vma_alloc_bytes_total", vma_alloc_total);
        row.U("eng_buf_bytes", buf);
        row.U("eng_buf_count", load(c.buf_count));
        row.U("eng_img_bytes", img);
        row.U("eng_img_count", load(c.img_count));
        // VMA allocations not made through UniqueBuffer/UniqueImage: raw vmaCreateImage/vmaCreateBuffer in
        // vk_presenter.cpp (frames, buffers), vk_order_hdr.cpp and vk_temporal_probe.cpp. Comparable units:
        // both sides are VMA allocation sizes. Raw sparse memory is outside VMA and in neither side. May be
        // briefly negative when a sample races a concurrent alloc/free.
        row.F("residual_alloc_bytes", double(vma_alloc_total) - double(buf) - double(img));
        row.U("stg_device_local_bytes", load(c.stg_bytes[0]));
        row.U("stg_host_uncached_bytes", load(c.stg_bytes[1]));
        row.U("stg_host_cached_bytes", load(c.stg_bytes[2]));
        row.U("stg_ring_trims", load(c.stg_ring_trims));
        row.U("stg_large_trims", load(c.stg_large_trims));
        row.U("sparse_raw_bytes", load(c.sparse_bytes));
        row.U("sparse_raw_calls", load(c.sparse_calls));
        row.U("buf_oom_retries", load(c.buf_oom_retries));
        row.U("img_oom_retries", load(c.img_oom_retries));
        row.U("gc_steps", load(c.gc_steps));
        row.U("gc_evictions", load(c.gc_evictions));
        row.U("gc_pinned_tiled_skips", load(c.gc_pinned_tiled_skips));
        row.U("gc_pinned_tiled_skip_guest_bytes_cumulative", load(c.gc_pinned_tiled_skip_bytes));
        row.U("gpu_frames", Ps4Stats::gpu_frames.load(std::memory_order_relaxed));
        row.U("rc_gc_calls", load(c.rc_gc_calls));
        row.U("rc_gc_ns", load(c.rc_gc_ns));
        row.U("rc_gc_max_ns", Get().rc_gc_max_ns.exchange(0, std::memory_order_relaxed));
        row.U("rc_gc_budget_ns", load(c.rc_gc_budget_ns));
        row.U("rc_gc_lock_ns", load(c.rc_gc_lock_ns));
        row.U("rc_stg_calls", load(c.rc_stg_calls));
        row.U("rc_stg_ns", load(c.rc_stg_ns));
        row.U("rc_stg_max_ns", Get().rc_stg_max_ns.exchange(0, std::memory_order_relaxed));
        row.U("rc_stg_budget_ns", load(c.rc_stg_budget_ns));
        row.U("rc_stg_scan_ns", load(c.rc_stg_scan_ns));
        row.U("rc_stg_examined", load(c.rc_stg_examined));
        row.U("rc_stg_destroy_ns", load(c.rc_stg_destroy_ns));
        row.U("rc_req_calls", load(c.rc_req_calls));
        row.U("rc_req_ns", load(c.rc_req_ns));
        row.U("rc_req_examined", load(c.rc_req_examined));
        ReadProcessCounters(row);
    };
    auto deep = [allocator, path](const std::string& label, unsigned index) {
        char* json = nullptr;
        vmaBuildStatsString(allocator, &json, VK_TRUE);
        if (!json) {
            return false;
        }
        const std::string out = path + ".deep-" + std::to_string(index) + "-" + label + ".json";
        std::FILE* file = OpenNew(out);
        const bool ok = file && std::fputs(json, file) != EOF;
        if (file && std::fclose(file) != 0) {
            vmaFreeStatsString(allocator, json);
            return false;
        }
        vmaFreeStatsString(allocator, json);
        return ok;
    };
    auto sampler = std::make_unique<Sampler>(path, 1'000'000'000ull, light, deep, path + ".mark");
    if (!sampler->Start()) {
        return nullptr;
    }
    std::fprintf(stderr, "AMM trace: writing %s (marker: %s.mark)\n", path.c_str(), path.c_str());
    return sampler;
}

} // namespace Vulkan::AmmTrace
