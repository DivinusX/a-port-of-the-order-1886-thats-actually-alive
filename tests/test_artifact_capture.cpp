// SPDX-License-Identifier: GPL-2.0-or-later
// Issue #27 diagnostics: artifact-capture rings, burst accounting and manifest (CPU-only).
#include "video_core/renderer_vulkan/vk_artifact_capture.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using Vulkan::ArtifactCapture::Mark;

namespace {

std::string ReadFile(const std::filesystem::path& path) {
    std::ifstream file{path};
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

int Expect(bool condition, const char* what) {
    if (!condition) {
        std::cerr << "FAIL: " << what << '\n';
        return 1;
    }
    return 0;
}

} // namespace

int main() {
    const auto dir = std::filesystem::temp_directory_path() / "order1886-artifact-test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
#ifdef _WIN32
    _putenv_s("ORDER1886_GPU_USER_DIR", dir.string().c_str());
#else
    setenv("ORDER1886_GPU_USER_DIR", dir.string().c_str(), 1);
#endif
    int failures = 0;
    // A burst of draws and presents before the mark: the ring must retain them.
    for (int i = 0; i < 2000; ++i) {
        Vulkan::ArtifactCapture::NoteDraw(0xe4fee1c, 0x0a54a188, 33354, 1, true, false, 2, true,
                                          false, 4, false, 1920, 800, true, 0x10a9282900ull, 0, 0,
                                          0, 0);
        if (i % 30 == 0) {
            Vulkan::ArtifactCapture::NotePresent(1000000ull * i, 0x104c7c0000ull, false);
        }
    }
    failures += Expect(!Vulkan::ArtifactCapture::WantDump(), "no burst before a mark");
    Vulkan::ArtifactCapture::Request(Mark::Artifact);
    failures += Expect(Vulkan::ArtifactCapture::WantDump(), "artifact mark arms a burst");
    int dumped = 0;
    while (Vulkan::ArtifactCapture::WantDump()) {
        failures += Expect(Vulkan::ArtifactCapture::DumpIndex() == dumped, "dump index counts");
        Vulkan::ArtifactCapture::FrameDumped(0x104c7c0000ull);
        ++dumped;
    }
    failures += Expect(dumped == 12, "artifact burst is 12 frames");
    // F10: immediate, shorter burst.
    Vulkan::ArtifactCapture::Request(Mark::Now);
    dumped = 0;
    while (Vulkan::ArtifactCapture::WantDump()) {
        Vulkan::ArtifactCapture::FrameDumped(0ull);
        ++dumped;
    }
    failures += Expect(dumped == 6, "manual burst is 6 frames");
    std::error_code ec;
    const auto base = dir / "captures" / "artifact";
    std::vector<std::filesystem::path> packages;
    for (const auto& entry : std::filesystem::directory_iterator(base, ec)) {
        packages.push_back(entry.path());
    }
    failures += Expect(packages.size() == 2, "two packages written");
    std::string manifest;
    for (const auto& package : packages) {
        const auto text = ReadFile(package / "manifest.json");
        if (text.find("\"manual\"") != std::string::npos) {
            manifest = text;
        }
    }
    failures += Expect(!manifest.empty(), "manual manifest found");
    failures += Expect(manifest.find("\"mark\": \"manual\"") != std::string::npos, "mark label");
    failures += Expect(manifest.find("\"frames_dumped\": 6") != std::string::npos, "frame count");
    failures += Expect(manifest.find("\"vs\": 240119324") != std::string::npos ||
                           manifest.find("0xe4fee1c") != std::string::npos,
                       "ring keeps the marked program pair");
    failures += Expect(manifest.find("\"indices\": 33354") != std::string::npos, "ring keeps counts");
    failures += Expect(manifest.find("\"read_only\": true") != std::string::npos,
                       "ring keeps depth layout");
    failures += Expect(manifest.find("\"presents\"") != std::string::npos, "present ring");
    std::cout << "artifact-capture-test: OK\n";
    return failures == 0 ? 0 : 1;
}
