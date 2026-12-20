// NM-5A/5B mouse control settings: parsing rules, defaults and backward compatibility, launch
// overrides, persistence through runtime.ini, separation from graphics.ini (cheats) and
// concurrent live access. Production code under test: gpu/shim/ps4_mouse_settings.h and
// gpu/shim/ps4_settings.cpp.
#undef NDEBUG
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "ps4_cheats.h"
#include "ps4_mouse_settings.h"
#include "ps4_native_mouse.h"
#include "ps4_settings.h"

// The loader's guest memory access (src/probe.c): no game image here; cheats are only parsed.
extern "C" int runtime_guest_peek(uint64_t, unsigned char*, size_t) { return -2; }
extern "C" int runtime_guest_patch(uint64_t, const unsigned char*, const unsigned char*, size_t) { return -2; }

namespace {
using namespace Ps4MouseSettings;

const std::string dir = "mouse-settings-test.d";
const std::string ini = dir + "/runtime.ini";
const std::string graphics = dir + "/graphics.ini";

void SetEnv(const char* key, const char* value) {
#ifdef _WIN32
    _putenv_s(key, value ? value : "");
#else
    if (value) setenv(key, value, 1);
    else unsetenv(key);
#endif
}
void Write(const std::string& path, const std::string& text) {
    std::ofstream(path, std::ios::binary) << text;
}
std::string Read(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    std::string text = s.str();  // Windows writes the files in text mode (CRLF): compare lines
    std::erase(text, '\r');
    return text;
}
bool Has(const std::string& text, const std::string& line) {
    return ("\n" + text).find("\n" + line + "\n") != std::string::npos;
}
// A fresh process-like state: the values a launch starts from, then Load().
void Fresh(const std::string& text) {
    auto& v = Ps4Settings::Get();
    v.mouse_sensitivity = 100;
    v.mouse_invert_y = false;
    v.native_mouse = v.native_mouse_saved = v.native_mouse_forced = false;
    v.mouse_ads_saved = 60;
    v.mouse_ads_scale = 0.6f;
    v.mouse_ads_forced = false;
    v.aim_assist = kAimAssistDefault;
    v.cheat_mask = 0;
    std::remove(ini.c_str());
    if (!text.empty()) Write(ini, text);
    Ps4Settings::Load();
}

void TestRules() {
    std::int64_t n = 0;
    assert(ParseWhole("120", n) && n == 120);
    assert(ParseWhole(" 7 ", n) && n == 7);
    assert(!ParseWhole("", n) && !ParseWhole("abc", n) && !ParseWhole("1.5", n) && !ParseWhole("12x", n));
    assert(!ParseWhole("99999999999999999999999", n));
    assert(Sensitivity("150") == 150 && Sensitivity("5") == 10 && Sensitivity("9999") == 500);
    assert(Sensitivity("abc") == 100 && Sensitivity("") == 100 && Sensitivity("nan") == 100);
    assert(AdsPercent("80") == 80 && AdsPercent("1") == 10 && AdsPercent("1000") == 200);
    assert(AdsPercent("inf") == 60 && AdsPercent("0.6") == 60);
    assert(NativeFlag("1") == 1 && NativeFlag("0") == 0 && NativeFlag("2") == -1 && NativeFlag("yes") == -1);
    assert(AdsEnv("0.8") == 0.8 && AdsEnv("0.05") == 0.05 && AdsEnv("20") == 20.0);
    assert(AdsEnv("0.04") < 0 && AdsEnv("21") < 0 && AdsEnv("nan") < 0 && AdsEnv("inf") < 0 && AdsEnv("1x") < 0);
    assert(AdsEnv(nullptr) < 0 && AdsEnv("") < 0);
    assert(NativeRequested("1", false) && NativeRequested("trace", false));
    assert(!NativeRequested("0", true) && !NativeRequested("legacy", true));
    assert(NativeRequested(nullptr, true) && NativeRequested("", true) && !NativeRequested(nullptr, false));
    // Sliders: every value reachable, ends clamp, snapping to the step.
    assert(Steps(kSensitivityMin, kSensitivityMax, kSensitivityStep) == 99);
    assert(Steps(kAdsMin, kAdsMax, kAdsStep) == 39);
    for (int i = 0; i < 99; ++i)
        assert(ToIndex(FromIndex(i, 10, 500, 5), 10, 500, 5) == i);
    assert(FromIndex(-3, 10, 500, 5) == 10 && FromIndex(500, 10, 500, 5) == 500);
    assert(ToIndex(100, 10, 500, 5) == 18 && ToIndex(102, 10, 500, 5) == 18 && ToIndex(103, 10, 500, 5) == 19);
    assert(ToIndex(60, kAdsMin, kAdsMax, kAdsStep) == 10 && FromIndex(10, kAdsMin, kAdsMax, kAdsStep) == 60);
    assert(EffectiveAdsPercent(100, 0.6) == 60 && EffectiveAdsPercent(150, 0.6) == 90 && EffectiveAdsPercent(200, 2.0) == 400);
    // NM-5AB-R4A Aim Assist: 0 Off, 1 Auto, 2 On; anything else Auto.
    assert(AimAssistMode("0") == kAimAssistOff && AimAssistMode("1") == kAimAssistAuto && AimAssistMode("2") == kAimAssistOn);
    assert(AimAssistMode("3") == kAimAssistAuto && AimAssistMode("-1") == kAimAssistAuto);
    assert(AimAssistMode("on") == kAimAssistAuto && AimAssistMode("") == kAimAssistAuto && AimAssistMode("1.5") == kAimAssistAuto);
    // While aiming: Off and On override the game's setting; Auto is off only for the native mouse.
    for (bool stock : {false, true})
        for (bool native : {false, true}) {
            assert(!AimAssistWhileAiming(kAimAssistOff, stock, native));
            assert(AimAssistWhileAiming(kAimAssistOn, stock, native));
            assert(AimAssistWhileAiming(kAimAssistAuto, stock, native) == (stock && !native));
        }
}

void TestDefaultsAndCompatibility() {
    SetEnv("ORDER1886_NATIVE_MOUSE", nullptr);
    SetEnv("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY", nullptr);
    auto& v = Ps4Settings::Get();
    Fresh("");
    assert(!v.native_mouse && !v.native_mouse_saved && v.mouse_sensitivity == 100 && !v.mouse_invert_y);
    assert(v.mouse_ads_saved == 60 && v.mouse_ads_scale == 0.6f && v.aim_assist == kAimAssistAuto);
    // A file written before NM-5 (no native_mouse, no mouse_ads_sensitivity): its keys kept,
    // the new ones take their defaults; legacy stays the default mode.
    Fresh("# old\ndisplay_mode=borderless\nmouse_look=1\nmouse_sensitivity=140\nmouse_invert_y=1\nhdr=1\n");
    assert(v.mouse_sensitivity == 140 && v.mouse_invert_y && !v.native_mouse && v.mouse_ads_saved == 60);
    assert(v.aim_assist == kAimAssistAuto); // a file without aim_assist: Auto
    Fresh("aim_assist=0\n");
    assert(v.aim_assist == kAimAssistOff);
    Fresh("aim_assist=2\r\n");
    assert(v.aim_assist == kAimAssistOn);
    Fresh("aim_assist=7\n");
    assert(v.aim_assist == kAimAssistAuto);
    Fresh("aim_assist=0\naim_assist=x\n");
    assert(v.aim_assist == kAimAssistAuto); // the last line wins; unusable means the default
    // Saved choices.
    Fresh("native_mouse=1\nmouse_ads_sensitivity=85\n");
    assert(v.native_mouse && v.native_mouse_saved && !v.native_mouse_forced && v.mouse_ads_saved == 85);
    assert(std::fabs(v.mouse_ads_scale - 0.85f) < 1e-6f && !v.mouse_ads_forced);
    // Invalid values: defaults, clamps, last line wins, CRLF.
    Fresh("mouse_sensitivity=abc\nmouse_ads_sensitivity=nan\nnative_mouse=2\n");
    assert(v.mouse_sensitivity == 100 && v.mouse_ads_saved == 60 && !v.native_mouse);
    Fresh("mouse_sensitivity=9999\nmouse_ads_sensitivity=-4\n");
    assert(v.mouse_sensitivity == 500 && v.mouse_ads_saved == 10);
    Fresh("native_mouse=1\r\nnative_mouse=0\r\nmouse_ads_sensitivity=70\r\n");
    assert(!v.native_mouse && v.mouse_ads_saved == 70);
}

void TestLaunchOverrides() {
    auto& v = Ps4Settings::Get();
    // The launch option decides this launch; the saved choice stays what Save writes.
    SetEnv("ORDER1886_NATIVE_MOUSE", "1");
    SetEnv("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY", "0.8");
    Fresh("native_mouse=0\nmouse_ads_sensitivity=60\n");
    assert(v.native_mouse && !v.native_mouse_saved && v.native_mouse_forced);
    assert(std::fabs(v.mouse_ads_scale - 0.8f) < 1e-6f && v.mouse_ads_saved == 60 && v.mouse_ads_forced);
    Ps4Settings::Save();
    std::string text = Read(ini);
    assert(Has(text, "native_mouse=0") && Has(text, "mouse_ads_sensitivity=60"));
    // An unusable override is ignored.
    SetEnv("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY", "50");
    Fresh("mouse_ads_sensitivity=75\n");
    assert(!v.mouse_ads_forced && std::fabs(v.mouse_ads_scale - 0.75f) < 1e-6f);
    // Launch option legacy beats saved native.
    SetEnv("ORDER1886_NATIVE_MOUSE", "0");
    Fresh("native_mouse=1\n");
    assert(!v.native_mouse && v.native_mouse_saved && v.native_mouse_forced);
    SetEnv("ORDER1886_NATIVE_MOUSE", nullptr);
    SetEnv("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY", nullptr);
}

void TestPersistenceAndSeparation() {
    auto& v = Ps4Settings::Get();
    // Cheats live in graphics.ini; mouse controls in runtime.ini. Saving one never rewrites the other.
    Write(graphics, "# q\npreset=4\nshadows=1\ntemporal_aa=1\ntexture_quality=2\nanisotropy=0\nultrawide=0\n"
                    "cheats=unlimited-health,unlimited-ammo\n");
    Fresh("display_mode=borderless\nhdr=1\nhdr_paper_white=250\noverlay_scale=150\nvibration=40\n"
          "mouse_sensitivity=100\nnative_mouse=0\nfuture_feature=keep=encoded\n");
    const unsigned cheats = v.cheat_mask;
    assert(cheats == Ps4Cheats::MaskFromIds("unlimited-health,unlimited-ammo"));
    const std::string before_graphics = Read(graphics);
    // An F1 Controls change (what the Controls rows store), then the save on menu close.
    v.mouse_sensitivity = 135;
    v.mouse_invert_y = true;
    v.native_mouse = v.native_mouse_saved = true;
    v.mouse_ads_saved = 90;
    v.mouse_ads_scale = 0.9f;
    v.aim_assist = kAimAssistOff;
    Ps4Settings::Save();
    assert(Read(graphics) == before_graphics);
    std::string text = Read(ini);
    for (const char* line : {"mouse_sensitivity=135", "mouse_invert_y=1", "native_mouse=1", "mouse_ads_sensitivity=90",
                             "aim_assist=0", "display_mode=borderless", "hdr=1", "hdr_paper_white=250",
                             "overlay_scale=150", "vibration=40"})
        assert(Has(text, line));
    assert(Has(text, "future_feature=keep=encoded"));
    // A cheat switch (Mods tab) saves graphics.ini only: the mouse keys are untouched.
    const std::string before_ini = Read(ini);
    v.cheat_mask = Ps4Cheats::MaskFromIds("unlimited-health");
    Ps4Settings::SaveQuality();
    assert(Read(ini) == before_ini && Has(Read(graphics), "cheats=unlimited-health"));
    // The next launch restores everything (persistence across restart).
    v.mouse_sensitivity = 100;
    v.mouse_invert_y = false;
    Fresh(before_ini);
    assert(v.mouse_sensitivity == 135 && v.mouse_invert_y && v.native_mouse && v.mouse_ads_saved == 90);
    assert(v.aim_assist == kAimAssistOff);
    assert(std::fabs(v.mouse_ads_scale - 0.9f) < 1e-6f && v.cheat_mask == Ps4Cheats::MaskFromIds("unlimited-health"));
    assert(v.display_mode == 1 && v.hdr && v.hdr_paper_white == 250 && v.overlay_scale == 150 && v.vibration == 40);
}

// The F1 menu (window thread) stores the live values while the guest camera thread reads them
// every update: no torn value, every read one of the values written.
void TestConcurrentAccess() {
    auto& v = Ps4Settings::Get();
    std::atomic<bool> stop{false};
    std::atomic<long> reads{0}, bad{0};
    // Initial values before the reader starts: it must never see the previous test's settings.
    v.mouse_sensitivity = 50;
    v.mouse_ads_scale = 0.3f;
    std::thread reader([&] {
        while (!stop.load()) {
            const auto s = Ps4NativeMouse::Settings::From(v.mouse_sensitivity.load(), v.mouse_invert_y.load());
            const float ads = v.mouse_ads_scale.load();
            const int pct = int(std::lround(s.yaw_rad_per_count / Ps4NativeMouse::kBaseRadPerCount * 100.0));
            if (!(pct == 50 || pct == 300) || !(ads == 0.3f || ads == 1.5f)) bad.fetch_add(1);
            reads.fetch_add(1);
        }
    });
    while (reads.load() == 0) std::this_thread::yield();
    for (int i = 0; i < 200000; ++i) {
        v.mouse_sensitivity = i % 2 ? 300 : 50;
        v.mouse_ads_scale = i % 2 ? 1.5f : 0.3f;
    }
    stop = true;
    reader.join();
    assert(reads.load() > 0 && bad.load() == 0);
}

} // namespace

int main() {
    std::filesystem::create_directories(dir);
    SetEnv("ORDER1886_CONFIG", ini.c_str());
    TestRules();
    TestDefaultsAndCompatibility();
    TestLaunchOverrides();
    TestPersistenceAndSeparation();
    TestConcurrentAccess();
    std::printf("mouse settings: all checks passed\n");
    return 0;
}
