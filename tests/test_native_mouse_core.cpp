// NM-4 native mouse core (gpu/shim/ps4_native_mouse.h): production header under test.
// Deterministic: synthetic clocks and motion; identical on Linux and Windows hosts.
#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>
#include "ps4_native_mouse.h"

using namespace Ps4NativeMouse;
static int failures;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static bool near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) <= eps * (1.0 + std::fabs(b)); }

static const Settings kDefault = Settings::From(100, false);

// Primes the consumer so the next take is not "stale" (the camera has been updating).
static void prime(Accumulator& a, double& t) { a.Take(t, true, kDefault); t += 1.0 / 60; }

static void zero_and_signed() {
    Accumulator a; double t = 1.0;
    a.SetArmed(true); prime(a, t);
    auto z = a.Take(t, true, kDefault); t += 1.0 / 60;
    CHECK(!z.valid && z.yaw == 0 && z.pitch == 0, "zero motion: nothing");
    a.Motion(10, -4);
    auto m = a.Take(t, true, kDefault); t += 1.0 / 60;
    CHECK(m.valid && near(m.yaw, 10 * kBaseRadPerCount) && near(m.pitch, -4 * kBaseRadPerCount), "signed: %g %g", m.yaw, m.pitch);
    a.Motion(-10, 4);
    m = a.Take(t, true, kDefault);
    CHECK(m.valid && near(m.yaw, -10 * kBaseRadPerCount) && near(m.pitch, 4 * kBaseRadPerCount), "signed reverse");
}

static void batching_and_rates() {
    // One 1000-count stroke split into many events and consumed at 30/60/120 Hz: total equal.
    const int total = 1000;
    double sums[3] = {};
    const int hz[3] = {30, 60, 120};
    for (int r = 0; r < 3; ++r) {
        Accumulator a; double t = 2.0; a.SetArmed(true); prime(a, t);
        const double frame = 1.0 / hz[r];
        int sent = 0; double sum = 0;
        // events at 1000 Hz (1 count each), consumer at hz[r]
        double next_take = t;
        for (int ms = 0; ms < 1500; ++ms) {
            const double now = t + ms / 1000.0;
            if (sent < total) { a.Motion(1.0f, 0.0f); ++sent; }
            if (now >= next_take) { auto g = a.Take(now, true, kDefault); if (g.valid) sum += g.yaw; next_take += frame; }
        }
        auto g = a.Take(t + 1.5 + frame, true, kDefault); if (g.valid) sum += g.yaw;
        sums[r] = sum;
    }
    for (int r = 0; r < 3; ++r) CHECK(near(sums[r], total * kBaseRadPerCount, 1e-5), "%d Hz total %g", hz[r], sums[r]);
    CHECK(near(sums[0], sums[2], 1e-6), "30 vs 120 Hz identical");
    // Batching: 7 events of 0.5 counts == one event of 3.5 counts (fixed point is exact here).
    Accumulator a, b; double t = 3.0, u = 3.0; a.SetArmed(true); b.SetArmed(true); prime(a, t); prime(b, u);
    for (int i = 0; i < 7; ++i) a.Motion(0.5f, -0.25f);
    b.Motion(3.5f, -1.75f);
    auto ga = a.Take(t, true, kDefault), gb = b.Take(u, true, kDefault);
    CHECK(ga.valid && gb.valid && ga.yaw == gb.yaw && ga.pitch == gb.pitch, "batching exact");
}

static void consume_once_and_disabled() {
    Accumulator a; double t = 4.0; a.SetArmed(true); prime(a, t);
    a.Motion(5, 5);
    auto first = a.Take(t, true, kDefault); t += 1.0 / 60;
    auto second = a.Take(t, true, kDefault); t += 1.0 / 60;
    CHECK(first.valid && !second.valid, "consumed once (multiple camera calls per host frame)");
    // Gate closed: discarded, not queued.
    a.Motion(50, 0);
    auto closed = a.Take(t, false, kDefault); t += 1.0 / 60;
    auto after = a.Take(t, true, kDefault); t += 1.0 / 60;
    CHECK(!closed.valid && !after.valid, "motion during disabled state discarded");
    // Disarm (focus loss, F1, Esc release): pending discarded; motion while disarmed ignored.
    a.Motion(30, 0);
    a.SetArmed(false);
    a.Motion(30, 0);
    a.SetArmed(true);
    auto re = a.Take(t, true, kDefault); t += 1.0 / 60;
    CHECK(!re.valid, "nothing replayed after disarm/rearm");
    CHECK(a.Armed(), "armed again");
    a.Motion(2, 0);
    auto ok = a.Take(t, true, kDefault);
    CHECK(ok.valid && near(ok.yaw, 2 * kBaseRadPerCount), "works after rearm");
}

static void stale_and_reset() {
    Accumulator a; double t = 5.0; a.SetArmed(true);
    a.Motion(10, 0);
    CHECK(!a.Take(t, true, kDefault).valid, "first take after start: stale, discarded");
    t += 1.0 / 60;
    a.Motion(10, 0);
    t += 0.5; // camera stopped updating (loading, cinematic, checkpoint restore)
    CHECK(!a.Take(t, true, kDefault).valid, "gap > 0.25 s: discarded");
    t += 1.0 / 60;
    a.Motion(10, 0);
    CHECK(a.Take(t, true, kDefault).valid, "resumes on next update");
    a.ResetConsumer(); t += 1.0 / 60;
    a.Motion(10, 0);
    CHECK(!a.Take(t, true, kDefault).valid, "reset: discarded");
    t += 1.0 / 60;
    a.Motion(1, 0);
    CHECK(!a.Take(t - 1.0, true, kDefault).valid, "clock backwards: discarded");
}

static void sensitivity_invert_large() {
    Accumulator a; double t = 6.0; a.SetArmed(true); prime(a, t);
    const auto s200 = Settings::From(200, false), sinv = Settings::From(100, true), sxy = Settings::From(100, false, 2.0, 0.5);
    a.Motion(10, 10);
    auto g = a.Take(t, true, s200); t += 1.0 / 60;
    CHECK(near(g.yaw, 20 * kBaseRadPerCount) && near(g.pitch, 20 * kBaseRadPerCount), "sensitivity 200 doubles");
    a.Motion(10, 10);
    g = a.Take(t, true, sinv); t += 1.0 / 60;
    CHECK(near(g.yaw, 10 * kBaseRadPerCount) && near(g.pitch, -10 * kBaseRadPerCount), "invert Y flips pitch only");
    a.Motion(10, 10);
    g = a.Take(t, true, sxy); t += 1.0 / 60;
    CHECK(near(g.yaw, 20 * kBaseRadPerCount) && near(g.pitch, 5 * kBaseRadPerCount), "independent X/Y scale");
    CHECK(near(Settings::From(5, false).yaw_rad_per_count, Settings::From(10, false).yaw_rad_per_count), "sensitivity clamped low");
    CHECK(near(Settings::From(100, false, NAN, INFINITY).yaw_rad_per_count, kBaseRadPerCount), "non-finite scale ignored");
    // Linearity: no acceleration, no dead zone, no saturation.
    for (int c : {1, 3, 100, 5000}) {
        a.Motion(static_cast<float>(c), 0);
        g = a.Take(t, true, kDefault); t += 1.0 / 60;
        CHECK(g.valid && near(g.yaw, c * kBaseRadPerCount), "linear at %d counts", c);
    }
    a.Motion(0.25f, 0); // sub-count motion survives (no dead zone)
    g = a.Take(t, true, kDefault); t += 1.0 / 60;
    CHECK(g.valid && near(g.yaw, 0.25 * kBaseRadPerCount), "quarter count kept");
    // Large / invalid deltas.
    a.Motion(30000, 0); a.Motion(NAN, 1); a.Motion(1, INFINITY);
    g = a.Take(t, true, kDefault); t += 1.0 / 60;
    CHECK(!g.valid, "junk events ignored");
    for (int i = 0; i < 3; ++i) a.Motion(15000, 0); // each event legal, sum junk
    g = a.Take(t, true, kDefault); t += 1.0 / 60;
    CHECK(!g.valid, "junk take discarded whole");
    a.Motion(1, 0);
    g = a.Take(t, true, kDefault);
    CHECK(g.valid && near(g.yaw, kBaseRadPerCount), "recovers after junk");
}

static void threaded_exactly_once() {
    // Producer and consumer race; every count must arrive exactly once. The producer pauses
    // every 1000 events until the consumer has completed two more takes, so a starved consumer
    // never sees a backlog anywhere near kMaxCountsPerTake (which would be discarded as junk,
    // correctly, and make the test depend on scheduling).
    Accumulator a; a.SetArmed(true);
    std::atomic<bool> done{false};
    std::atomic<int> takes{0};
    const int events = 200000;
    double consumed = 0; double t = 7.0;
    a.Take(t, true, kDefault);
    std::thread producer([&] {
        for (int i = 0; i < events; ++i) {
            a.Motion(1.0f, -1.0f);
            if (i % 1000 == 999) {
                const int seen = takes.load();
                while (takes.load() < seen + 2) std::this_thread::yield();
            }
        }
        done = true;
    });
    while (!done.load()) {
        t += 0.001;
        auto g = a.Take(t, true, kDefault);
        takes.fetch_add(1);
        if (g.valid) consumed += g.yaw;
    }
    producer.join();
    t += 0.001; auto g = a.Take(t, true, kDefault); if (g.valid) consumed += g.yaw;
    CHECK(near(consumed / kBaseRadPerCount, events, 1e-6), "threaded: %f of %d counts", consumed / kBaseRadPerCount, events);
}

int main() {
    zero_and_signed();
    batching_and_rates();
    consume_once_and_disabled();
    stale_and_reset();
    sensitivity_invert_large();
    threaded_exactly_once();
    if (failures) { std::printf("native mouse core: %d failure(s)\n", failures); return 1; }
    std::printf("native mouse core: all checks passed\n");
    return 0;
}
