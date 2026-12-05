// SPDX-FileCopyrightText: Copyright 2025 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "common/path_util.h"
#include "common/singleton.h"
#include "common/types.h"

#include <array>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace Storage {

enum class BlobType : u32 {
    ShaderMeta,
    ShaderBinary,
    PipelineKey,
    ShaderProfile,
};

class DataBase {
public:
    static DataBase& Instance() {
        return *Common::Singleton<DataBase>::Instance();
    }

    void Open();
    void Close();
    [[nodiscard]] bool IsOpened() const {
        return opened;
    }
    void FinishPreload();
    /// removes every cached blob (an incompatible cache is rebuilt, not ignored).
    void Clear();

    bool Save(BlobType type, const std::string& name, std::vector<u8>&& data);
    bool Save(BlobType type, const std::string& name, std::vector<u32>&& data);

    void Load(BlobType type, const std::string& name, std::vector<u8>& data);
    void Load(BlobType type, const std::string& name, std::vector<u32>& data);

    /// `stop` returning true ends the walk early (background warm-up at exit).
    void ForEachBlob(BlobType type, const std::function<void(std::vector<u8>&& data)>& func,
                     const std::function<bool()>& stop = {});
    /// blobs are plain files written beside and renamed into place, so other threads
    /// may read them while the IO thread saves (the zip archive cannot).
    [[nodiscard]] bool ConcurrentReads() const;
    /// number of blobs ForEachBlob visits (the loading screen's total).
    size_t CountBlobs(BlobType type);

    // R1 index hooks (used by the free WriteVector/LoadVector helpers). O(1), mutex-guarded.
    void IndexMarkPending(BlobType type, const std::string& name);
    void IndexMarkPresent(BlobType type, const std::string& name, u64 size);
    void IndexMarkAbsent(BlobType type, const std::string& name);
    /// 0=absent (skip open), 1=pending (real open), 2=present (real open, size_out set,
    /// skip GetSize), 3=unknown (legacy real open + GetSize).
    int IndexLookup(BlobType type, const std::string& name, u64& size_out);
    /// R1 diagnostic counters (printf -> native.log). Public so the IO worker can emit them
    /// periodically under ORDER1886_BLOB_INDEX_STATS=1 (Close() is not reached on window-close).
    void IndexLogStats() const;

    /// R2 bounded diagnostic counters (cumulative since process start).
    struct CacheIOStats {
        u64 dropped;        ///< enqueue rejects (queue full or shutting down)
        u64 drop_bytes;     ///< bytes of rejected writes
        u64 drain_dropped;  ///< accepted writes discarded by the shutdown drain deadline
        u64 failures;       ///< write/rename failures
        u64 max_items;      ///< peak queue depth (bounded by ORDER1886_CACHE_QUEUE_ITEMS)
        u64 max_bytes;      ///< peak queued bytes (bounded by ORDER1886_CACHE_QUEUE_BYTES)
        u64 drain_ms;       ///< last clean-Close drain duration
    };
    [[nodiscard]] CacheIOStats GetCacheIOStats() const;

private:
    std::jthread io_worker{};
    std::filesystem::path cache_path{};
    bool opened{};

    // R1: in-memory blob index (ORDER1886_BLOB_INDEX, default on). One mutex guards the
    // maps; every critical section is O(1) and no filesystem call holds the lock. The
    // index never fabricates data: Present entries still open+read the real file and
    // self-heal to Absent on any failure. See docs/verification/2026-12-05-r1-blob-index-architecture.md.
    struct BlobEntry {
        u64 size{};
        bool pending{};
    };
    static constexpr size_t kIndexCapacity = 262144;
    std::array<std::unordered_map<std::string, BlobEntry>, 4> blob_index_{};
    std::mutex index_mutex_{};
    bool index_enabled_{false};
    bool index_complete_{false};
    std::atomic<u64> idx_absent_skips_{0};
    std::atomic<u64> idx_size_skips_{0};
    std::atomic<u64> idx_pending_{0};
    std::atomic<u64> idx_unknown_{0};
    std::atomic<u64> idx_scans_{0};
    std::atomic<u64> idx_count_served_{0};
    std::atomic<u64> idx_foreach_served_{0};

    void IndexBuild();
};

} // namespace Storage
