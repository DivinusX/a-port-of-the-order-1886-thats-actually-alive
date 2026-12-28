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
    // --- StoreLauncherNumber: adds a key the file does not have yet (sharpness set in F1 before
    // the launcher ever saved it), and still refuses what is not a settings object.
    WriteFile("settings.json", "{\n \"render_width\": 1920\n}");
    assert(Ps4Settings::StoreLauncherNumber("sharpness", 50));
    assert(ReadFile("settings.json") == "{\"sharpness\": 50,\n \"render_width\": 1920\n}");
    assert(Ps4Settings::StoreLauncherNumber("sharpness", 0));
    assert(ReadFile("settings.json") == "{\"sharpness\": 0,\n \"render_width\": 1920\n}");
    for (const char* bad : {"{}", "[1]", "x"}) {
        WriteFile("settings.json", bad);
        assert(!Ps4Settings::StoreLauncherNumber("sharpness", 50) && ReadFile("settings.json") == bad);
    }
    fs::remove("settings.json");
    assert(!Ps4Settings::StoreLauncherString("aspect_ratio", "16:9"));
    assert(!fs::exists("settings.json"));
    fs::current_path(fs::temp_directory_path()); // Windows keeps the current folder
    fs::remove_all(dir);

    // --- V278-CP-008: "Cinematic picture fills the window" follows the EFFECTIVE framing only
    // (prepared/prepared.json), never the requested one (settings.json); hiding it keeps the
    // player's saved fill preference (graphics.ini ultrawide=1).
    fs::path vis = fs::temp_directory_path() / "order1886-cinematic-fill-visibility";
    fs::remove_all(vis);
    fs::create_directories(vis / "prepared");
    fs::current_path(vis);
    struct Case { const char* effective; const char* requested; bool visible; };
    const Case cases[] = {{"original", "original", true}, {"original", "16:9", true},
                          {"16:9", "16:9", false}, {"16:9", "original", false}};
    for (const Case& c : cases) {
        WriteFile("prepared/prepared.json", std::string("{\"inputs\": {\"aspect_ratio\": \"") + c.effective +
                                                "\"}, \"display_profile\": {\"aspect_ratio\": \"" + c.effective + "\"}}");
        WriteFile("settings.json", std::string("{\"aspect_ratio\": \"") + c.requested + "\", \"render_width\": 1920}");
        WriteFile("graphics.ini", "ultrawide=1\n");
        Ps4Settings::LoadQuality();
        assert(Ps4Settings::CinematicFillVisible() == c.visible);
        assert(Ps4Settings::Get().launcher_aspect.load() == (std::string(c.requested) == "16:9" ? 1 : 0));
        // Hidden or shown, the saved preference survives a save.
        assert(Ps4Settings::Get().ultrawide.load());
        Ps4Settings::SaveQuality();
        assert(ReadFile("graphics.ini").find("ultrawide=1") != std::string::npos);
    }
    // No usable receipt (absent prepared.json): the row stays, shown unavailable, as before.
    fs::remove("prepared/prepared.json");
    Ps4Settings::LoadQuality();
    assert(Ps4Settings::Get().effective_aspect.load() == -1);
    assert(Ps4Settings::CinematicFillVisible() && !Ps4Settings::Get().ultrawide_available.load());
    fs::current_path(fs::temp_directory_path());
    fs::remove_all(vis);

    std::printf("aspect-settings test: ok\n");
    return 0;
}
