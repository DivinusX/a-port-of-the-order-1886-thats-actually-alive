// SDL3 window for the Vulkan swapchain (X11 or Wayland).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <SDL3/SDL.h>
#include "common/assert.h"
#include "common/logging/log.h"
#include "sdl_window.h"
#include "ps4_overlay.h"
#include "ps4_graphics.h"
#include "ps4_settings.h"
#include "ps4_mouse.h"
#include "ps4_native_mouse.h"
#include "ps4_menu_pointer.h"
extern "C" {
#include "../../src/runtime_menu.h"
}

namespace Frontend {

WindowSDL::WindowSDL(s32 width_, s32 height_, const char* title) : width{width_}, height{height_} {
    // Gamepads are sampled by runtime_pad.c; their events are pumped here with the window's.
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        UNREACHABLE_MSG("Failed to initialize SDL video: {}", SDL_GetError());
    }
    const char* driver = SDL_GetCurrentVideoDriver();
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width_);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height_);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_VULKAN_BOOLEAN, true);
    // Wayland window units are logical. Request a native-density Vulkan drawable rather
    // than leaving the compositor to enlarge the lower-resolution buffer.
    if (driver && std::strcmp(driver, "wayland") == 0) {
        SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);
    }
    base_title = title;
    window = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);
    ASSERT_MSG(window, "Failed to create window: {}", SDL_GetError());
    mouse_focused = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    // the game's own icon (run.py converts sce_sys/icon0.png to BMP, SDL's built-in format).
    if (const char* icon_path = std::getenv("ORDER1886_WINDOW_ICON")) {
        if (SDL_Surface* icon = SDL_LoadBMP(icon_path)) {
            SDL_SetWindowIcon(window, icon);
            SDL_DestroySurface(icon);
        }
    }

    const SDL_PropertiesID wp = SDL_GetWindowProperties(window);
#ifdef _WIN32
    if (driver && !std::strcmp(driver, "windows")) {
        window_info.type = WindowSystemType::Windows;
        window_info.render_surface = SDL_GetPointerProperty(wp, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    } else
#endif
    if (driver && !std::strcmp(driver, "x11")) {
        window_info.type = WindowSystemType::X11;
        window_info.display_connection = SDL_GetPointerProperty(wp, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
        window_info.render_surface = reinterpret_cast<void*>(SDL_GetNumberProperty(wp, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
    } else if (driver && !std::strcmp(driver, "wayland")) {
        window_info.type = WindowSystemType::Wayland;
        window_info.display_connection = SDL_GetPointerProperty(wp, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
        window_info.render_surface = SDL_GetPointerProperty(wp, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
    } else {
        UNREACHABLE_MSG("Unsupported SDL video driver {}", driver ? driver : "(none)");
    }
    // ORDER1886_FULLSCREEN=1 (older launchers) still asks for fullscreen.
    if (const char* fullscreen = std::getenv("ORDER1886_FULLSCREEN"); fullscreen && fullscreen[0] == '1' &&
        Ps4Settings::Get().display_mode == Ps4Graphics::Windowed) {
        Ps4Settings::Get().display_mode = Ps4Graphics::Borderless;
    }
    ApplyDisplayMode(Ps4Settings::Get().display_mode);
    // Start visible until the window thread has a focused gameplay capture.
    SDL_ShowCursor();
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    width = w;
    height = h;
    LOG_INFO(Frontend, "Window {}x{} on {}", w, h, driver);
}

// Wayland has compositor fullscreen, not a display mode switch. Giving SDL an explicit
// desktop mode there simulates exclusive mode at the logical size, defeating native density.
void WindowSDL::ApplyDisplayMode(int mode) {
    display_mode = mode;
    if (mode == Ps4Graphics::Windowed) {
        SDL_SetWindowFullscreen(window, false);
    } else {
        const SDL_DisplayMode* desktop = mode == Ps4Graphics::Fullscreen &&
                                                window_info.type != WindowSystemType::Wayland
            ? SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window)) : nullptr;
        if (!SDL_SetWindowFullscreenMode(window, desktop)) {
            LOG_WARNING(Frontend, "Fullscreen mode: {}", SDL_GetError());
        }
        SDL_SetWindowFullscreen(window, true);
    }
    SDL_SyncWindow(window);
    std::printf("Window: %s\n", Ps4Graphics::DisplayModeNames[mode]);
    if (const char* trace = std::getenv("ORDER1886_MENU_TRACE"); trace && *trace) {
        int logical_w{}, logical_h{}, pixel_w{}, pixel_h{};
        SDL_GetWindowSize(window, &logical_w, &logical_h);
        SDL_GetWindowSizeInPixels(window, &pixel_w, &pixel_h);
        std::printf("Window: driver=%s fullscreen=%d explicit_mode=%d logical=%dx%d drawable=%dx%d density=%.3f\n",
                    SDL_GetCurrentVideoDriver(), (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0,
                    SDL_GetWindowFullscreenMode(window) != nullptr, logical_w, logical_h, pixel_w, pixel_h,
                    SDL_GetWindowPixelDensity(window));
        std::fflush(stdout);
    }
}

WindowSDL::~WindowSDL() {
    Ps4Mouse::input.Capture(false, SDL_GetTicksNS() * 1e-9);
    SDL_SetWindowRelativeMouseMode(window, false);
    SDL_ShowCursor();
    SDL_DestroyWindow(window);
}

void WindowSDL::BeginTextInput(const std::string& initial, const std::string& prompt) {
    std::scoped_lock lock{text_mutex};
    text = initial;
    text_prompt = prompt;
    text_state = 0;
    text_requested = true;
}

int WindowSDL::PollTextInput(std::string& out) {
    std::scoped_lock lock{text_mutex};
    out = text;
    return text_state;
}

void WindowSDL::UpdateTextTitle() {
    const std::string title = text_active ? base_title + " \u2014 " + text_prompt + ": " + text + "_  (Enter = OK, Esc = cancel)"
                                          : base_title;
    SDL_SetWindowTitle(window, title.c_str());
    Ps4Overlay::SetTextEntry(text_active, text_prompt, text);
}

// Only the verified native mode routes original menus to the system cursor.
static Ps4MenuPointer::Pointer::Page PointerPage() {
    return Ps4NativeMouse::adapter_live.load(std::memory_order_acquire) ? Ps4MenuPointer::pointer.Current() : 0;
}

void WindowSDL::UpdateMouseCapture() {
    const auto page = PointerPage();
    const int menu = Ps4MenuPointer::Pointer::Id(page);
    const bool page_changed = pointer_page != page;
    pointer_page = page;
    const bool blocked = text_active || Ps4Overlay::CapturesInput();
    const bool input_focus = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    const bool wanted = Ps4Mouse::WantsCapture(Ps4Settings::Get().mouse_look, mouse_released,
        blocked || menu, mouse_focused, input_focus);
    bool relative = SDL_GetWindowRelativeMouseMode(window);
    const bool capture_changed = wanted != mouse_captured || relative != wanted;
    if (capture_changed) {
        const bool applied = SDL_SetWindowRelativeMouseMode(window, wanted);
        if (!applied) {
            LOG_WARNING(Frontend, "Mouse capture failed: {}. Press F6 to retry.", SDL_GetError());
            mouse_released = true;
        }
        relative = SDL_GetWindowRelativeMouseMode(window);
        mouse_captured = applied && wanted && relative;
        Ps4Mouse::input.Capture(mouse_captured, SDL_GetTicksNS() * 1e-9);
    } else if (page_changed && mouse_captured) {
        // The menu opened and closed between polls: reset even if SDL stayed relative.
        const double now = SDL_GetTicksNS() * 1e-9;
        Ps4Mouse::input.Capture(false, now);
        Ps4Mouse::input.Capture(true, now);
        Ps4NativeMouse::accumulator.SetArmed(false);
    }
    if (page_changed || capture_changed) mouse_route_changed = SDL_GetTicksNS();
    const bool absolute = menu && !relative && !blocked && mouse_focused && input_focus;
    if (menu) Ps4MenuPointer::pointer.Arm(page, absolute);

    // Relative mode and SDL's cursor visibility flag are independent.
    const bool cursor_changed = SDL_CursorVisible() == mouse_captured;
    if (cursor_changed) {
        if (mouse_captured) SDL_HideCursor();
        else SDL_ShowCursor();
    }
    UpdateNativeMouse();
    if (page_changed || capture_changed || cursor_changed) {
        if (const char* trace = std::getenv("ORDER1886_MENU_TRACE"); trace && *trace) {
            std::printf("Window: mouse capture requested=%d actual=%d cursor_visible=%d native_armed=%d "
                        "menu=%d absolute=%d f1_or_text=%d focus=%d released=%d\n", wanted, relative,
                        SDL_CursorVisible(), Ps4NativeMouse::accumulator.Armed(), menu, absolute, blocked,
                        mouse_focused && input_focus, mouse_released);
            std::fflush(stdout);
        }
    }
}

// Native mouse camera (NM-4): armed only while the runtime's verified adapter is live and the
// mouse is captured for the game (not released, not in the F1 menu, window focused). Every
// disarm discards pending motion, so nothing is replayed after a menu or a focus change.
void WindowSDL::UpdateNativeMouse() {
    Ps4NativeMouse::accumulator.SetArmed(mouse_captured &&
        (Ps4NativeMouse::adapter_live.load(std::memory_order_acquire) ||
         Ps4NativeMouse::observe.load(std::memory_order_acquire)) && !Ps4Overlay::CapturesInput());
}

// Developer measurement hook (NM-4): ORDER1886_NATIVE_MOUSE_INJECT=<file> holds lines "polls dx dy";
// the file is taken whole when it appears (then renamed to <file>.consumed-N), then each window poll feeds (dx, dy) counts through
// the same entry points as an SDL relative motion event, so the legacy stick path and the native
// camera path receive identical synthetic input. Inert unless the variable is set.
static void InjectScriptedMotion(bool captured) {
    static const char* path = std::getenv("ORDER1886_NATIVE_MOUSE_INJECT");
    static int polls_left;
    static float step_x, step_y;
    struct Segment { int polls; float dx, dy; };
    static std::vector<Segment> queue;
    if (!path || !*path) return;
    if (polls_left == 0 && queue.empty()) {
        if (FILE* f = std::fopen(path, "r")) {
            Segment seg{};
            while (std::fscanf(f, "%d %f %f", &seg.polls, &seg.dx, &seg.dy) == 3)
                if (seg.polls > 0 && seg.polls <= 100000) queue.push_back(seg);
            std::fclose(f);
            // Keep the consumed script (renamed, never deleted) so a run's input stays on record.
            static unsigned consumed;
            const std::string kept = std::string(path) + ".consumed-" + std::to_string(++consumed);
            std::rename(path, kept.c_str());
            std::reverse(queue.begin(), queue.end());
        }
    }
    if (polls_left == 0 && !queue.empty()) {
        const Segment seg = queue.back();
        queue.pop_back();
        polls_left = seg.polls; step_x = seg.dx; step_y = seg.dy;
        LOG_INFO(Frontend, "NM inject: {} polls of ({}, {}) counts, captured={} native_armed={}", seg.polls, seg.dx,
                 seg.dy, captured, Ps4NativeMouse::accumulator.Armed());
    }
    if (polls_left > 0) {
        --polls_left;
        Ps4Mouse::input.Motion(step_x, step_y);
        Ps4NativeMouse::accumulator.Motion(step_x, step_y);
    }
}

bool WindowSDL::PollEvents() {
    {
        std::scoped_lock lock{text_mutex};
        if (text_requested) { // SDL text input must be toggled from the window thread
            text_requested = false;
            text_active = true;
            SDL_StartTextInput(window);
            UpdateTextTitle();
        }
    }
    if (!text_active) {
        Ps4Overlay::UpdateTextInput(window);
    }
    if (const int mode = Ps4Settings::Get().display_mode; mode != display_mode) {
        ApplyDisplayMode(mode);
    }
    SDL_Event event;
    UpdateMouseCapture();
    const auto window_id = SDL_GetWindowID(window);
    const auto menu_point = [&](float x, float y, bool click = false) {
        int w = 0, h = 0;
        if (!SDL_GetWindowSize(window, &w, &h)) return Ps4MenuPointer::WindowFraction{};
        const auto point = Ps4MenuPointer::NormalizeWindowPoint(x, y, w, h);
        if (click) {
            if (const char* trace = std::getenv("ORDER1886_MENU_TRACE"); trace && *trace) {
                std::printf("Window: menu click menu=%d logical=(%.3f,%.3f)/%dx%d fraction=(%.6f,%.6f)\n",
                            Ps4MenuPointer::Pointer::Id(pointer_page), x, y, w, h, point.x, point.y);
                std::fflush(stdout);
            }
        }
        return point;
    };
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && !text_active &&
            !Ps4Overlay::CapturesInput() &&
            (event.key.key == SDLK_F6 || (event.key.key == SDLK_ESCAPE && mouse_captured))) {
            mouse_released = event.key.key == SDLK_ESCAPE || !mouse_released;
            UpdateMouseCapture();
            continue;
        }
        if (text_active && (event.type == SDL_EVENT_TEXT_INPUT || event.type == SDL_EVENT_KEY_DOWN)) {
            std::scoped_lock lock{text_mutex};
            if (event.type == SDL_EVENT_TEXT_INPUT) {
                text += event.text.text;
            } else if (event.key.key == SDLK_BACKSPACE && !text.empty()) {
                size_t cut = text.size() - 1; // drop one UTF-8 code point
                while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
                text.erase(cut);
            } else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER || event.key.key == SDLK_ESCAPE) {
                text_state = event.key.key == SDLK_ESCAPE ? 2 : 1;
                text_active = false;
                SDL_StopTextInput(window);
            }
            UpdateTextTitle();
            continue;
        }
        // The controller finishes the text dialog too: Cross (A) accepts, Circle (B) cancels.
        if (text_active && event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
            (event.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH ||
             event.gbutton.button == SDL_GAMEPAD_BUTTON_EAST)) {
            std::scoped_lock lock{text_mutex};
            text_state = event.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH ? 1 : 2;
            text_active = false;
            SDL_StopTextInput(window);
            UpdateTextTitle();
            continue;
        }
        const bool button = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP;
        const bool down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        const auto mask = button && event.button.windowID == window_id
            ? (event.button.button == SDL_BUTTON_LEFT ? 1u : event.button.button == SDL_BUTTON_RIGHT ? 2u : 0u)
            : 0u;
        const bool menu_owned = mask && (Ps4MenuPointer::Pointer::Id(PointerPage()) ||
                                         text_active || Ps4Overlay::CapturesInput());
        const bool fresh_down = mask && mouse_edges.Update(mask, down, event.button.clicks, menu_owned);
        if (Ps4Overlay::HandleEvent(event)) {
            UpdateMouseCapture(); // F1 can gain or lose input mid-poll.
            continue;
        }
        const bool pointer_event = event.type == SDL_EVENT_MOUSE_MOTION || button || event.type == SDL_EVENT_MOUSE_WHEEL;
        if (pointer_event) {
            if (PointerPage() != pointer_page) UpdateMouseCapture();
            // Do not deliver queued menu events to newly captured gameplay (or vice versa).
            if (event.common.timestamp < mouse_route_changed) continue;
        }
        const int pointer_menu = Ps4MenuPointer::Pointer::Id(pointer_page);
        switch (event.type) {
        case SDL_EVENT_MOUSE_MOTION:
            if (event.motion.windowID == window_id) {
                if (pointer_menu) {
                    if (!mouse_captured) Ps4MenuPointer::pointer.Move(pointer_page, menu_point(event.motion.x, event.motion.y));
                    break;
                }
                Ps4Mouse::input.Motion(event.motion.xrel, event.motion.yrel);
                Ps4NativeMouse::accumulator.Motion(event.motion.xrel, event.motion.yrel);
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (mask) {
                if (pointer_menu) {
                    // Grouped clicks may repeat a chapter arrow, never a row or confirmation.
                    const bool repeat = mask == 1 && event.button.clicks > 1;
                    if (!mouse_captured && fresh_down && (!repeat || pointer_menu == MENU_CHAPTER_SELECTION)) {
                        const auto point = menu_point(event.button.x, event.button.y, true);
                        Ps4MenuPointer::pointer.Click(pointer_page, point, mask == 1, repeat);
                    } else if (mask == 1 && !down) {
                        Ps4MenuPointer::pointer.ReleaseLeft(pointer_page);
                    }
                } else if (!down || fresh_down) {
                    Ps4Mouse::input.Button(mask, down);
                }
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            if (event.wheel.windowID == window_id && pointer_menu && !mouse_captured) {
                Ps4MenuPointer::pointer.Wheel(pointer_page, menu_point(event.wheel.mouse_x, event.wheel.mouse_y),
                    event.wheel.y * (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f));
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (event.window.windowID == SDL_GetWindowID(window)) {
                // SDL flags may already reflect a queued focus gain. Every focus-lost
                // event must still release capture and discard prior motion/buttons.
                mouse_focused = event.type == SDL_EVENT_WINDOW_FOCUS_GAINED;
                if (mouse_focused) {
                    const auto held = SDL_GetMouseState(nullptr, nullptr);
                    mouse_edges.Sync(((held & SDL_BUTTON_LMASK) ? 1u : 0u) |
                                     ((held & SDL_BUTTON_RMASK) ? 2u : 0u));
                }
                UpdateMouseCapture();
            }
            break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_RESIZED: {
            int w = 0, h = 0;
            SDL_GetWindowSizeInPixels(window, &w, &h);
            width = w;
            height = h;
            break;
        }
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            is_open = false;
            break;
        default:
            break;
        }
    }
    UpdateMouseCapture();
    InjectScriptedMotion(mouse_captured);
    Ps4Mouse::input.Update(SDL_GetTicksNS() * 1e-9,
        Ps4Settings::Get().mouse_sensitivity, Ps4Settings::Get().mouse_invert_y);
    return is_open;
}

} // namespace Frontend
