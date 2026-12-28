// SPDX-License-Identifier: GPL-2.0-or-later
#include "ps4_settings.h"
#include "ps4_cheats.h"
#include "ps4_graphics.h"
#include "ps4_mouse_settings.h"
#include "order_tsr_math.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>

namespace Ps4Settings {

namespace {

const char* Path() {
    const char* env = std::getenv("ORDER1886_CONFIG");
    return env && env[0] ? env : "order1886.ini";
}

float Clamp(float v, float lo, float hi) {
    return std::clamp(v, lo, hi);
}

void Set(Values& v, const std::string& key, const std::string& value) {
    using namespace Ps4MouseSettings;
    if (key == "mouse_look") { v.mouse_look = Boolean(value, kLookDefault); return; }
    if (key == "mouse_invert_y") { v.mouse_invert_y = Boolean(value, kInvertDefault); return; }
    if (key == "mouse_sensitivity") { v.mouse_sensitivity = Sensitivity(value); return; }
    if (key == "native_mouse") {
        if (const int flag = NativeFlag(value); flag >= 0) v.native_mouse_saved = flag == 1;
        return;
    }
    if (key == "mouse_ads_sensitivity") { v.mouse_ads_saved = AdsPercent(value); return; }
    if (key == "aim_assist") { v.aim_assist = AimAssistMode(value); return; }
    const float f = float(std::atof(value.c_str()));
    const int i = std::atoi(value.c_str());
    static const char* const overlay_keys[] = {"overlay_fps", "overlay_frametime", "overlay_upscaler",
                                               "overlay_gpu", "overlay_cpu", "overlay_ram", "overlay_vram"};
    for (unsigned item = 0; item < 7; ++item) {
        if (key == overlay_keys[item]) {
            const unsigned bit = 1u << item;
            v.overlay_items = i ? (v.overlay_items | bit) : (v.overlay_items & ~bit);
            return;
        }
    }
    if (key == "overlay_scale") {
        v.overlay_scale = std::clamp(i, 50, 300);
        return;
    }
    if (key == "overlay_corner") {
        v.overlay_corner = i >= 0 && i <= 3 ? i : 1;
        return;
    }
    if (key == "overlay_opacity") {
        v.overlay_opacity = std::clamp(i, 0, 100);
        return;
    }
    if (key == "overlay_layout") {
        v.overlay_layout = i == 1 ? 1 : 0;
        return;
    }
    if (key == "menu_tab") {
        v.menu_tab = i >= 0 && i < MenuTabCount ? i : 0;
        return;
    }
    if (key == "upscaler") {
        for (int u = 0; u < UpscalerCount; ++u) {
            if (value == UpscalerName(u)) {
                v.upscaler = u;
            }
        }
    } else if (key == "preset") {
        v.preset = std::clamp(i, 0, PresetCount - 1);
    } else if (key == "sharpen") {
        v.sharpen = i != 0;
    } else if (key == "sharpness") {
        v.sharpness = Clamp(f, 0.0f, 2.0f);
    } else if (key == "jitter") {
        v.jitter = i != 0;
    } else if (key == "reactive") {
        v.reactive = i != 0;
    } else if (key == "object_motion") {
        v.object_motion = i != 0;
    } else if (key == "reactive_scale") {
        v.reactive_scale = Clamp(f, 0.0f, 16.0f);
    } else if (key == "reactive_threshold") {
        v.reactive_threshold = Clamp(f, 0.0f, 1.0f);
    } else if (key == "reactive_max") {
        v.reactive_max = Clamp(f, 0.0f, 1.0f);
    } else if (key == "debug_view") {
        v.debug_view = std::clamp(i, 0, DebugViewCount - 1);
    } else if (key == "show_fps") {
        v.show_fps = i != 0;
    } else if (key == "display_mode") {
        v.display_mode = Ps4Graphics::ParseDisplayMode(value);
    } else if (key == "vsync") {
        v.vsync = i != 0;
    } else if (key == "fps_limit") {
        v.fps_limit = Ps4Graphics::ParseFpsLimit(i);
    } else if (key == "async_shaders") {
        v.async_shaders = i != 0;
    } else if (key == "presentation_filter") {
        v.fsr1 = value == "fsr1";
    } else if (key == "fsr1") {
        // Legacy engine switches do not override the explicit presentation filter.
        return;
    } else if (key == "rcas") {
        v.rcas = i != 0;
    } else if (key == "rcas_strength") {
        v.rcas_strength = Ps4Graphics::ParseRcasStrength(value.empty() ? -1 : i);
    } else if (key == "frames_queued") {
        v.frames_queued = Ps4Graphics::ParseFramesQueued(value.empty() ? -1 : i);
    }   else if (key == "deferred_readback") {
        v.deferred_readback = i != 0;
    } else if (key == "stale_readback") {
        v.stale_readback = i != 0;
    } else if (key == "anisotropy") {
        v.anisotropy = Ps4Graphics::ParseAnisotropy(i);
    } else if (key == "vibration") {
        v.vibration = value.empty() ? 100 : std::clamp(i, 0, 100);
    } else if (key == "restart_unconfirmed") {
        v.restart_unconfirmed = i != 0;

    } else if (key == "fsr4_auto_exposure") {
        v.fsr4_auto_exposure = i != 0;
    } else if (key == "fsr4_invert_jitter") {
        v.fsr4_invert_jitter = i != 0;
    } else if (key == "sun_sync") {
        // Words or numbers: off=0, staging=1 (default), drain=2 (the v0.2.9 synchronous path).
        if (value == "off") {
            v.sun_sync = 0;
        } else if (value == "drain") {
            v.sun_sync = 2;
        } else if (value == "staging") {
            v.sun_sync = 1;
        } else {
            v.sun_sync = std::clamp(i, 0, 2);
        }
    } else if (key == "htile_expand") {
        v.htile_expand = i != 0;
    } else if (key == "hdr") {
        v.hdr = i != 0;
    } else if (key == "hdr_paper_white") {
        v.hdr_paper_white = std::clamp(i, HdrPaperWhiteMin, HdrPaperWhiteMax);
    } else if (key == "hdr_peak") {
        v.hdr_peak = std::clamp(i, HdrPeakMin, HdrPeakMax);
    } else if (key == "hdr_knee") {
        // Percent; a fraction (0.8, the test builds' ORDER1886_HDR_KNEE) is accepted too.
        const int percent = f > 0.0f && f <= 1.0f ? int(f * 100.0f + 0.5f) : i;
        v.hdr_knee = std::clamp(percent, HdrKneeMin, HdrKneeMax);
    } else if (key == "tsr") {
        v.tsr = std::clamp(i, 0, 7680);
    } else if (key == "upscale_preset") {
        v.sr_mode = SrModeFromKey(value);
    } else if (key == "render_width") {
        v.sr_native_width = i >= 1280 && i % 16 == 0 ? i : 0;
    } else if (key == "sr_output") {
        v.sr_output = i >= 1280 ? std::min(i, 3840) : 0;
    } else if (key == "live_resolution") {
        v.live_resolution = value == "auto" ? -1 : std::clamp(i, 0, 1);
    } else if (key == "output_res") {
        v.output_res = OutputAutomatic;
        for (int r = 0; r < OutputCount; ++r) {
            if (value == std::to_string(OutputWidths[r]) + "x" + std::to_string(OutputHeights[r])) {
                v.output_res = r;
            }
        }
    }
}

} // namespace

Values& Get() {
    static Values values;
    return values;
}

void Load() {
    auto& v = Get();
    v.fsr1 = false;
    if (FILE* file = std::fopen(Path(), "r")) {
        char line[256];
        while (std::fgets(line, sizeof(line), file)) {
            std::string text{line};
            text.erase(text.find_last_not_of(" \t\r\n") + 1);
            const auto eq = text.find('=');
            if (text.empty() || text[0] == '#' || eq == std::string::npos) {
                continue;
            }
            Set(v, text.substr(0, eq), text.substr(eq + 1));
        }
        std::fclose(file);
        std::printf("Settings: %s\n", Path());
    }
    // Environment overrides (scripts, A/B tests).
    if (const char* env = std::getenv("ORDER1886_UPSCALER")) {
        v.upscaler = UpscalerOff;
        for (int u = 0; u < UpscalerCount; ++u) {
            if (std::strcmp(env, UpscalerName(u)) == 0) v.upscaler = u;
        }
    }
    const std::pair<const char*, const char*> env_keys[] = {
        {"ORDER1886_FSR_SHARPNESS", "sharpness"},        {"ORDER1886_JITTER", "jitter"},
        {"ORDER1886_REACTIVE", "reactive"},              {"ORDER1886_REACTIVE_SCALE", "reactive_scale"},
        {"ORDER1886_REACTIVE_THRESHOLD", "reactive_threshold"}, {"ORDER1886_REACTIVE_MAX", "reactive_max"},
        {"ORDER1886_UPSCALE_PRESET", "preset"},            {"ORDER1886_OBJECT_MOTION", "object_motion"},
        {"ORDER1886_ASYNC_SHADERS", "async_shaders"},      {"ORDER1886_DEFERRED_READBACK", "deferred_readback"},
        {"ORDER1886_STALE_READBACK", "stale_readback"},     {"ORDER1886_FSR1", "fsr1"},
        {"ORDER1886_RCAS", "rcas"},                        {"ORDER1886_FRAMES_AHEAD", "frames_queued"},
        {"ORDER1886_ANISOTROPY", "anisotropy"},            {"ORDER1886_VIBRATION", "vibration"},
        {"ORDER1886_SUN_SYNC", "sun_sync"},                {"ORDER1886_HTILE_DRAW_EXPAND", "htile_expand"},
        {"ORDER1886_HDR", "hdr"},                          {"ORDER1886_HDR_PAPER_WHITE", "hdr_paper_white"},
        {"ORDER1886_HDR_PEAK", "hdr_peak"},                {"ORDER1886_HDR_KNEE", "hdr_knee"},
        {"ORDER1886_TSR", "tsr"},                          {"ORDER1886_SR_MODE", "upscale_preset"},
        {"ORDER1886_SR_OUTPUT", "sr_output"},              {"ORDER1886_SR_NATIVE_WIDTH", "render_width"},
    };
    for (const auto& [env, key] : env_keys) {
        if (const char* value = std::getenv(env); value && value[0]) {
            Set(v, key, value);
        }
    }
    v.requested_upscaler = v.upscaler.load();
    // NM-5B mouse controls: a launch variable overrides the saved value for this launch only.
    {
        const char* mode = std::getenv("ORDER1886_NATIVE_MOUSE");
        v.native_mouse_forced = mode && mode[0];
        v.native_mouse = Ps4MouseSettings::NativeRequested(mode, v.native_mouse_saved);
        const double ads = Ps4MouseSettings::AdsEnv(std::getenv("ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY"));
        v.mouse_ads_forced = ads > 0.0;
        v.mouse_ads_scale = ads > 0.0 ? float(ads) : float(v.mouse_ads_saved.load()) / 100.0f;
        std::printf("Controls: mouse %s requested (%s), sensitivity %d%%, ADS %.2fx (%s), invert Y %s, aim assist %s\n",
                    v.native_mouse ? "native" : "legacy", v.native_mouse_forced ? "launch option" : "saved",
                    v.mouse_sensitivity.load(), v.mouse_ads_scale.load(),
                    v.mouse_ads_forced ? "launch option" : "saved", v.mouse_invert_y ? "on" : "off",
                    Ps4MouseSettings::AimAssistName(v.aim_assist.load()));
    }
    // No inherited engine reconstruction, cheats, HUD, or speculative readbacks. Sharpening
    // (rcas) and asynchronous shaders are launcher settings and keep the values read above.
    v.upscaler = UpscalerOff;
    v.object_motion = false;
    v.jitter = false;
    v.live_resolution = 0;
    v.deferred_readback = false;
    v.stale_readback = false;
    v.startup_preset = v.preset;
    v.startup_upscaler = v.upscaler;
    v.startup_requested_upscaler = v.requested_upscaler;
    if (v.sr_mode != SrUnmanaged) {
        v.upscaling_generation = 1; // the first frame brings the scene to its size
    }
    v.running_upscaler = v.requested_upscaler.load();
    v.running_tsr = v.requested_upscaler != UpscalerOff ? v.tsr.load() : 0;
    v.startup_object_motion = v.object_motion;
    v.startup_output_res = v.output_res;
    v.startup_live_resolution = v.live_resolution;
    v.startup_deferred_readback = v.deferred_readback;
    v.startup_stale_readback = v.stale_readback;
    v.startup_anisotropy = v.anisotropy;
    v.startup_hdr = v.hdr;
    // PROJECT AUDIO: the speaker layout this session runs with (the launcher sets the variable
    // only for an explicit layout; the audio port reads it once when the game opens it).
    v.startup_speakers = SpeakersFromEnv(std::getenv("ORDER1886_AUDIO_SPEAKERS"));
    std::printf("Settings: HDR %s (paper white %d nits, peak %d nits, highlights from %d%%)\n",
                v.hdr ? "on" : "off", v.hdr_paper_white.load(), v.hdr_peak.load(), v.hdr_knee.load());
    const int out = v.output_res;
    std::printf("Settings: output %s, sharpening %s (%d), anisotropy %d, async shaders %d, "
                "frames queued %d, overlay items 0x%x, sun sync %d, htile expand %d\n",
                out == OutputAutomatic ? "window"
                                       : (std::to_string(OutputWidths[out]) + "x" +
                                          std::to_string(OutputHeights[out])).c_str(),
                v.rcas ? "on" : "off", v.rcas_strength.load(), v.anisotropy.load(),
                int(v.async_shaders.load()), v.frames_queued.load(), v.overlay_items.load(),
                v.sun_sync.load(), int(v.htile_expand.load()));
    LoadQuality();
}

bool GraphicsNeedRestart() {
    const auto& v = Get();
    return v.deferred_readback != v.startup_deferred_readback ||
           v.stale_readback != v.startup_stale_readback ||
           v.anisotropy != v.startup_anisotropy;
}

void ConfigureUpscalerSupport(bool fsr4, bool fsr411, const char* problem) {
    auto& v = Get();
    v.fsr4_supported = fsr4;
    v.fsr411_supported = fsr4 && fsr411;
    if (!fsr4) {
        static std::string kept;
        kept = problem ? problem : "GPU does not support the FSR 4 shaders";
        v.fsr4_problem = kept.c_str();
    } else {
        v.fsr4_problem = nullptr;
    }
    const int requested = v.upscaler;
    if ((requested == UpscalerFsr4 && !v.fsr4_supported) ||
        (requested == UpscalerFsr411 && !v.fsr411_supported)) {
        v.fsr4_problem = "GPU does not support the selected FSR 4 shaders; using FSR 3.1";
        std::printf("Upscaler: %s unsupported on this GPU; falling back to FSR 3.1 before the first frame\n",
                    UpscalerName(requested));
        v.upscaler = UpscalerFsr3;
        // The launcher's choice drives provider selection; keeping the old request would make
        // vk_order_resolve look for an FSR 4 provider the device cannot run.
        v.requested_upscaler = UpscalerFsr3;
    }
}

void ConfigureDlssSupport(bool available, const char* problem) {
    auto& v = Get();
    v.dlss_supported = available;
    static std::string kept;
    kept = problem ? problem : "";
    v.dlss_problem = available || kept.empty() ? nullptr : kept.c_str();
    if (v.upscaler == UpscalerDlss && !available) {
        std::printf("Upscaler: DLSS unavailable (%s); falling back to FSR 3.1\n",
                    kept.empty() ? "ps4_dlss.dll or nvngx_dlss.dll missing" : kept.c_str());
        v.upscaler = UpscalerFsr3;
    }
}

bool FixedRenderSession() {
    const char* size = std::getenv("ORDER1886_RENDER_RES");
    return size && size[0];
}

bool MenuEnabled() {
    static const bool enabled = [] {
        const char* value = std::getenv("ORDER1886_SETTINGS_MENU");
        return value && value[0] == '1';
    }();
    return enabled;
}





void Save() {
    static std::mutex save_mutex;
    const std::scoped_lock guard(save_mutex);
    const auto& v = Get();
    const std::filesystem::path path(Path()), temp = path.string() + ".tmp";
    FILE* file = std::fopen(temp.string().c_str(), "w+");
    if (!file) { std::printf("Settings: cannot write %s\n", Path()); return; }
    std::fprintf(file,
        "# The Order: 1886 runtime settings\n"
        "display_mode=%s\nvsync=%d\nfps_limit=%d\nframes_queued=%d\npresentation_filter=%s\n"
        "vibration=%d\nanisotropy=%d\nshow_fps=%d\n"
        "overlay_scale=%d\noverlay_corner=%d\noverlay_opacity=%d\noverlay_layout=%d\n",
        Ps4Graphics::DisplayModeKeys[std::clamp(v.display_mode.load(), 0, 2)].data(),
        int(v.vsync.load()), v.fps_limit.load(), v.frames_queued.load(),
        v.fsr1.load() ? "fsr1" : "linear",
        v.vibration.load(), v.anisotropy.load(), int(v.show_fps.load()),
        v.overlay_scale.load(), v.overlay_corner.load(), v.overlay_opacity.load(), v.overlay_layout.load());
    std::fprintf(file, "mouse_look=%d\nmouse_sensitivity=%d\nmouse_invert_y=%d\n",
        int(v.mouse_look.load()), v.mouse_sensitivity.load(), int(v.mouse_invert_y.load()));
    // NM-5B: the saved choices, never a launch override nobody changed in F1.
    std::fprintf(file, "native_mouse=%d\nmouse_ads_sensitivity=%d\n", int(v.native_mouse_saved.load()),
        v.mouse_ads_saved.load());
    // NM-5AB-R4A: 0 Off, 1 Auto, 2 On.
    std::fprintf(file, "aim_assist=%d\n", v.aim_assist.load());
    // The sun-shadow chain (theorder1886-port#26): an in-game save must keep the launcher's
    // readback mode and expand switch, or the next launch silently reverts the flicker fix.
    std::fprintf(file, "sun_sync=%d\nhtile_expand=%d\n",
        v.sun_sync.load(), int(v.htile_expand.load()));
    // HDR (#66): the launcher imports these back (order1886.py, MENU_SETTING_MAP).
    std::fprintf(file, "hdr=%d\nhdr_paper_white=%d\nhdr_peak=%d\nhdr_knee=%d\n", int(v.hdr.load()),
        v.hdr_paper_white.load(), v.hdr_peak.load(), v.hdr_knee.load());
    // The launcher's FSR 3.1 choice arrives as this key; dropping it on an in-game save would
    // switch the player back to the game's own resolve at the next launch.
    if (v.requested_upscaler != UpscalerOff) {
        std::fprintf(file, "upscaler=%s\n", UpscalerName(v.requested_upscaler));
    }
    if (v.sr_mode != SrUnmanaged) {
        std::fprintf(file, "upscale_preset=%s\n", SrModeKey(v.sr_mode));
    }
    // F1 > Output resolution, in the launcher's own format (output_resolution).
    const int out = v.output_res;
    if (out >= 0 && out < OutputCount) {
        std::fprintf(file, "output_res=%dx%d\n", OutputWidths[out], OutputHeights[out]);
    } else {
        std::fprintf(file, "output_res=automatic\n");
    }
    // menu_settings=2: this file carries the menu's frame-rate choice as menu_frame_rate (only
    // when F1 changed it), so the launcher no longer guesses it from fps_limit, which is the
    // presentation cap and differs from the game rate whenever the launcher's cap is lower.
    std::fprintf(file, "menu_settings=2\n");
    if (const int rate = v.menu_frame_rate; rate >= 0) {
        std::fprintf(file, "menu_frame_rate=%d\n", rate);
    }
    // Retain entries this writer does not own. Conditional keys are owned even when omitted.
    std::unordered_set<std::string> owned{"upscaler", "menu_frame_rate"};
    auto key_of = [](const std::string& line) {
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) return std::string{};
        return line.substr(0, eq);
    };
    bool ok = !std::ferror(file) && std::fseek(file, 0, SEEK_SET) == 0;
    if (ok) {
        char line[256];
        while (std::fgets(line, sizeof(line), file)) owned.insert(key_of(line));
        ok = !std::ferror(file) && std::fseek(file, 0, SEEK_END) == 0;
    }
    if (ok) {
        std::ifstream previous(path, std::ios::binary);
        std::string line;
        while (std::getline(previous, line)) {
            auto key = key_of(line);
            if (!key.empty() && !owned.contains(key)) {
                // Text output translates newlines on Windows; remove the original CR, if any.
                if (line.back() == '\r') line.pop_back();
                if (std::fwrite(line.data(), 1, line.size(), file) != line.size() || std::fputc('\n', file) == EOF) {
                    ok = false;
                    break;
                }
            }
        }
        ok = ok && !previous.bad();
    }
    ok = std::fclose(file) == 0 && ok;
    std::error_code error;
    if (ok) std::filesystem::rename(temp, path, error);
    if (!ok || error) {
        std::filesystem::remove(temp, error);
        std::printf("Settings: cannot replace %s\n", Path());
    }
}

namespace {
// graphics.ini and the launcher's settings.json sit next to runtime.ini (the state folder).
std::string SiblingPath(const char* name) {
    const std::string config = Path();
    const size_t slash = config.find_last_of("/\\");
    return slash == std::string::npos ? std::string(name) : config.substr(0, slash + 1) + name;
}

// The quoted value after "key": at `at` -> 0 (original), 1 (16:9), -1 (absent or unknown).
int AspectValueAt(const std::string& text, size_t at) {
    const size_t colon = text.find(':', at);
    if (colon == std::string::npos) return -1;
    const size_t open = text.find('"', colon + 1);
    if (open == std::string::npos) return -1;
    const size_t close = text.find('"', open + 1);
    if (close == std::string::npos || close < open) return -1;
    const std::string value = text.substr(open + 1, close - open - 1);
    if (value == "original") return 0;
    if (value == "16:9") return 1;
    return -1;
}

// Next occurrence of `quoted` in KEY position: the previous non-whitespace character must be
// '{' or ','. A JSON string value equal to the key text ("game_dir": "aspect_ratio") must not
// shadow the real key, whose value would then be parsed or written by mistake.
size_t FindKeyAt(const std::string& text, const std::string& quoted, size_t from) {
    for (size_t at = text.find(quoted, from); at != std::string::npos; at = text.find(quoted, at + 1)) {
        if (at == 0) continue;
        const size_t prev = text.find_last_not_of(" \t\r\n", at - 1);
        if (prev != std::string::npos && (text[prev] == '{' || text[prev] == ',')) return at;
    }
    return std::string::npos;
}
} // namespace

bool PresetRecipe(int preset, QualityRecipe& out) {
    switch (preset) {
    // Textures stay High in every preset: the texture-quality clamp also reached the game's
    // button-prompt icons (drawn like scene geometry), so it is not offered yet.
    case QualityDeck: out = {false, 2, 2, 30, 1280}; return true;
    case QualityLow: out = {false, 2, 2, 30, 0}; return true;
    case QualityMedium: out = {true, 2, 8, 60, 0}; return true;
    case QualityHigh: out = {true, 2, 16, 60, 0}; return true;
    default: return false;
    }
}

const char* QualityPresetName(int preset) {
    static constexpr const char* names[] = {"Steam Deck", "Low", "Medium", "High", "Custom"};
    return names[std::clamp(preset, 0, int(QualityCustom))];
}

void LoadQuality() {
    auto& v = Get();
    // Ultrawide needs the game's Original (2.4:1) framing: with 16:9 framing there is no band
    // and cropping would cut the picture. The prepared image records which one it uses.
    {
        std::string prepared;
        if (FILE* file = std::fopen(SiblingPath("prepared/prepared.json").c_str(), "rb")) {
            char buffer[4096];
            for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), file)) > 0;) prepared.append(buffer, n);
            std::fclose(file);
        }
        v.effective_aspect = ParseEffectiveAspect(prepared);
        v.ultrawide_available = v.effective_aspect == 0;
    }
    // The render width the launcher will prepare next (Custom stores 0 and the width beside it).
    {
        std::string saved;
        if (FILE* file = std::fopen(SiblingPath("settings.json").c_str(), "rb")) {
            char buffer[4096];
            for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), file)) > 0;) saved.append(buffer, n);
            std::fclose(file);
        }
        const auto number = [&](const char* key) {
            const size_t at = saved.find(std::string("\"") + key + "\"");
            if (at == std::string::npos) return -1;
            const size_t colon = saved.find(':', at);
            return colon == std::string::npos ? -1 : std::atoi(saved.c_str() + colon + 1);
        };
        int width = number("render_width");
        if (width == 0) width = number("custom_render_width");
        v.launcher_render_width = width > 0 ? width : 0;
        v.launcher_aspect = ParseRequestedAspect(saved);
        v.launcher_speakers = ParseRequestedSpeakers(saved);
    }
    const std::string path = SiblingPath("graphics.ini");
    FILE* file = std::fopen(path.c_str(), "r");
    if (!file) {
        return; // defaults: shadows on, high textures, the launcher's anisotropy
    }
    char line[256];
    while (std::fgets(line, sizeof(line), file)) {
        std::string text(line);
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) {
            text.pop_back();
        }
        const size_t eq = text.find('=');
        if (text.empty() || text[0] == '#' || eq == std::string::npos) continue;
        const std::string key = text.substr(0, eq);
        const int value = std::atoi(text.c_str() + eq + 1);
        if (key == "shadows") v.shadows = value != 0;
        else if (key == "temporal_aa") v.temporal_aa = value != 0;
        // texture_quality is not offered yet (see PresetRecipe): an older graphics.ini that
        // lowered it is ignored and textures stay at full quality.
        else if (key == "anisotropy") v.quality_anisotropy = std::clamp(value, 0, 16);
        else if (key == "preset") v.quality_preset = std::clamp(value, 0, int(QualityCustom));
        else if (key == "ultrawide") v.ultrawide = value != 0;
        else if (key == "cheats") v.cheat_mask = Ps4Cheats::MaskFromIds(text.substr(eq + 1));
    }
    std::fclose(file);
    v.quality_generation.fetch_add(1);
    std::printf("Quality: %s preset, shadows %s, temporal %s, textures %d, anisotropy %d, ultrawide %s, cheats %s (%s)\n",
                QualityPresetName(v.quality_preset), v.shadows ? "on" : "off",
                v.temporal_aa ? "on" : "off",
                v.texture_quality.load(), v.quality_anisotropy.load(),
                v.ultrawide ? (v.ultrawide_available ? "on" : "on, unavailable: 16:9 framing") : "off",
                v.cheat_mask ? Ps4Cheats::IdsFromMask(v.cheat_mask).c_str() : "none",
                path.c_str());
    std::fflush(stdout);
}

void SaveQuality() {
    const auto& v = Get();
    const std::string path = SiblingPath("graphics.ini");
    FILE* file = std::fopen(path.c_str(), "w");
    if (!file) {
        std::printf("Quality: cannot write %s\n", path.c_str());
        return;
    }
    std::fprintf(file,
                 "# The Order: 1886 quality settings (in-game menu, F1 > Quality and Mods)\n"
                 "preset=%d\nshadows=%d\ntemporal_aa=%d\ntexture_quality=%d\nanisotropy=%d\nultrawide=%d\ncheats=%s\n",
                 v.quality_preset.load(), int(v.shadows.load()), int(v.temporal_aa.load()),
                 v.texture_quality.load(),
                 v.quality_anisotropy.load(), int(v.ultrawide.load()),
                 Ps4Cheats::IdsFromMask(v.cheat_mask.load()).c_str());
    std::fclose(file);
}

namespace {
// Replace the numbers after "key": in place; the launcher owns the rest of the file.
// A key the file does not have is refused, or added first with `add`.
bool EditLauncherNumbers(std::initializer_list<std::pair<const char*, int>> values, bool add = false) {
    const std::string path = SiblingPath("settings.json");
    std::string text;
    if (FILE* file = std::fopen(path.c_str(), "rb")) {
        char buffer[4096];
        for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), file)) > 0;) text.append(buffer, n);
        std::fclose(file);
    }
    if (text.empty()) {
        return false;
    }
    const auto set = [&](const char* key, int value) {
        const std::string quoted = std::string("\"") + key + "\"";
        size_t at = text.find(quoted);
        if (at == std::string::npos && add && value >= 0) {
            const size_t open = text.find_first_not_of(" \t\r\n");
            const size_t next = open == std::string::npos ? open : text.find_first_not_of(" \t\r\n", open + 1);
            if (next == std::string::npos || text[open] != '{' || text[next] != '"') return false;
            text.insert(open + 1, quoted + ": " + std::to_string(value) + ",");
            return true;
        }
        if (at == std::string::npos || value < 0) return false;
        at = text.find(':', at + quoted.size());
        if (at == std::string::npos) return false;
        const size_t start = text.find_first_not_of(" \t", at + 1);
        if (start == std::string::npos) return false;
        size_t end = start;
        while (end < text.size() && (std::isdigit(static_cast<unsigned char>(text[end])) || text[end] == '-')) {
            ++end;
        }
        if (end == start) return false;
        text.replace(start, end - start, std::to_string(value));
        return true;
    };
    bool changed = false;
    for (const auto& [key, value] : values) {
        changed |= set(key, value);
    }
    if (!changed) {
        return false;
    }
    const std::string temp = path + ".tmp";
    FILE* out = std::fopen(temp.c_str(), "wb");
    if (!out) return false;
    const bool ok = std::fwrite(text.data(), 1, text.size(), out) == text.size();
    std::fclose(out);
    if (!ok) {
        std::remove(temp.c_str());
        return false;
    }
#ifdef _WIN32
    // The Windows C runtime's rename() refuses an existing destination.
    std::remove(path.c_str());
#endif
    return std::rename(temp.c_str(), path.c_str()) == 0;
}
} // namespace

bool StoreForNextLaunch(int render_width, int frame_rate, int anisotropy) {
    // A key the caller leaves out (0 width or rate, negative anisotropy) is not touched.
    const bool ok = EditLauncherNumbers({{"render_width", render_width > 0 ? render_width : -1},
                                         {"frame_rate", frame_rate > 0 ? frame_rate : -1},
                                         {"anisotropy", anisotropy}});
    if (ok && render_width > 0) {
        Get().launcher_render_width = render_width;
    }
    return ok;
}

bool StoreLauncherNumber(const char* key, int value) {
    return EditLauncherNumbers({{key, value}}, true);
}

int ParseEffectiveAspect(const std::string& prepared_json) {
    // prepared.json records the framing in both inputs and display_profile; either 16:9
    // occurrence means the image is Vert+-prepared. Unknown values are not receipts.
    int found = -1;
    const std::string key = "\"aspect_ratio\"";
    for (size_t at = FindKeyAt(prepared_json, key, 0); at != std::string::npos;
         at = FindKeyAt(prepared_json, key, at + 1)) {
        const int value = AspectValueAt(prepared_json, at);
        if (value == 1) return 1;
        if (value == 0) found = 0;
    }
    return found;
}

int ParseRequestedAspect(const std::string& settings_json) {
    const size_t at = FindKeyAt(settings_json, "\"aspect_ratio\"", 0);
    return at == std::string::npos ? -1 : AspectValueAt(settings_json, at);
}

int SpeakerChoiceIndex(int speakers) {
    return speakers == 2 ? 1 : speakers == 6 ? 2 : speakers == 8 ? 3 : 0;
}

int SpeakersFromChoice(int index) {
    static constexpr int speakers[SpeakerChoiceCount] = {0, 2, 6, 8};
    return index >= 0 && index < SpeakerChoiceCount ? speakers[index] : 0;
}

const char* SpeakerLayoutKey(int speakers) {
    static constexpr const char* keys[SpeakerChoiceCount] = {"auto", "stereo", "5.1", "7.1"};
    return keys[SpeakerChoiceIndex(speakers)];
}

const char* SpeakerLayoutLabel(int speakers) {
    static constexpr const char* labels[SpeakerChoiceCount] = {"Auto (default)", "Stereo (2.0)",
                                                               "Surround (5.1)", "Surround (7.1)"};
    return labels[SpeakerChoiceIndex(speakers)];
}

int SpeakersFromEnv(const char* value) {
    // Read exactly like src/runtime_audio.c speakers_for() (atoi, then 2, 6 or 8), so F1 never
    // labels a session differently from what the runtime told the game.
    if (!value || !value[0]) return 0;
    const int n = std::atoi(value);
    return n == 2 || n == 6 || n == 8 ? n : 0;
}

int ParseRequestedSpeakers(const std::string& settings_json) {
    const std::string quoted = "\"speaker_layout\"";
    const size_t at = FindKeyAt(settings_json, quoted, 0);
    if (at == std::string::npos) return -1;
    const size_t colon = settings_json.find(':', at + quoted.size());
    const size_t open = colon == std::string::npos ? colon : settings_json.find_first_not_of(" \t\r\n", colon + 1);
    // Not a JSON string: StoreLauncherString cannot write it, so F1 shows the row unavailable
    // (the next launch repairs the value, order1886.py ensure_speaker_layout_setting).
    if (open == std::string::npos || settings_json[open] != '"') return -1;
    const size_t close = settings_json.find('"', open + 1);
    if (close == std::string::npos) return 0;
    const std::string value = settings_json.substr(open + 1, close - open - 1);
    for (int i = 1; i < SpeakerChoiceCount; ++i) {
        if (value == SpeakerLayoutKey(SpeakersFromChoice(i))) return SpeakersFromChoice(i);
    }
    return 0;
}

bool SpeakerRestartPending(int requested, int startup) {
    return requested >= 0 && requested != startup;
}

std::string SpeakerStatusNote(int requested, int startup, int game_speakers, int device_channels) {
    std::string note = std::string("This session: ") + SpeakerLayoutLabel(startup);
    if (game_speakers > 0) {
        note += " \xe2\x80\x94 the game mixes for " + std::to_string(game_speakers) + " speakers";
        if (device_channels > 0) {
            note += " (output device: " + std::to_string(device_channels) + " channels)";
        }
    }
    note += ".";
    if (game_speakers >= 6 && !SpeakerRestartPending(requested, startup)) {
        note += " If dialogue sounds distant or echoey, select Stereo.";
    }
    if (SpeakerRestartPending(requested, startup)) {
        // "Apply and restart" re-runs with this launch's environment, so only a new start from
        // the launcher applies a different layout.
        note += std::string(" Quit and start the game again from the launcher to use ") +
                SpeakerLayoutLabel(requested) + ".";
    }
    return note;
}

void ReportAudioSpeakers(int game_speakers, int device_channels) {
    auto& v = Get();
    v.audio_device_channels.store(device_channels, std::memory_order_relaxed);
    v.audio_game_speakers.store(game_speakers, std::memory_order_release);
}

bool CinematicFillVisible() {
    // Only a running 16:9 Vert+ image hides the row (no bars to fill); Original and an unknown
    // receipt keep it, the latter shown unavailable as before.
    return Get().effective_aspect.load() != 1;
}

bool StoreLauncherString(const char* key, const char* value) {
    // Replace the quoted value in place; the launcher owns the rest of the file. Missing file
    // or missing key: refuse (never create, never corrupt), like EditLauncherNumbers.
    const std::string path = SiblingPath("settings.json");
    std::string text;
    if (FILE* file = std::fopen(path.c_str(), "rb")) {
        char buffer[4096];
        for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), file)) > 0;) text.append(buffer, n);
        std::fclose(file);
    }
    if (text.empty()) {
        return false;
    }
    const std::string quoted = std::string("\"") + key + "\"";
    size_t at = FindKeyAt(text, quoted, 0);
    if (at == std::string::npos) return false;
    at = text.find(':', at + quoted.size());
    if (at == std::string::npos) return false;
    // Only a JSON string value is replaced: searching on for the next quote would write into
    // the following key ("key": 6, "other": "x") and corrupt the file.
    const size_t open = text.find_first_not_of(" \t\r\n", at + 1);
    if (open == std::string::npos || text[open] != '"') return false;
    const size_t close = text.find('"', open + 1);
    if (close == std::string::npos) return false;
    text.replace(open + 1, close - open - 1, value);
    // Keep the file's modification time: order1886.py menu_settings_import adopts runtime.ini only
    // while it is newer than settings.json, and the string keys written here are never imported,
    // so a newer settings.json would only hide F1 changes not yet saved (a crash before close).
    std::error_code time_error;
    const auto modified = std::filesystem::last_write_time(path, time_error);
    const std::string temp = path + ".tmp";
    FILE* out = std::fopen(temp.c_str(), "wb");
    if (!out) return false;
    const bool ok = std::fwrite(text.data(), 1, text.size(), out) == text.size();
    std::fclose(out);
    if (!ok) {
        std::remove(temp.c_str());
        return false;
    }
#ifdef _WIN32
    // The Windows C runtime's rename() refuses an existing destination.
    std::remove(path.c_str());
#endif
    if (std::rename(temp.c_str(), path.c_str()) != 0) return false;
    if (!time_error) std::filesystem::last_write_time(path, modified, time_error);
    return true;
}

float PresetScale(int preset) {
    static constexpr float scales[PresetCount] = {1.0f, 1.5f, 1.7f, 2.0f, 3.0f};
    return scales[std::clamp(preset, 0, PresetCount - 1)];
}

const char* PresetName(int preset) {
    static constexpr const char* names[PresetCount] = {"Native AA", "Quality", "Balanced",
                                                       "Performance", "Ultra Performance"};
    return names[std::clamp(preset, 0, PresetCount - 1)];
}

namespace {
constexpr const char* SrModeKeys[PresetCount] = {"native_aa", "quality", "balanced", "performance",
                                                 "ultra_performance"};
}

const char* SrModeKey(int mode) {
    return mode < 0 ? "native" : SrModeKeys[std::min(mode, PresetCount - 1)];
}

int SrModeFromKey(const std::string& key) {
    for (int mode = 0; mode < PresetCount; ++mode) {
        if (key == SrModeKeys[mode]) return mode;
    }
    return key == "native" ? SrOff : SrUnmanaged;
}

Upscaling WantedUpscaling() {
    const auto& v = Get();
    const int upscaler = v.requested_upscaler, mode = v.sr_mode, native = v.sr_native_width;
    if (mode == SrUnmanaged) {
        return {upscaler, 0, upscaler == UpscalerOff ? 0 : v.tsr.load()};
    }
    // The providers order1886.py qualifies for it (SUPER_RESOLUTION_PROVIDERS).
    if (mode == SrOff || v.sr_output == 0 || (upscaler != UpscalerFsr3 && upscaler != UpscalerDlss)) {
        return {upscaler, native, 0};
    }
    if (mode == NativeAA) {
        return {upscaler, native, native};
    }
    const int choice = v.output_res;
    const int output = choice >= 0 && choice < OutputCount ? OutputWidths[choice] : v.sr_output.load();
    return {upscaler, OrderTsrMath::RenderWidth(output, mode), output};
}

void ChangeUpscaling() {
    auto& v = Get();
    if (v.sr_mode == SrUnmanaged) {
        return; // started without the launcher's settings: everything waits for a restart
    }
    v.upscaling_changed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now().time_since_epoch()).count();
    v.upscaling_generation.fetch_add(1, std::memory_order_release);
}

const char* UpscalerName(int upscaler) {
    static constexpr const char* names[UpscalerCount] = {"off", "fsr3", "fsr4", "fsr411", "taa", "dlss"};
    return names[std::clamp(upscaler, 0, UpscalerCount - 1)];
}

} // namespace Ps4Settings
