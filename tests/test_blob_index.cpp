// SPDX-License-Identifier: GPL-2.0-or-later
// R1 deterministic tests for the pipeline-cache in-memory blob index. Compiles the real
// cache_storage.cpp + io_file.cpp against a temp directory (see tests/stubs). Exercises the
// ownership/consistency contract in docs/verification/2026-12-05-r1-blob-index-architecture.md.
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "common/elf_info.h"
#include "common/io_file.h"
#include "common/path_util.h"
#include "video_core/cache_storage.h"

namespace fs = std::filesystem;
using Storage::BlobType;
using Storage::DataBase;

namespace {

fs::path g_root;
fs::path g_cache;

const char* Ext(BlobType t) {
    switch (t) {
    case BlobType::ShaderMeta: return ".meta";
    case BlobType::ShaderBinary: return ".spv";
    case BlobType::PipelineKey: return ".key";
    case BlobType::ShaderProfile: return ".bin";
    }
    return "";
}

fs::path BlobPath(BlobType t, const std::string& name) {
    return g_cache / (name + Ext(t));
}

std::vector<u8> Bytes(const std::string& s) {
    return std::vector<u8>(s.begin(), s.end());
}

std::string Str(const std::vector<u8>& v) {
    return std::string(v.begin(), v.end());
}

// Writes are async (IO worker). Poll until the blob lands on disk so assertions are
// deterministic; fail the test if it never appears.
void WaitForBlob(BlobType t, const std::string& name) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!fs::exists(BlobPath(t, name))) {
        assert(std::chrono::steady_clock::now() < deadline && "blob write timed out");
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

void Save(BlobType t, const std::string& name, const std::string& data) {
    assert(DataBase::Instance().Save(t, name, Bytes(data)));
}

std::string Load(BlobType t, const std::string& name) {
    std::vector<u8> v;
    DataBase::Instance().Load(t, name, v);
    return Str(v);
}

void TestConstructionAndAbsent() {
    // Open on an empty directory: index built, nothing counted, absent loads are empty.
    assert(DataBase::Instance().CountBlobs(BlobType::PipelineKey) == 0);
    assert(Load(BlobType::PipelineKey, "never_saved").empty());
    assert(!fs::exists(BlobPath(BlobType::PipelineKey, "never_saved")));
    std::puts("  construction + absent-skip: OK");
}

void TestSaveLoad() {
    Save(BlobType::PipelineKey, "g_0x1", "pipeline-one");
    WaitForBlob(BlobType::PipelineKey, "g_0x1");
    assert(Load(BlobType::PipelineKey, "g_0x1") == "pipeline-one");
    assert(DataBase::Instance().CountBlobs(BlobType::PipelineKey) == 1);
    // Save followed by Load after the write lands must serve the exact bytes.
    std::puts("  save->load: OK");
}

void TestDuplicate() {
    Save(BlobType::PipelineKey, "g_0x1", "pipeline-one-UPDATED");
    // The file already exists, so wait for the renamed CONTENT, not mere existence.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (Load(BlobType::PipelineKey, "g_0x1") != "pipeline-one-UPDATED") {
        assert(std::chrono::steady_clock::now() < deadline && "duplicate write timed out");
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    assert(Load(BlobType::PipelineKey, "g_0x1") == "pipeline-one-UPDATED");
    assert(DataBase::Instance().CountBlobs(BlobType::PipelineKey) == 1);
    std::puts("  duplicate overwrite: OK");
}

void TestEnumeration() {
    for (int i = 0; i < 8; ++i) {
        Save(BlobType::ShaderMeta, "meta_" + std::to_string(i), "m" + std::to_string(i));
    }
    for (int i = 0; i < 8; ++i) {
        WaitForBlob(BlobType::ShaderMeta, "meta_" + std::to_string(i));
    }
    assert(DataBase::Instance().CountBlobs(BlobType::ShaderMeta) == 8);
    size_t visited = 0;
    DataBase::Instance().ForEachBlob(BlobType::ShaderMeta, [&](std::vector<u8>&& data) {
        ++visited;
        assert(!data.empty());
    });
    assert(visited == 8);
    // stop predicate ends the walk early
    size_t early = 0;
    DataBase::Instance().ForEachBlob(BlobType::ShaderMeta,
                                     [&](std::vector<u8>&&) { ++early; },
                                     [&] { return early >= 3; });
    assert(early == 3);
    std::puts("  enumeration consistency + stop: OK");
}

void TestMissingDeleted() {
    Save(BlobType::ShaderBinary, "spv_del", "binary-data");
    WaitForBlob(BlobType::ShaderBinary, "spv_del");
    assert(Load(BlobType::ShaderBinary, "spv_del") == "binary-data");
    // External deletion: the index said Present, but Load must never yield invalid data.
    fs::remove(BlobPath(BlobType::ShaderBinary, "spv_del"));
    assert(Load(BlobType::ShaderBinary, "spv_del").empty());
    // Self-heal: the stale entry is gone, so it is no longer counted.
    assert(DataBase::Instance().CountBlobs(BlobType::ShaderBinary) == 0);
    std::puts("  missing/deleted self-heal: OK");
}

void TestCorruptIncomplete() {
    // Truncated file (short read) must not yield partial data.
    Save(BlobType::ShaderBinary, "spv_trunc", "0123456789");
    WaitForBlob(BlobType::ShaderBinary, "spv_trunc");
    fs::resize_file(BlobPath(BlobType::ShaderBinary, "spv_trunc"), 4);
    assert(Load(BlobType::ShaderBinary, "spv_trunc").empty());

    // Externally grown file must not yield incomplete data either (size guard).
    Save(BlobType::ShaderBinary, "spv_grow", "abc");
    WaitForBlob(BlobType::ShaderBinary, "spv_grow");
    fs::resize_file(BlobPath(BlobType::ShaderBinary, "spv_grow"), 99);
    assert(Load(BlobType::ShaderBinary, "spv_grow").empty());
    std::puts("  corrupt/incomplete guard: OK");
}

void TestFailedWrite() {
    // A directory occupying the target path makes the worker's rename fail; the blob must
    // be marked absent and never reported valid.
    const auto target = BlobPath(BlobType::PipelineKey, "g_fail");
    fs::create_directories(target);
    Save(BlobType::PipelineKey, "g_fail", "will-not-land");
    // Give the worker time to attempt and fail the rename.
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    assert(Load(BlobType::PipelineKey, "g_fail").empty());
    assert(fs::is_directory(target));
    fs::remove_all(target);
    std::puts("  failed write -> absent: OK");
}

void TestConcurrent() {
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([t, &failures] {
            for (int i = 0; i < 25; ++i) {
                const auto name = "conc_" + std::to_string(t) + "_" + std::to_string(i);
                const auto data = "d" + name;
                if (!DataBase::Instance().Save(BlobType::PipelineKey, name, Bytes(data))) {
                    ++failures;
                }
                std::vector<u8> v;
                DataBase::Instance().Load(BlobType::PipelineKey, name, v);
                DataBase::Instance().CountBlobs(BlobType::PipelineKey);
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    assert(failures == 0);
    // Every blob eventually lands and loads back exactly.
    for (int t = 0; t < 4; ++t) {
        for (int i = 0; i < 25; ++i) {
            const auto name = "conc_" + std::to_string(t) + "_" + std::to_string(i);
            WaitForBlob(BlobType::PipelineKey, name);
            assert(Load(BlobType::PipelineKey, name) == "d" + name);
        }
    }
    std::puts("  concurrent access: OK");
}

void TestInvalidation() {
    DataBase::Instance().Clear();
    assert(DataBase::Instance().CountBlobs(BlobType::PipelineKey) == 0);
    assert(DataBase::Instance().CountBlobs(BlobType::ShaderMeta) == 0);
    assert(Load(BlobType::PipelineKey, "g_0x1").empty());
    std::puts("  clear/invalidation: OK");
}

void TestRestart() {
    for (int i = 0; i < 5; ++i) {
        Save(BlobType::PipelineKey, "restart_" + std::to_string(i), "r" + std::to_string(i));
    }
    for (int i = 0; i < 5; ++i) {
        WaitForBlob(BlobType::PipelineKey, "restart_" + std::to_string(i));
    }
    DataBase::Instance().Close();
    // Reopen rebuilds the index from disk: persisted blobs are visible again.
    DataBase::Instance().Open();
    assert(DataBase::Instance().CountBlobs(BlobType::PipelineKey) == 5);
    for (int i = 0; i < 5; ++i) {
        assert(Load(BlobType::PipelineKey, "restart_" + std::to_string(i)) ==
               "r" + std::to_string(i));
    }
    std::puts("  clean shutdown + restart rebuild: OK");
}

} // namespace

int main() {
    g_root = fs::temp_directory_path() /
             ("order1886_blob_index_test_" + std::to_string(std::chrono::steady_clock::now()
                                                                .time_since_epoch()
                                                                .count()));
    fs::create_directories(g_root);
    Common::FS::SetUserPath(Common::FS::PathType::CacheDir, g_root);
    Common::ElfInfo::Instance().game_serial = "TEST00001";
    g_cache = g_root / "TEST00001";

    DataBase::Instance().Open();
    TestConstructionAndAbsent();
    TestSaveLoad();
    TestDuplicate();
    TestEnumeration();
    TestMissingDeleted();
    TestCorruptIncomplete();
    TestFailedWrite();
    TestConcurrent();
    TestInvalidation();
    TestRestart();
    DataBase::Instance().Close();

    std::error_code ec;
    fs::remove_all(g_root, ec);
    std::puts("blob-index-test: OK");
    return 0;
}
