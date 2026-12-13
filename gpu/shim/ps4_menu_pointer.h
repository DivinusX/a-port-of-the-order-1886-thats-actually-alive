// SPDX-License-Identifier: GPL-2.0-or-later
// NM-5C: transfer system-cursor input to the original menu. The presenter supplies the actual
// blit bounds; the window supplies positions in logical window fractions (DPI independent).
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include "../ps4gpu.h"

namespace Ps4MenuPointer {

inline constexpr float kBandRatio = 12.0f / 5.0f;

// SDL's absolute pointer events and SDL_GetWindowSize share logical units, even when the
// Vulkan drawable is denser. Normalize once, then use the actual blit's physical bounds.
struct WindowFraction {
    float x{-1}, y{-1};
    bool operator==(const WindowFraction&) const = default;
};

inline WindowFraction NormalizeWindowPoint(float logical_x, float logical_y, int logical_w, int logical_h) {
    if (logical_w <= 0 || logical_h <= 0) return {};
    return {logical_x / logical_w, logical_y / logical_h};
}

struct Stage {
    float x{}, y{};
    bool inside{};
};

struct Viewport {
    int win_w{}, win_h{}, left{}, top{}, right{}, bottom{}, source_top{}, source_bottom{}, band_top{}, band_height{};
    bool operator==(const Viewport&) const = default;

    Stage Map(WindowFraction point) const {
        if (band_height <= 0 || right <= left || bottom <= top) return {};
        const float nx = (point.x * win_w - left) / (right - left);
        const float ny = (point.y * win_h - top) / (bottom - top);
        const float band_y = (source_top - band_top + ny * (source_bottom - source_top)) / band_height;
        return {nx * 1920.0f, band_y * 800.0f,
                nx >= 0 && nx < 1 && ny >= 0 && ny < 1 && band_y >= 0 && band_y < 1};
    }
};

class Pointer {
public:
    using Page = std::uint64_t;
    static int Id(Page page) { return static_cast<int>(static_cast<std::uint32_t>(page)); }
    Page Current() const { return page_.load(std::memory_order_acquire); }
    int Menu() const { return Id(Current()); }

    void SetMenu(int menu) {
        std::scoped_lock lock{mutex_};
        Clear();
        armed_ = false;
        constexpr Page epoch = Page{1} << 32;
        page_.store(((Current() + epoch) & ~(epoch - 1)) | static_cast<std::uint32_t>(menu),
                    std::memory_order_release);
    }

    void Arm(Page page, bool armed) {
        std::scoped_lock lock{mutex_};
        if (Current() != page) return;
        if (armed_ != armed) Clear();
        armed_ = armed;
    }

    void SetViewport(Viewport viewport) {
        std::scoped_lock lock{mutex_};
        if (viewport_ == viewport) return;
        Clear();
        viewport_ = viewport;
        if (const char* trace = std::getenv("ORDER1886_MENU_TRACE"); trace && *trace) {
            std::printf("Window: menu viewport swapchain=%dx%d dst=[%d,%d..%d,%d] src_y=[%d..%d] band_top=%d band_height=%d\n",
                        viewport.win_w, viewport.win_h, viewport.left, viewport.top, viewport.right, viewport.bottom,
                        viewport.source_top, viewport.source_bottom, viewport.band_top, viewport.band_height);
            std::fflush(stdout);
        }
    }

    void Move(Page page, WindowFraction point) {
        std::scoped_lock lock{mutex_};
        if (!armed_ || Current() != page) return;
        if (left_ && point != point_) {
            // Reject the regular click, but let a held press start a slider at its original point.
            drag_origin_ = point_;
            drag_start_ = left_ == PS4GPU_MENU_CLICK && left_held_;
            left_ = 0;
        }
        point_ = point;
        moved_ = true;
    }

    void Click(Page page, WindowFraction point, bool left, bool repeat = false) {
        std::scoped_lock lock{mutex_};
        if (!armed_ || Current() != page) return;
        point_ = point;
        left_ = !left ? 0 : repeat ? PS4GPU_MENU_REPEAT_CLICK : PS4GPU_MENU_CLICK;
        drag_start_ = false;
        if (left) left_held_ = true;
        right_ |= !left;
    }

    void ReleaseLeft(Page page) {
        std::scoped_lock lock{mutex_};
        if (Current() == page) left_held_ = drag_start_ = false;
    }

    void Wheel(Page page, WindowFraction point, float delta) {
        std::scoped_lock lock{mutex_};
        if (!armed_ || Current() != page || !std::isfinite(delta)) return;
        if (point != point_) left_ = 0;
        drag_start_ = false;
        point_ = point;
        wheel_ = std::clamp(wheel_ + delta, -16.0f, 16.0f);
    }

    struct Taken {
        Stage stage;
        bool moved{};
        int left{}; // PS4GPU_MENU_CLICK or PS4GPU_MENU_REPEAT_CLICK
        bool right{};
        int wheel{};
        bool left_held{}, reset{};
        bool drag_start{};
    };

    Taken Take() {
        std::scoped_lock lock{mutex_};
        if (!armed_) return {};
        const int notches = static_cast<int>(wheel_);
        if (drag_start_) {
            drag_start_ = false;
            const Stage origin = viewport_.Map(drag_origin_);
            if (origin.inside) {
                const Taken taken{origin, false, 0, right_, notches, true, reset_, true};
                right_ = reset_ = false;
                wheel_ -= notches;
                return taken; // next sample still sees the latest position and its motion
            }
        }
        const Taken taken{viewport_.Map(point_), moved_, left_, right_, notches, left_held_, reset_};
        moved_ = right_ = false;
        left_ = 0;
        reset_ = false;
        wheel_ -= notches;
        return taken;
    }

    void DropAccept() {
        std::scoped_lock lock{mutex_};
        left_ = 0;
        drag_start_ = false;
    }

    void Discard() {
        std::scoped_lock lock{mutex_};
        Clear();
    }

private:
    void Clear() {
        point_ = {};
        moved_ = right_ = false;
        left_ = 0;
        left_held_ = drag_start_ = false;
        reset_ = true;
        wheel_ = 0;
    }

    std::atomic<Page> page_{0};
    std::mutex mutex_;
    Viewport viewport_;
    WindowFraction point_, drag_origin_;
    float wheel_{};
    int left_{};
    bool armed_{}, moved_{}, right_{};
    bool left_held_{}, reset_{}, drag_start_{};
};

inline Pointer pointer;

} // namespace Ps4MenuPointer
