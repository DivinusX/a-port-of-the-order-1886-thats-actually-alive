// SPDX-License-Identifier: GPL-2.0-or-later
// NM-5C: transfer system-cursor input to the original menu. The presenter supplies the actual
// blit bounds; the window supplies positions in logical window fractions (DPI independent).
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

namespace Ps4MenuPointer {

inline constexpr float kBandRatio = 12.0f / 5.0f;

struct Stage {
    float x{}, y{};
    bool inside{};
};

struct Viewport {
    int win_w{}, win_h{}, left{}, top{}, right{}, bottom{}, source_top{}, source_bottom{}, band_top{}, band_height{};
    bool operator==(const Viewport&) const = default;

    Stage Map(float x, float y) const {
        if (band_height <= 0 || right <= left || bottom <= top) return {};
        const float nx = (x * win_w - left) / (right - left);
        const float ny = (y * win_h - top) / (bottom - top);
        const float band_y = (source_top - band_top + ny * (source_bottom - source_top)) / band_height;
        return {nx * 1920.0f, band_y * 800.0f,
                nx >= 0 && nx < 1 && ny >= 0 && ny < 1 && band_y >= 0 && band_y < 1};
    }
};

class Pointer {
public:
    int Menu() const { return menu_.load(std::memory_order_acquire); }

    void SetMenu(int menu) {
        std::scoped_lock lock{mutex_};
        Clear();
        armed_ = false;
        menu_.store(menu, std::memory_order_release);
    }

    void Arm(int menu, bool armed) {
        std::scoped_lock lock{mutex_};
        if (Menu() != menu) return;
        if (armed_ != armed) Clear();
        armed_ = armed;
    }

    void SetViewport(Viewport viewport) {
        std::scoped_lock lock{mutex_};
        if (viewport_ == viewport) return;
        Clear();
        viewport_ = viewport;
    }

    void Move(int menu, float x, float y) {
        std::scoped_lock lock{mutex_};
        if (!armed_ || Menu() != menu) return;
        if (x != x_ || y != y_) left_ = false; // never retarget an earlier click
        x_ = x;
        y_ = y;
        moved_ = true;
    }

    void Click(int menu, float x, float y, bool left) {
        std::scoped_lock lock{mutex_};
        if (!armed_ || Menu() != menu) return;
        x_ = x;
        y_ = y;
        left_ = left;
        right_ |= !left;
    }

    void Wheel(int menu, float x, float y, float delta) {
        std::scoped_lock lock{mutex_};
        if (!armed_ || Menu() != menu || !std::isfinite(delta)) return;
        if (x != x_ || y != y_) left_ = false;
        x_ = x;
        y_ = y;
        wheel_ = std::clamp(wheel_ + delta, -16.0f, 16.0f);
    }

    struct Taken {
        Stage stage;
        bool moved{}, left{}, right{};
        int wheel{};
    };

    Taken Take() {
        std::scoped_lock lock{mutex_};
        if (!armed_) return {};
        const int notches = static_cast<int>(wheel_);
        const Taken taken{viewport_.Map(x_, y_), moved_, left_, right_, notches};
        moved_ = left_ = right_ = false;
        wheel_ -= notches;
        return taken;
    }

    void Discard() {
        std::scoped_lock lock{mutex_};
        Clear();
    }

private:
    void Clear() {
        x_ = y_ = -1;
        moved_ = left_ = right_ = false;
        wheel_ = 0;
    }

    std::atomic<int> menu_{0};
    std::mutex mutex_;
    Viewport viewport_;
    float x_{-1}, y_{-1}, wheel_{};
    bool armed_{}, moved_{}, left_{}, right_{};
};

inline Pointer pointer;

} // namespace Ps4MenuPointer
