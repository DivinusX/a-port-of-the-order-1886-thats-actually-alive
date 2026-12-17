// PROJECT AUDIO (AUDIO-CP-002): F1 > Audio > Speakers backing in gpu/shim/ps4_settings.cpp.
// The launcher's settings.json "speaker_layout" (auto | stereo | 5.1 | 7.1) is the one persistent
// value; F1 reads it as the requested layout and rewrites it in place. The layout this session
// runs with comes from ORDER1886_AUDIO_SPEAKERS (set by the launcher only for an explicit layout),
// and the runtime reports what the game was actually told (ps4gpu_audio_speakers).
#undef NDEBUG
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "ps4_settings.h"

// The loader's guest memory access (src/probe.c): no game image here; cheats are only parsed.
extern "C" int runtime_guest_peek(uint64_t, unsigned char*, size_t) { return -2; }
extern "C" int runtime_guest_patch(uint64_t, const unsigned char*, const unsigned char*, size_t) { return -2; }

namespace fs = std::filesystem;
using namespace Ps4Settings;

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
bool Has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
} // namespace

int main() {
    // --- Values: the speaker counts speakers_for() accepts (src/runtime_audio.c), 0 = Auto.
    assert(SpeakerChoiceIndex(0) == 0 && SpeakerChoiceIndex(2) == 1);
    assert(SpeakerChoiceIndex(6) == 2 && SpeakerChoiceIndex(8) == 3);
    assert(SpeakerChoiceIndex(-1) == 0 && SpeakerChoiceIndex(4) == 0);
    for (int i = 0; i < SpeakerChoiceCount; ++i) assert(SpeakerChoiceIndex(SpeakersFromChoice(i)) == i);
    assert(SpeakersFromChoice(-1) == 0 && SpeakersFromChoice(4) == 0);
    assert(std::string(SpeakerLayoutKey(0)) == "auto" && std::string(SpeakerLayoutKey(2)) == "stereo");
    assert(std::string(SpeakerLayoutKey(6)) == "5.1" && std::string(SpeakerLayoutKey(8)) == "7.1");
    assert(std::string(SpeakerLayoutLabel(0)) == "Auto (default)");
    assert(std::string(SpeakerLayoutLabel(2)) == "Stereo (2.0)");
    assert(std::string(SpeakerLayoutLabel(6)) == "Surround (5.1)");
    assert(std::string(SpeakerLayoutLabel(8)) == "Surround (7.1)");

    // --- This session's layout from the launch variable; anything else is Auto.
    assert(SpeakersFromEnv(nullptr) == 0 && SpeakersFromEnv("") == 0);
    assert(SpeakersFromEnv("2") == 2 && SpeakersFromEnv("6") == 6 && SpeakersFromEnv("8") == 8);
    // Read like speakers_for() (atoi, then 2/6/8), so F1 never mislabels what the runtime did.
    assert(SpeakersFromEnv("02") == 2 && SpeakersFromEnv("8x") == 8 && SpeakersFromEnv(" 6") == 6);
    assert(SpeakersFromEnv("5") == 0 && SpeakersFromEnv("stereo") == 0 && SpeakersFromEnv("0") == 0);

    // --- Requested layout from settings.json: -1 no key (F1 cannot store), invalid -> Auto.
    assert(ParseRequestedSpeakers("") == -1);
    assert(ParseRequestedSpeakers("{\"hdr\": true}") == -1);
    assert(ParseRequestedSpeakers("{\"speaker_layout\": \"auto\"}") == 0);
    assert(ParseRequestedSpeakers("{\"speaker_layout\": \"stereo\"}") == 2);
    assert(ParseRequestedSpeakers("{\"speaker_layout\":\"5.1\"}") == 6);
    assert(ParseRequestedSpeakers("{\n  \"speaker_layout\": \"7.1\",\n  \"x\": 1\n}") == 8);
    assert(ParseRequestedSpeakers("{\"speaker_layout\": \"quad\"}") == 0);
    // Not a JSON string: F1 could not store into it, so the row is unavailable (the launch repairs it).
    assert(ParseRequestedSpeakers("{\"speaker_layout\": 6, \"x\": \"stereo\"}") == -1);
    assert(ParseRequestedSpeakers("{\"speaker_layout\": null}") == -1);
    // Key position only: a string value equal to the key text must not shadow the key.
    assert(ParseRequestedSpeakers("{\"game_dir\": \"speaker_layout\", \"speaker_layout\": \"stereo\"}") == 2);
    assert(ParseRequestedSpeakers("{\"game_dir\": \"speaker_layout\"}") == -1);

    // --- Restart-required: a known request that differs from this session's layout.
    assert(!SpeakerRestartPending(0, 0) && !SpeakerRestartPending(2, 2));
    assert(SpeakerRestartPending(2, 0) && SpeakerRestartPending(0, 8) && SpeakerRestartPending(8, 6));
    assert(!SpeakerRestartPending(-1, 2));

    // --- Requested versus effective, as F1 shows it.
    std::string note = SpeakerStatusNote(0, 0, 8, 8);
    assert(Has(note, "This session: Auto") && Has(note, "8 channels") && Has(note, "8 speakers"));
    assert(Has(note, "distant or echoey"));  // surround in effect: say what to try
    assert(!Has(note, "Voices are on the centre"));  // the cause is not established: no claim
    assert(!Has(note, "Restart"));
    note = SpeakerStatusNote(2, 0, 6, 6);
    assert(Has(note, "This session: Auto") && Has(note, "6 speakers"));
    assert(Has(note, "Quit and start the game again from the launcher to use Stereo (2.0)."));
    note = SpeakerStatusNote(2, 2, 2, 8);
    assert(Has(note, "This session: Stereo (2.0)") && Has(note, "2 speakers") && Has(note, "8 channels"));
    assert(!Has(note, "Restart") && !Has(note, "distant"));
    note = SpeakerStatusNote(0, 0, 2, 2);
    assert(Has(note, "2 speakers") && !Has(note, "distant") && !Has(note, "Restart"));
    note = SpeakerStatusNote(-1, 6, 0, 0);  // audio not open yet, no launcher key
    assert(Has(note, "This session: Surround (5.1)") && !Has(note, "Restart"));

    // --- Runtime report: what the game was told, and the device's channel count.
    assert(Get().audio_game_speakers.load() == 0 && Get().audio_device_channels.load() == 0);
    ReportAudioSpeakers(8, 8);
    assert(Get().audio_game_speakers.load() == 8 && Get().audio_device_channels.load() == 8);

    // --- Load: the launch variable sets this session's layout; LoadQuality reads the request.
    fs::path dir = fs::temp_directory_path() / "order1886-speaker-settings";
    fs::remove_all(dir);
    fs::create_directories(dir);
    fs::current_path(dir);
#ifdef _WIN32
    _putenv_s("ORDER1886_CONFIG", (dir / "runtime.ini").string().c_str());
    _putenv_s("ORDER1886_AUDIO_SPEAKERS", "2");
#else
    setenv("ORDER1886_CONFIG", (dir / "runtime.ini").string().c_str(), 1);
    setenv("ORDER1886_AUDIO_SPEAKERS", "2", 1);
#endif
    WriteFile("runtime.ini", "vsync=1\n");
    WriteFile("settings.json", "{\n  \"aspect_ratio\": \"original\",\n  \"speaker_layout\": \"auto\",\n  \"hdr\": true\n}\n");
    Load();
    assert(Get().startup_speakers == 2);
    assert(Get().launcher_speakers.load() == 0);

    // --- F1 stores the request in place; neighbours and this session's layout stay. The file keeps
    // its modification time: order1886.py menu_settings_import compares it with runtime.ini, and a
    // newer settings.json would hide F1 changes not yet re-saved (a crash before the menu closes).
    const auto old_time = fs::file_time_type::clock::now() - std::chrono::hours(1);
    fs::last_write_time("settings.json", old_time);
    assert(StoreLauncherString("speaker_layout", SpeakerLayoutKey(8)));
    assert(fs::last_write_time("settings.json") == old_time);
    std::string text = ReadFile("settings.json");
    assert(Has(text, "\"speaker_layout\": \"7.1\"") && Has(text, "\"aspect_ratio\": \"original\"") &&
           Has(text, "\"hdr\": true"));
    LoadQuality();
    assert(Get().launcher_speakers.load() == 8 && Get().startup_speakers == 2);
    // The launcher's own choice made between sessions is what F1 shows at the next start.
    WriteFile("settings.json", "{\"speaker_layout\": \"5.1\"}");
    LoadQuality();
    assert(Get().launcher_speakers.load() == 6);

    // --- A key whose value is not a JSON string is never written into (it would corrupt the file).
    const std::string numeric = "{\"speaker_layout\": 6, \"game_dir\": \"/games/x\"}";
    WriteFile("settings.json", numeric);
    assert(!StoreLauncherString("speaker_layout", "stereo"));
    assert(ReadFile("settings.json") == numeric);
    // Missing key or file: refuse, never create.
    WriteFile("settings.json", "{\"hdr\": true}");
    assert(!StoreLauncherString("speaker_layout", "stereo"));
    assert(ReadFile("settings.json") == "{\"hdr\": true}");
    fs::remove("settings.json");
    assert(!StoreLauncherString("speaker_layout", "stereo"));
    assert(!fs::exists("settings.json"));

    fs::current_path(fs::temp_directory_path());
    fs::remove_all(dir);
    std::printf("speaker-settings test: ok\n");
    return 0;
}
