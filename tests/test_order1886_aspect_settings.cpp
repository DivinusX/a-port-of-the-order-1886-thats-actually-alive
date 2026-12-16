// WP-02B: F1 framing control backing (Issue lineage: PR #78 / Oreo81 Vert+ foundation).
// Production code under test: gpu/shim/ps4_settings.cpp — the pure aspect parsers (requested in
// the launcher's settings.json, effective in prepared/prepared.json) and the string-value
// launcher-settings writer used by the F1 "Cinematic framing" row.
#undef NDEBUG
#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

#include "ps4_settings.h"

// The loader's guest memory access (src/probe.c): no game image here; cheats are only parsed.
extern "C" int runtime_guest_peek(uint64_t, unsigned char*, size_t) { return -2; }
extern "C" int runtime_guest_patch(uint64_t, const unsigned char*, const unsigned char*, size_t) { return -2; }

namespace fs = std::filesystem;

namespace {
void WriteFile(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
    assert(out);
}
std::string ReadFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
} // namespace

int main() {
    // --- ParseEffectiveAspect: the framing the prepared image actually uses.
    assert(Ps4Settings::ParseEffectiveAspect("") == -1);
    assert(Ps4Settings::ParseEffectiveAspect("{}") == -1);
    assert(Ps4Settings::ParseEffectiveAspect("{\"aspect_ratio\": \"original\"}") == 0);
    assert(Ps4Settings::ParseEffectiveAspect("{\"aspect_ratio\": \"16:9\"}") == 1);
    // prepared.json records the value in inputs and in display_profile; either occurrence counts.
    assert(Ps4Settings::ParseEffectiveAspect(
               "{\"inputs\": {\"aspect_ratio\": \"16:9\"}, \"display_profile\": "
               "{\"aspect_ratio\": \"16:9\", \"applied\": true}}") == 1);
    assert(Ps4Settings::ParseEffectiveAspect(
               "{\"inputs\": {\"aspect_ratio\": \"original\"}, \"display_profile\": "
               "{\"aspect_ratio\": \"original\"}}") == 0);
    // Compact separators (no space after the colon) parse the same.
    assert(Ps4Settings::ParseEffectiveAspect("{\"aspect_ratio\":\"16:9\"}") == 1);
    // An unrelated "aspect_ratio" mention with an unknown value is not a receipt.
    assert(Ps4Settings::ParseEffectiveAspect("{\"aspect_ratio\": \"21:9\"}") == -1);
    // Key position required: a string VALUE equal to "aspect_ratio" must not shadow the key.
    assert(Ps4Settings::ParseRequestedAspect(
               "{\"game_dir\": \"aspect_ratio\", \"runtime\": \"x\", \"aspect_ratio\": \"16:9\"}") == 1);
    assert(Ps4Settings::ParseEffectiveAspect(
               "{\"inputs\": {\"note\": \"aspect_ratio\"}, \"display_profile\": "
               "{\"aspect_ratio\": \"16:9\"}}") == 1);

    // --- ParseRequestedAspect: the framing the launcher will prepare next.
    assert(Ps4Settings::ParseRequestedAspect("{}") == -1);
    assert(Ps4Settings::ParseRequestedAspect("{\"aspect_ratio\": \"original\", \"vsync\": true}") == 0);
    assert(Ps4Settings::ParseRequestedAspect("{\"aspect_ratio\":\"16:9\"}") == 1);
    // Only the first occurrence counts (settings.json carries one key).
    assert(Ps4Settings::ParseRequestedAspect(
               "{\"aspect_ratio\": \"16:9\", \"other\": \"aspect_ratio\": x}") == 1);

    // --- StoreLauncherString: atomic in-place replacement of a quoted value.
    fs::path dir = fs::temp_directory_path() / "order1886-aspect-store";
    fs::remove_all(dir);
    fs::create_directories(dir);
    fs::current_path(dir);
    WriteFile("settings.json", "{\"aspect_ratio\": \"original\", \"render_width\": 1920, \"vsync\": true}");
    assert(Ps4Settings::StoreLauncherString("aspect_ratio", "16:9"));
    std::string text = ReadFile("settings.json");
    assert(text.find("\"aspect_ratio\": \"16:9\"") != std::string::npos);
    assert(text.find("\"render_width\": 1920") != std::string::npos);   // neighbours untouched
    assert(text.find("\"vsync\": true") != std::string::npos);
    assert(Ps4Settings::StoreLauncherString("aspect_ratio", "original"));
    assert(ReadFile("settings.json").find("\"aspect_ratio\": \"original\"") != std::string::npos);
    // Round-trips through the parsers.
    assert(Ps4Settings::ParseRequestedAspect(ReadFile("settings.json")) == 0);
    assert(Ps4Settings::StoreLauncherString("aspect_ratio", "16:9"));
    assert(Ps4Settings::ParseRequestedAspect(ReadFile("settings.json")) == 1);

    // Missing file or missing key: refuse, never corrupt, never create.
    assert(!Ps4Settings::StoreLauncherString("volume", "0.5"));
    // A value literally equal to the key text must not be written into.
    WriteFile("settings.json", "{\"game_dir\": \"aspect_ratio\", \"runtime\": \"\", \"aspect_ratio\": \"original\"}");
    assert(Ps4Settings::StoreLauncherString("aspect_ratio", "16:9"));
    text = ReadFile("settings.json");
    assert(text.find("\"game_dir\": \"aspect_ratio\"") != std::string::npos);  // value untouched
    assert(text.find("\"runtime\": \"\"") != std::string::npos);               // neighbour untouched
    assert(text.find("\"aspect_ratio\": \"16:9\"") != std::string::npos);      // real key updated
    fs::remove("settings.json");
    assert(!Ps4Settings::StoreLauncherString("aspect_ratio", "16:9"));
    assert(!fs::exists("settings.json"));
    fs::remove_all(dir);

    std::printf("aspect-settings test: ok\n");
    return 0;
}
