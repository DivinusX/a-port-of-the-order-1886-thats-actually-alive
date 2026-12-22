// SPDX-FileCopyrightText: Copyright 2025-2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "common/elf_info.h"
#include "common/io_file.h"
#include "common/logging/log.h"
#include "common/polyfill_thread.h"
#include "common/thread.h"
#include "core/emulator_settings.h"
#include "shader_recompiler/unorm_decode.h"

#include "video_core/cache_storage.h"

#include <miniz.h>

#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <future>
#include <mutex>
#include <queue>

namespace {

std::mutex submit_mutex{};
u32 num_requests{};
std::condition_variable_any request_cv{};
struct IoRequest {
    std::packaged_task<void()> task;
    size_t bytes{};
};
std::queue<IoRequest> req_queue{};
std::mutex m_request{};
size_t queued_bytes{};
std::atomic<bool> shutting_down{false};

// R2 queue bounds (env-overridable for deterministic tests; read per call so a test can
// tighten them). Cache blobs are regenerable, so a full queue drops the write (counted)
// rather than blocking the gameplay-critical thread.
size_t QueueMaxItems() {
    const char* e = std::getenv("ORDER1886_CACHE_QUEUE_ITEMS");
    return e ? static_cast<size_t>(std::strtoull(e, nullptr, 10)) : size_t{2048};
}
size_t QueueMaxBytes() {
    const char* e = std::getenv("ORDER1886_CACHE_QUEUE_BYTES");
    return e ? static_cast<size_t>(std::strtoull(e, nullptr, 10)) : size_t{128} << 20;
}

// R2 bounded diagnostic counters.
std::atomic<u64> r2_dropped{0};
std::atomic<u64> r2_drop_bytes{0};
std::atomic<u64> r2_drain_dropped{0};
std::atomic<u64> r2_failures{0};
std::atomic<u64> r2_max_items{0};
std::atomic<u64> r2_max_bytes{0};
std::atomic<u64> r2_drain_ms{0};

mz_zip_archive zip_ar{};
bool ar_is_read_only{true};

} // namespace

namespace Storage {

void ProcessIO(const std::stop_token& stoken) {
    Common::SetCurrentThreadName("shadPS4:PipelineCacheIO");

    const auto drain_one = [&]() -> bool {
        IoRequest req{};
        {
            std::scoped_lock lock{m_request};
            if (req_queue.empty()) {
                return false;
            }
            req = std::move(req_queue.front());
            req_queue.pop();
            queued_bytes -= req.bytes;
        }
        if (req.task.valid()) {
            req.task();
            req.task.get_future().wait();
        }
        {
            std::scoped_lock lk{submit_mutex};
            --num_requests;
        }
        static std::atomic<u64> processed{0};
        if (++processed % 1000 == 0 && std::getenv("ORDER1886_BLOB_INDEX_STATS")) {
            DataBase::Instance().IndexLogStats();
        }
        return true;
    };

    while (true) {
        {
            std::unique_lock lk{submit_mutex};
            Common::CondvarWait(request_cv, lk, stoken, [&] { return num_requests > 0; });
        }
        if (stoken.stop_requested()) {
            // Guard late enqueues on EVERY shutdown path (explicit Close() or the io_worker
            // jthread destructor at process exit), so nothing races into a draining worker.
            std::scoped_lock lock{m_request};
            shutting_down.store(true, std::memory_order_release);
        }
        // Drain everything queued. This also runs once after stop is requested, so accepted
        // writes are persisted on clean shutdown (R2). A generous deadline prevents an
        // indefinite hang on a pathological disk; the remainder is dropped and counted
        // (cache blobs are regenerable, never mandatory persistence).
        const auto drain_start = std::chrono::steady_clock::now();
        while (drain_one()) {
            if (stoken.stop_requested() &&
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - drain_start).count() > 30000) {
                std::scoped_lock lock{m_request};
                while (!req_queue.empty()) {
                    queued_bytes -= req_queue.front().bytes;
                    req_queue.pop();
                    r2_drain_dropped.fetch_add(1, std::memory_order_relaxed);
                }
                break;
            }
        }
        if (stoken.stop_requested()) {
            break;
        }
    }
}

constexpr std::string GetBlobFileExtension(BlobType type) {
    switch (type) {
    case BlobType::ShaderMeta: {
        return "meta";
    }
    case BlobType::ShaderBinary: {
        return "spv";
    }
    case BlobType::PipelineKey: {
        return "key";
    }
    case BlobType::ShaderProfile: {
        return "bin";
    }
    default:
        UNREACHABLE();
    }
}

void DataBase::Open() {
    if (opened) {
        return;
    }

    const auto& game_info = Common::ElfInfo::Instance();

    using namespace Common::FS;
    // Keep NbN per-invocation shader cache isolated per selector combination so
    // stale pre-NbN shader blobs are never loaded and rollback to =0 reuses the
    // untouched original cache directory.
    const auto parse_env_default_on = [](const char* name) noexcept {
        const char* s = std::getenv(name);
        if (!s || s[0] == '\0') {
            return true;
        }
        return !(s[0] == '0' || s[0] == 'n' || s[0] == 'N' || s[0] == 'f' || s[0] == 'F');
    };
    const bool vs1077_pi = parse_env_default_on("ORDER1886_VS1077_PER_INVOCATION");
    const bool vs5c48_pi = parse_env_default_on("ORDER1886_VS5C48_PER_INVOCATION");
    std::string cache_name{game_info.GameSerial()};
    if (vs1077_pi) {
        cache_name += "-vs1077pi";
    }
    if (vs5c48_pi) {
        cache_name += "-vs5c48pi";
    }
    if (Shader::UnormDecodeN1Enabled()) {
        cache_name += "-unorm8n1";
    }
    if (EmulatorSettings.IsPipelineCacheArchived()) {
        mz_zip_zero_struct(&zip_ar);

        cache_path = GetUserPath(PathType::CacheDir) /
                     std::filesystem::path{cache_name}.replace_extension(".zip");

        if (!mz_zip_reader_init_file(&zip_ar, cache_path.string().c_str(),
                                     MZ_ZIP_FLAG_READ_ALLOW_WRITING) ||
            !mz_zip_validate_archive(&zip_ar, 0)) {
            LOG_INFO(Render, "Cache archive {} is not found or archive is corrupted",
                     cache_path.string().c_str());
            mz_zip_reader_end(&zip_ar);
            mz_zip_writer_init_file(&zip_ar, cache_path.string().c_str(), 0);
        }
    } else {
        cache_path = GetUserPath(PathType::CacheDir) / cache_name;
        if (!std::filesystem::exists(cache_path)) {
            std::filesystem::create_directories(cache_path);
        }
    }

    {
        std::scoped_lock lock{m_request};
        shutting_down.store(false, std::memory_order_release);
        queued_bytes = 0;
    }
    io_worker = std::jthread{ProcessIO};
    index_enabled_ = EmulatorSettings.IsBlobIndexEnabled() &&
                     !EmulatorSettings.IsPipelineCacheArchived();
    index_complete_ = false;
    if (index_enabled_) {
        IndexBuild();
    }
    opened = true;
}

void DataBase::Close() {
    if (!IsOpened()) {
        return;
    }

    // Reject new enqueues before stopping the worker so the drain is race-free (R2).
    {
        std::scoped_lock lock{m_request};
        shutting_down.store(true, std::memory_order_release);
    }
    const auto drain_start = std::chrono::steady_clock::now();
    io_worker.request_stop();
    io_worker.join(); // ProcessIO drains accepted writes, then exits
    r2_drain_ms.store(static_cast<u64>(std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now() - drain_start).count()),
                      std::memory_order_relaxed);

    if (EmulatorSettings.IsPipelineCacheArchived()) {
        mz_zip_writer_finalize_archive(&zip_ar);
        mz_zip_writer_end(&zip_ar);
    }

    IndexLogStats();
    {
        std::scoped_lock lk{index_mutex_};
        for (auto& m : blob_index_) {
            m.clear();
        }
        index_complete_ = false;
    }
    index_enabled_ = false;
    {
        std::scoped_lock lock{m_request};
        while (!req_queue.empty()) {
            queued_bytes -= req_queue.front().bytes;
            req_queue.pop();
        }
        queued_bytes = 0;
        // shutting_down stays true until the next Open(): a Save racing past the opened
        // check must still be rejected rather than enqueue into a joined worker.
    }
    {
        std::scoped_lock lk{submit_mutex};
        num_requests = 0;
    }
    opened = false;
    LOG_INFO(Render, "Cache dumped");
}

template <typename T>
bool WriteVector(const BlobType type, std::filesystem::path&& path_, std::vector<T>&& v) {
    const auto stem = path_.stem().string();
    const size_t bytes = v.size() * sizeof(T);
    DataBase::Instance().IndexMarkPending(type, stem);
    bool rejected = false;
    {
        std::scoped_lock lock{m_request};
        if (shutting_down.load(std::memory_order_acquire) ||
            req_queue.size() >= QueueMaxItems() || queued_bytes + bytes > QueueMaxBytes()) {
            rejected = true;
        } else {
            auto request = std::packaged_task<void()>{
                [path_, type, stem, v = std::move(v)]() {
                    auto path{path_};
                    path.replace_extension(GetBlobFileExtension(type));
                    if (EmulatorSettings.IsPipelineCacheArchived()) {
                        ASSERT_MSG(!ar_is_read_only,
                                   "The archive is read-only. Did you forget to call `FinishPreload`?");
                        if (!mz_zip_writer_add_mem(&zip_ar, path.string().c_str(), v.data(),
                                                   v.size() * sizeof(T), MZ_BEST_COMPRESSION)) {
                            LOG_ERROR(Render, "Failed to add {} to the archive", path.string().c_str());
                            r2_failures.fetch_add(1, std::memory_order_relaxed);
                        }
                    } else {
                        // write beside and rename into place, so an interrupted write never
                        // leaves a truncated blob that the next start would load.
                        using namespace Common::FS;
                        auto temp{path};
                        temp += ".tmp";
                        {
                            const auto file = IOFile{temp, FileAccessMode::Create};
                            if (!file.IsOpen() || file.Write(v) != v.size()) {
                                DataBase::Instance().IndexMarkAbsent(type, stem);
                                r2_failures.fetch_add(1, std::memory_order_relaxed);
                                return;
                            }
                        }
                        std::error_code error;
                        std::filesystem::rename(temp, path, error);
                        if (error) {
                            DataBase::Instance().IndexMarkAbsent(type, stem);
                            r2_failures.fetch_add(1, std::memory_order_relaxed);
                        } else {
                            DataBase::Instance().IndexMarkPresent(type, stem, v.size() * sizeof(T));
                        }
                    }
                }};
            req_queue.push(IoRequest{std::move(request), bytes});
            queued_bytes += bytes;
            if (req_queue.size() > r2_max_items.load(std::memory_order_relaxed)) {
                r2_max_items.store(req_queue.size(), std::memory_order_relaxed);
            }
            if (queued_bytes > r2_max_bytes.load(std::memory_order_relaxed)) {
                r2_max_bytes.store(queued_bytes, std::memory_order_relaxed);
            }
        }
    }
    if (rejected) {
        // Regenerable cache write rejected (shutdown or queue full): never block gameplay.
        // The index must not claim a blob that will not be written.
        DataBase::Instance().IndexMarkAbsent(type, stem);
        r2_dropped.fetch_add(1, std::memory_order_relaxed);
        r2_drop_bytes.fetch_add(bytes, std::memory_order_relaxed);
        return false;
    }

    std::scoped_lock lk{submit_mutex};
    ++num_requests;
    request_cv.notify_one();
    return true;
}

template <typename T>
void LoadVector(BlobType type, std::filesystem::path& path, std::vector<T>& v) {
    using namespace Common::FS;
    const auto stem = path.stem().string();
    path.replace_extension(GetBlobFileExtension(type));
    if (EmulatorSettings.IsPipelineCacheArchived()) {
        int index{-1};
        index = mz_zip_reader_locate_file(&zip_ar, path.string().c_str(), nullptr, 0);
        if (index < 0) {
            LOG_WARNING(Render, "File {} is not found in the archive", path.string().c_str());
            return;
        }
        mz_zip_archive_file_stat stat{};
        mz_zip_reader_file_stat(&zip_ar, index, &stat);
        v.resize(stat.m_uncomp_size / sizeof(T));
        mz_zip_reader_extract_to_mem(&zip_ar, index, v.data(), stat.m_uncomp_size, 0);
    } else {
        u64 indexed_size = 0;
        const int state = DataBase::Instance().IndexLookup(type, stem, indexed_size);
        if (state == 0) {
            // Known absent: return empty without touching the filesystem.
            return;
        }
        const auto file = IOFile{path, FileAccessMode::Read};
        if (!file.IsOpen()) {
            // Present entry whose file vanished (external delete) or pending write not yet
            // renamed: self-heal so the blob is recompiles, never reported valid.
            DataBase::Instance().IndexMarkAbsent(type, stem);
            return;
        }
        const u64 bytes = (state == 2) ? indexed_size : file.GetSize();
        v.resize(bytes / sizeof(T));
        if (file.Read(v) != v.size()) {
            v.clear();
            DataBase::Instance().IndexMarkAbsent(type, stem);
            return;
        }
        if (state == 2) {
            // Guard the hard rule: an externally grown file must not yield incomplete data.
            file.Seek(0, SeekOrigin::End);
            if (static_cast<u64>(file.Tell()) != indexed_size) {
                v.clear();
                DataBase::Instance().IndexMarkAbsent(type, stem);
            }
        }
    }
}

bool DataBase::Save(BlobType type, const std::string& name, std::vector<u8>&& data) {
    if (!opened) {
        return false;
    }

    auto path = EmulatorSettings.IsPipelineCacheArchived() ? std::filesystem::path{name}
                                                           : cache_path / name;
    return WriteVector(type, std::move(path), std::move(data));
}

bool DataBase::Save(BlobType type, const std::string& name, std::vector<u32>&& data) {
    if (!opened) {
        return false;
    }

    auto path = EmulatorSettings.IsPipelineCacheArchived() ? std::filesystem::path{name}
                                                           : cache_path / name;
    return WriteVector(type, std::move(path), std::move(data));
}

void DataBase::Load(BlobType type, const std::string& name, std::vector<u8>& data) {
    if (!opened) {
        return;
    }

    auto path = EmulatorSettings.IsPipelineCacheArchived() ? std::filesystem::path{name}
                                                           : cache_path / name;
    return LoadVector(type, path, data);
}

void DataBase::Load(BlobType type, const std::string& name, std::vector<u32>& data) {
    if (!opened) {
        return;
    }

    auto path = EmulatorSettings.IsPipelineCacheArchived() ? std::filesystem::path{name}
                                                           : cache_path / name;
    return LoadVector(type, path, data);
}

size_t DataBase::CountBlobs(BlobType type) {
    if (index_enabled_ && index_complete_) {
        std::scoped_lock lk{index_mutex_};
        idx_count_served_.fetch_add(1, std::memory_order_relaxed);
        size_t count = 0;
        for (const auto& [name, entry] : blob_index_[static_cast<size_t>(type)]) {
            count += !entry.pending;
        }
        return count;
    }
    const auto& ext = GetBlobFileExtension(type);
    size_t count = 0;
    if (EmulatorSettings.IsPipelineCacheArchived()) {
        const auto num_files = mz_zip_reader_get_num_files(&zip_ar);
        for (int index = 0; index < num_files; ++index) {
            std::array<char, MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE> file_name{};
            mz_zip_reader_get_filename(&zip_ar, index, file_name.data(), file_name.size());
            count += std::string{file_name.data()}.ends_with(ext);
        }
        return count;
    }
    idx_scans_.fetch_add(1, std::memory_order_relaxed);
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator{cache_path, error}) {
        count += entry.path().extension().string().ends_with(ext);
    }
    return count;
}

bool DataBase::ConcurrentReads() const {
    return !EmulatorSettings.IsPipelineCacheArchived();
}

void DataBase::ForEachBlob(BlobType type, const std::function<void(std::vector<u8>&& data)>& func,
                           const std::function<bool()>& stop) {
    if (index_enabled_ && index_complete_) {
        std::vector<std::string> names;
        {
            std::scoped_lock lk{index_mutex_};
            idx_foreach_served_.fetch_add(1, std::memory_order_relaxed);
            for (const auto& [name, entry] : blob_index_[static_cast<size_t>(type)]) {
                if (!entry.pending) {
                    names.push_back(name);
                }
            }
        }
        for (const auto& name : names) {
            if (stop && stop()) {
                return;
            }
            std::vector<u8> data;
            Load(type, name, data);
            if (!data.empty()) {
                func(std::move(data));
            }
        }
        return;
    }
    const auto& ext = GetBlobFileExtension(type);
    if (EmulatorSettings.IsPipelineCacheArchived()) {
        const auto num_files = mz_zip_reader_get_num_files(&zip_ar);
        for (int index = 0; index < num_files; ++index) {
            std::array<char, MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE> file_name{};
            file_name.fill(0);
            mz_zip_reader_get_filename(&zip_ar, index, file_name.data(), file_name.size());
            if (std::string{file_name.data()}.ends_with(ext)) {
                mz_zip_archive_file_stat stat{};
                mz_zip_reader_file_stat(&zip_ar, index, &stat);
                std::vector<u8> data(stat.m_uncomp_size);
                mz_zip_reader_extract_to_mem(&zip_ar, index, data.data(), data.size(), 0);
                func(std::move(data));
            }
        }
    } else {
        idx_scans_.fetch_add(1, std::memory_order_relaxed);
        for (const auto& file_name : std::filesystem::directory_iterator{cache_path}) {
            if (stop && stop()) {
                return;
            }
            if (file_name.path().extension().string().ends_with(ext)) {
                using namespace Common::FS;
                const auto& file = IOFile{file_name, FileAccessMode::Read};
                if (file.IsOpen()) {
                    std::vector<u8> data(file.GetSize());
                    file.Read(data);
                    func(std::move(data));
                }
            }
        }
    }
}

void DataBase::Clear() {
    if (!opened || EmulatorSettings.IsPipelineCacheArchived()) {
        return;
    }
    {
        std::scoped_lock lk{index_mutex_};
        for (auto& m : blob_index_) {
            m.clear();
        }
    }
    idx_scans_.fetch_add(1, std::memory_order_relaxed);
    std::error_code ec;
    [[maybe_unused]] u64 removed = 0;
    for (const auto& entry : std::filesystem::directory_iterator(cache_path, ec)) {
        if (entry.is_regular_file(ec) && std::filesystem::remove(entry.path(), ec)) {
            ++removed;
        }
    }
    LOG_WARNING(Render, "Pipeline cache cleared ({} files): it is rebuilt for this build", removed);
}

void DataBase::FinishPreload() {
    if (EmulatorSettings.IsPipelineCacheArchived()) {
        mz_zip_writer_init_from_reader(&zip_ar, cache_path.string().c_str());
        ar_is_read_only = false;
    }
}

void DataBase::IndexBuild() {
    std::scoped_lock lk{index_mutex_};
    for (auto& m : blob_index_) {
        m.clear();
    }
    index_complete_ = false;
    idx_scans_.fetch_add(1, std::memory_order_relaxed);
    std::error_code ec;
    size_t total = 0;
    for (const auto& entry : std::filesystem::directory_iterator{cache_path, ec}) {
        if (ec) {
            break;
        }
        std::error_code fe;
        if (!entry.is_regular_file(fe) || fe) {
            continue;
        }
        const auto& p = entry.path();
        const auto ext = p.extension().string();
        int t = -1;
        for (int i = 0; i < 4; ++i) {
            if (ext == "." + GetBlobFileExtension(static_cast<BlobType>(i))) {
                t = i;
                break;
            }
        }
        if (t < 0) {
            continue; // ignores .tmp leftovers and unknown extensions
        }
        if (total >= kIndexCapacity) {
            for (auto& m : blob_index_) {
                m.clear();
            }
            return; // index_complete_ stays false -> full filesystem fallback
        }
        std::error_code se;
        const auto sz = entry.file_size(se);
        if (se) {
            continue;
        }
        blob_index_[t].emplace(p.stem().string(), BlobEntry{sz, false});
        ++total;
    }
    index_complete_ = !ec;
}

void DataBase::IndexMarkPending(BlobType type, const std::string& name) {
    if (!index_enabled_ || !index_complete_) {
        return;
    }
    std::scoped_lock lk{index_mutex_};
    auto& m = blob_index_[static_cast<size_t>(type)];
    if (m.find(name) == m.end() && m.size() >= kIndexCapacity) {
        index_complete_ = false;
        for (auto& mm : blob_index_) {
            mm.clear();
        }
        return;
    }
    m[name] = BlobEntry{0, true};
}

void DataBase::IndexMarkPresent(BlobType type, const std::string& name, u64 size) {
    if (!index_enabled_ || !index_complete_) {
        return;
    }
    std::scoped_lock lk{index_mutex_};
    auto& m = blob_index_[static_cast<size_t>(type)];
    if (m.find(name) == m.end() && m.size() >= kIndexCapacity) {
        index_complete_ = false;
        for (auto& mm : blob_index_) {
            mm.clear();
        }
        return;
    }
    m[name] = BlobEntry{size, false};
}

void DataBase::IndexMarkAbsent(BlobType type, const std::string& name) {
    if (!index_enabled_) {
        return;
    }
    std::scoped_lock lk{index_mutex_};
    blob_index_[static_cast<size_t>(type)].erase(name);
}

int DataBase::IndexLookup(BlobType type, const std::string& name, u64& size_out) {
    if (!index_enabled_ || !index_complete_) {
        idx_unknown_.fetch_add(1, std::memory_order_relaxed);
        return 3;
    }
    std::scoped_lock lk{index_mutex_};
    const auto& m = blob_index_[static_cast<size_t>(type)];
    const auto it = m.find(name);
    if (it == m.end()) {
        idx_absent_skips_.fetch_add(1, std::memory_order_relaxed);
        return 0;
    }
    if (it->second.pending) {
        idx_pending_.fetch_add(1, std::memory_order_relaxed);
        return 1;
    }
    size_out = it->second.size;
    idx_size_skips_.fetch_add(1, std::memory_order_relaxed);
    return 2;
}

void DataBase::IndexLogStats() const {
    // printf (not LOG_INFO): the shim's default log level is warning, and these counters
    // are the R1/R2 diagnostic — they must reach native.log like the warm-up summary does.
    if (index_enabled_) {
        std::printf("Blob index: absent-skips=%llu size-skips=%llu pending=%llu unknown=%llu "
                    "scans=%llu count-served=%llu foreach-served=%llu\n",
                    static_cast<unsigned long long>(idx_absent_skips_.load()),
                    static_cast<unsigned long long>(idx_size_skips_.load()),
                    static_cast<unsigned long long>(idx_pending_.load()),
                    static_cast<unsigned long long>(idx_unknown_.load()),
                    static_cast<unsigned long long>(idx_scans_.load()),
                    static_cast<unsigned long long>(idx_count_served_.load()),
                    static_cast<unsigned long long>(idx_foreach_served_.load()));
    }
    std::printf("Cache IO: dropped=%llu drop-bytes=%llu drain-dropped=%llu failures=%llu "
                "max-items=%llu max-bytes=%llu drain-ms=%llu\n",
                static_cast<unsigned long long>(r2_dropped.load()),
                static_cast<unsigned long long>(r2_drop_bytes.load()),
                static_cast<unsigned long long>(r2_drain_dropped.load()),
                static_cast<unsigned long long>(r2_failures.load()),
                static_cast<unsigned long long>(r2_max_items.load()),
                static_cast<unsigned long long>(r2_max_bytes.load()),
                static_cast<unsigned long long>(r2_drain_ms.load()));
}

DataBase::CacheIOStats DataBase::GetCacheIOStats() const {
    return CacheIOStats{r2_dropped.load(),       r2_drop_bytes.load(),
                        r2_drain_dropped.load(), r2_failures.load(),
                        r2_max_items.load(),     r2_max_bytes.load(),
                        r2_drain_ms.load()};
}

} // namespace Storage
