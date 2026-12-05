// Minimal dependency stand-ins so cache_storage.cpp + io_file.cpp can be unit-tested
// against a real temp directory without the full runtime (no Vulkan, no Core::Emulator).
#include <filesystem>
#include <string>

#include "common/path_util.h"

#ifdef _WIN32
#include "common/ntapi.h"
#endif

namespace Common::FS {

namespace {
std::filesystem::path g_paths[32];
}

const std::filesystem::path& GetUserPath(PathType user_path) {
    return g_paths[static_cast<int>(user_path)];
}
void SetUserPath(PathType user_path, const std::filesystem::path& new_path) {
    g_paths[static_cast<int>(user_path)] = new_path;
}
std::string GetUserPathString(PathType user_path) {
    return GetUserPath(user_path).string();
}
std::string PathToUTF8String(const std::filesystem::path& path) {
    return path.string();
}
bool ValidatePath(const std::filesystem::path&) {
    return true;
}

} // namespace Common::FS

namespace Common {
void SetCurrentThreadName(const char*) {}
} // namespace Common

#ifdef _WIN32
// IOFile::Unlink is never exercised by the cache-storage tests; the pointer only needs
// to exist for the link.
NtSetInformationFile_t NtSetInformationFile = nullptr;
#endif
