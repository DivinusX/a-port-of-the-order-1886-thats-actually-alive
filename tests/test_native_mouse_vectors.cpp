// SPDX-License-Identifier: GPL-2.0-or-later
// Shared deterministic mouse vectors (Issue #109, native mouse research).
//
// One generator, one expected file (tests/data/native_mouse_vectors_v1.txt), identical on Linux and
// Windows: every vector feeds the production Ps4Mouse::Input (gpu/shim/ps4_mouse.h) a fixed event
// sequence and records the guest-visible sample after each update. Any platform difference in the
// shipped transfer (libm, float conversion, clamping) shows up as a mismatch here, not in a gameplay
// session. Usage:
//   native-mouse-vectors-test <expected file>           compare (exit 1 on the first mismatch)
//   native-mouse-vectors-test <expected file> --write   regenerate after an intended change
// The vectors pin today's legacy speed->stick path; the native accumulator (NM-4) adds its own
// vectors to the same file format instead of a second suite.
#include <cinttypes>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "ps4_mouse.h"

namespace {

struct Event { double t; float dx, dy; int button; bool down; bool update; };
struct Vector { std::string id; int sensitivity; bool invert; Ps4Mouse::Tuning tuning; std::vector<Event> events; };

// Deterministic 32-bit LCG (Numerical Recipes constants): same sequence on every host.
struct Lcg {
    std::uint32_t s;
    std::uint32_t next() { return s = s * 1664525u + 1013904223u; }
    int range(int lo, int hi) { return lo + int(next() % std::uint32_t(hi - lo + 1)); }
};

void constant(std::vector<Event>& e, double rate_hz, double update_hz, double seconds, float counts_per_s_x,
              float counts_per_s_y) {
    // Mouse reports at rate_hz carrying integer counts (Bresenham-style remainder), updates at update_hz.
    const int reports = int(std::lround(seconds * rate_hz));
    const int updates = int(std::lround(seconds * update_hz));
    double acc_x = 0, acc_y = 0;
    int r = 1, u = 1;
    while (r <= reports || u <= updates) {
        const double tr = r <= reports ? r / rate_hz : 1e9, tu = u <= updates ? u / update_hz : 1e9;
        if (tr <= tu) {
            acc_x += counts_per_s_x / rate_hz;
            acc_y += counts_per_s_y / rate_hz;
            const float cx = float(std::trunc(acc_x)), cy = float(std::trunc(acc_y));
            acc_x -= cx;
            acc_y -= cy;
            e.push_back({tr, cx, cy, 0, false, false});
            ++r;
        } else {
            e.push_back({tu, 0, 0, 0, false, true});
            ++u;
        }
    }
}

std::vector<Vector> vectors() {
    std::vector<Vector> v;
    const Ps4Mouse::Tuning shipped{};
    const Ps4Mouse::Tuning neutral{16, 0, 1, 1};
    for (int sens : {10, 100, 500})
        for (float speed : {50.0f, 200.0f, 657.0f, 2000.0f}) {
            Vector x{"const_s" + std::to_string(sens) + "_c" + std::to_string(int(speed)), sens, false, shipped, {}};
            constant(x.events, 1000, 60, 0.5, speed, -speed / 2);
            v.push_back(x);
        }
    for (double hz : {30.0, 60.0, 144.0, 240.0}) {
        Vector x{"rate_u" + std::to_string(int(hz)), 100, false, shipped, {}};
        constant(x.events, 1000, hz, 0.5, 300, 0);
        v.push_back(x);
    }
    for (int n : {1, 5, 20, 200, 2000}) { // flick: n counts within 10 ms, then rest
        Vector x{"flick_n" + std::to_string(n), 100, false, shipped, {}};
        for (int i = 0; i < 10; ++i) x.events.push_back({0.001 * (i + 0.5), float(n) / 10, 0, 0, false, false});
        for (int i = 1; i <= 6; ++i) x.events.push_back({i / 60.0, 0, 0, 0, false, true});
        v.push_back(x);
    }
    { // invert, buttons, neutral tuning
        Vector x{"invert_buttons", 100, true, neutral, {}};
        x.events.push_back({0.001, 0, 0, 1, true, false});
        constant(x.events, 500, 60, 0.25, 120, 240);
        x.events.push_back({0.26, 0, 0, 1, false, false});
        x.events.push_back({0.27, 0, 0, 3, true, false});
        x.events.push_back({0.28, 0, 0, 0, false, true});
        v.push_back(x);
    }
    { // pseudo-random jitter around rest and reversals
        Vector x{"jitter_lcg", 200, false, shipped, {}};
        Lcg g{0x1886u};
        double t = 0;
        for (int i = 0; i < 400; ++i) {
            t += 0.00025 * g.range(1, 8);
            if (g.range(0, 5) == 0) x.events.push_back({t, 0, 0, 0, false, true});
            else x.events.push_back({t, float(g.range(-6, 6)), float(g.range(-6, 6)), 0, false, false});
        }
        v.push_back(x);
    }
    return v;
}

std::vector<std::string> run(const Vector& vec) {
    Ps4Mouse::Input input;
    input.SetTuning(vec.tuning);
    input.Capture(true, 0);
    std::vector<std::string> out;
    std::uint32_t buttons = 0;
    int step = 0;
    for (const auto& e : vec.events) {
        if (e.button) {
            const std::uint32_t mask = std::uint32_t(e.button);
            buttons = e.down ? (buttons | mask) : (buttons & ~mask);
            input.Button(mask, e.down);
        } else if (e.update) {
            input.Update(e.t, vec.sensitivity, vec.invert);
            const auto s = input.Sample();
            char line[96];
            std::snprintf(line, sizeof line, "%s %d %u %u %" PRIu32, vec.id.c_str(), step++, unsigned(s.x), unsigned(s.y),
                          std::uint32_t(s.buttons));
            out.emplace_back(line);
        } else {
            input.Motion(e.dx, e.dy);
        }
    }
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <expected file> [--write]\n", argv[0]);
        return 2;
    }
    std::vector<std::string> actual;
    for (const auto& vec : vectors())
        for (auto& line : run(vec)) actual.push_back(std::move(line));
    std::uint64_t digest = 1469598103934665603ull; // FNV-1a over every line, printed for cross-host comparison
    for (const auto& line : actual)
        for (unsigned char c : line + "\n") digest = (digest ^ c) * 1099511628211ull;
    if (argc > 2 && std::strcmp(argv[2], "--write") == 0) {
        std::FILE* f = std::fopen(argv[1], "wb");
        if (!f) return 2;
        std::fputs("# native mouse vectors v1: <vector> <update> <x> <y> <buttons> (gpu/shim/ps4_mouse.h)\n", f);
        for (const auto& line : actual) std::fprintf(f, "%s\n", line.c_str());
        std::fclose(f);
        std::printf("wrote %zu samples, digest %016" PRIx64 "\n", actual.size(), digest);
        return 0;
    }
    std::FILE* f = std::fopen(argv[1], "rb");
    if (!f) {
        std::fprintf(stderr, "cannot open %s\n", argv[1]);
        return 2;
    }
    std::vector<std::string> expected;
    char buf[256];
    while (std::fgets(buf, sizeof buf, f)) {
        std::string s(buf);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (!s.empty() && s[0] != '#') expected.push_back(s);
    }
    std::fclose(f);
    for (std::size_t i = 0; i < actual.size() || i < expected.size(); ++i) {
        const std::string a = i < actual.size() ? actual[i] : "<missing>", e = i < expected.size() ? expected[i] : "<missing>";
        if (a != e) {
            std::fprintf(stderr, "FAIL: sample %zu: expected '%s', got '%s'\n", i, e.c_str(), a.c_str());
            return 1;
        }
    }
    std::printf("PASS: %zu native mouse vector samples identical to %s (digest %016" PRIx64 ")\n", actual.size(), argv[1],
                digest);
    return 0;
}
