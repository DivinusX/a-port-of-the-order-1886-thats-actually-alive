// SPDX-License-Identifier: GPL-2.0-or-later
#include "ps4_overlay.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

#include <SDL3/SDL.h>
#include "ps4_settings.h"
#include "ps4_graphics.h"
#include "ps4_render_size.h"
#include "order_tsr_math.h"
#include "ps4_perf_stats.h"
#include "ps4_guest_image.h"
#include "ps4_cheats.h"
#include "ps4_mouse_settings.h"
#include "ps4_native_mouse.h"
#include "ps4_framing_preview.h"
#include "../ps4gpu.h"

extern "C" void runtime_restart(void); // src/probe.c: starts run.py again, ends this process
#include "common/elf_info.h"
#include "imgui.h"
#include "imgui_internal.h" // RegisterUserTexture (save pictures)
#include "imgui_impl_vulkan.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_frame_capture.h"
#include "video_core/renderer_vulkan/vk_artifact_capture.h"
#include "video_core/renderdoc.h"

// DejaVu Sans (Cyrillic), embedded (third_party/fonts, Bitstream Vera license).
#ifdef _WIN32
asm(".section .rdata,\"dr\"\n"
    ".balign 16\n"
    ".global ps4_font_ttf\n"
    "ps4_font_ttf:\n"
    ".incbin \"" PS4_FONT_PATH "\"\n"
    ".global ps4_font_ttf_end\n"
    "ps4_font_ttf_end:\n"
    ".text\n");
#else
asm(".section .rodata\n"
    ".balign 16\n"
    ".hidden ps4_font_ttf\n"
    ".global ps4_font_ttf\n"
    "ps4_font_ttf:\n"
    ".incbin \"" PS4_FONT_PATH "\"\n"
    ".hidden ps4_font_ttf_end\n"
    ".global ps4_font_ttf_end\n"
    "ps4_font_ttf_end:\n"
    ".previous\n");
#endif
// Cinzel (SIL OFL 1.1, third_party/fonts/LICENSE-Cinzel-OFL.txt): F1 title and section headings.
#ifdef _WIN32
asm(".section .rdata,\"dr\"\n"
    ".balign 16\n"
    ".global ps4_display_font_ttf\n"
    "ps4_display_font_ttf:\n"
    ".incbin \"" PS4_DISPLAY_FONT_PATH "\"\n"
    ".global ps4_display_font_ttf_end\n"
    "ps4_display_font_ttf_end:\n"
    ".text\n");
#else
asm(".section .rodata\n"
    ".balign 16\n"
    ".hidden ps4_display_font_ttf\n"
    ".global ps4_display_font_ttf\n"
    "ps4_display_font_ttf:\n"
    ".incbin \"" PS4_DISPLAY_FONT_PATH "\"\n"
    ".hidden ps4_display_font_ttf_end\n"
    ".global ps4_display_font_ttf_end\n"
    "ps4_display_font_ttf_end:\n"
    ".previous\n");
#endif
extern "C" const unsigned char ps4_display_font_ttf[];
extern "C" const unsigned char ps4_display_font_ttf_end[];
extern "C" const unsigned char ps4_font_ttf[];
extern "C" const unsigned char ps4_font_ttf_end[];

namespace Ps4Overlay {

namespace {

std::mutex imgui_mutex; // the ImGui context: window thread (input) and present thread
bool initialized = false;
std::atomic<bool> menu_open{false};
bool r3_down = false, l2_down = false;
std::atomic<bool> loading{false};
std::atomic<u32> loading_done{0}, loading_total{0};
std::atomic<u32> background_done{0}, background_total{0};
// A short message in a corner (saved screenshot), shown until notice_until.
std::mutex notice_mutex;
std::string notice_text;
std::atomic<s64> notice_until{0}; // steady_clock milliseconds
// Settings changed while open: saved on close, or when the window closes with the menu
// still open (SaveChangedSettings, window thread).
std::atomic<bool> dirty{false};
int requested_tab = -1; // switch on the next frame (L1/R1, Q/E, menu opened)
int active_tab = 0;     // the tab being drawn; 0 Graphics, 1 Mods, 2 Debugging, 3 Controls, 4 Audio
// Controls (NM-5A) and Audio (PROJECT AUDIO) are appended so the existing tabs keep their
// numbers (menu_tab).
constexpr int TabCount = Ps4Settings::MenuTabCount;
const char* const TabNames[TabCount] = {"Graphics", "Mods", "Debugging", "Controls", "Audio"};
// The game's text dialog (SetTextEntry), guarded by imgui_mutex.
bool text_entry_active = false;
std::string text_entry_prompt, text_entry_text;
// The game's save list (sceSaveDataDialog): a choice made with the arrows/D-pad.
std::atomic<bool> choice_active{false};
std::string choice_title;
std::vector<std::string> choice_items;
int choice_index = 0;
std::atomic<int> choice_result{-1}; // -1 open, -2 cancelled, else the chosen index
// Save pictures: decoded by BeginChoice, made textures on the present thread (null = none).
// Closed lists' textures wait in choice_retired until the backend has destroyed them.
std::vector<Ps4Png::Image> choice_pictures;
std::vector<ImTextureData*> choice_textures, choice_retired;
std::atomic<bool> choice_retiring{false};
// WP-02C: the two "Cinematic framing" preview pictures (0 Original, 1 Vert+), embedded in this
// library, decoded and uploaded once the first time the row's information panel shows them, then
// kept for the session like the font atlas (no per-frame decoding or uploads).
ImTextureData* framing_textures[2] = {};
// v0.2.78.1 header: the game's emblem, cropped by the launcher from the player's own
// sce_sys/icon0.png (ORDER1886_MENU_EMBLEM); uploaded once, null when absent (text-only header).
ImTextureData* emblem_texture = nullptr;
bool emblem_tried = false;
ImFont* display_font = nullptr; // Cinzel; null falls back to the default font
// F1 key prompts follow the last meaningful input (Ps4Settings::MenuPromptStyle), guarded by
// imgui_mutex. A connected controller alone changes nothing; stick drift never does.
int prompt_style = Ps4Settings::PromptKeyboard;
int PadPromptStyle(SDL_JoystickID id) {
    switch (SDL_GetGamepadTypeForID(id)) {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5:
        return Ps4Settings::PromptPlayStation;
    default:
        return Ps4Settings::PromptXbox; // Xbox and every other standard layout name A/B/X/Y
    }
}
void NotePromptInput(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_WHEEL:
        prompt_style = Ps4Settings::PromptKeyboard;
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (std::abs(event.motion.xrel) + std::abs(event.motion.yrel) >= 3.0f) {
            prompt_style = Ps4Settings::PromptKeyboard;
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        prompt_style = PadPromptStyle(event.gbutton.which);
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (Ps4Settings::MeaningfulAxis(event.gaxis.value)) {
            prompt_style = PadPromptStyle(event.gaxis.which);
        }
        break;
    default:
        break;
    }
}
bool framing_wanted = false, framing_failed = false, framing_compare = false;
float base_scale = 1.0f;

std::mutex presentation_mutex;
Ps4PerfStats::PresentationCounter presentation_counter;
std::chrono::steady_clock::time_point last_ui_frame{};

bool SettingsMenuEnabled() {
    // Opt-in per launch (ORDER1886_SETTINGS_MENU=1): the menu and the settings it edits
    // live are not gameplay-qualified for this title yet, so it stays closed by default.
    return Ps4Settings::MenuEnabled();
}

void SetOpen(bool value) {
    if (value && !SettingsMenuEnabled()) {
        return;
    }
    if (menu_open.exchange(value) == value) {
        return;
    }
    ImGui::GetIO().MouseDrawCursor = value;
    if (value) {
        requested_tab = Ps4Settings::Get().menu_tab;
    }
    if (!value && dirty.exchange(false)) {
        Ps4Settings::Save();
    }
}

ImGuiKey KeyFromSdl(SDL_Keycode key) {
    switch (key) {
    case SDLK_TAB: return ImGuiKey_Tab;
    case SDLK_LEFT: return ImGuiKey_LeftArrow;
    case SDLK_RIGHT: return ImGuiKey_RightArrow;
    case SDLK_UP: return ImGuiKey_UpArrow;
    case SDLK_DOWN: return ImGuiKey_DownArrow;
    case SDLK_PAGEUP: return ImGuiKey_PageUp;
    case SDLK_PAGEDOWN: return ImGuiKey_PageDown;
    case SDLK_HOME: return ImGuiKey_Home;
    case SDLK_END: return ImGuiKey_End;
    case SDLK_DELETE: return ImGuiKey_Delete;
    case SDLK_BACKSPACE: return ImGuiKey_Backspace;
    case SDLK_SPACE: return ImGuiKey_Space;
    case SDLK_RETURN: return ImGuiKey_Enter;
    case SDLK_KP_ENTER: return ImGuiKey_KeypadEnter;
    case SDLK_ESCAPE: return ImGuiKey_Escape;
    case SDLK_Q: return ImGuiKey_Q;
    case SDLK_E: return ImGuiKey_E;
    case SDLK_LCTRL: return ImGuiKey_LeftCtrl;
    case SDLK_RCTRL: return ImGuiKey_RightCtrl;
    case SDLK_LSHIFT: return ImGuiKey_LeftShift;
    case SDLK_RSHIFT: return ImGuiKey_RightShift;
    case SDLK_LALT: return ImGuiKey_LeftAlt;
    case SDLK_RALT: return ImGuiKey_RightAlt;
    default: return ImGuiKey_None;
    }
}

ImGuiKey KeyFromGamepad(u8 button) {
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return ImGuiKey_GamepadFaceDown;
    case SDL_GAMEPAD_BUTTON_EAST: return ImGuiKey_GamepadFaceRight;
    case SDL_GAMEPAD_BUTTON_WEST: return ImGuiKey_GamepadFaceLeft;
    case SDL_GAMEPAD_BUTTON_NORTH: return ImGuiKey_GamepadFaceUp;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return ImGuiKey_GamepadDpadUp;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return ImGuiKey_GamepadDpadDown;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return ImGuiKey_GamepadDpadLeft;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return ImGuiKey_GamepadDpadRight;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return ImGuiKey_GamepadL1;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return ImGuiKey_GamepadR1;
    case SDL_GAMEPAD_BUTTON_START: return ImGuiKey_GamepadStart;
    case SDL_GAMEPAD_BUTTON_BACK: return ImGuiKey_GamepadBack;
    default: return ImGuiKey_None;
    }
}

float PixelDensity(SDL_WindowID id) {
    SDL_Window* window = SDL_GetWindowFromID(id);
    const float density = window ? SDL_GetWindowPixelDensity(window) : 1.0f;
    return density > 0.0f ? density : 1.0f;
}

// Marks the settings dirty when a widget changed them.
template <typename T>
void Store(std::atomic<T>& target, T value, bool changed) {
    if (changed) {
        target = value;
        dirty = true;
    }
}

void Checkbox(const char* label, std::atomic<bool>& value) {
    bool v = value;
    const bool changed = ImGui::Checkbox(label, &v);
    Store(value, v, changed);
}

// A combo over `count` labels storing an index or a value from `values`.
void Choice(const char* label, std::atomic<int>& target, const char* const* labels, const int* values,
            int count) {
    int current = 0;
    for (int i = 0; i < count; ++i) {
        if ((values ? values[i] : i) == target.load()) current = i;
    }
    if (ImGui::Combo(label, &current, labels, count)) {
        Store(target, values ? values[current] : current, true);
    }
}

// Controller button names in the help text follow ORDER1886_GLYPHS (run.py sets xbox or nintendo when
// the glyph feature is on); unset is PlayStation. Read once: the environment is fixed for a run.
static const char* PadText(const char* playstation, const char* xbox, const char* nintendo) {
    static const char* style = std::getenv("ORDER1886_GLYPHS");
    if (!style) return playstation;
    return !std::strcmp(style, "xbox") ? xbox : !std::strcmp(style, "nintendo") ? nintendo : playstation;
}

// The note for the item under the mouse or the gamepad/keyboard focus, shown in the footer.
const char* footer_help = nullptr;

void Help(const char* text) {
    if (text && (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || ImGui::IsItemFocused())) {
        footer_help = text;
    }
}

// Two-column rows: the name on the left, the control on the right.
bool BeginRows(const char* id) {
    if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchProp)) {
        return false;
    }
    ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 0.52f);
    ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 0.48f);
    return true;
}

void Row(const char* label) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::PushID(label);
}

void CheckRow(const char* label, std::atomic<bool>& value, const char* help = nullptr) {
    Row(label);
    Checkbox("##value", value);
    Help(help);
    ImGui::PopID();
}

void ChoiceRow(const char* label, std::atomic<int>& target, const char* const* labels, const int* values,
               int count, const char* help = nullptr) {
    Row(label);
    Choice("##value", target, labels, values, count);
    Help(help);
    ImGui::PopID();
}

// A 0.1x to 100x multiplier with a 1x button.



void InfoRow(const char* label, const char* text) {
    Row(label);
    ImGui::TextDisabled("%s", text);
    ImGui::PopID();
}

void SliderRow(const char* label, std::atomic<int>& value, int lo, int hi, const char* format, const char* help) {
    Row(label);
    int v = value;
    if (ImGui::SliderInt("##value", &v, lo, hi, format, ImGuiSliderFlags_AlwaysClamp)) {
        Store(value, std::clamp(v, lo, hi), true);
    }
    Help(help);
    ImGui::PopID();
}

const char* UpscalerLabel(int upscaler) {
    switch (upscaler) {
    case Ps4Settings::UpscalerFsr3: return "FSR 3.1";
    case Ps4Settings::UpscalerFsr4: return "FSR 4";
    case Ps4Settings::UpscalerFsr411: return "FSR 4.1.1";
    case Ps4Settings::UpscalerTaa: return "TAA";
    case Ps4Settings::UpscalerDlss: return "DLSS";
    default: return "";
    }
}

const Vulkan::Instance* overlay_instance = nullptr; // for the overlay's measurements

// The performance overlay's text with the current settings (also the menu's preview).
std::string OverlayText() {
    namespace P = Ps4PerfStats;
    const auto& s = Ps4Settings::Get();
    const unsigned items = s.overlay_items;
    if ((items & (P::Gpu | P::Cpu | P::Ram | P::Vram)) && overlay_instance) {
        P::Start(*overlay_instance, items);
    }
    P::Sample sample = P::Latest();
    {
        std::scoped_lock lock{presentation_mutex};
        const auto timing = presentation_counter.Latest();
        sample.fps = timing.fps;
        sample.frame_ms = timing.interval_ms;
    }
    sample.upscaler = UpscalerLabel(s.upscaler);
    return P::Format(sample, items, s.overlay_layout == 0);
}

constexpr const char* Unsupported = "Unavailable: game version or code signature mismatch.";


void TextEntryBox() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
                                   viewport->WorkPos.y + viewport->WorkSize.y * 0.42f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(viewport->WorkSize.x * 0.32f, 0.0f),
                                        ImVec2(viewport->WorkSize.x * 0.8f, FLT_MAX));
    ImGui::SetNextWindowBgAlpha(0.92f);
    ImGui::Begin("##text_entry", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::TextColored(ImVec4(0.85f, 0.72f, 0.45f, 1.0f), "%s", text_entry_prompt.c_str());
    ImGui::Separator();
    ImGui::SetWindowFontScale(1.4f);
    ImGui::Text("%s_", text_entry_text.c_str());
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Separator();
    ImGui::TextDisabled("Keyboard: type, Backspace to erase, Enter = OK, Esc = cancel");
    ImGui::TextDisabled("%s", PadText("Controller: Cross (A) = OK, Circle (B) = cancel", "Controller: A = OK, B = cancel", "Controller: B = OK, A = cancel"));
    ImGui::End();
}

void ChoiceBox() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
                                   viewport->WorkPos.y + viewport->WorkSize.y * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(viewport->WorkSize.x * 0.36f, 0.0f),
                                        ImVec2(viewport->WorkSize.x * 0.8f, viewport->WorkSize.y * 0.8f));
    ImGui::SetNextWindowBgAlpha(0.94f);
    ImGui::Begin("##choice", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::TextColored(ImVec4(0.85f, 0.72f, 0.45f, 1.0f), "%s", choice_title.c_str());
    ImGui::Separator();
    // Save pictures are 228x128; rows without one keep the text aligned when others have one.
    const bool pictures = std::any_of(choice_textures.begin(), choice_textures.end(),
                                      [](ImTextureData* tex) { return tex != nullptr; });
    const ImVec2 picture_size(228.0f * base_scale, 128.0f * base_scale);
    for (int i = 0; i < int(choice_items.size()); ++i) {
        const bool selected = i == choice_index;
        ImGui::BeginGroup();
        ImTextureData* tex = i < int(choice_textures.size()) ? choice_textures[i] : nullptr;
        if (tex) {
            ImGui::Image(tex->GetTexRef(), picture_size);
        } else if (pictures) {
            ImGui::Dummy(picture_size);
        }
        if (pictures) {
            ImGui::SameLine();
        }
        if (selected) {
            ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.55f, 1.0f), "> %s", choice_items[i].c_str());
        } else {
            ImGui::Text("  %s", choice_items[i].c_str());
        }
        ImGui::EndGroup();
        if (selected) {
            if (pictures) {
                const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
                const float pad = 3.0f * base_scale;
                ImGui::GetWindowDrawList()->AddRect(ImVec2(min.x - pad, min.y - pad),
                                                    ImVec2(max.x + pad, max.y + pad),
                                                    IM_COL32(255, 230, 140, 255), 0.0f, 0,
                                                    2.0f * base_scale);
            }
            ImGui::SetScrollHereY();
        }
    }
    ImGui::Separator();
    ImGui::TextDisabled("%s", PadText("Up/Down or D-pad: choose   Enter or Cross (A): OK   Esc or Circle (B): cancel", "Up/Down or D-pad: choose   Enter or A: OK   Esc or B: cancel", "Up/Down or D-pad: choose   Enter or B: OK   Esc or A: cancel"));
    ImGui::End();
}

void LoadingScreen() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
                                   viewport->WorkPos.y + viewport->WorkSize.y * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x * 0.4f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##loading", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
    const u32 done = loading_done, total = loading_total;
    ImGui::SetWindowFontScale(1.6f);
    ImGui::TextUnformatted(total ? "Loading shader cache..." : "Preparing graphics...");
    ImGui::SetWindowFontScale(1.0f);
    if (total) {
        char count[64];
        std::snprintf(count, sizeof(count), "%u / %u (%u%%)", done, total,
                      u32(u64(done) * 100 / total));
        ImGui::ProgressBar(float(done) / float(total), ImVec2(-1.0f, 0.0f), count);
    }
    ImGui::TextDisabled("The first start after an update takes longer.");
    ImGui::End();
}

// ---- Performance overlay card -------------------------------------------------------------
// A hardware panel in the style of modern game overlays: the frame rate large and coloured
// against the frame-rate limit, a frame-time graph, then GPU and CPU (load and temperature)
// and memory. Rows this PC cannot measure are left out instead of showing "n/a"; the
// overlay items in the settings choose which rows appear (temperatures always do when known).
constexpr ImVec4 kText{0.93f, 0.94f, 0.97f, 1.0f};
constexpr ImVec4 kDim{0.60f, 0.64f, 0.72f, 1.0f};
constexpr ImVec4 kGpuAccent{0.40f, 0.78f, 1.00f, 1.0f};
constexpr ImVec4 kCpuAccent{0.72f, 0.56f, 1.00f, 1.0f};
constexpr ImVec4 kMemAccent{0.36f, 0.86f, 0.74f, 1.0f};
constexpr ImVec4 kTrack{1.0f, 1.0f, 1.0f, 0.10f};

ImVec4 TierColor(Ps4PerfStats::Tier tier) {
    switch (tier) {
    case Ps4PerfStats::Tier::Good: return {0.38f, 0.88f, 0.56f, 1.0f};
    case Ps4PerfStats::Tier::Warn: return {1.00f, 0.77f, 0.32f, 1.0f};
    default: return {1.00f, 0.40f, 0.40f, 1.0f};
    }
}

// Host frame intervals for the graph (the overlay draws once per presented frame).
struct FrameHistory {
    static constexpr int Size = 120;
    float ms[Size]{};
    int head = 0, count = 0;
    void Push(float value) {
        ms[head] = value;
        head = (head + 1) % Size;
        count = std::min(count + 1, Size);
    }
    float At(int i) const { return ms[(head - count + i + Size) % Size]; } // oldest first
};
FrameHistory frame_history;

void Meter(float fraction, float width, const ImVec4& color) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = std::max(3.0f, ImGui::GetFontSize() * 0.28f);
    draw->AddRectFilled(p, ImVec2(p.x + width, p.y + h), ImGui::GetColorU32(kTrack), h * 0.5f);
    const float f = std::clamp(fraction, 0.0f, 1.0f);
    if (f > 0.0f) {
        draw->AddRectFilled(p, ImVec2(p.x + std::max(width * f, h), p.y + h), ImGui::GetColorU32(color),
                            h * 0.5f);
    }
    ImGui::Dummy(ImVec2(width, h));
}

void FrameGraph(float width, float target_ms) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetFontSize() * 2.2f;
    draw->AddRectFilled(p, ImVec2(p.x + width, p.y + h), ImGui::GetColorU32(ImVec4(1, 1, 1, 0.04f)),
                        ImGui::GetFontSize() * 0.3f);
    const int n = frame_history.count;
    float top = target_ms * 2.0f;
    for (int i = 0; i < n; ++i) top = std::max(top, frame_history.At(i));
    const auto y_of = [&](float ms) { return p.y + h - 2.0f - (h - 4.0f) * std::clamp(ms / top, 0.0f, 1.0f); };
    // the frame-time budget of the frame-rate limit
    const float target_y = y_of(target_ms);
    draw->AddLine(ImVec2(p.x, target_y), ImVec2(p.x + width, target_y),
                  ImGui::GetColorU32(ImVec4(1, 1, 1, 0.18f)), 1.0f);
    if (n >= 2) {
        const float step = width / float(FrameHistory::Size - 1);
        const float x0 = p.x + width - step * float(n - 1);
        ImVec2 prev(x0, y_of(frame_history.At(0)));
        for (int i = 1; i < n; ++i) {
            const float ms = frame_history.At(i);
            const ImVec2 cur(x0 + step * float(i), y_of(ms));
            // spikes above 1.5x the budget stand out
            const ImVec4 color = ms > target_ms * 1.5f ? TierColor(Ps4PerfStats::Tier::Bad) : kGpuAccent;
            draw->AddLine(prev, cur, ImGui::GetColorU32(color), std::max(1.0f, ImGui::GetFontSize() * 0.09f));
            prev = cur;
        }
    }
    ImGui::Dummy(ImVec2(width, h));
}

// "GPU  Radeon RX 9070 XT ...... 45%  47°C" then the load meter across the card.
void HardwareRow(const char* tag, const ImVec4& accent, const std::string& name, float percent,
                 float temp_c, float width) {
    const bool has_load = percent >= 0.0f;
    if (name.empty() && !has_load && temp_c < 0.0f) {
        return;
    }
    const float em = ImGui::GetFontSize();
    const float x = ImGui::GetCursorPosX();
    // Line 1: tag and the whole model name (cut only if it is wider than the card).
    ImGui::TextColored(accent, "%s", tag);
    ImGui::SameLine(x + em * 2.6f);
    std::string label = name;
    const float name_room = width - em * 2.6f;
    while (label.size() > 3 && ImGui::CalcTextSize(label.c_str()).x > name_room) {
        label.erase(label.size() - 4);
        label += "...";
    }
    ImGui::TextColored(kDim, "%s", label.c_str());
    // Line 2: load meter, then load and temperature in fixed columns at the right edge, so
    // the GPU and CPU numbers line up.
    char load[16] = "", temp[16] = "";
    if (has_load) std::snprintf(load, sizeof(load), "%.0f%%", percent);
    if (temp_c >= 0.0f) std::snprintf(temp, sizeof(temp), "%.0f\xC2\xB0" "C", temp_c);
    const float temp_col = ImGui::CalcTextSize("100\xC2\xB0" "C").x;
    const float load_col = ImGui::CalcTextSize("100%").x;
    const float gap = em * 0.6f;
    const float numbers_w = temp_col + load_col + gap;
    const float line_h = ImGui::GetTextLineHeight();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    if (has_load) {
        const float bar_w = width - numbers_w - gap;
        const float h = std::max(3.0f, em * 0.28f);
        const float y = start.y + (line_h - h) * 0.5f;
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(ImVec2(start.x, y), ImVec2(start.x + bar_w, y + h), ImGui::GetColorU32(kTrack),
                            h * 0.5f);
        const float f = std::clamp(percent / 100.0f, 0.0f, 1.0f);
        if (f > 0.0f) {
            draw->AddRectFilled(ImVec2(start.x, y), ImVec2(start.x + std::max(bar_w * f, h), y + h),
                                ImGui::GetColorU32(accent), h * 0.5f);
        }
    }
    ImGui::Dummy(ImVec2(1.0f, line_h));
    if (load[0]) {
        ImGui::SameLine(x + width - temp_col - gap - ImGui::CalcTextSize(load).x);
        ImGui::TextUnformatted(load);
    }
    if (temp[0]) {
        ImGui::SameLine(x + width - ImGui::CalcTextSize(temp).x);
        ImGui::TextColored(TierColor(Ps4PerfStats::TempTier(temp_c)), "%s", temp);
    }
}

void MemoryRow(const char* tag, double used, double total, float width) {
    if (used < 0.0) {
        return;
    }
    const float x = ImGui::GetCursorPosX();
    ImGui::TextColored(kMemAccent, "%s", tag);
    char value[48];
    if (total > 0.0) std::snprintf(value, sizeof(value), "%.1f / %.0f GB", used, total);
    else std::snprintf(value, sizeof(value), "%.1f GB", used);
    ImGui::SameLine(x + width - ImGui::CalcTextSize(value).x);
    ImGui::TextColored(kDim, "%s", value);
    if (total > 0.0) Meter(float(used / total), width, kMemAccent);
}

void Divider(float width) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float y = p.y + ImGui::GetFontSize() * 0.25f;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, y), ImVec2(p.x + width, y),
                                        ImGui::GetColorU32(ImVec4(1, 1, 1, 0.08f)), 1.0f);
    ImGui::Dummy(ImVec2(width, ImGui::GetFontSize() * 0.5f));
}

void FpsCounter() {
    namespace P = Ps4PerfStats;
    const auto& s = Ps4Settings::Get();
    const unsigned items = s.overlay_items;
    if (!items) {
        return;
    }
    // The sampler also feeds temperatures, so it runs whenever the card is shown.
    if (overlay_instance) {
        P::Start(*overlay_instance, items);
    }
    P::Sample sample = P::Latest();
    {
        std::scoped_lock lock{presentation_mutex};
        const auto timing = presentation_counter.Latest();
        sample.fps = timing.fps;
        sample.frame_ms = timing.interval_ms;
    }
    const float dt_ms = ImGui::GetIO().DeltaTime * 1000.0f;
    if (dt_ms > 0.0f && dt_ms < 1000.0f) frame_history.Push(dt_ms);

    // The rate the game aims for: its own frame interval (2 = 30 FPS, 1 = 60 FPS) caps it below
    // the presentation limit, so a 30 FPS session is not shown in red against a 60 FPS limit.
    float target_fps = s.fps_limit > 0 ? float(s.fps_limit.load()) : 60.0f;
    if (volatile uint32_t* interval = Ps4GuestImage::IntervalGlobal(); interval && *interval > 0) {
        target_fps = std::min(target_fps, 60.0f / float(*interval));
    }
    // The game's own frame rate (guest flips); host presents when the game has not flipped yet.
    const float fps = sample.game_fps >= 0.0f ? sample.game_fps : sample.fps;
    const float frame_ms = sample.game_frame_ms >= 0.0f ? sample.game_frame_ms : sample.frame_ms;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float pad = 12.0f * base_scale;
    const int corner = s.overlay_corner;
    const bool right = corner == 1 || corner == 3, bottom = corner >= 2;
    ImGui::SetNextWindowPos(ImVec2(right ? viewport->WorkPos.x + viewport->WorkSize.x - pad : viewport->WorkPos.x + pad,
                                   bottom ? viewport->WorkPos.y + viewport->WorkSize.y - pad : viewport->WorkPos.y + pad),
                            ImGuiCond_Always, ImVec2(right ? 1.0f : 0.0f, bottom ? 1.0f : 0.0f));
    ImGui::SetNextWindowBgAlpha(std::max(s.overlay_opacity / 100.0f, 0.25f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.045f, 0.05f, 0.065f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.09f));
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f * base_scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * base_scale, 9.0f * base_scale));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f * base_scale, 3.0f * base_scale));
    ImGui::Begin("##fps", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoFocusOnAppearing);
    const float scale = s.overlay_scale / 100.0f;
    ImGui::SetWindowFontScale(scale);
    const float em = ImGui::GetFontSize();
    const bool row = s.overlay_layout == 0;
    const ImVec4 fps_color = fps >= 0.0f ? TierColor(P::FpsTier(fps, target_fps)) : kDim;

    if (row) {
        // One compact line: 60 FPS 16.7 ms | GPU 45% 47°C | CPU 12% 45°C | VRAM 5.1 GB
        const auto sep = [&] {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1, 1, 1, 0.20f), "|");
            ImGui::SameLine();
        };
        if (items & P::Fps) {
            if (fps >= 0.0f) ImGui::TextColored(fps_color, "%.0f", fps);
            else ImGui::TextColored(kDim, "--");
            ImGui::SameLine();
            ImGui::TextColored(kDim, "FPS");
        }
        if ((items & P::FrameTime) && frame_ms >= 0.0f) {
            if (items & P::Fps) ImGui::SameLine();
            ImGui::TextColored(kDim, "%.1f ms", frame_ms);
        }
        const auto hw = [&](const char* tag, const ImVec4& accent, float pct, float temp) {
            if (pct < 0.0f && temp < 0.0f) return;
            sep();
            ImGui::TextColored(accent, "%s", tag);
            if (pct >= 0.0f) {
                ImGui::SameLine();
                ImGui::Text("%.0f%%", pct);
            }
            if (temp >= 0.0f) {
                ImGui::SameLine();
                ImGui::TextColored(TierColor(P::TempTier(temp)), "%.0f\xC2\xB0", temp);
            }
        };
        hw("GPU", kGpuAccent, sample.gpu_percent, sample.gpu_temp_c);
        hw("CPU", kCpuAccent, sample.system_cpu_percent, sample.cpu_temp_c);
        if ((items & P::Vram) && sample.vram_used_gb >= 0.0) {
            sep();
            ImGui::TextColored(kMemAccent, "VRAM");
            ImGui::SameLine();
            ImGui::Text("%.1f GB", sample.vram_used_gb);
        }
        if ((items & P::Ram) && sample.system_ram_used_gb >= 0.0) {
            sep();
            ImGui::TextColored(kMemAccent, "RAM");
            ImGui::SameLine();
            ImGui::Text("%.1f GB", sample.system_ram_used_gb);
        }
    } else {
        const float width = em * 15.0f;
        // Header: big frame rate, unit and frame time beside it.
        if (items & (P::Fps | P::FrameTime)) {
            const float x = ImGui::GetCursorPosX();
            if (items & P::Fps) {
                ImGui::SetWindowFontScale(scale * 2.1f);
                if (fps >= 0.0f) ImGui::TextColored(fps_color, "%.0f", fps);
                else ImGui::TextColored(kDim, "--");
                const float big_w = ImGui::GetItemRectSize().x;
                const float big_h = ImGui::GetItemRectSize().y;
                ImGui::SetWindowFontScale(scale);
                ImGui::SameLine(x + big_w + em * 0.35f);
                const float y = ImGui::GetCursorPosY();
                ImGui::SetCursorPosY(y + big_h - em * 1.25f);
                ImGui::TextColored(kDim, "FPS");
            }
            char info[64] = "";
            if ((items & P::FrameTime) && frame_ms >= 0.0f) {
                std::snprintf(info, sizeof(info), "%.1f ms", frame_ms);
            }
            if (info[0]) {
                ImGui::SameLine(x + width - ImGui::CalcTextSize(info).x);
                ImGui::TextColored(kDim, "%s", info);
            }
            if ((items & P::Fps) && sample.fps >= 0.0f && sample.game_fps >= 0.0f &&
                std::abs(sample.fps - sample.game_fps) > 1.5f) {
                // frame generation / presentation rate above the game's own
                ImGui::TextColored(kDim, "Presented %.0f FPS", sample.fps);
            }
            if (items & P::FrameTime) {
                FrameGraph(width, 1000.0f / target_fps);
            }
        }
        // GPU and CPU always appear with whatever this PC can report (load, temperature).
        const bool gpu_any = sample.gpu_temp_c >= 0.0f || sample.gpu_percent >= 0.0f;
        const bool cpu_any = sample.cpu_temp_c >= 0.0f || sample.system_cpu_percent >= 0.0f;
        if (gpu_any || cpu_any) {
            Divider(width);
            if (gpu_any) {
                HardwareRow("GPU", kGpuAccent, P::ShortGpuName(sample.gpu_name), sample.gpu_percent,
                            sample.gpu_temp_c, width);
            }
            if (cpu_any) {
                HardwareRow("CPU", kCpuAccent, sample.cpu_name, sample.system_cpu_percent,
                            sample.cpu_temp_c, width);
            }
        }
        const bool vram = (items & P::Vram) && sample.vram_used_gb >= 0.0;
        const bool ram = (items & P::Ram) && sample.system_ram_used_gb >= 0.0;
        if (vram || ram) {
            Divider(width);
            if (vram) MemoryRow("VRAM", sample.vram_used_gb, sample.vram_total_gb, width);
            if (ram) MemoryRow("RAM", sample.system_ram_used_gb, sample.ram_total_gb, width);
        }
        if (items & P::Upscaler) {
            const std::string upscaler = UpscalerLabel(s.upscaler);
            Divider(width);
            ImGui::TextColored(kDim, "%s", upscaler.empty() ? "Native" : upscaler.c_str());
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(3);
}

void BackgroundLoading() {
    const u32 done = background_done, total = std::max(background_total.load(), 1u);
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float pad = 12.0f * base_scale;
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + pad,
                                   viewport->WorkPos.y + viewport->WorkSize.y - pad),
                            ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.35f);
    ImGui::Begin("##background_loading", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::TextDisabled("Loading shader cache %u%%", u32(u64(done) * 100 / total));
    ImGui::End();
}

s64 NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

bool NoticeActive() {
    return notice_until.load(std::memory_order_relaxed) > NowMs();
}

void Notice() {
    std::string text;
    {
        std::scoped_lock lock{notice_mutex};
        text = notice_text;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float pad = 12.0f * base_scale;
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - pad,
                                   viewport->WorkPos.y + viewport->WorkSize.y - pad),
                            ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.6f);
    ImGui::Begin("##notice", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::TextUnformatted(text.c_str());
    ImGui::End();
}


// ---- In-game settings menu (F1) -------------------------------------------------------------
// Laid out like Longshot's (rows of label | value, a description column, key hints). v0.2.78.1
// visual language, "Victorian minimalism": flat charcoal, ivory text, antique brass for selection,
// focus and hierarchy only; thin dividers instead of cards; Cinzel for the title and headings.
// Every colour, size and corner the menu draws with is set here.
namespace Menu {

constexpr ImU32 Rgba(u32 rgb, float alpha = 1.0f) {
    return IM_COL32((rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff, int(alpha * 255.0f));
}
constexpr ImU32 Backdrop = IM_COL32(6, 6, 5, 175);
constexpr ImU32 BackdropLow = IM_COL32(0, 0, 0, 225);
constexpr ImU32 Panel = Rgba(0x10100f, 0.97f);      // primary background
constexpr ImU32 PanelTop = Rgba(0x151412, 0.98f);   // dialogs' title band
constexpr ImU32 Surface = Rgba(0x1c1b18);           // secondary surface (key caps, tracks)
constexpr ImU32 Surface2 = Rgba(0x171614);          // hovered row, empty picture
constexpr ImU32 SurfaceHi = Rgba(0x24221d);         // hovered control
constexpr ImU32 Line = Rgba(0x35312a);              // dividers
constexpr ImU32 LineStrong = Rgba(0x4a443a);
constexpr ImU32 Ink = Rgba(0xe5dfd3);               // primary text
constexpr ImU32 Muted = Rgba(0xa8a397);             // secondary text
constexpr ImU32 Dim = Rgba(0x7a766c);               // disabled, captions (still >= 4:1 on Panel)
constexpr ImU32 Accent = Rgba(0xa78b56);            // antique brass
constexpr ImU32 AccentSoft = Rgba(0xa78b56, 0.12f);
constexpr ImU32 AccentLine = Rgba(0xa78b56, 0.60f);
constexpr ImU32 AccentInk = Rgba(0x10100f);         // text on brass
constexpr ImU32 Focus = Rgba(0xd9c49a);             // pale gold: selected text
constexpr ImU32 RowFocus = Rgba(0x29241a);          // selected row
constexpr ImU32 Good = Rgba(0x9fb98e);
constexpr ImU32 GoodSoft = Rgba(0x9fb98e, 0.12f);
constexpr ImU32 Warn = Rgba(0xd2a463);
constexpr ImU32 WarnSoft = Rgba(0xd2a463, 0.12f);
constexpr ImU32 Bad = Rgba(0xcc8473);
constexpr ImU32 BadSoft = Rgba(0xcc8473, 0.12f);
constexpr float Corner = 2.0f; // every rectangle's rounding, times the UI scale

// Slider (NM-5A): a Choice over evenly spaced values that stops at its ends and shows a track
// the mouse can click or drag; arrows, D-pad and the value's edges step it like a Choice.
enum class Kind { Choice, Toggle, Slider };
struct Row {
    const char* section; // non-null: a heading drawn above this row
    const char* label;
    Kind kind;
    std::vector<std::string> values; // Toggle: {"Off", "On"}
    int current;
    bool available;
    const char* title;
    const char* body;
    std::string note;          // shown under the body with a gold bar (current effect)
    void (*apply)(int index);  // stores the new value
    int cheat = -1;            // Mods rows: index into Ps4Cheats::Table(), apply stays null
    const char* badge = nullptr;  // short chip after the label ("Active", "Restart", ...)
    int badge_tone = 0;           // 0 gold, 1 green, 2 amber, 3 red
    int preview = -1;             // WP-02C: framing preview picture to show (0 Original, 1 Vert+)
};

int focused = 0;
// 0: the game decides its own interval; otherwise the interval the menu set, plus one (the
// interval itself can be 0), kept every frame.
std::atomic<u32> chosen_interval{0};

const int OutputChoices[] = {Ps4Settings::OutputAutomatic, 0, 1, 2, 3};
// One frame-rate row. 30 and 60 are the engine's own intervals (2 and 1); every higher rate runs
// the engine uncapped (interval 0) and lets the presentation cap pace it, so no executable code
// is changed live. Unlocked removes the cap: V-Sync or the GPU sets the limit.
constexpr int Rates[] = {30, 60, 90, 120, 144, 165, 0};
constexpr int RateCount = int(sizeof(Rates) / sizeof(Rates[0]));

// The prologue lift cutscene breaks above 30 FPS (#38): the camera leaves the characters behind.
// While the runtime holds the native rate, the game's interval stays 2 and the presentation cap
// 30 (driver.cpp); fps_limit and chosen_interval keep the player's choice for afterwards.
std::mutex hold_mutex;
u32 held_restore_interval = 2; // the game's own interval when the hold began

void SetGameFrameRate(int index) {
    const int rate = Rates[index];
    const u32 interval = rate == 30 ? 2u : rate == 60 ? 1u : 0u;
    std::scoped_lock lock{hold_mutex};
    chosen_interval = interval + 1;
    Ps4Settings::Get().fps_limit = rate;
    Ps4Settings::Get().menu_frame_rate = rate; // kept for the next launch (runtime.ini)
    if (Ps4Settings::Get().native_rate_held.load()) {
        return; // applied when the hold ends
    }
    if (volatile uint32_t* global = Ps4GuestImage::IntervalGlobal()) {
        *global = interval;
    }
}

bool HoldNativeFrameRate(bool on) {
    volatile uint32_t* global = Ps4GuestImage::IntervalGlobal();
    if (!global) {
        return false;
    }
    auto& s = Ps4Settings::Get();
    std::scoped_lock lock{hold_mutex};
    if (on) {
        if (!s.native_rate_held.load()) {
            held_restore_interval = *global;
            s.native_rate_held = true;
        }
        *global = 2;
    } else if (s.native_rate_held.load()) {
        s.native_rate_held = false;
        const u32 chosen = chosen_interval.load();
        *global = chosen ? chosen - 1 : held_restore_interval;
    }
    return true;
}

// ---- Quality (shadows, textures, anisotropy, presets) ---------------------------------------
constexpr int QualityAnisotropies[] = {0, 1, 2, 4, 8, 16};
constexpr int QualityAnisotropyCount = int(sizeof(QualityAnisotropies) / sizeof(QualityAnisotropies[0]));

int RateIndex(int fps) {
    for (int i = 0; i < RateCount; ++i) {
        if (Rates[i] == fps) return i;
    }
    return 0;
}

// A single choice made by hand turns the preset into Custom.
void MarkCustom() {
    Ps4Settings::Get().quality_preset = Ps4Settings::QualityCustom;
}

void ApplyQualityPreset(int index) {
    auto& s = Ps4Settings::Get();
    s.quality_preset = index;
    Ps4Settings::QualityRecipe recipe{};
    if (!Ps4Settings::PresetRecipe(index, recipe)) {
        Ps4Settings::SaveQuality();
        return;
    }
    s.shadows = recipe.shadows;
    s.texture_quality = recipe.texture_quality;
    s.quality_anisotropy = recipe.anisotropy;
    s.quality_generation.fetch_add(1);
    if (Ps4GuestImage::IntervalGlobal()) {
        SetGameFrameRate(RateIndex(recipe.frame_rate));
    }
    Ps4Settings::SaveQuality();
    // The launcher prepares the game with these at the next Play (the render resolution is
    // part of the prepared image and cannot change while the game runs).
    const bool stored = Ps4Settings::StoreForNextLaunch(recipe.render_width, recipe.frame_rate,
                                                        recipe.anisotropy);
    std::string text = std::string(Ps4Settings::QualityPresetName(index)) +
                       " preset applied. Restart the game to apply all preset changes.";
    if (recipe.render_width > 0 && !stored) {
        text += " Set the render resolution to " + std::to_string(recipe.render_width) +
                " in the launcher.";
    }
    ShowNotice(text, 8000);
}

// Choosing a preset in the row opens a confirmation dialog (Apply / Cancel) instead of
// applying it at once; -1 while no dialog is open.
int pending_preset = -1;
int dialog_focus = 0; // 0 Apply, 1 Cancel

void OpenPresetDialog(int index) {
    if (index == Ps4Settings::QualityCustom) {
        ApplyQualityPreset(index); // Custom changes nothing: no dialog
        return;
    }
    pending_preset = index;
    dialog_focus = 0;
}

void ApplyShadows(int index) {
    Ps4Settings::Get().shadows = index == 1;
    MarkCustom();
    Ps4Settings::SaveQuality();
}

void ApplyTemporalAA(int index) {
    Ps4Settings::Get().temporal_aa = index == 1;
    MarkCustom();
    Ps4Settings::SaveQuality();
}

void ApplyQualityAnisotropy(int index) {
    auto& s = Ps4Settings::Get();
    s.quality_anisotropy = QualityAnisotropies[std::clamp(index, 0, QualityAnisotropyCount - 1)];
    s.quality_generation.fetch_add(1);
    MarkCustom();
    Ps4Settings::SaveQuality();
}

// ---- Render resolution, upscaling and sharpening (Screen) ---------------------------------
// The launcher prepares the game for the largest size it may need; up to that the render width,
// the provider (FSR 3.1, DLSS) and the super resolution mode change while the game runs
// (ps4_render_size.h). A larger width and FSR 4 wait for the next launch. The width is stored in
// the launcher's settings.json, the rest in runtime.ini, which the launcher imports.
bool LiveUpscaling() {
    return Ps4RenderSize::Current() > 0 && Ps4Settings::Get().sr_mode != Ps4Settings::SrUnmanaged;
}
bool LiveProvider(int upscaler) {
    return LiveUpscaling() && (upscaler == Ps4Settings::UpscalerOff ||
                               (Ps4Settings::Get().upscaler_live_mask.load() >> upscaler & 1u));
}

constexpr int RenderWidths[] = {1280, 1600, 1920, 2560, 3200, 3840};
std::vector<int> render_choices;

void ApplyRenderWidth(int index) {
    if (index < 0 || index >= int(render_choices.size())) return;
    const int width = render_choices[size_t(index)];
    if (!Ps4Settings::StoreForNextLaunch(width, 0, -1)) {
        ShowNotice("Could not save the render resolution: set it in the launcher.", 6000);
        return;
    }
    if (LiveUpscaling() && width <= Ps4RenderSize::Capacity()) {
        Ps4Settings::Get().sr_native_width = width;
        Ps4Settings::ChangeUpscaling();
        return;
    }
    ShowNotice("Render resolution " + std::to_string(width) +
                   " wide saved. Restart the game to render at the new size.",
               6000);
}

void ApplyFraming(int index) {
    // WP-02B: the framing choice is a launcher-settings request only; the prepared image bakes
    // it, so the notice states the restart, exactly like ApplyRenderWidth does for the width.
    if (index != 0 && index != 1) return;
    if (!Ps4Settings::StoreLauncherString("aspect_ratio", index == 1 ? "16:9" : "original")) {
        ShowNotice("Could not save the framing: set it in the launcher.", 6000);
        return;
    }
    Ps4Settings::Get().launcher_aspect = index;
    ShowNotice(std::string(index == 1 ? "16:9 Vert+ framing saved." : "Original cinematic framing saved.") +
                   " Restart the game to prepare the new framing.",
               6000);
}

void ApplySpeakers(int index) {
    // PROJECT AUDIO: the layout is the launcher's settings.json speaker_layout. The game's audio
    // port is opened once at boot with the speaker count it is told, so this records the request
    // for the next launch only: no restart and no live audio-device change.
    const int speakers = Ps4Settings::SpeakersFromChoice(index);
    if (!Ps4Settings::StoreLauncherString("speaker_layout", Ps4Settings::SpeakerLayoutKey(speakers))) {
        ShowNotice("Could not save the speaker layout: set it in the launcher (Game > Audio).", 6000);
        return;
    }
    auto& s = Ps4Settings::Get();
    s.launcher_speakers = speakers;
    ShowNotice(std::string(Ps4Settings::SpeakerLayoutLabel(speakers)) + " saved." +
                   (Ps4Settings::SpeakerRestartPending(speakers, s.startup_speakers)
                        ? " Quit and start the game again from the launcher to apply it."
                        : " This session already uses it."),
               6000);
}

struct UpscalingChoice {
    const char* label;
    int upscaler; ///< Ps4Settings::Upscaler; UpscalerOff for Linear and FSR 1
    bool fsr1;
};
std::vector<UpscalingChoice> upscaling_choices;

void ApplyUpscaling(int index) {
    if (index < 0 || index >= int(upscaling_choices.size())) return;
    auto& s = Ps4Settings::Get();
    const UpscalingChoice& choice = upscaling_choices[size_t(index)];
    s.fsr1 = choice.fsr1;                 // live: the presenter reads it every frame
    s.requested_upscaler = choice.upscaler; // runtime.ini upscaler= on close
    Ps4Settings::ChangeUpscaling();
}

void ApplySuperResolution(int index) { // 0 Off, then Ps4Settings::Preset
    Ps4Settings::Get().sr_mode = std::clamp(index, 0, int(Ps4Settings::PresetCount)) - 1;
    Ps4Settings::ChangeUpscaling();
}

constexpr int SharpenSteps = 5; // Off, 25, 50, 75, 100 %
void ApplySharpening(int index) {
    auto& s = Ps4Settings::Get();
    const int strength = std::clamp(index, 0, SharpenSteps - 1) * 25;
    s.rcas = strength > 0;
    if (strength > 0) s.rcas_strength = strength;
    Ps4Settings::StoreLauncherNumber("sharpness", strength); // the launcher owns this setting
}

// ---- HDR (#66) --------------------------------------------------------------------------------
// HDR10 output is decided when the swapchain is created, so the switch applies at the next launch;
// paper white, peak and highlight start are read every frame (vk_order_hdr.cpp). All of them are
// saved to runtime.ini when the menu closes and the launcher imports them (MENU_SETTING_MAP).
constexpr int HdrPaperWhites[] = {80, 100, 150, 200, 250, 300, 400, 500};
constexpr int HdrPeaks[] = {400, 600, 800, 1000, 1500, 2000, 3000, 4000};
constexpr int HdrKnees[] = {50, 60, 70, 75, 80, 85, 90, 95};
std::vector<int> hdr_paper_choices, hdr_peak_choices, hdr_knee_choices;

/// The fixed steps plus the current value when it is not one of them (a value typed in the
/// launcher), sorted; `current` gets the index of the current value.
template <size_t N>
std::vector<int> HdrChoices(const int (&steps)[N], int value, int& current) {
    std::vector<int> choices(std::begin(steps), std::end(steps));
    if (std::find(choices.begin(), choices.end(), value) == choices.end()) {
        choices.push_back(value);
        std::sort(choices.begin(), choices.end());
    }
    current = int(std::find(choices.begin(), choices.end(), value) - choices.begin());
    return choices;
}

void ApplyHdr(int index) {
    Ps4Settings::Get().hdr = index == 1;
}
void ApplyHdrPaperWhite(int index) {
    if (index >= 0 && index < int(hdr_paper_choices.size())) {
        Ps4Settings::Get().hdr_paper_white = hdr_paper_choices[size_t(index)];
    }
}
void ApplyHdrPeak(int index) {
    if (index >= 0 && index < int(hdr_peak_choices.size())) {
        Ps4Settings::Get().hdr_peak = hdr_peak_choices[size_t(index)];
    }
}
void ApplyHdrKnee(int index) {
    if (index >= 0 && index < int(hdr_knee_choices.size())) {
        Ps4Settings::Get().hdr_knee = hdr_knee_choices[size_t(index)];
    }
}

void AddHdrRows(std::vector<Row>& rows) {
    auto& s = Ps4Settings::Get();
    const bool on = s.hdr.load();
    const bool pending = on != s.startup_hdr;
    const int state = s.hdr_state.load();
    std::string note;
    if (state == 1) {
        note = "Running now: HDR10 output.";
    } else if (state == 2) {
        note = "HDR is on, but this display does not offer HDR10 now: turn on \"Use HDR\" in the "
               "Windows display settings, then restart the game.";
    }
    if (pending) {
        note += std::string(note.empty() ? "" : " ") +
                (on ? "Restart the game to start HDR10 output." : "Restart the game to go back to SDR.");
    }
    rows.push_back({"HDR", "HDR10 output", Kind::Toggle, {"Off", "On"}, on ? 1 : 0, true, "HDR10 output",
                    "Shows the highlights the game squeezes into SDR white - the sun, bright sky, lamps "
                    "and metal glints - brighter on an HDR display. Everything else, the HUD and "
                    "subtitles included, keeps its normal brightness. Needs an HDR display with "
                    "\"Use HDR\" turned on in the Windows display settings. Applies at the next launch.",
                    note, ApplyHdr});
    if (pending) {
        rows.back().badge = "Restart";
    }

    const bool running = state == 1;
    const std::string live = running ? "Changes right away." : "Takes effect while HDR10 output is running.";
    int current = 0;
    hdr_paper_choices = HdrChoices(HdrPaperWhites, s.hdr_paper_white.load(), current);
    std::vector<std::string> labels;
    for (const int nits : hdr_paper_choices) {
        labels.push_back(std::to_string(nits) + " nits" + (nits == 200 ? " (default)" : ""));
    }
    rows.push_back({nullptr, "Paper white", Kind::Choice, labels, current, true, "Paper white",
                    "How bright normal white is: the HUD, menus, subtitles and the scene below the "
                    "highlights. Raise it in a bright room, lower it in a dark one. 200 nits suits most "
                    "TVs and monitors.",
                    live, ApplyHdrPaperWhite});

    hdr_peak_choices = HdrChoices(HdrPeaks, s.hdr_peak.load(), current);
    labels.clear();
    for (const int nits : hdr_peak_choices) {
        labels.push_back(std::to_string(nits) + " nits" + (nits == 1000 ? " (default)" : ""));
    }
    rows.push_back({nullptr, "Peak brightness", Kind::Choice, labels, current, true, "Peak brightness",
                    "How bright the brightest highlights may get. Set it to your display's peak "
                    "brightness (its HDR specification, or the Windows HDR Calibration result): higher "
                    "than the display can show clips the brightest detail, lower wastes its range.",
                    live, ApplyHdrPeak});

    hdr_knee_choices = HdrChoices(HdrKnees, s.hdr_knee.load(), current);
    labels.clear();
    for (const int percent : hdr_knee_choices) {
        labels.push_back(std::to_string(percent) + "%" + (percent == 80 ? " (default)" : ""));
    }
    rows.push_back({nullptr, "Highlight start", Kind::Choice, labels, current, true, "Highlight start",
                    "Where in the SDR range highlights start to get brighter than in SDR. Lower "
                    "brightens more of the picture (bright skin and walls too); higher keeps it to the "
                    "sun, lamps and glints. 80% keeps faces exactly as in SDR.",
                    live, ApplyHdrKnee});
}

// ---- Mods (cheats; issue #24) ---------------------------------------------------------------
// Toggling a cheat patches the loaded image right away: every site's expected bytes are
// checked first (Ps4Cheats), so a build that differs from the verified one is refused and
// the row says why. The selection is kept in graphics.ini and reapplied at the next start.
void ApplyCheatToggle(int cheat, int index) {
    const Ps4Cheats::Cheat& entry = Ps4Cheats::Table()[cheat];
    std::string problem;
    if (!Ps4Cheats::SetEnabled(entry, index == 1, problem)) {
        std::printf("Cheats: %s: %s\n", entry.id, problem.c_str());
        std::fflush(stdout);
        return;  // the image was not touched; the row re-reads its own state next draw
    }
    // One line per successful switch, so a session log shows when a cheat changed during play
    // (failures already say why above). Bounded by the number of menu presses.
    std::printf("Cheats: %s switched %s during play.\n", entry.id, index == 1 ? "on" : "off");
    std::fflush(stdout);
    unsigned mask = Ps4Settings::Get().cheat_mask.load(std::memory_order_relaxed);
    if (index == 1) {
        mask |= 1u << cheat;
    } else {
        mask &= ~(1u << cheat);
    }
    Ps4Settings::Get().cheat_mask = mask;
    Ps4Settings::SaveQuality();
}

std::vector<Row> BuildModsRows() {
    std::vector<Row> rows;
    for (size_t i = 0; i < Ps4Cheats::Count(); ++i) {
        const Ps4Cheats::Cheat& entry = Ps4Cheats::Table()[i];
        const Ps4Cheats::State state = Ps4Cheats::Of(entry);
        const bool known = state != Ps4Cheats::State::Unknown;
        const bool on = state == Ps4Cheats::State::On;
        rows.push_back({i == 0 ? "Cheats" : nullptr, entry.title, Kind::Toggle, {"Off", "On"}, on ? 1 : 0,
                        known, entry.title, entry.body,
                        known ? (on ? "Active now. It is applied automatically every time the game starts, "
                                      "until you switch it off here."
                                    : "Switch it on and it takes effect immediately: no restart and no "
                                      "Apply button. It then stays on for every future start.")
                              : "Not available: the instruction bytes at these sites are not the "
                                "ones verified for this cheat, so this build is refused.",
                        nullptr, static_cast<int>(i)});
        if (!known) {
            rows.back().badge = "Unavailable";
            rows.back().badge_tone = 3;
        } else if (on) {
            rows.back().badge = "Active";
            rows.back().badge_tone = 1;
        }
    }
    return rows;
}

// Debugging tab (v0.2.73, Issue #27): player-facing diagnostic capture marks. Each row is an
// action toggle: flipping it fires the same request as the keyboard shortcut of the same name,
// and the switch snaps back to Off on the next frame - nothing here is stored or persisted.
// Captures are written locally under the game-data captures directory and never uploaded.
// Storage is bounded per session (kDebugCaptureCap completed packages); a repeat press while a
// burst is still saving re-arms it, so accidental double presses cannot queue unbounded
// captures.
constexpr int kDebugCaptureCap = 24;

void DebugCaptureRequest(Vulkan::ArtifactCapture::Mark mark, const char* ok_message) {
    if (Vulkan::ArtifactCapture::CompletedPackages() >= kDebugCaptureCap) {
        ShowNotice("Capture storage limit reached for this session. Ask a developer, or free "
                   "space in the captures folder, then try again.", 4000);
        return;
    }
    Vulkan::ArtifactCapture::Request(mark);
    ShowNotice(ok_message, 2500);
}

void MarkArtifactAction(int index) {
    if (index == 1) {
        DebugCaptureRequest(Vulkan::ArtifactCapture::Mark::Artifact,
                            "Visual issue marked. Diagnostic capture requested.");
    }
}
void MarkCleanAction(int index) {
    if (index == 1) {
        DebugCaptureRequest(Vulkan::ArtifactCapture::Mark::Clean,
                            "Clean reference marked. Diagnostic capture requested.");
    }
}
void MarkNowAction(int index) {
    if (index == 1) {
        DebugCaptureRequest(Vulkan::ArtifactCapture::Mark::Now,
                           "Diagnostic capture requested.");
    }
}

std::vector<Row> BuildDebuggingRows() {
    const bool available = Vulkan::ArtifactCapture::Enabled();
    std::string status;
    if (Vulkan::ArtifactCapture::WantDump()) {
        status = "Status: saving...";
    } else if (const int done = Vulkan::ArtifactCapture::CompletedPackages(); done > 0) {
        status = "Status: " + std::to_string(done) + " capture(s) completed. Saved locally in: " +
                 Vulkan::ArtifactCapture::DumpDir() + " (not uploaded)";
    } else {
        status = "Captures are saved locally and are not automatically uploaded. Folder: " +
                 Vulkan::ArtifactCapture::DumpDir();
    }
    return {
        {"Debugging", "Mark Visual Issue (F7)", Kind::Toggle, {"Off", "Mark"}, 0, available,
         "Mark Visual Issue",
         "Use this when you notice a graphical problem, such as black spots on characters' "
         "faces, flickering textures, incorrect shadows, broken lighting or visual corruption. "
         "This records diagnostic information around the affected moment. These tools do not "
         "fix problems - they give developers evidence to find the cause.",
         status, MarkArtifactAction},
        {nullptr, "Mark Clean Reference (F8)", Kind::Toggle, {"Off", "Mark"}, 0, available,
         "Mark Clean Reference",
         "Use this when the scene looks correct. A clean reference helps developers compare "
         "normal rendering against a graphical problem. It is useful even when nothing looks "
         "wrong right now.",
         "", MarkCleanAction},
        {nullptr, "Capture Diagnostics (F10)", Kind::Toggle, {"Off", "Mark"}, 0, available,
         "Capture Diagnostics",
         "Immediately request a diagnostic capture of the current scene. Use this when "
         "developers ask for additional information or when investigating a graphical problem.",
         "", MarkNowAction},
    };
}

// ---- Controls (NM-5A/5B, Issue #109) ----------------------------------------------------------
// Mouse sensitivity, ADS multiplier and vertical inversion change the live values the mouse
// paths read on every update (window thread for legacy, guest camera thread for native), so they
// apply at once and are saved with the rest of runtime.ini when the menu closes. The mouse mode
// switches live only between the two consumers of an adapter installed at startup; the camera
// hooks are never added to or removed from a running game, so choosing native in a launch that
// started legacy is saved and takes effect at the next start.
namespace Controls {
using namespace Ps4MouseSettings;
// A slider drag changes the value on every step; its log line waits for the release.
bool dragging = false;
std::string drag_log;

void Log(const std::string& line) {
    if (dragging) {
        drag_log = line;
        return;
    }
    std::printf("Controls: %s\n", line.c_str());
    std::fflush(stdout);
}
void EndDrag() {
    dragging = false;
    if (!drag_log.empty()) {
        Log(drag_log);
        drag_log.clear();
    }
}

bool Installed() { return Ps4NativeMouse::adapter_installed.load(std::memory_order_acquire); }
bool Running() { return Ps4NativeMouse::adapter_live.load(std::memory_order_acquire); }
bool Measuring() { return Ps4NativeMouse::observe.load(std::memory_order_acquire); }
const char* RunningName() { return Running() ? "native camera" : "legacy stick emulation"; }

void ApplyMode(int index) {
    auto& s = Ps4Settings::Get();
    const bool native = index == 1;
    s.native_mouse = native;
    s.native_mouse_saved = native;
    s.native_mouse_forced = false;
    if (Installed()) {
        Ps4NativeMouse::adapter_live.store(native, std::memory_order_release);
    }
    Log(std::string("mouse mode ") + (native ? "native" : "legacy") + " chosen; running " + RunningName() +
        (native && !Installed() ? " until the next start" : "") + ".");
}
void ApplySensitivity(int index) {
    const int value = FromIndex(index, kSensitivityMin, kSensitivityMax, kSensitivityStep);
    Ps4Settings::Get().mouse_sensitivity = value;
    Log("mouse sensitivity " + std::to_string(value) + "%.");
}
void SetAds(int percent) {
    auto& s = Ps4Settings::Get();
    s.mouse_ads_saved = percent;
    s.mouse_ads_scale = float(percent) / 100.0f;
    s.mouse_ads_forced = false;
}
std::string AdsText(double scale) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.2fx", scale);
    return text;
}
void ApplyAds(int index) {
    const int percent = FromIndex(index, kAdsMin, kAdsMax, kAdsStep);
    SetAds(percent);
    Log("ADS sensitivity " + AdsText(percent / 100.0) + ".");
}
void ApplyInvert(int index) {
    Ps4Settings::Get().mouse_invert_y = index == 1;
    Log(std::string("invert vertical axis ") + (index == 1 ? "on." : "off."));
}

// NM-5AB-R4A: the requested mode and what the game's assistance does now. The runtime's hook reads
// the mode on every player-input update and reports the game's own setting and the input owner.
struct AimAssistView {
    const char* badge;
    int tone;
    std::string note;
};
AimAssistView AimAssistNow(int mode) {
    const auto& s = Ps4Settings::Get();
    const int install = s.aim_assist_install.load(std::memory_order_acquire);
    if (install == 2) {
        const char* problem = s.aim_assist_problem.load(std::memory_order_acquire);
        return {"Unavailable", 3,
                std::string("Unavailable: ") + (problem ? problem : "not installed") +
                    ". The executable check refused it, so the game's own Aim Assist setting stays in "
                    "charge. Your choice is kept."};
    }
    if (install != 1) {
        return {"Unavailable", 3, "Not active in this launch: the game's own Aim Assist setting stays in charge."};
    }
    const unsigned status = s.aim_assist_status.load(std::memory_order_relaxed);
    if (!(status & PS4GPU_AIM_SEEN)) {
        return {"Waiting", 2, "Applies as soon as gameplay starts."};
    }
    // The last device that claimed, not whether the mouse is captured this instant: F1 itself
    // releases the mouse, and the camera takes it back when the menu closes.
    const bool stock = status & PS4GPU_AIM_STOCK_ON, mouse = status & PS4GPU_AIM_NATIVE_OWNS;
    const bool native = mouse && Running();
    const bool on = AimAssistWhileAiming(mode, stock, native);
    const char* input = native ? "native mouse"
                        : status & PS4GPU_AIM_CONTROLLER_OWNS ? "controller"
                        : mouse ? "mouse in legacy stick emulation"
                                : "legacy mouse or keyboard (no controller or native mouse detected yet)";
    return {on ? "On" : "Off", 1,
            std::string("While aiming now: ") + (on ? "on" : "off") + ". Game setting: " + (stock ? "On" : "Off") +
                ". Input in control: " + input + "."};
}
void ApplyAimAssist(int index) {
    const int mode = std::clamp(index, kAimAssistOff, kAimAssistOn);
    Ps4Settings::Get().aim_assist = mode;
    Log(std::string("aim assist ") + AimAssistName(mode) + " chosen; " + AimAssistNow(mode).note);
}
void ApplyDefaults(int index) {
    if (index != 1) {
        return;
    }
    auto& s = Ps4Settings::Get();
    s.mouse_sensitivity = kSensitivityDefault;
    SetAds(kAdsDefault);
    s.mouse_invert_y = kInvertDefault;
    s.aim_assist = kAimAssistDefault;
    Log(std::string("defaults restored: sensitivity 100%, ADS 0.60x, invert vertical axis off, aim assist Auto; "
                    "mouse mode unchanged (running ") + RunningName() + ").");
    ShowNotice("Control defaults restored.", 2500);
}

std::vector<Row> Rows() {
    auto& s = Ps4Settings::Get();
    std::vector<Row> rows;

    // Mouse mode: requested (this session's choice) and running (what turns the camera) apart.
    const bool requested = s.native_mouse.load();
    const char* problem = Ps4NativeMouse::unavailable.load(std::memory_order_acquire);
    std::string note = std::string("Running now: ") +
                       (Running() ? "native camera adapter (verified executable, installed at start)."
                                  : "legacy: the mouse drives the right stick, as in the original game.");
    const char* badge = "Active";
    int tone = 1;
    if (Measuring()) {
        note = "Measurement mode (developer launch): the adapter only records; the legacy path moves the camera.";
        badge = "Measurement";
        tone = 2;
    } else if (requested && !Installed()) {
        if (problem) {
            note += std::string(" Native unavailable: ") + problem +
                    ". The executable check refused it, so the legacy mouse stays in use.";
            badge = "Unavailable";
            tone = 3;
        } else {
            note += " Native takes effect at the next start: the camera adapter is only installed "
                    "while the game starts, never into a running game.";
            badge = "Restart";
            tone = 2;
        }
    }
    if (s.native_mouse_forced) {
        note += " This launch's mode was set by the launcher; it overrides the saved choice for this "
                "launch only. Choosing here saves your choice.";
    }
    rows.push_back({"Mouse", "Mouse input mode", Kind::Choice,
                    {"Legacy \xe2\x80\x94 stick emulation", "Native camera"}, requested ? 1 : 0, !Measuring(),
                    "Mouse input mode",
                    "Native camera turns the view directly by the mouse's movement, like a PC shooter, "
                    "with its own sensitivity while aiming. Legacy is the original behaviour: the mouse "
                    "is turned into right-stick input, with the stick's dead zone and acceleration. "
                    "Switching between the two applies at once when this launch started with the "
                    "native adapter installed; otherwise native waits for the next start.",
                    note, ApplyMode});
    rows.back().badge = badge;
    rows.back().badge_tone = tone;

    const int sensitivity = s.mouse_sensitivity.load();
    std::vector<std::string> labels;
    for (int i = 0; i < Steps(kSensitivityMin, kSensitivityMax, kSensitivityStep); ++i) {
        labels.push_back(std::to_string(FromIndex(i, kSensitivityMin, kSensitivityMax, kSensitivityStep)) + "%");
    }
    rows.push_back({nullptr, "Mouse sensitivity", Kind::Slider, labels,
                    ToIndex(sensitivity, kSensitivityMin, kSensitivityMax, kSensitivityStep), true,
                    "Mouse sensitivity",
                    "How far the view turns for the same mouse movement. 100% is the default; it "
                    "doubles at 200%. No acceleration or smoothing is added: the turn follows the hand "
                    "exactly. Applies right away, in native and legacy modes.",
                    "Now " + std::to_string(sensitivity) + "% of the default turn speed.", ApplySensitivity});

    const double ads = s.mouse_ads_scale.load();
    labels.clear();
    for (int i = 0; i < Steps(kAdsMin, kAdsMax, kAdsStep); ++i) {
        labels.push_back(AdsText(FromIndex(i, kAdsMin, kAdsMax, kAdsStep) / 100.0));
    }
    std::string ads_note = "While aiming the view turns at " + AdsText(ads) + " of your mouse sensitivity: " +
                           std::to_string(EffectiveAdsPercent(sensitivity, ads)) + "% of the default.";
    if (!Running()) {
        ads_note += " Used by the native camera; in legacy mode the game's own aim slowdown applies.";
    }
    if (s.mouse_ads_forced) {
        ads_note += " This launch's value came from the launcher; choosing one here replaces and saves it.";
    }
    rows.push_back({nullptr, "ADS sensitivity", Kind::Slider, labels,
                    ToIndex(int(std::lround(ads * 100.0)), kAdsMin, kAdsMax, kAdsStep), true,
                    "ADS sensitivity",
                    "A multiplier on your mouse sensitivity while aiming down the sights, set apart "
                    "from normal sensitivity. 0.60x is the default. Moving into and out of aim blends "
                    "smoothly between the two. Applies right away.",
                    ads_note, ApplyAds});

    rows.push_back({nullptr, "Invert vertical axis", Kind::Toggle, {"Off", "On"}, s.mouse_invert_y ? 1 : 0, true,
                    "Invert vertical axis",
                    "Moving the mouse forward looks down instead of up. Applies to normal look and "
                    "aiming, in native and legacy modes. A controller keeps its own setting in the "
                    "game's options.",
                    "", ApplyInvert});

    const int aim = s.aim_assist.load();
    const AimAssistView view = AimAssistNow(aim);
    rows.push_back({nullptr, "Aim Assist", Kind::Choice, {"Off", "Auto", "On"},
                    std::clamp(aim, kAimAssistOff, kAimAssistOn), true, "Aim Assist",
                    "The game's own aim slowdown near enemies while you aim a weapon. Auto turns it off "
                    "while the native mouse is turning the camera and keeps the game's own Aim Assist "
                    "setting for a controller or the legacy mouse. Off and On override the game's setting "
                    "without changing it. Applies right away. Blacksight, grenade throws and scripted or "
                    "restricted cameras always keep the game's own behaviour.",
                    view.note, ApplyAimAssist});
    rows.back().badge = view.badge;
    rows.back().badge_tone = view.tone;

    rows.push_back({"Defaults", "Restore control defaults", Kind::Toggle, {"", "Restore"}, 0, true,
                    "Restore control defaults",
                    "Puts mouse sensitivity back to 100%, ADS sensitivity to 0.60x, vertical inversion "
                    "off and Aim Assist to Auto. The mouse mode, graphics, display, cheats, mods and "
                    "controller settings are not touched.",
                    "", ApplyDefaults});
    return rows;
}
} // namespace Controls

// PROJECT AUDIO: the Audio tab (4).
std::vector<Row> BuildAudioRows() {
    auto& s = Ps4Settings::Get();
    std::vector<Row> rows;
    // PROJECT AUDIO: speakers. Requested (the launcher's settings.json, shared with the launcher's
    // Game > Audio setting) and effective (this session's layout and what the game was told) are
    // shown apart; a different request is restart-required, never applied live.
    {
        const int requested = s.launcher_speakers.load();
        const int startup = s.startup_speakers;
        std::vector<std::string> labels;
        for (int i = 0; i < Ps4Settings::SpeakerChoiceCount; ++i) {
            labels.push_back(Ps4Settings::SpeakerLayoutLabel(Ps4Settings::SpeakersFromChoice(i)));
        }
        // The runtime stores channels before speakers (release), so read speakers first.
        const int told = s.audio_game_speakers.load(std::memory_order_acquire);
        const int channels = s.audio_device_channels.load(std::memory_order_relaxed);
        std::string note = Ps4Settings::SpeakerStatusNote(requested, startup, told, channels);
        if (requested < 0) {
            note += " Not available here: the launcher's settings file has no speaker setting yet. "
                    "Set it in the launcher (Game > Audio).";
        }
        rows.push_back({"Output", "Speakers", Kind::Choice, labels,
                        Ps4Settings::SpeakerChoiceIndex(requested >= 0 ? requested : startup), requested >= 0,
                        "Speakers",
                        "If dialogue sounds distant or echoey, select Stereo. Exit the game and launch it "
                        "again to apply changes. Auto mixes for the speaker "
                        "layout your output device reports; Stereo, 5.1 and 7.1 tell the game that "
                        "layout whatever the device reports. The launcher's Game page carries the same "
                        "setting.",
                        note, ApplySpeakers});
        if (Ps4Settings::SpeakerRestartPending(requested, startup)) {
            rows.back().badge = "Restart";
        }
    }
    return rows;
}

std::vector<Row> BuildRows(int tab) {
    if (tab == 1) {
        return BuildModsRows();
    }
    if (tab == 2) {
        return BuildDebuggingRows();
    }
    if (tab == 3) {
        return Controls::Rows();
    }
    if (tab == 4) {
        return BuildAudioRows();
    }
    auto& s = Ps4Settings::Get();
    std::vector<Row> rows;
    volatile uint32_t* global = Ps4GuestImage::IntervalGlobal();
    const u32 interval = global ? *global : 2u;
    const int limit = s.fps_limit.load();
    int rate = interval >= 2 ? 0 : interval == 1 ? 1 : RateCount - 1;
    if (interval == 0) {
        for (int i = 2; i < RateCount - 1; ++i) {
            if (Rates[i] == limit) {
                rate = i;
            }
        }
    }
    std::vector<std::string> labels;
    for (int i = 0; i < RateCount; ++i) {
        labels.push_back(Rates[i] == 0    ? "Unlocked \xe2\x80\x94 experimental"
                         : Rates[i] == 30 ? "30 FPS \xe2\x80\x94 native"
                                          : std::to_string(Rates[i]) + " FPS \xe2\x80\x94 experimental");
    }
    std::string note = "Not available: this executable is not the verified 01.02 build.";
    if (global) {
        note = rate == 0 ? "Running at 30 FPS, as on the console."
               : rate == RateCount - 1
                   ? "Running uncapped: V-Sync or the GPU sets the limit."
                   : "Running at " + std::to_string(Rates[rate]) + " FPS.";
        if (s.native_rate_held.load()) {
            note = "Held at 30 FPS during the prologue's lift cutscene, which breaks above 30. "
                   "Your frame rate comes back when the scene ends.";
        }
    }
    rows.push_back({"Frame rate", "Game frame rate", Kind::Choice, labels, rate, global != nullptr,
                    "Game frame rate",
                    "How many frames the game runs per second. Changes right away. 30 FPS is native; "
                    "the rest are experimental: the game clock follows measured time, but some "
                    "quick-time events in Chapters 6 and 9 can get stuck, so go back to 30 there if one "
                    "does. With V-Sync on, the display's refresh rate is the most you will see.",
                    note, SetGameFrameRate});
    if (global && rate != 0) {
        rows.back().badge = "Experimental";
        rows.back().badge_tone = 2;
    }
    const int mode = std::clamp(s.display_mode.load(), 0, int(Ps4Graphics::DisplayModeCount) - 1);
    rows.push_back({"Screen", "Window mode", Kind::Choice, {"Window", "Borderless", "Fullscreen"}, mode,
                    true, "Window mode",
                    "Window keeps the desktop around the game. Borderless fills the screen without a "
                    "border and switches instantly. Fullscreen takes the display for itself.",
                    "", [](int index) { Ps4Settings::Get().display_mode = index; }});
    rows.push_back({nullptr, "V-Sync", Kind::Toggle, {"Off", "On"}, s.vsync ? 1 : 0, true, "V-Sync",
                    "Waits for the monitor before showing each frame: no tearing, a little more "
                    "input delay. Off shows frames as soon as they are ready.",
                    "", [](int index) { Ps4Settings::Get().vsync = index == 1; }});
    int output = 0;
    for (int i = 0; i < 5; ++i) {
        if (OutputChoices[i] == s.output_res) {
            output = i;
        }
    }
    std::string size_note;
    if (const int w = s.image_width, h = s.image_height; w > 0 && h > 0) {
        size_note = "The game's picture is " + std::to_string(w) + "x" + std::to_string(h) + ".";
    }
    rows.push_back({nullptr, "Output resolution", Kind::Choice,
                    {"Automatic (window)", "1280x720", "1920x1080", "2560x1440", "3840x2160"}, output, true,
                    "Output resolution",
                    "The size the finished picture is scaled to before it is fitted to the window. "
                    "Automatic follows the window. The game still renders its scene at its own size.",
                    size_note, [](int index) {
                        Ps4Settings::Get().output_res = OutputChoices[index];
                        Ps4Settings::ChangeUpscaling();
                    }});

    // Render resolution: what the game itself renders at (next launch).
    {
        render_choices.assign(std::begin(RenderWidths), std::end(RenderWidths));
        const int reconstructed = s.tsr_render_width.load();
        const int now = reconstructed > 0 ? reconstructed : s.image_width.load();
        // The super resolution mode chooses the render width itself.
        const auto wanted = Ps4Settings::WantedUpscaling();
        const bool chosen = wanted.output_width > 0 && s.sr_mode != Ps4Settings::NativeAA;
        const bool live = LiveUpscaling();
        const int next = chosen ? now : s.launcher_render_width.load();
        if (next > 0 && std::find(render_choices.begin(), render_choices.end(), next) == render_choices.end()) {
            render_choices.push_back(next);
            std::sort(render_choices.begin(), render_choices.end());
        }
        std::vector<std::string> labels;
        int current = int(std::find(render_choices.begin(), render_choices.end(), 1920) - render_choices.begin());
        for (size_t i = 0; i < render_choices.size(); ++i) {
            const int w = render_choices[i];
            labels.push_back(std::to_string(w) + " wide" + (w == 1920 ? " (Original)" : w == 3840 ? " (native 4K)" : w == 1280 ? " (Steam Deck)" : ""));
            if (w == (next > 0 ? next : now)) current = int(i);
        }
        std::string note;
        if (now > 0) {
            note = "The game renders " + std::to_string(now) + " wide now.";
        }
        const bool pending = !chosen && next > 0 && now > 0 &&
                             (live ? next > Ps4RenderSize::Capacity() : next != now);
        if (chosen) {
            note += " Super resolution picks this size and rebuilds the picture at " +
                    std::to_string(wanted.output_width) + " wide.";
        } else if (live) {
            note += " Sizes up to " + std::to_string(Ps4RenderSize::Capacity()) + " wide change right away.";
        }
        if (pending) {
            note += " Restart the game to render at " + std::to_string(next) + " wide (the launcher prepares the game again once).";
        }
        rows.push_back({nullptr, "Render resolution", Kind::Choice, labels, current, next > 0 && !chosen,
                        "Render resolution",
                        "The size the game itself renders at: every pass, from the scene to the final "
                        "image, runs at this width, and the height follows the framing. Higher is "
                        "sharper and costs GPU time and memory; Output resolution only scales the "
                        "finished picture. A size above the one the launcher prepared the game for "
                        "applies at the next launch. Sizes other than 1920 are experimental.",
                        next > 0 ? note : std::string("Not available: the launcher's settings file was not found. Set it in the launcher."),
                        ApplyRenderWidth});
        if (pending) {
            rows.back().badge = "Restart";
        }
    }

    // Upscaling: Linear / FSR 1 (live) and the temporal providers (next launch).
    {
        upscaling_choices.clear();
        upscaling_choices.push_back({"Linear", Ps4Settings::UpscalerOff, false});
        upscaling_choices.push_back({"FSR 1", Ps4Settings::UpscalerOff, true});
        const unsigned mask = s.upscaler_available_mask.load();
        const int requested = s.requested_upscaler.load();
        const auto offer = [&](int upscaler, const char* label) {
            if ((mask >> upscaler & 1u) || requested == upscaler) upscaling_choices.push_back({label, upscaler, true});
        };
        offer(Ps4Settings::UpscalerFsr3, "FSR 3.1 AA + FSR 1");
        offer(Ps4Settings::UpscalerFsr4, "FSR 4 + FSR 1");
        offer(Ps4Settings::UpscalerDlss, "DLSS + FSR 1");
        std::vector<std::string> labels;
        int current = s.fsr1 ? 1 : 0;
        for (size_t i = 0; i < upscaling_choices.size(); ++i) {
            labels.push_back(upscaling_choices[i].label);
            if (requested != Ps4Settings::UpscalerOff && upscaling_choices[i].upscaler == requested) current = int(i);
        }
        const int running = s.running_upscaler;
        const bool pending = requested != running && !LiveProvider(requested);
        std::string note;
        if (running != Ps4Settings::UpscalerOff) {
            note = std::string("Running now: ") + (running == Ps4Settings::UpscalerFsr3 ? "FSR 3.1" : running == Ps4Settings::UpscalerDlss ? "DLSS" : "FSR 4") +
                   " replaces the game's temporal anti-aliasing.";
        }
        if (s.upscaler_failed) {
            note = "The selected upscaler could not run: the game's own anti-aliasing is used.";
        }
        if (pending) {
            note += std::string(note.empty() ? "" : " ") + "Restart the game to " +
                    (requested == Ps4Settings::UpscalerOff ? "go back to the game's own anti-aliasing." : "start the selected temporal upscaler.");
        }
        rows.push_back({nullptr, "Upscaling", Kind::Choice, labels, current, true, "Upscaling",
                        "How the game's picture reaches the output size. Linear stretches it; FSR 1 "
                        "scales it with edge-aware upsampling. FSR 3.1, "
                        "FSR 4 and DLSS also replace the game's temporal anti-aliasing, then FSR 1 scales "
                        "what is left. Changes apply after a short pause; FSR 4 needs a restart. When the "
                        "output matches the render size, FSR 1 has nothing to scale and does not run. "
                        "Only the ones this GPU supports are listed (DLSS: Windows with an RTX GPU).",
                        note, ApplyUpscaling});
        if (pending) {
            rows.back().badge = "Restart";
        }
    }

    // Temporal super resolution (vk_order_tsr.h): the scene renders smaller, the provider rebuilds it.
    if (LiveUpscaling()) {
        const int provider = s.requested_upscaler, mode = s.sr_mode;
        const bool can = (provider == Ps4Settings::UpscalerFsr3 || provider == Ps4Settings::UpscalerDlss) &&
                         LiveProvider(provider) && s.sr_output > 0;
        const int choice = s.output_res;
        const int output = choice >= 0 && choice < Ps4Settings::OutputCount ? Ps4Settings::OutputWidths[choice]
                                                                            : s.sr_output.load();
        std::vector<std::string> labels{"Off"};
        for (int m = 0; m < Ps4Settings::PresetCount; ++m) {
            const int width = m == Ps4Settings::NativeAA ? s.sr_native_width.load() : OrderTsrMath::RenderWidth(output, m);
            labels.push_back((m == Ps4Settings::NativeAA && provider == Ps4Settings::UpscalerDlss
                                  ? std::string("DLAA") : std::string(Ps4Settings::PresetName(m))) +
                             " (" + std::to_string(width) + ")");
        }
        const auto wanted = Ps4Settings::WantedUpscaling();
        const bool pending = can && wanted.render_width > Ps4RenderSize::Capacity();
        std::string note;
        if (!can) {
            note = "Choose FSR 3.1 or DLSS under Upscaling first.";
        } else if (pending) {
            note = "This mode renders larger than the game was prepared for: restart to use it.";
        } else if (s.running_tsr > 0 && !s.upscaler_failed) {
            note = "Running now: " + std::to_string(Ps4RenderSize::Current()) + " wide rebuilt to " +
                   std::to_string(s.running_tsr.load()) + ".";
        } else if (mode != Ps4Settings::SrOff) {
            note = "Not running now. If this stays, the upscaler could not run it.";
        }
        rows.push_back({nullptr, "Super resolution", Kind::Choice, labels, std::max(mode, -1) + 1, can,
                        "Super resolution",
                        "The game renders its scene smaller (the width in brackets) and FSR 3.1 or DLSS "
                        "rebuilds the output size from several frames, so the graphics card does less "
                        "work. It raises the frame rate only where the graphics card is the limit. The "
                        "game cannot render below 1280 wide. The picture pauses at a change, a few seconds for DLSS. "
                        "Experimental.",
                        note, ApplySuperResolution});
        if (pending) {
            rows.back().badge = "Restart";
        }
    }

    // Sharpening (RCAS): live, saved in the launcher's settings.
    {
        const int strength = s.rcas ? std::clamp(s.rcas_strength.load(), 0, 100) : 0;
        const int current = s.rcas ? std::clamp((strength + 12) / 25, 1, SharpenSteps - 1) : 0;
        rows.push_back({nullptr, "Sharpening", Kind::Choice, {"Off", "25%", "50%", "75%", "100%"}, current, true,
                        "Sharpening",
                        "AMD RCAS sharpening after scaling. It runs with FSR 1, or when the output "
                        "matches the render size; with Linear scaling to a larger output it has no "
                        "pass to run in. Changes right away.",
                        s.rcas && !s.rcas_applied.load() ? "Not running now: choose FSR 1, or an output that matches the render size." : "",
                        ApplySharpening});
    }
    // WP-02B: cinematic framing (aspect ratio) - the launcher's selector mirrored here. The
    // Vert+ FOV/aspect patch (PR #78, Oreo81) is baked into the prepared image, so a change is
    // restart-required: this row records the request in the launcher's settings.json and the
    // next Play re-prepares the game once. Never applied live, never simulated.
    {
        const int requested = s.launcher_aspect.load();
        const int effective = s.effective_aspect.load();
        std::string note;
        if (effective >= 0) {
            note = "The game runs " + std::string(effective ? "16:9 Vert+" : "Original") + " framing now.";
        }
        const bool pending = requested >= 0 && effective >= 0 && requested != effective;
        if (pending) {
            note += " Restart the game to switch to " + std::string(requested ? "16:9 Vert+" : "Original")
                  + " framing (the launcher prepares the game again once).";
        }
        rows.push_back({nullptr, "Cinematic framing", Kind::Choice,
                        {"Original cinematic aspect", "16:9 Vert+ (experimental)"},
                        requested >= 0 ? requested : (effective >= 0 ? effective : 0), requested >= 0,
                        "Cinematic framing",
                        "Original keeps the game's 2.4:1 cinematic picture with bars inside the "
                        "16:9 frame. 16:9 Vert+ restores the true vertical field of view at full "
                        "screen (the patch from PR #78 by Oreo81, ported from saxons-kicks; "
                        "restored in v0.2.78); it is experimental. Framing is baked into the "
                        "prepared game image: it applies at the next launch, when the launcher "
                        "prepares the game again. The launcher's Graphics page carries the same "
                        "setting and the home page shows which framing runs.",
                        requested >= 0 ? note
                                       : std::string("Not available: the launcher's settings file was not found. Set it in the launcher."),
                        ApplyFraming});
        rows.back().preview = requested >= 0 ? requested : (effective >= 0 ? effective : 0);
        if (pending) {
            rows.back().badge = "Restart";
        }
    }
    // V278-CP-008: shown only while the RUNNING framing is Original (or unknown); a running 16:9
    // Vert+ image has no bars to fill, so the row is hidden. A pending framing change does not
    // move it until the restart. The saved preference (ultrawide) is left untouched.
    if (Ps4Settings::CinematicFillVisible()) {
        const bool ultrawide_ok = s.ultrawide_available.load();
        rows.push_back({nullptr, "Cinematic picture fills the window", Kind::Toggle, {"Off", "Fill screen"},
                        s.ultrawide && ultrawide_ok ? 1 : 0, ultrawide_ok, "Cinematic picture fills the window",
                        "The game's picture is 2.4:1: normally it sits inside a 16:9 frame with black bars "
                        "above and below. Fill screen shows only the picture, scaled to fit any window "
                        "shape: nothing left over at 21:9 or 2.4:1, thin bars at 20:9, side bars only at "
                        "32:9 - the right setting for Sunshine and Moonlight stream resolutions that match "
                        "no monitor. Menus, subtitles and prompts stay inside the picture. Changes right "
                        "away.",
                        ultrawide_ok ? std::string()
                                     : std::string("Not available: choose Original framing (this menu's "
                                                   "Cinematic framing row, or the launcher). "
                                                   "With 16:9 framing there are no bars to remove."),
                        [](int index) {
                            Ps4Settings::Get().ultrawide = index == 1;
                            Ps4Settings::SaveQuality();
                        }});
    }
    AddHdrRows(rows);
    rows.push_back({"Overlay", "FPS counter", Kind::Toggle, {"Off", "On"}, s.show_fps ? 1 : 0, true,
                    "FPS counter", "The performance card in a corner of the screen: frame rate, frame "
                    "time, GPU and CPU load and temperature, memory. F9 also shows or hides it.",
                    "", [](int index) { Ps4Settings::Get().show_fps = index == 1; }});

    // Quality: everything here changes right away except the render resolution of the Steam
    // Deck preset, which the launcher applies at the next start.
    const int preset = std::clamp(s.quality_preset.load(), 0, int(Ps4Settings::QualityCustom));
    rows.push_back({"Quality", "Preset", Kind::Choice, {"Steam Deck", "Low", "Medium", "High", "Custom"},
                    preset, true, "Quality preset",
                    "Sets shadows, anisotropic filtering and the frame rate together. Steam Deck: "
                    "shadows off, 2x filtering, 30 FPS and a 1280-wide render resolution. Low: the "
                    "same at your render resolution. Medium: shadows on, 8x, 60 FPS. High: everything "
                    "at full quality, 16x, 60 FPS. Changing any option below turns the preset into "
                    "Custom.",
                    preset != Ps4Settings::QualityCustom
                        ? "Restart the game to apply all preset changes (render resolution and "
                          "frame-rate profile). Shadows and filtering already changed."
                        : "",
                    OpenPresetDialog});
    rows.back().badge = "Restart";
    rows.back().badge_tone = 0;
    rows.push_back({nullptr, "Temporal AA", Kind::Toggle, {"Off", "On"}, s.temporal_aa ? 1 : 0,
                    true, "Temporal AA",
                    "On blends the previous frame into the game's multisample resolve: the edges "
                    "soften and the picture smears at high resolutions. Off resolves the same "
                    "samples with the game's own weights and no blend, so native-resolution "
                    "rendering is sharp and only thin edges shimmer. Changes right away.",
                    "", ApplyTemporalAA});
    rows.push_back({nullptr, "Shadows", Kind::Toggle, {"Off", "On"}, s.shadows ? 1 : 0, true, "Shadows",
                    "Off skips drawing the sun, lamp and torch shadow maps: the scene is lit as if "
                    "nothing cast a shadow. It saves GPU time and CPU time on the GPU thread, which "
                    "helps most on handhelds and older PCs. Changes right away.",
                    "", ApplyShadows});
    int aniso = 0;
    for (int i = 0; i < QualityAnisotropyCount; ++i) {
        if (QualityAnisotropies[i] == s.quality_anisotropy) aniso = i;
    }
    rows.push_back({nullptr, "Anisotropic filtering", Kind::Choice,
                    {"Launcher setting", "Off", "2x", "4x", "8x", "16x"}, aniso, true,
                    "Anisotropic filtering",
                    "Keeps floors and walls sharp at a glancing angle. Higher costs more memory "
                    "bandwidth; 2x is a good balance on the Steam Deck. Launcher setting uses the "
                    "value chosen in the launcher. Changes right away.",
                    "", ApplyQualityAnisotropy});
    return rows;
}

ImVec2 TextSize(float size, const char* text) {
    return ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
}
void Text(ImDrawList* dl, float size, ImVec2 pos, ImU32 color, const char* text, float wrap = 0.0f) {
    dl->AddText(ImGui::GetFont(), size, pos, color, text, nullptr, wrap);
}
void TextCentered(ImDrawList* dl, float size, ImVec2 a, ImVec2 b, ImU32 color, const char* text) {
    const ImVec2 t = TextSize(size, text);
    Text(dl, size, ImVec2((a.x + b.x - t.x) * 0.5f, (a.y + b.y - t.y) * 0.5f), color, text);
}
void Arrow(ImDrawList* dl, ImVec2 center, float r, bool right, ImU32 color) {
    if (right) {
        dl->AddTriangleFilled(ImVec2(center.x - r * 0.6f, center.y - r), ImVec2(center.x - r * 0.6f, center.y + r),
                              ImVec2(center.x + r * 0.8f, center.y), color);
    } else {
        dl->AddTriangleFilled(ImVec2(center.x + r * 0.6f, center.y - r), ImVec2(center.x + r * 0.6f, center.y + r),
                              ImVec2(center.x - r * 0.8f, center.y), color);
    }
}
void KeyCap(ImDrawList* dl, float s, ImVec2& pos, const char* key, float h = 34.0f) {
    const float size = 20.0f * s;
    h *= s;
    const ImVec2 t = TextSize(size, key);
    const ImVec2 a = pos, b = ImVec2(pos.x + std::max(t.x + 18.0f * s, h), pos.y + h);
    dl->AddRectFilled(a, b, Surface, Corner * s);
    dl->AddRect(a, b, LineStrong, Corner * s);
    TextCentered(dl, size, a, b, Ink, key);
    pos.x = b.x + 6.0f * s;
}
ImU32 ToneInk(int tone) {
    return tone == 1 ? Good : tone == 2 ? Warn : tone == 3 ? Bad : Accent;
}
ImU32 ToneSoft(int tone) {
    return tone == 1 ? GoodSoft : tone == 2 ? WarnSoft : tone == 3 ? BadSoft : AccentSoft;
}
// A small rounded chip; returns its width.
float Chip(ImDrawList* dl, float s, ImVec2 pos, const char* text, int tone, float size = 17.0f) {
    const ImVec2 t = TextSize(size * s, text);
    const ImVec2 a = pos, b(pos.x + t.x + 18.0f * s, pos.y + t.y + 8.0f * s);
    dl->AddRectFilled(a, b, ToneSoft(tone), Corner * s);
    dl->AddRect(a, b, (ToneInk(tone) & 0x00ffffffu) | 0x99000000u, Corner * s);
    Text(dl, size * s, ImVec2(a.x + 9.0f * s, a.y + 4.0f * s), ToneInk(tone), text);
    return b.x - a.x;
}
// A flat rectangular switch: brass with the knob right when on, an outline with the knob left when
// off (position, not only colour, tells the state).
void Switch(ImDrawList* dl, float s, ImVec2 center, bool on, bool focus, bool available) {
    const float w = 46.0f * s, h = 22.0f * s, k = h - 8.0f * s;
    const ImVec2 a(center.x - w * 0.5f, center.y - h * 0.5f), b(center.x + w * 0.5f, center.y + h * 0.5f);
    if (on && available) {
        dl->AddRectFilled(a, b, focus ? Focus : Accent, Corner * s);
    } else {
        dl->AddRectFilled(a, b, Surface, Corner * s);
    }
    dl->AddRect(a, b, !available ? Line : focus ? Focus : on ? Accent : LineStrong, Corner * s, 0,
                focus ? 1.5f * s : 1.0f);
    const float kx = on ? b.x - 4.0f * s - k : a.x + 4.0f * s;
    dl->AddRectFilled(ImVec2(kx, a.y + 4.0f * s), ImVec2(kx + k, b.y - 4.0f * s),
                      !available ? Dim : on ? AccentInk : Muted, Corner * 0.5f * s);
}
// Cinzel (display_font) with optional letter spacing; ASCII text only.
ImFont* DisplayFont() {
    return display_font ? display_font : ImGui::GetFont();
}
ImVec2 DisplaySize(float size, const char* text, float tracking = 0.0f) {
    ImVec2 t = DisplayFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    const size_t n = std::strlen(text);
    t.x += tracking * float(n > 0 ? n - 1 : 0);
    return t;
}
void DisplayText(ImDrawList* dl, float size, ImVec2 pos, ImU32 color, const char* text, float tracking = 0.0f) {
    ImFont* font = DisplayFont();
    if (tracking <= 0.0f) {
        dl->AddText(font, size, pos, color, text);
        return;
    }
    for (const char* c = text; *c; ++c) {
        const char glyph[2] = {*c, 0};
        dl->AddText(font, size, pos, color, glyph);
        pos.x += font->CalcTextSizeA(size, FLT_MAX, 0.0f, glyph).x + tracking;
    }
}
void Chevron(ImDrawList* dl, ImVec2 c, float r, bool right, ImU32 color, float thickness) {
    const float d = right ? 1.0f : -1.0f; // a thin open angle, no box behind it
    const ImVec2 pts[3] = {ImVec2(c.x - d * r * 0.5f, c.y - r), ImVec2(c.x + d * r * 0.5f, c.y),
                           ImVec2(c.x - d * r * 0.5f, c.y + r)};
    dl->AddPolyline(pts, 3, color, 0, thickness);
}
void Change(std::vector<Row>& rows, int row, int step) {
    Row& r = rows[row];
    if (!r.available || r.values.empty()) {
        return;
    }
    const int count = int(r.values.size());
    const int next = r.kind == Kind::Toggle   ? (step == 0 ? 1 - r.current : std::clamp(r.current + step, 0, 1))
                     : r.kind == Kind::Slider ? std::clamp(r.current + step, 0, count - 1)
                                              : (r.current + step + count) % count;
    if (next != r.current) {
        if (r.cheat >= 0) {
            ApplyCheatToggle(r.cheat, next);
        } else {
            r.apply(next);
        }
        r.current = next;
        dirty = true;
    }
}

// The slider row the mouse holds (index in the active tab), or -1.
int slider_drag_row = -1;

// A slider set to a position (mouse click or drag on its track).
void ChangeTo(std::vector<Row>& rows, int row, int index) {
    Row& r = rows[row];
    if (r.kind == Kind::Slider && r.available && !r.values.empty()) {
        Change(rows, row, std::clamp(index, 0, int(r.values.size()) - 1) - r.current);
    }
}

void Draw() {
    // A drag ends with the button, or with the tab it started on (its row index means nothing elsewhere).
    if (slider_drag_row >= 0 && (!ImGui::IsMouseDown(0) || requested_tab >= 0)) {
        slider_drag_row = -1;
        Controls::EndDrag();
    }
    if (requested_tab >= 0) {
        const int tab = std::clamp(requested_tab, 0, TabCount - 1);
        requested_tab = -1;
        if (tab != active_tab) {
            active_tab = tab;
            focused = 0;
            Ps4Settings::Get().menu_tab = tab;
            dirty = true;
        }
    }
    std::vector<Row> rows = BuildRows(active_tab);
    const int count = int(rows.size());
    focused = std::clamp(focused, 0, count - 1);

    // A dialog left open when the menu closed does not come back on the next open.
    static int last_frame = -2;
    if (ImGui::GetFrameCount() - last_frame > 1) {
        pending_preset = -1;
    }
    last_frame = ImGui::GetFrameCount();

    // Keyboard and controller (forwarded to ImGui while the menu is open).
    const auto pressed = [](ImGuiKey key) { return ImGui::IsKeyPressed(key, true); };
    const bool confirm = ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
                         ImGui::IsKeyPressed(ImGuiKey_Space, false) ||
                         ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false);
    const bool back = ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    bool close = false;
    // Set while the preset dialog takes the input; the buttons' mouse clicks are checked when
    // they are drawn.
    const bool dialog = pending_preset >= 0;
    if (dialog) {
        if (pressed(ImGuiKey_LeftArrow) || pressed(ImGuiKey_GamepadDpadLeft) ||
            pressed(ImGuiKey_RightArrow) || pressed(ImGuiKey_GamepadDpadRight) ||
            pressed(ImGuiKey_UpArrow) || pressed(ImGuiKey_GamepadDpadUp) ||
            pressed(ImGuiKey_DownArrow) || pressed(ImGuiKey_GamepadDpadDown)) {
            dialog_focus = 1 - dialog_focus;
        }
        if (confirm) {
            if (dialog_focus == 0) {
                ApplyQualityPreset(pending_preset);
                dirty = true;
            }
            pending_preset = -1;
        } else if (back) {
            pending_preset = -1;
        }
    } else {
        if (pressed(ImGuiKey_UpArrow) || pressed(ImGuiKey_GamepadDpadUp)) {
            focused = (focused + count - 1) % count;
        }
        if (pressed(ImGuiKey_DownArrow) || pressed(ImGuiKey_GamepadDpadDown)) {
            focused = (focused + 1) % count;
        }
        if (pressed(ImGuiKey_LeftArrow) || pressed(ImGuiKey_GamepadDpadLeft)) {
            Change(rows, focused, -1);
        }
        if (pressed(ImGuiKey_RightArrow) || pressed(ImGuiKey_GamepadDpadRight)) {
            Change(rows, focused, 1);
        }
        if (pressed(ImGuiKey_GamepadL1) || pressed(ImGuiKey_Q)) {
            requested_tab = (active_tab + TabCount - 1) % TabCount;
        }
        if (pressed(ImGuiKey_GamepadR1) || pressed(ImGuiKey_E)) {
            requested_tab = (active_tab + 1) % TabCount;
        }
        if (confirm) {
            Change(rows, focused, rows[focused].kind == Kind::Toggle ? 0 : 1);
        }
        // WP-02C: Tab or Triangle (Y) on the framing row shows both previews side by side.
        if (rows[focused].preview >= 0 &&
            (ImGui::IsKeyPressed(ImGuiKey_Tab, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false))) {
            framing_compare = !framing_compare;
        }
        close = back;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    const float s = std::max(H / 1080.0f, 0.6f);
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("##settings_menu", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 mouse = io.MousePos;
    const auto inside = [&](ImVec2 p, ImVec2 q) {
        return mouse.x >= p.x && mouse.x < q.x && mouse.y >= p.y && mouse.y < q.y;
    };
    dl->AddRectFilledMultiColor(ImVec2(0, 0), io.DisplaySize, Backdrop, Backdrop, BackdropLow, BackdropLow);

    // Panel: one flat charcoal plane with a thin divider-coloured edge; no shadow, no gradient.
    const float margin = std::min(56.0f * s, W * 0.03f);
    const float round = Corner * s;
    const ImVec2 p0(margin, margin), p1(W - margin, H - margin);
    dl->AddRectFilled(p0, p1, Panel, round);
    dl->AddRect(p0, p1, Line, round);

    // Header: the game's emblem (from the player's own files; text only without it), the title in
    // Cinzel, then flat tabs with Q/E (L1/R1) caps.
    const float bar = 104.0f * s;
    float title_x = p0.x + 40.0f * s;
    if (emblem_texture) {
        const float eh = 68.0f * s;
        const float ew = eh * float(emblem_texture->Width) / float(std::max(emblem_texture->Height, 1));
        const ImVec2 ea(p0.x + 34.0f * s, p0.y + (bar - eh) * 0.5f);
        dl->AddImage(emblem_texture->GetTexRef(), ea, ImVec2(ea.x + ew, ea.y + eh));
        title_x = ea.x + ew + 20.0f * s;
    }
    const char* title = "THE ORDER: 1886";
    const float title_size = 30.0f * s;
    DisplayText(dl, title_size, ImVec2(title_x, p0.y + 24.0f * s), Ink, title, 1.0f * s);
    const char* subtitle = "Actually Alive";
    const float sub_size = 17.0f * s;
    const float sub_y = p0.y + 62.0f * s;
    DisplayText(dl, sub_size, ImVec2(title_x + 1.0f * s, sub_y), Accent, subtitle, 2.0f * s);
    {
        const float sx = title_x + 1.0f * s + DisplaySize(sub_size, subtitle, 2.0f * s).x + 14.0f * s;
        dl->AddLine(ImVec2(sx, sub_y + 3.0f * s), ImVec2(sx, sub_y + 18.0f * s), Line, 1.0f * s);
        Text(dl, 17.0f * s, ImVec2(sx + 14.0f * s, sub_y + 0.5f * s), Muted, "Settings");
    }
    const float header_right = std::max(title_x + DisplaySize(title_size, title, 1.0f * s).x,
                                        title_x + DisplaySize(sub_size, subtitle, 2.0f * s).x + 110.0f * s);

    unsigned active_mods = 0;
    for (unsigned m = Ps4Settings::Get().cheat_mask.load(std::memory_order_relaxed); m; m &= m - 1) {
        ++active_mods;
    }
    // Flat tabs: pale gold text and a thin brass underline for the active one, muted text for the
    // rest. Spacing shrinks before the type does, so narrow windows (16:10, 4:3) keep every label.
    float tab_size = 23.0f * s;
    const float caps = 2.0f * (34.0f * s + 18.0f * s);
    const float region_l = header_right + 48.0f * s, region_r = p1.x - 40.0f * s;
    const auto tabs_width = [&](float size, float gap) {
        float w = 0.0f;
        for (int t = 0; t < TabCount; ++t) {
            w += TextSize(size, TabNames[t]).x + (t == 1 && active_mods > 0 ? 26.0f * s : 0.0f);
        }
        return w + gap * float(TabCount - 1) + caps;
    };
    float tab_gap = 46.0f * s;
    while (tab_gap > 16.0f * s && tabs_width(tab_size, tab_gap) > region_r - region_l) {
        tab_gap -= 2.0f * s;
    }
    while (tab_size > 16.0f * s && tabs_width(tab_size, tab_gap) > region_r - region_l) {
        tab_size -= 1.0f * s;
    }
    const float tabs_total = tabs_width(tab_size, tab_gap);
    float tx = std::max(region_l, region_r - tabs_total) + 34.0f * s + 18.0f * s;
    const float tab_mid = p0.y + bar * 0.5f;
    const float first_tab_x = tx;
    for (int t = 0; t < TabCount; ++t) {
        const char* name = TabNames[t];
        const ImVec2 nt = TextSize(tab_size, name);
        const float extra = t == 1 && active_mods > 0 ? 26.0f * s : 0.0f;
        const ImVec2 a(tx - tab_gap * 0.5f, p0.y), b(tx + nt.x + extra + tab_gap * 0.5f, p0.y + bar);
        const bool active = t == active_tab;
        const bool hover = !dialog && inside(a, b);
        Text(dl, tab_size, ImVec2(tx, tab_mid - nt.y * 0.5f), active ? Focus : (hover ? Ink : Muted), name);
        if (extra > 0.0f) {
            const std::string n = std::to_string(active_mods);
            Text(dl, tab_size * 0.72f, ImVec2(tx + nt.x + 8.0f * s, tab_mid - nt.y * 0.5f), active ? Focus : Good,
                 n.c_str());
        }
        if (active) {
            dl->AddRectFilled(ImVec2(tx, p0.y + bar - 3.0f * s), ImVec2(tx + nt.x + extra, p0.y + bar - 1.0f * s),
                              Accent);
        }
        if (hover && !active && ImGui::IsMouseClicked(0)) {
            requested_tab = t;
        }
        tx += nt.x + extra + tab_gap;
    }
    {
        ImVec2 q(first_tab_x - 34.0f * s - 18.0f * s, tab_mid - 15.0f * s);
        KeyCap(dl, s, q, Ps4Settings::MenuPrompt(prompt_style, Ps4Settings::PromptTabPrev), 30.0f);
        ImVec2 e(tx - tab_gap + 18.0f * s, q.y);
        KeyCap(dl, s, e, Ps4Settings::MenuPrompt(prompt_style, Ps4Settings::PromptTabNext), 30.0f);
    }
    dl->AddLine(ImVec2(p0.x + 24.0f * s, p0.y + bar), ImVec2(p1.x - 24.0f * s, p0.y + bar), Line);

    // Content area: the list on the left (58%), the description column on the right.
    const float left = p0.x + 40.0f * s, inner = p1.x - p0.x - 80.0f * s;
    const float list_w = inner * 0.58f;
    float top = p0.y + bar + 30.0f * s;
    const float bottom = p1.y - 84.0f * s;

    // Each tab but Graphics opens with one plain sentence on how its settings apply: a brass rule,
    // a heading and a muted line, no card.
    const auto intro = [&](const char* head, const char* body) {
        const float wrap = list_w - 24.0f * s;
        const float body_h = ImGui::GetFont()->CalcTextSizeA(20.0f * s, FLT_MAX, wrap, body).y;
        const float h = 32.0f * s + body_h;
        dl->AddRectFilled(ImVec2(left, top + 2.0f * s), ImVec2(left + 2.0f * s, top + h), Accent);
        Text(dl, 22.0f * s, ImVec2(left + 20.0f * s, top), Ink, head);
        Text(dl, 20.0f * s, ImVec2(left + 20.0f * s, top + 32.0f * s), Muted, body, wrap);
        top += h + 28.0f * s;
    };
    if (active_tab == 1) {
        intro("Mods apply automatically",
              "Switching a mod changes the game the moment you press it: no restart and no Apply "
              "button. Your choice is saved and applied again every time the game starts.");
    } else if (active_tab == 2) {
        intro("Help developers investigate graphical issues",
              "Use these tools to help developers investigate graphical issues. "
              "Captures are saved locally and are not automatically uploaded.");
    } else if (active_tab == 3) {
        intro("Changes apply as you make them",
              "Sensitivity, aiming sensitivity, inversion and Aim Assist change the moment you set them and "
              "are kept when you close this menu. Only switching on the native camera in a game "
              "that started in legacy mode waits for the next start.");
    } else if (active_tab == 4) {
        intro("Applies at the next start",
              "If dialogue sounds distant or echoey, select Stereo. Exit the game and launch it again to apply "
              "changes. Your choice is saved at once and shared with the launcher.");
    }

    // Flat rows separated by hairlines; the list scrolls inside its column.
    const float row_h = 58.0f * s, gap = 0.0f;
    const float label_w = list_w * 0.50f;
    const float text = 23.0f * s;
    std::vector<float> ys(count), heads(count, 0.0f);
    float y = 0.0f;
    for (int i = 0; i < count; ++i) {
        if (rows[i].section) {
            const float h = (i > 0 ? 26.0f * s : 0.0f) + 22.0f * s + 10.0f * s;
            heads[i] = h;
            y += h;
        }
        ys[i] = y;
        y += row_h + gap;
    }
    const float content = y - gap;
    const float avail = bottom - top;
    const float max_scroll = std::max(content - avail, 0.0f);
    // Scrolling: the mouse wheel over the list and the scroll bar move the list freely; moving the
    // keyboard or controller focus scrolls only as far as needed to show the focused row.
    static float scroll = 0.0f;
    static int scroll_tab = -1, scroll_focus = -1;
    static bool dragging = false;
    static float drag_offset = 0.0f;
    if (scroll_tab != active_tab) {
        scroll_tab = active_tab;
        scroll = 0.0f;
        scroll_focus = -1;
        dragging = false;
    }
    if (focused != scroll_focus) {
        scroll_focus = focused;
        const float head = focused > 0 && rows[focused].section ? heads[focused] : 0.0f;
        if (ys[focused] - head < scroll) {
            scroll = ys[focused] - head;
        } else if (ys[focused] + row_h > scroll + avail) {
            scroll = ys[focused] + row_h - avail;
        }
    }
    const float bar_x = left + list_w + 12.0f * s, bar_w = 4.0f * s;
    if (!dialog && max_scroll > 0.0f && io.MouseWheel != 0.0f &&
        inside(ImVec2(left, top), ImVec2(bar_x + bar_w + 6.0f * s, bottom))) {
        scroll -= io.MouseWheel * (row_h + gap) * 1.5f;
    }
    float thumb_h = avail, thumb_y = top;
    if (max_scroll > 0.0f) {
        thumb_h = std::max(avail * avail / content, 40.0f * s);
        thumb_y = top + (avail - thumb_h) * (std::clamp(scroll, 0.0f, max_scroll) / max_scroll);
        const ImVec2 track_a(bar_x - 6.0f * s, top), track_b(bar_x + bar_w + 6.0f * s, bottom);
        if (!dialog && ImGui::IsMouseClicked(0) && inside(track_a, track_b)) {
            if (mouse.y >= thumb_y && mouse.y < thumb_y + thumb_h) {
                dragging = true;
                drag_offset = mouse.y - thumb_y;
            } else {
                scroll += (mouse.y < thumb_y ? -1.0f : 1.0f) * avail * 0.9f; // a page per click
            }
        }
        if (dragging) {
            if (ImGui::IsMouseDown(0)) {
                scroll = (mouse.y - drag_offset - top) / std::max(avail - thumb_h, 1.0f) * max_scroll;
            } else {
                dragging = false;
            }
        }
    } else {
        dragging = false;
    }
    scroll = std::clamp(scroll, 0.0f, max_scroll);
    const float shift = scroll;
    dl->PushClipRect(ImVec2(left - 8.0f * s, top - 4.0f * s), ImVec2(left + list_w + 24.0f * s, bottom + 4.0f * s), true);
    for (int i = 0; i < count; ++i) {
        Row& r = rows[i];
        const float ry = top + ys[i] - shift;
        if (r.section) {
            // Section heading: Cinzel in brass (its lower case is small capitals), then a hairline.
            const float hy = ry - heads[i] + (i > 0 ? 26.0f * s : 0.0f);
            const ImVec2 t = DisplaySize(18.0f * s, r.section, 1.5f * s);
            DisplayText(dl, 18.0f * s, ImVec2(left + 2.0f * s, hy), Accent, r.section, 1.5f * s);
            dl->AddLine(ImVec2(left + 18.0f * s + t.x, hy + t.y * 0.55f), ImVec2(left + list_w, hy + t.y * 0.55f), Line);
        }
        if (ry + row_h < top || ry > bottom) {
            continue;  // scrolled out of the list area: not drawn, not clickable
        }
        const bool focus = i == focused;
        const ImVec2 a(left, ry), b(left + list_w, ry + row_h);
        const ImVec2 va(left + label_w, ry), vb = b;
        const bool hover = !dialog && inside(a, b) && ry >= top && ry + row_h <= bottom;
        // Slider track inside the value box (NM-5A): between the two chevrons.
        const float track_x0 = va.x + 8.0f * s + 44.0f * s, track_x1 = vb.x - 8.0f * s - 44.0f * s;
        const auto track_index = [&]() {
            const float t = std::clamp((mouse.x - track_x0) / std::max(track_x1 - track_x0, 1.0f), 0.0f, 1.0f);
            return int(std::lround(t * float(int(r.values.size()) - 1)));
        };
        // Mouse: a click focuses the row; on the value it changes it (left half back for choices).
        if (hover && ImGui::IsMouseClicked(0)) {
            focused = i;
            if (mouse.x >= va.x) {
                if (r.kind == Kind::Toggle) {
                    Change(rows, i, 0);
                } else if (r.kind == Kind::Slider && r.available && mouse.x >= track_x0 - 6.0f * s &&
                           mouse.x <= track_x1 + 6.0f * s) {
                    slider_drag_row = i;  // held: follows the mouse until the button is released
                    Controls::dragging = true;
                    ChangeTo(rows, i, track_index());
                } else {
                    Change(rows, i, mouse.x < (va.x + vb.x) * 0.5f ? -1 : 1);
                }
            }
        }
        if (slider_drag_row == i && ImGui::IsMouseDown(0)) {
            ChangeTo(rows, i, track_index());
        }
        // Selected: warm charcoal and a brass bar at the left edge; hovered: a faint lift only.
        if (focus) {
            dl->AddRectFilled(a, b, RowFocus);
            dl->AddRectFilled(a, ImVec2(a.x + 3.0f * s, b.y), Accent);
        } else if (hover) {
            dl->AddRectFilled(a, b, Surface2);
        }
        dl->AddLine(ImVec2(a.x, b.y - 0.5f), ImVec2(b.x, b.y - 0.5f), Line);
        const float ly = a.y + (row_h - text) * 0.5f - 1.0f * s;
        Text(dl, text, ImVec2(a.x + 24.0f * s, ly), !r.available ? Dim : focus ? Focus : Ink, r.label);
        if (r.badge) {
            const float lx = a.x + 24.0f * s + TextSize(text, r.label).x + 12.0f * s;
            if (lx + 90.0f * s < va.x) {
                Chip(dl, s, ImVec2(lx, a.y + (row_h - 24.0f * s) * 0.5f), r.badge, r.badge_tone, 15.0f);
            }
        }
        if (r.kind == Kind::Toggle) {
            const bool on = r.current == 1;
            const ImVec2 sc(vb.x - 44.0f * s, (a.y + b.y) * 0.5f);
            Switch(dl, s, sc, on, focus, r.available);
            const char* state = r.values[r.current].c_str();
            const ImVec2 t = TextSize(text, state);
            Text(dl, text, ImVec2(sc.x - 40.0f * s - t.x, (a.y + b.y - t.y) * 0.5f),
                 !r.available ? Dim : on ? Ink : Muted, state);
        } else {
            const ImVec2 ca(va.x + 8.0f * s, a.y + 8.0f * s), cb(vb.x - 8.0f * s, b.y - 8.0f * s);
            const ImU32 ink = r.available ? (focus ? Focus : Ink) : Dim;
            const ImVec2 t = TextSize(text, r.values[r.current].c_str());
            const int n = int(r.values.size());
            const bool dots = r.kind == Kind::Choice && n > 1 && n <= 8;
            const bool slider = r.kind == Kind::Slider && n > 1;
            const float cyv = (ca.y + cb.y) * 0.5f - (dots ? 4.0f * s : slider ? 6.0f * s : 0.0f);
            Text(dl, text, ImVec2((ca.x + cb.x - t.x) * 0.5f, cyv - t.y * 0.5f), ink, r.values[r.current].c_str());
            if (slider) {
                // Track along the bottom of the value box: filled up to the knob.
                const float ty = cb.y - 9.0f * s, t = float(r.current) / float(n - 1);
                const float kx = track_x0 + (track_x1 - track_x0) * t;
                dl->AddRectFilled(ImVec2(track_x0, ty - 1.0f * s), ImVec2(track_x1, ty + 1.0f * s), LineStrong);
                dl->AddRectFilled(ImVec2(track_x0, ty - 1.0f * s), ImVec2(kx, ty + 1.0f * s), r.available ? Accent : Dim);
                const float kw = (focus || slider_drag_row == i ? 3.0f : 2.0f) * s;
                dl->AddRectFilled(ImVec2(kx - kw, ty - 6.0f * s), ImVec2(kx + kw, ty + 6.0f * s),
                                  r.available ? (focus ? Focus : Accent) : Dim);
            }
            if (dots) {
                const float step = 10.0f * s, dx0 = (ca.x + cb.x) * 0.5f - step * float(n - 1) * 0.5f;
                for (int k = 0; k < n; ++k) {
                    const float d = (k == r.current ? 2.5f : 1.5f) * s;
                    const ImVec2 c(dx0 + step * float(k), cb.y - 6.0f * s);
                    dl->AddRectFilled(ImVec2(c.x - d, c.y - d), ImVec2(c.x + d, c.y + d),
                                      k == r.current ? (r.available ? Accent : Dim) : LineStrong);
                }
            }
            if (r.available) {
                const ImU32 arrow = focus ? Focus : Dim;
                Chevron(dl, ImVec2(ca.x + 16.0f * s, (ca.y + cb.y) * 0.5f), 6.0f * s, false, arrow, 1.5f * s);
                Chevron(dl, ImVec2(cb.x - 16.0f * s, (ca.y + cb.y) * 0.5f), 6.0f * s, true, arrow, 1.5f * s);
            }
        }
    }
    dl->PopClipRect();
    if (max_scroll > 0.0f) {
        // Scroll bar beside the list: drag the thumb, click the track to move a page.
        const float y0 = top + (avail - thumb_h) * (shift / max_scroll);
        const bool bar_hover = !dialog && inside(ImVec2(bar_x - 6.0f * s, top), ImVec2(bar_x + bar_w + 6.0f * s, bottom));
        dl->AddRectFilled(ImVec2(bar_x + bar_w * 0.5f - 0.5f * s, top), ImVec2(bar_x + bar_w * 0.5f + 0.5f * s, bottom), Line);
        dl->AddRectFilled(ImVec2(bar_x, y0), ImVec2(bar_x + bar_w, y0 + thumb_h),
                          dragging ? Focus : (bar_hover ? Accent : LineStrong));
    }

    // Description card for the focused row.
    const Row& r = rows[focused];
    // Description column: no card, a hairline separates it from the list.
    const ImVec2 da(left + list_w + 40.0f * s, p0.y + bar + 30.0f * s), db(p1.x - 40.0f * s, bottom);
    dl->AddLine(ImVec2(da.x, da.y), ImVec2(da.x, db.y), Line);
    const float pad = 32.0f * s, wrap = db.x - da.x - pad * 2;
    // Long descriptions scroll with the mouse wheel over the card; the card's height last frame
    // tells how far. A new row starts at the top.
    static float desc_scroll = 0.0f, desc_height = 0.0f;
    static int desc_row = -1, desc_tab = -1;
    if (desc_row != focused || desc_tab != active_tab) {
        desc_row = focused;
        desc_tab = active_tab;
        desc_scroll = 0.0f;
    }
    const float desc_max = std::max(desc_height - (db.y - da.y), 0.0f);
    if (!dialog && desc_max > 0.0f && io.MouseWheel != 0.0f && inside(da, db)) {
        desc_scroll -= io.MouseWheel * 60.0f * s;
    }
    desc_scroll = std::clamp(desc_scroll, 0.0f, desc_max);
    dl->PushClipRect(da, db, true);
    float dy = da.y + 2.0f * s - desc_scroll;
    Text(dl, 29.0f * s, ImVec2(da.x + pad, dy), Focus, r.title, wrap);
    dy += ImGui::GetFont()->CalcTextSizeA(29.0f * s, FLT_MAX, wrap, r.title).y + 12.0f * s;
    dl->AddRectFilled(ImVec2(da.x + pad, dy), ImVec2(da.x + pad + 40.0f * s, dy + 2.0f * s), Accent);
    dy += 22.0f * s;
    {
        // Status chips: what the row is doing now.
        float cx = da.x + pad;
        if (r.cheat >= 0) {
            cx += Chip(dl, s, ImVec2(cx, dy), !r.available ? "Unavailable" : r.current ? "Active" : "Off",
                       !r.available ? 3 : r.current ? 1 : 0) + 10.0f * s;
            Chip(dl, s, ImVec2(cx, dy), "Applies automatically", 0);
            dy += 42.0f * s;
        } else if (r.badge) {
            Chip(dl, s, ImVec2(cx, dy), r.badge, r.badge_tone);
            dy += 42.0f * s;
        } else if (!r.available) {
            Chip(dl, s, ImVec2(cx, dy), "Unavailable", 3);
            dy += 42.0f * s;
        }
    }
    Text(dl, 22.0f * s, ImVec2(da.x + pad, dy), Ink, r.body, wrap);  // wrap is a width
    dy += ImGui::GetFont()->CalcTextSizeA(22.0f * s, FLT_MAX, wrap, r.body).y + 24.0f * s;
    if (!r.note.empty()) {
        // What the setting does now (requested vs effective, restart): a rule in the status tone.
        const float nw = wrap - 22.0f * s;
        const ImVec2 t = ImGui::GetFont()->CalcTextSizeA(21.0f * s, FLT_MAX, nw, r.note.c_str());
        const int tone = !r.available ? 3 : (r.cheat >= 0 && r.current) ? 1 : 0;
        const ImVec2 na(da.x + pad, dy), nb(db.x - pad, dy + t.y + 20.0f * s);
        dl->AddRectFilled(na, nb, ToneSoft(tone));
        dl->AddRectFilled(na, ImVec2(na.x + 2.0f * s, nb.y), ToneInk(tone));
        Text(dl, 21.0f * s, ImVec2(na.x + 20.0f * s, na.y + 10.0f * s), Ink, r.note.c_str(), nw);
        dy = nb.y;
    }
    if (r.preview >= 0) {
        // WP-02C: the REQUESTED framing as real gameplay (Original: its 2.40:1 band inside the
        // bars; Vert+: the full 16:9 frame). The note above already says which framing runs now
        // and whether a restart is needed. Pictures are uploaded once (UpdateFramingTextures).
        framing_wanted = true;
        dy += 22.0f * s;
        const std::string toggle_text = std::string(framing_compare ? "Single view (" : "View comparison (") +
                                        Ps4Settings::MenuPrompt(prompt_style, Ps4Settings::PromptCompare) + ")";
        const char* toggle = toggle_text.c_str();
        const ImVec2 ca(da.x + pad, dy);
        const float cw = Chip(dl, s, ca, toggle, 0);
        const ImVec2 cb(ca.x + cw, ca.y + TextSize(17.0f * s, toggle).y + 8.0f * s);
        if (!dialog && inside(ca, cb) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            framing_compare = !framing_compare;
        }
        dy = cb.y + 16.0f * s;
        static const char* const captions[2] = {"Original cinematic aspect - 2.40:1", "Full-screen 16:9 - Vert+"};
        const int first = framing_compare ? 0 : r.preview, count = framing_compare ? 2 : 1;
        const float gap = 16.0f * s;
        const float w = framing_compare ? (wrap - gap) * 0.5f : std::min(wrap, 640.0f * s);
        const float h = w * 9.0f / 16.0f;
        float cap_h = 0.0f; // captions wrap in narrow (16:10, Steam Deck, 5:4) compare slots
        for (int k = 0; k < count; ++k) {
            const int which = first + k;
            const ImVec2 a(da.x + pad + float(k) * (w + gap), dy), b(a.x + w, a.y + h);
            if (ImTextureData* tex = framing_textures[which]) {
                dl->AddImage(tex->GetTexRef(), a, b);
            } else {
                dl->AddRectFilled(a, b, IM_COL32(0, 0, 0, 255));
            }
            dl->AddRect(a, b, which == r.preview ? Accent : Line, 0.0f, 0, 1.0f);
            Text(dl, 19.0f * s, ImVec2(a.x, b.y + 8.0f * s), which == r.preview ? Ink : Muted, captions[which], w);
            cap_h = std::max(cap_h, ImGui::GetFont()->CalcTextSizeA(19.0f * s, FLT_MAX, w, captions[which]).y);
        }
        dy += h + 8.0f * s + cap_h + 16.0f * s;
        const char* credit = framing_failed ? "Preview pictures are unavailable in this build."
                                            : "Real gameplay captures of one scene. Vert+ field of view: PR #78 by Oreo81.";
        Text(dl, 18.0f * s, ImVec2(da.x + pad, dy), Dim, credit, wrap);
        dy += ImGui::GetFont()->CalcTextSizeA(18.0f * s, FLT_MAX, wrap, credit).y + 10.0f * s;
    }
    dl->PopClipRect();
    desc_height = dy + desc_scroll + pad - da.y;
    if (desc_max > 0.0f) {
        // A thin indicator inside the card's right edge.
        const float ch = db.y - da.y, th = std::max(ch * ch / desc_height, 30.0f * s);
        const float ty = da.y + (ch - th) * (desc_scroll / desc_max);
        dl->AddRectFilled(ImVec2(db.x - 4.0f * s, ty + 6.0f * s), ImVec2(db.x - 1.0f * s, ty + th - 6.0f * s),
                          LineStrong);
    }

    // Footer: a reminder on the left, key hints on the right.
    const float hy = p1.y - 60.0f * s;
    dl->AddLine(ImVec2(p0.x + 24.0f * s, hy - 16.0f * s), ImVec2(p1.x - 24.0f * s, hy - 16.0f * s), Line);
    Text(dl, 19.0f * s, ImVec2(p0.x + 40.0f * s, hy + 7.0f * s), Muted,
                   active_tab == 1 ? "Mods are saved as soon as you switch them."
          : active_tab == 2 ? "Debugging buttons act at once; nothing here is saved."
          : active_tab == 4 ? "Speakers is saved at once and applies at the next start."
                            : "Settings are saved when you close the menu.");
    // Key prompts for the last meaningful input: keyboard keys, PlayStation or Xbox buttons.
    using Ps4Settings::MenuPrompt;
    struct Hint { const char* label; const char* keys[2]; };
    const bool keyboard = prompt_style == Ps4Settings::PromptKeyboard;
    const Hint hints[] = {
        {"Choose", {MenuPrompt(prompt_style, Ps4Settings::PromptUp), MenuPrompt(prompt_style, Ps4Settings::PromptDown)}},
        {"Change", {MenuPrompt(prompt_style, Ps4Settings::PromptLeft), MenuPrompt(prompt_style, Ps4Settings::PromptRight)}},
        {"Close", {keyboard ? "F1" : MenuPrompt(prompt_style, Ps4Settings::PromptClose),
                   keyboard ? MenuPrompt(prompt_style, Ps4Settings::PromptClose) : nullptr}}};
    float width = 0.0f;
    for (const Hint& h : hints) {
        width += TextSize(21.0f * s, h.label).x + 12.0f * s;
        for (const char* k : h.keys) {
            if (k) {
                width += std::max(TextSize(20.0f * s, k).x + 18.0f * s, 34.0f * s) + 6.0f * s;
            }
        }
        width += 26.0f * s;
    }
    ImVec2 hp(p1.x - 40.0f * s - width + 26.0f * s, hy);
    for (const Hint& h : hints) {
        Text(dl, 21.0f * s, ImVec2(hp.x, hp.y + 5.0f * s), Muted, h.label);
        hp.x += TextSize(21.0f * s, h.label).x + 12.0f * s;
        for (const char* k : h.keys) {
            if (k) {
                KeyCap(dl, s, hp, k);
            }
        }
        hp.x += 26.0f * s;
    }

    // Preset confirmation dialog: what the preset changes, then Apply / Cancel.
    Ps4Settings::QualityRecipe recipe{};
    if (pending_preset >= 0 && Ps4Settings::PresetRecipe(pending_preset, recipe)) {
        dl->AddRectFilled(p0, p1, IM_COL32(0, 0, 0, 170), round);
        const float dw = std::min(800.0f * s, W - 2 * margin - 40.0f * s);
        const float dh = 540.0f * s;
        const ImVec2 a((W - dw) * 0.5f, (H - dh) * 0.5f), b(a.x + dw, a.y + dh);
        dl->AddRectFilled(a, b, Rgba(0x10100f), Corner * s);
        dl->AddRectFilled(a, ImVec2(b.x, a.y + 100.0f * s), PanelTop, Corner * s, ImDrawFlags_RoundCornersTop);
        dl->AddRect(a, b, AccentLine, Corner * s, 0, 1.0f * s);
        const float dpad = 36.0f * s;
        float ty = a.y + dpad;
        const std::string title =
            std::string("Apply the ") + Ps4Settings::QualityPresetName(pending_preset) + " preset?";
        Text(dl, 32.0f * s, ImVec2(a.x + dpad, ty), Focus, title.c_str());
        ty += 58.0f * s;
        std::string aniso_text = recipe.anisotropy <= 1 ? std::string("Off")
                                                        : std::to_string(recipe.anisotropy) + "x";
        const std::string width_text = recipe.render_width > 0
                                           ? std::to_string(recipe.render_width) + " wide (after restart)"
                                           : std::string("Unchanged");
        const std::pair<const char*, std::string> lines[] = {
            {"Shadows", recipe.shadows ? "On" : "Off"},
            {"Anisotropic filtering", aniso_text},
            {"Frame rate", std::to_string(recipe.frame_rate) + " FPS"},
            {"Render resolution", width_text},
        };
        for (const auto& [label, value] : lines) {
            const ImVec2 la(a.x + dpad, ty), lb(b.x - dpad, ty + 44.0f * s);
            dl->AddLine(ImVec2(la.x, lb.y), ImVec2(lb.x, lb.y), Line);
            Text(dl, 23.0f * s, ImVec2(la.x + 18.0f * s, la.y + 10.0f * s), Muted, label);
            const ImVec2 vt = TextSize(23.0f * s, value.c_str());
            Text(dl, 23.0f * s, ImVec2(lb.x - 18.0f * s - vt.x, la.y + 10.0f * s), Ink, value.c_str());
            ty += 52.0f * s;
        }
        ty += 8.0f * s;
        const char* note = "Shadows, filtering and the frame rate change right away. "
                           "Restart the game to apply all preset changes.";
        const float nw = dw - dpad * 2 - 40.0f * s;
        const float nh = ImGui::GetFont()->CalcTextSizeA(21.0f * s, FLT_MAX, nw, note).y + 26.0f * s;
        dl->AddRectFilled(ImVec2(a.x + dpad, ty), ImVec2(b.x - dpad, ty + nh), AccentSoft);
        dl->AddRectFilled(ImVec2(a.x + dpad, ty), ImVec2(a.x + dpad + 2.0f * s, ty + nh), Accent);
        Text(dl, 21.0f * s, ImVec2(a.x + dpad + 22.0f * s, ty + 13.0f * s), Ink, note, nw);
        // Buttons: arrows move between them, Enter or the south button presses, east cancels.
        const float bw = 200.0f * s, bh = 58.0f * s, by = b.y - dpad - bh;
        const ImVec2 apply_a(b.x - dpad - bw * 2 - 16.0f * s, by), apply_b(apply_a.x + bw, by + bh);
        const ImVec2 cancel_a(b.x - dpad - bw, by), cancel_b(cancel_a.x + bw, by + bh);
        if (inside(apply_a, apply_b)) dialog_focus = 0;
        if (inside(cancel_a, cancel_b)) dialog_focus = 1;
        const auto button = [&](ImVec2 p, ImVec2 q, const char* label, bool focus, bool primary) {
            const float br = Corner * s;
            dl->AddRectFilled(p, q, focus ? (primary ? Accent : SurfaceHi) : Surface, br);
            dl->AddRect(p, q, focus ? Focus : LineStrong, br, 0, focus ? 1.5f * s : 1.0f);
            TextCentered(dl, 25.0f * s, p, q, focus && primary ? AccentInk : Ink, label);
        };
        button(apply_a, apply_b, "Apply", dialog_focus == 0, true);
        button(cancel_a, cancel_b, "Cancel", dialog_focus == 1, false);
        if (ImGui::IsMouseClicked(0)) {
            if (inside(apply_a, apply_b)) {
                ApplyQualityPreset(pending_preset);
                dirty = true;
                pending_preset = -1;
            } else if (inside(cancel_a, cancel_b)) {
                pending_preset = -1;
            }
        }
    }
    ImGui::End();
    if (close) {
        SetOpen(false);
    }
}

// Keep the interval the menu chose: the game writes its own at a few scripted moments.
void EnforceFrameRate() {
    const u32 chosen = chosen_interval.load(std::memory_order_relaxed);
    const bool held = Ps4Settings::Get().native_rate_held.load(std::memory_order_relaxed);
    if (!chosen && !held) {
        return;
    }
    const u32 interval = held ? 2u : chosen - 1;
    if (volatile uint32_t* global = Ps4GuestImage::IntervalGlobal(); global && *global != interval) {
        *global = interval;
    }
}

} // namespace Menu

} // namespace

bool HoldNativeFrameRate(bool on) {
    return Menu::HoldNativeFrameRate(on);
}

void OnPresented(bool loading_frame) {
    const auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count();
    std::scoped_lock lock{presentation_mutex};
    presentation_counter.Present(u64(now_ns), loading_frame);
    Ps4PerfStats::OnHostPresented(u64(now_ns), loading_frame);
}

void ShowNotice(const std::string& text, int milliseconds) {
    {
        std::scoped_lock lock{notice_mutex};
        notice_text = text;
    }
    notice_until.store(NowMs() + milliseconds, std::memory_order_relaxed);
}

void Init(const Vulkan::Instance& instance, vk::Format format, u32 image_count) {
    std::scoped_lock lock{imgui_mutex};
    if (initialized) {
        return;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // window positions are not kept
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    io.BackendPlatformName = "ps4";

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.Colors[ImGuiCol_WindowBg].w = 0.92f;

    ImFontConfig font_config;
    font_config.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(ps4_font_ttf),
                                   int(ps4_font_ttf_end - ps4_font_ttf), 18.0f, &font_config);
    // The first font stays the default; Cinzel is only used where the menu asks for it.
    display_font = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(ps4_display_font_ttf),
                                                  int(ps4_display_font_ttf_end - ps4_display_font_ttf), 18.0f,
                                                  &font_config);

    const vk::Instance vk_instance = instance.GetInstance();
    ImGui_ImplVulkan_LoadFunctions(
        instance.ApiVersion(),
        [](const char* name, void* user) {
            return VULKAN_HPP_DEFAULT_DISPATCHER.vkGetInstanceProcAddr(
                *static_cast<const vk::Instance*>(user), name);
        },
        const_cast<vk::Instance*>(&vk_instance));

    const VkFormat color_format = static_cast<VkFormat>(format);
    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = instance.ApiVersion();
    info.Instance = vk_instance;
    info.PhysicalDevice = instance.GetPhysicalDevice();
    info.Device = instance.GetDevice();
    info.QueueFamily = instance.GetGraphicsQueueFamilyIndex();
    info.Queue = instance.GetGraphicsQueue();
    // Font atlas, the save list pictures (up to 33, and a closed list's until freed) and the two
    // framing previews (WP-02C).
    info.DescriptorPoolSize = 128;
    info.MinImageCount = std::max(image_count, 2u);
    info.ImageCount = std::max(image_count, 2u);
    info.UseDynamicRendering = true;
    info.PipelineInfoMain.PipelineRenderingCreateInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &color_format,
    };
    if (!ImGui_ImplVulkan_Init(&info)) {
        std::printf("Overlay: ImGui Vulkan backend init failed\n");
        ImGui::DestroyContext();
        return;
    }
    overlay_instance = &instance;
    initialized = true;
    std::printf("Overlay: %s\n", SettingsMenuEnabled()
                    ? "menu ready (Insert or R3+L2)"
                    : "settings menu disabled; system dialogs and screenshots available");
}

void UpdateTextInput(SDL_Window* window) {
    bool want = false;
    {
        std::scoped_lock lock{imgui_mutex};
        want = initialized && menu_open && ImGui::GetIO().WantTextInput;
    }
    if (want != SDL_TextInputActive(window)) {
        if (want) {
            SDL_StartTextInput(window);
        } else {
            SDL_StopTextInput(window);
        }
    }
}

// imgui_mutex held. The backend frees a texture some frames after its last use.
void RetireChoiceTextures() {
    for (ImTextureData* tex : choice_textures) {
        if (tex) {
            tex->WantDestroyNextFrame = true;
            choice_retired.push_back(tex);
        }
    }
    choice_textures.clear();
    choice_pictures.clear();
    choice_retiring = !choice_retired.empty();
}

// imgui_mutex held, before NewFrame: new pictures become textures, destroyed ones are freed.
void UpdateChoiceTextures() {
    if (!choice_pictures.empty()) {
        choice_textures.assign(choice_pictures.size(), nullptr);
        for (size_t i = 0; i < choice_pictures.size(); ++i) {
            const Ps4Png::Image& picture = choice_pictures[i];
            if (picture.rgba.empty()) {
                continue;
            }
            ImTextureData* tex = IM_NEW(ImTextureData)();
            tex->Create(ImTextureFormat_RGBA32, picture.width, picture.height);
            std::memcpy(tex->GetPixels(), picture.rgba.data(), picture.rgba.size());
            ImGui::RegisterUserTexture(tex);
            choice_textures[i] = tex;
        }
        choice_pictures.clear();
    }
    std::erase_if(choice_retired, [](ImTextureData* tex) {
        if (tex->Status != ImTextureStatus_Destroyed) {
            return false;
        }
        ImGui::UnregisterUserTexture(tex);
        IM_DELETE(tex);
        return true;
    });
    choice_retiring = !choice_retired.empty();
}

// imgui_mutex held, before NewFrame: the framing previews become textures once, the first time
// the row's panel asks for them; they stay for the session (two 384x216 RGBA pictures).
void UpdateFramingTextures() {
    if (!framing_wanted || framing_failed || framing_textures[0]) {
        return;
    }
    const unsigned char* const data[2] = {Ps4FramingPreview::kOriginal, Ps4FramingPreview::kVertPlus};
    const size_t sizes[2] = {Ps4FramingPreview::kOriginalSize, Ps4FramingPreview::kVertPlusSize};
    Ps4Png::Image pictures[2];
    for (int i = 0; i < 2; ++i) {
        if (!Ps4Png::DecodeRgba(data[i], sizes[i], pictures[i])) {
            framing_failed = true;
            std::printf("Overlay: framing preview %d could not be decoded\n", i);
            return;
        }
    }
    for (int i = 0; i < 2; ++i) {
        ImTextureData* tex = IM_NEW(ImTextureData)();
        tex->Create(ImTextureFormat_RGBA32, pictures[i].width, pictures[i].height);
        std::memcpy(tex->GetPixels(), pictures[i].rgba.data(), pictures[i].rgba.size());
        ImGui::RegisterUserTexture(tex);
        framing_textures[i] = tex;
    }
}

// imgui_mutex held, before NewFrame: the header emblem becomes a texture once and stays for the
// session, like the framing previews. No file means a text-only header.
void UpdateEmblemTexture() {
    if (emblem_tried) {
        return;
    }
    emblem_tried = true;
    const char* path = std::getenv("ORDER1886_MENU_EMBLEM");
    Ps4Png::Image picture;
    if (!path || !*path || !Ps4Png::LoadRgba(path, picture) || picture.rgba.empty() || picture.width > 1024 ||
        picture.height > 1024) {
        return;
    }
    ImTextureData* tex = IM_NEW(ImTextureData)();
    tex->Create(ImTextureFormat_RGBA32, picture.width, picture.height);
    std::memcpy(tex->GetPixels(), picture.rgba.data(), picture.rgba.size());
    ImGui::RegisterUserTexture(tex);
    emblem_texture = tex;
}

// The save list takes the keys and buttons that move and confirm; the rest stays with the game
// (held neutral by CapturesInput).
bool HandleChoiceEvent(const SDL_Event& event) {
    int move = 0, finish = 0; // finish: 1 accept, 2 cancel
    if (event.type == SDL_EVENT_KEY_DOWN) {
        const SDL_Keycode key = event.key.key;
        move = key == SDLK_UP || key == SDLK_W ? -1 : key == SDLK_DOWN || key == SDLK_S ? 1 : 0;
        finish = key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE ? 1
                 : key == SDLK_ESCAPE || key == SDLK_BACKSPACE                   ? 2
                                                                                 : 0;
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        const u8 button = event.gbutton.button;
        move = button == SDL_GAMEPAD_BUTTON_DPAD_UP ? -1 : button == SDL_GAMEPAD_BUTTON_DPAD_DOWN ? 1 : 0;
        finish = button == SDL_GAMEPAD_BUTTON_SOUTH ? 1 : button == SDL_GAMEPAD_BUTTON_EAST ? 2 : 0;
    } else {
        return event.type == SDL_EVENT_KEY_UP || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP;
    }
    const int count = int(choice_items.size());
    if (move && count) {
        choice_index = (choice_index + move + count) % count;
    }
    if (finish) {
        choice_result = finish == 1 && count ? choice_index : -2;
        choice_active = false;
        RetireChoiceTextures();
    }
    return true;
}

bool HandleEvent(const SDL_Event& event) {
    std::scoped_lock lock{imgui_mutex};
    if (!initialized) {
        return false;
    }
    if (choice_active && !menu_open) {
        return HandleChoiceEvent(event);
    }
    NotePromptInput(event);
    ImGuiIO& io = ImGui::GetIO();
    const bool is_open = menu_open;
    const bool settings_menu_enabled = SettingsMenuEnabled();
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: {
        const bool down = event.type == SDL_EVENT_KEY_DOWN;
        // v0.2.73 (Issue #27) diagnostics (F7/F8/F10): player-facing artifact capture marks.
        // Consumed here; never forwarded to the guest, and independent of the F1 settings menu.
        // The Debugging tab buttons invoke exactly these same requests.
        if (down && !event.key.repeat) {
            using Vulkan::ArtifactCapture::Mark;
            if (event.key.key == SDLK_F7) {
                Menu::DebugCaptureRequest(Mark::Artifact, "Visual issue marked. Diagnostic capture requested.");
                return true;
            }
            if (event.key.key == SDLK_F8) {
                Menu::DebugCaptureRequest(Mark::Clean, "Clean reference marked. Diagnostic capture requested.");
                return true;
            }
            if (event.key.key == SDLK_F10) {
                Menu::DebugCaptureRequest(Mark::Now, "Diagnostic capture requested.");
                return true;
            }
        }
        if (event.key.key == SDLK_F9) {
            if (down && !event.key.repeat) {
                auto& settings = Ps4Settings::Get();
                settings.show_fps = !settings.show_fps.load();
            }
            return true;
        }
        static const bool capture_key = [] {
            const char* env = std::getenv("ORDER1886_FRAME_CAPTURE_KEY");
            return env && *env == '1';
        }();
        if (event.key.key == SDLK_F12) {
            if (down && !event.key.repeat) {
                VideoCore::RequestScreenshot(VideoCore::ScreenshotRequest::GameOnly);
            }
            return true;
        }
        if (down && !event.key.repeat && capture_key && event.key.key == SDLK_F11) {
            Vulkan::FrameCapture::Request();
            return true;
        }
        // F1 (and Insert) open and close the menu; Esc closes it.
        const bool toggle_key = event.key.key == SDLK_F1 || event.key.key == SDLK_INSERT;
        if (settings_menu_enabled && down && !event.key.repeat &&
            (toggle_key || (is_open && event.key.key == SDLK_ESCAPE))) {
            SetOpen(toggle_key ? !is_open : false);
            return true;
        }
        if (!is_open) {
            return false;
        }
        io.AddKeyEvent(ImGuiMod_Ctrl, (event.key.mod & SDL_KMOD_CTRL) != 0);
        io.AddKeyEvent(ImGuiMod_Shift, (event.key.mod & SDL_KMOD_SHIFT) != 0);
        io.AddKeyEvent(ImGuiMod_Alt, (event.key.mod & SDL_KMOD_ALT) != 0);
        if (const ImGuiKey key = KeyFromSdl(event.key.key); key != ImGuiKey_None) {
            io.AddKeyEvent(key, down);
        }
        return true;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: {
        const bool down = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        const u8 button = event.gbutton.button;
        // R3+L2 opens the optional host settings menu.
        if (button == SDL_GAMEPAD_BUTTON_RIGHT_STICK) {
            r3_down = down;
            if (settings_menu_enabled && down && l2_down) {
                SetOpen(!is_open);
                return true;
            }
        }
        if (!is_open) {
            return false;
        }
        if (const ImGuiKey key = KeyFromGamepad(button); key != ImGuiKey_None) {
            io.AddKeyEvent(key, down);
        }
        return true;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) {
            const bool down = event.gaxis.value > 16000;
            if (settings_menu_enabled && down && !l2_down && r3_down) {
                l2_down = true;
                SetOpen(!is_open);
                return true;
            }
            l2_down = down;
        }
        return false;
    }
    case SDL_EVENT_TEXT_INPUT: {
        // Typed characters (Ctrl+click on a slider, a text field): key events alone erase but
        // do not type. SDL sends them while text input is on (UpdateTextInput).
        if (!is_open) {
            return false;
        }
        io.AddInputCharactersUTF8(event.text.text);
        return true;
    }
    case SDL_EVENT_MOUSE_MOTION: {
        if (!is_open) {
            return false;
        }
        const float density = PixelDensity(event.motion.windowID);
        io.AddMousePosEvent(event.motion.x * density, event.motion.y * density);
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (!is_open) {
            return false;
        }
        const int button = event.button.button == SDL_BUTTON_LEFT    ? 0
                           : event.button.button == SDL_BUTTON_RIGHT  ? 1
                           : event.button.button == SDL_BUTTON_MIDDLE ? 2
                                                                      : -1;
        if (button >= 0) {
            io.AddMouseButtonEvent(button, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        }
        return true;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (!is_open) {
            return false;
        }
        io.AddMouseWheelEvent(event.wheel.x, event.wheel.y);
        return true;
    default:
        return false;
    }
}

// After "Apply and restart", the new options are kept once the game has shown about ten
// seconds of frames after loading (run.py restores the previous ones otherwise).
void ConfirmRestart() {
    static u32 frames = 0;
    auto& s = Ps4Settings::Get();
    if (!s.restart_unconfirmed || loading || ++frames < 600) {
        return;
    }
    s.restart_unconfirmed = false;
    Ps4Settings::Save();
    std::puts("Settings: graphics options confirmed after restart");
}

void SaveChangedSettings() {
    if (dirty.exchange(false)) {
        Ps4Settings::Save();
        std::puts("Settings: menu changes saved on exit");
    }
}

void SetBackgroundLoading(u32 done, u32 total) {
    background_done = done;
    background_total = total;
}

void SetLoading(bool active, u32 done, u32 total) {
    loading_done = done;
    loading_total = total;
    loading = active;
}

bool Visible() {
    const auto& s = Ps4Settings::Get();
    return initialized && (loading || background_total || menu_open || text_entry_active || choice_active ||
                           choice_retiring || s.show_fps || NoticeActive());
}

bool CapturesInput() {
    return menu_open || text_entry_active || choice_active;
}

void BeginChoice(const std::string& title, const std::vector<std::string>& items,
                 std::vector<Ps4Png::Image> pictures, int focus) {
    std::scoped_lock lock{imgui_mutex};
    RetireChoiceTextures();
    choice_pictures = std::move(pictures);
    choice_pictures.resize(items.size());
    choice_title = title;
    choice_items = items;
    choice_index = focus >= 0 && focus < int(items.size()) ? focus : 0;
    choice_result = -1;
    choice_active = true;
}

int PollChoice() {
    return choice_result;
}

void SetTextEntry(bool active, const std::string& prompt, const std::string& text) {
    std::scoped_lock lock{imgui_mutex};
    text_entry_active = active;
    text_entry_prompt = prompt;
    text_entry_text = text;
}

namespace {
/// HDR10 swapchain (#66): the overlay draws straight into PQ-encoded pixels, so its sRGB vertex
/// colours are re-encoded as PQ at paper white (0: SDR swapchain, colours unchanged).
float hdr_paper_white = 0.0f;
std::array<u8, 256> hdr_lut{};

void EncodeDrawDataPq(ImDrawData* data) {
    if (!data) {
        return;
    }
    for (int n = 0; n < data->CmdListsCount; ++n) {
        for (ImDrawVert& v : data->CmdLists[n]->VtxBuffer) {
            const u32 c = v.col;
            v.col = (c & 0xFF000000u) | (u32(hdr_lut[(c >> 16) & 0xFF]) << 16) |
                    (u32(hdr_lut[(c >> 8) & 0xFF]) << 8) | u32(hdr_lut[c & 0xFF]);
        }
    }
}
} // namespace

void SetHdrPaperWhite(float nits) {
    if (nits == hdr_paper_white) {
        return;
    }
    hdr_paper_white = nits;
    if (nits <= 0.0f) {
        return;
    }
    for (int i = 0; i < 256; ++i) {
        const float s = float(i) / 255.0f;
        const float linear = s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
        const float y = std::pow(linear * nits / 10000.0f, 0.1593017578125f);
        const float pq = std::pow((0.8359375f + 18.8515625f * y) / (1.0f + 18.6875f * y), 78.84375f);
        hdr_lut[i] = u8(std::clamp(pq * 255.0f + 0.5f, 0.0f, 255.0f));
    }
}

void Render(vk::CommandBuffer cmdbuf, vk::ImageView view, vk::Extent2D extent) {
    // ImGui needs a UI delta even when no presentation sample exists yet.
    const auto now = std::chrono::steady_clock::now();
    const float ms = std::chrono::duration<float, std::milli>(now - last_ui_frame).count();
    last_ui_frame = now;
    ConfirmRestart();
    Menu::EnforceFrameRate();
    if (!Visible()) {
        return;
    }
    std::scoped_lock lock{imgui_mutex};
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(float(extent.width), float(extent.height));
    io.DeltaTime = ms > 0.0f && ms < 1000.0f ? ms / 1000.0f : 1.0f / 60.0f;
    // UI scale follows the display height (1080p = 1).
    const float scale = std::max(float(extent.height) / 1080.0f, 0.75f);
    if (std::abs(scale - base_scale) > 0.01f) {
        ImGuiStyle& style = ImGui::GetStyle();
        style.ScaleAllSizes(scale / base_scale);
        style.FontScaleMain = scale;
        base_scale = scale;
    }

    UpdateChoiceTextures();
    UpdateFramingTextures();
    UpdateEmblemTexture();
    ImGui_ImplVulkan_NewFrame();
    ImGui::NewFrame();
    if (loading) {
        LoadingScreen();
    }

    if (Ps4Settings::Get().show_fps && !menu_open) {
        FpsCounter();
    }
    if (NoticeActive()) {
        Notice();
    }

    if (background_total && !loading && !menu_open) {
        BackgroundLoading();
    }
    if (text_entry_active) {
        TextEntryBox();
    }
    if (choice_active && !menu_open) {
        ChoiceBox();
    }
    if (menu_open) {
        Menu::Draw();
    }
    ImGui::Render();
    if (hdr_paper_white > 0.0f) {
        EncodeDrawDataPq(ImGui::GetDrawData());
    }

    const vk::RenderingAttachmentInfo attachment{
        .imageView = view,
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eLoad,
        .storeOp = vk::AttachmentStoreOp::eStore,
    };
    cmdbuf.beginRendering(vk::RenderingInfo{
        .renderArea = {{0, 0}, extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &attachment,
    });
    {
        // Font atlas uploads submit to the graphics queue themselves.
        std::scoped_lock submit_lock{Vulkan::Scheduler::submit_mutex};
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmdbuf);
    }
    cmdbuf.endRendering();
}

} // namespace Ps4Overlay
