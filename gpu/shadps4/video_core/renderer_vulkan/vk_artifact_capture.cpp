// SPDX-License-Identifier: GPL-2.0-or-later
// Issue #27 diagnostics: developer-marked artifact capture (F7/F8/F10).
// See vk_artifact_capture.h. No GPU work happens here: the presenter performs the
// bounded raw dumps; this module keeps small CPU-side rings and writes the manifest.

#include "video_core/renderer_vulkan/vk_artifact_capture.h"

#include <atomic>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <string_view>

namespace Vulkan::ArtifactCapture {
namespace {

constexpr size_t MaxDraws = 32768; ///< a whole burst's per-frame draw windows, dense scenes too
constexpr size_t MaxPresents = 240;
constexpr int ArtifactFrames = 12; ///< ~0.2 s of consecutive presented frames
constexpr int CleanFrames = 12;
constexpr int NowFrames = 6;

struct DrawEntry {
    u64 vs{};
    u64 fs{};
    u64 ns{};
    u32 indices{};
    u32 instances{};
    u32 samples{};
    u32 depth_func{};
    u32 width{};
    u32 height{};
    u64 index_address{};
    u32 first_vertex{};
    u32 first_instance{};
    u32 scissor_x{};
    u32 scissor_y{};
    bool indexed{};
    bool indirect{};
    bool depth_test{};
    bool depth_write{};
    bool guest_bias{};
    bool read_only_depth{};
};

struct PresentEntry {
    u64 ns{};
    u64 address{};
    u64 draws{}; ///< absolute draw counter at present time
    bool loading{};
};

std::mutex rings_mutex;
std::array<DrawEntry, MaxDraws> draws{};
std::array<PresentEntry, MaxPresents> presents{};
size_t draw_pos{};
size_t present_pos{};
u64 draw_total{};

std::atomic<bool> enabled{true};
std::atomic<bool> enabled_init{false};
std::atomic<int> frames_left{0};
std::atomic<int> claimed_frames{0};
std::atomic<int> completed_packages{0};
std::mutex dir_mutex;
std::string dir;
std::string last_package;
std::string mark_name;
u64 event_ns{};

u64 NowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

const char* MarkLabel(Mark mark) {
    switch (mark) {
    case Mark::Artifact:
        return "artifact";
    case Mark::Clean:
        return "clean";
    case Mark::Now:
        return "manual";
    }
    return "?";
}

std::string BaseDir() {
    const char* user = std::getenv("ORDER1886_GPU_USER_DIR");
    const auto base = std::filesystem::path(user && *user ? user : "user") / "captures";
    return (base / "artifact").string();
}

std::string JsonEscape(std::string_view text) {
    std::string out;
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
        }
        out += c;
    }
    return out;
}

const char* EnvOrEmpty(const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "";
}

void WriteManifest() {
    std::string out_dir;
    std::string label;
    {
        std::scoped_lock lock{dir_mutex};
        out_dir = dir;
        label = mark_name;
    }
    if (out_dir.empty()) {
        return;
    }
    const std::filesystem::path path{std::filesystem::path{out_dir} / "manifest.json"};
    std::FILE* handle = std::fopen(path.string().c_str(), "wb");
    if (!handle) {
        std::fprintf(stderr, "artifact-capture: cannot write %s\n", path.string().c_str());
        return;
    }
    const auto tt = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    char stamp[64];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&tt));
    std::fprintf(handle, "{\n");
    std::fprintf(handle, "  \"tool\": \"order1886 artifact capture (issue #27 diagnostics)\",\n");
    std::fprintf(handle, "  \"utc\": \"%s\",\n", stamp);
    std::fprintf(handle, "  \"mark\": \"%s\",\n", label.c_str());
    std::fprintf(handle, "  \"event_ns\": %llu,\n", static_cast<unsigned long long>(event_ns));
    std::fprintf(handle, "  \"frames_dumped\": %d,\n", claimed_frames.load());
    std::fprintf(handle, "  \"total_draws_seen\": %llu,\n",
                 static_cast<unsigned long long>(draw_total));
    std::fprintf(handle, "  \"config\": \"%s\",\n", JsonEscape(EnvOrEmpty("ORDER1886_CONFIG")).c_str());
    std::fprintf(handle, "  \"gpu_user_dir\": \"%s\",\n",
                 JsonEscape(EnvOrEmpty("ORDER1886_GPU_USER_DIR")).c_str());
    std::fprintf(handle, "  \"user_dir\": \"%s\",\n", JsonEscape(EnvOrEmpty("ORDER1886_USER_DIR")).c_str());
    std::fprintf(handle, "  \"raw_frames\": \"display_*.raw and output_*.raw, BGRA8 top-down\",\n");
    {
        std::scoped_lock lock{rings_mutex};
        std::fprintf(handle, "  \"presents\": [\n");
        bool first = true;
        for (const auto& p : presents) {
            if (p.ns == 0) {
                continue;
            }
            std::fprintf(handle, "    %s{\"ns\": %llu, \"buffer\": %llu, \"draws\": %llu, "
                                 "\"loading\": %s}\n",
                         first ? "" : ", ", static_cast<unsigned long long>(p.ns),
                         static_cast<unsigned long long>(p.address),
                         static_cast<unsigned long long>(p.draws), p.loading ? "true" : "false");
            first = false;
        }
        std::fprintf(handle, "  ],\n  \"draws\": [\n");
        first = true;
        for (const auto& d : draws) {
            if (d.ns == 0) {
                continue;
            }
            std::fprintf(handle,
                         "    %s{\"ns\": %llu, \"vs\": %llu, \"fs\": %llu, \"indices\": %u, "
                         "\"instances\": %u, \"indexed\": %s, \"indirect\": %s, \"samples\": %u, "
                         "\"depth\": {\"test\": %s, \"write\": %s, \"func\": %u, \"guest_bias\": "
                         "%s, \"read_only\": %s}, \"area\": [%u, %u], \"index_addr\": %llu, "
                         "\"base\": [%u, %u], \"scissor\": [%u, %u]}\n",
                         first ? "" : ", ", static_cast<unsigned long long>(d.ns),
                         static_cast<unsigned long long>(d.vs),
                         static_cast<unsigned long long>(d.fs), d.indices, d.instances,
                         d.indexed ? "true" : "false", d.indirect ? "true" : "false", d.samples,
                         d.depth_test ? "true" : "false", d.depth_write ? "true" : "false",
                         d.depth_func, d.guest_bias ? "true" : "false",
                         d.read_only_depth ? "true" : "false", d.width, d.height,
                         static_cast<unsigned long long>(d.index_address), d.first_vertex,
                         d.first_instance, d.scissor_x, d.scissor_y);
            first = false;
        }
        std::fprintf(handle, "  ]\n}\n");
    }
    std::fclose(handle);
    std::fprintf(stderr, "artifact-capture: %s package written to %s\n", label.c_str(),
                 out_dir.c_str());
}

} // namespace

bool Enabled() {
    if (!enabled_init.exchange(true)) {
        const char* env = std::getenv("ORDER1886_ARTIFACT_HOTKEY");
        enabled.store(!env || std::strcmp(env, "0") != 0);
    }
    return enabled.load();
}

void Request(Mark mark) {
    if (!Enabled()) {
        return;
    }
    const int frames = mark == Mark::Artifact ? ArtifactFrames
                       : mark == Mark::Clean  ? CleanFrames
                                              : NowFrames;
    const auto ns = NowNs();
    std::string out_dir;
    {
        std::scoped_lock lock{dir_mutex};
        const auto tt = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        char stamp[32];
        std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", std::gmtime(&tt));
        dir = (std::filesystem::path(BaseDir()) / (std::string(stamp) + "-" + MarkLabel(mark)))
                  .string();
        mark_name = MarkLabel(mark);
        event_ns = ns;
        out_dir = dir;
    }
    std::error_code ec;
    std::filesystem::create_directories(out_dir, ec);
    claimed_frames.store(0);
    frames_left.store(frames);
    std::fprintf(stderr, "artifact-capture: %s marked; dumping %d presented frames to %s\n",
                 MarkLabel(mark), frames, out_dir.c_str());
}

bool WantDump() {
    return Enabled() && frames_left.load() > 0;
}

int DumpIndex() {
    return claimed_frames.load();
}

std::string DumpDir() {
    std::scoped_lock lock{dir_mutex};
    return dir;
}

void FrameDumped(u64 display_address) {
    {
        std::scoped_lock lock{rings_mutex};
        if (present_pos > 0) {
            presents[(present_pos - 1) % MaxPresents].address = display_address;
        }
    }
    const int left = --frames_left;
    claimed_frames.fetch_add(1);
    if (left <= 0) {
        WriteManifest();
        {
            std::scoped_lock lock{dir_mutex};
            last_package = dir;
        }
        completed_packages.fetch_add(1);
    }
}

int CompletedPackages() {
    return completed_packages.load();
}

std::string LastPackage() {
    std::scoped_lock lock{dir_mutex};
    return last_package;
}

void NotePresent(u64 timestamp_ns, u64 buffer_address, bool loading) {
    if (!Enabled()) {
        return;
    }
    std::scoped_lock lock{rings_mutex};
    presents[present_pos % MaxPresents] = PresentEntry{timestamp_ns, buffer_address, draw_total,
                                                       loading};
    ++present_pos;
}

void NoteDraw(u64 vs_hash, u64 fs_hash, u32 indices, u32 instances, bool indexed, bool indirect,
              u32 samples, bool depth_test, bool depth_write, u32 depth_func, bool guest_bias,
              u32 width, u32 height, bool read_only_depth, u64 index_address, u32 first_vertex,
              u32 first_instance, u32 scissor_x, u32 scissor_y) {
    if (!Enabled()) {
        return;
    }
    std::scoped_lock lock{rings_mutex};
    draws[draw_pos % MaxDraws] = DrawEntry{vs_hash,     fs_hash,     NowNs(),
                                           indices,     instances,   samples,
                                           depth_func,  width,       height,
                                           index_address, first_vertex, first_instance,
                                           scissor_x,   scissor_y,   indexed,
                                           indirect,    depth_test,  depth_write,
                                           guest_bias,  read_only_depth};
    ++draw_pos;
    ++draw_total;
}

} // namespace Vulkan::ArtifactCapture
