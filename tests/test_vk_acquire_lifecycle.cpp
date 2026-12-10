// PKG-2A (SV-04, PKG2W-FU-01): the acquire fence lifecycle for every vkAcquireNextImageKHR
// result. Scripted results stand in for the device. A small WSI model then enforces the spec
// rules the runtime must keep (acquire with an unsignaled fence and semaphore and nothing
// pending on them, never destroy a fence with a pending signal, never wait on a fence nothing
// will signal, never hold more images than the surface allows) across frame-index wraparound,
// SUBOPTIMAL / OUT_OF_DATE on acquire and present, and recreation. Negative controls replay the
// ac19171 behaviour and must trip the model, so the checks are known to bite.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <string>
#include <vector>
#include "video_core/renderer_vulkan/vk_acquire_lifecycle.h"

using namespace Vulkan::AcquireLifecycle;
using R = vk::Result;

namespace {

int checks = 0;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        assert(x);                                                                                 \
        ++checks;                                                                                  \
    } while (0)

/// Scripted device calls for one Run().
struct Calls {
    R acquire = R::eSuccess;
    std::vector<R> waits{R::eSuccess};
    R reset = R::eSuccess;
    int acquires = 0, wait_calls = 0, resets = 0;

    AcquireStep Run(bool has_fence = true) {
        return Vulkan::AcquireLifecycle::Run(
            has_fence, [&] { ++acquires; return acquire; },
            [&] {
                assert(wait_calls < static_cast<int>(waits.size()) && "waited past the script");
                return waits[wait_calls++];
            },
            [&] { ++resets; return reset; });
    }
};

void TestResults() {
    // Which results acquire an image (and so submit the semaphore/fence signal operations).
    CHECK(AcquiredImage(R::eSuccess));
    CHECK(AcquiredImage(R::eSuboptimalKHR));
    for (R r : {R::eErrorOutOfDateKHR, R::eErrorSurfaceLostKHR, R::eErrorDeviceLost, R::eTimeout,
                R::eNotReady, R::eErrorUnknown, R::eErrorOutOfHostMemory}) {
        CHECK(!AcquiredImage(r));
    }

    // VK_SUCCESS: wait once, reset once, use the image.
    {
        Calls c;
        auto s = c.Run();
        CHECK(s.action == AcquireAction::Use && s.image_acquired && s.fence_settled);
        CHECK(c.acquires == 1 && c.wait_calls == 1 && c.resets == 1);
    }
    // VK_SUBOPTIMAL_KHR (PKG2W-FU-01): the image was acquired, so the fence is settled exactly
    // like VK_SUCCESS before the caller recreates.
    {
        Calls c{.acquire = R::eSuboptimalKHR};
        auto s = c.Run();
        CHECK(s.action == AcquireAction::Recreate && s.image_acquired && s.fence_settled);
        CHECK(c.wait_calls == 1 && c.resets == 1);
    }
    // Nothing acquired: recreate without touching the fence (a wait would never return).
    for (R r : {R::eErrorOutOfDateKHR, R::eErrorSurfaceLostKHR, R::eErrorUnknown}) {
        Calls c{.acquire = r, .waits = {}};
        auto s = c.Run();
        CHECK(s.action == AcquireAction::Recreate && !s.image_acquired && !s.fence_settled);
        CHECK(c.wait_calls == 0 && c.resets == 0);
    }
    // VK_TIMEOUT / VK_NOT_READY cannot come back with an infinite timeout; if they do, nothing was
    // acquired: stop, never wait.
    for (R r : {R::eTimeout, R::eNotReady, R::eErrorOutOfHostMemory}) {
        Calls c{.acquire = r, .waits = {}};
        auto s = c.Run();
        CHECK(s.action == AcquireAction::Fatal && s.failure && c.wait_calls == 0 && c.resets == 0);
    }
    // Lost device on acquire: terminal, no fence wait.
    {
        Calls c{.acquire = R::eErrorDeviceLost, .waits = {}};
        auto s = c.Run();
        CHECK(s.action == AcquireAction::DeviceLost && c.wait_calls == 0 && c.resets == 0);
    }
    // Fence wait: timeouts are waited out; then reset.
    {
        Calls c{.waits = {R::eTimeout, R::eTimeout, R::eSuccess}};
        auto s = c.Run();
        CHECK(s.action == AcquireAction::Use && c.wait_calls == 3 && c.resets == 1);
    }
    // Fence wait failures: never reset a fence that may still be pending.
    for (auto [acq, wait, want] :
         {std::tuple{R::eSuccess, R::eErrorDeviceLost, AcquireAction::DeviceLost},
          std::tuple{R::eSuboptimalKHR, R::eErrorDeviceLost, AcquireAction::DeviceLost},
          std::tuple{R::eSuccess, R::eErrorOutOfHostMemory, AcquireAction::Fatal},
          std::tuple{R::eSuboptimalKHR, R::eErrorOutOfDeviceMemory, AcquireAction::Fatal}}) {
        Calls c{.acquire = acq, .waits = {R::eTimeout, wait}};
        auto s = c.Run();
        CHECK(s.action == want && s.fence_result == wait && !s.fence_settled && s.failure);
        CHECK(c.wait_calls == 2 && c.resets == 0);
    }
    // Fence reset failures.
    for (auto [reset, want] : {std::pair{R::eErrorDeviceLost, AcquireAction::DeviceLost},
                               std::pair{R::eErrorOutOfDeviceMemory, AcquireAction::Fatal}}) {
        Calls c{.reset = reset};
        auto s = c.Run();
        CHECK(s.action == want && s.fence_result == reset && !s.fence_settled);
        CHECK(c.wait_calls == 1 && c.resets == 1);
    }
    // No fence passed: nothing to wait for.
    {
        Calls c{.acquire = R::eSuboptimalKHR, .waits = {}};
        auto s = c.Run(false);
        CHECK(s.action == AcquireAction::Recreate && c.wait_calls == 0 && !s.fence_settled);
    }
}

// ----- WSI model ---------------------------------------------------------------------------

struct SpecViolation : std::runtime_error {
    using std::runtime_error::runtime_error;
};

enum class Sync { Unsignaled, Pending, Signaled };

/// A swapchain as the presentation engine sees it, plus the runtime's per-frame semaphores and
/// fences. Signal operations of an acquire stay Pending until the next host call that observes
/// them (wait, or the end of the frame), as a real WSI is free to do.
struct Wsi {
    int max_held; // images the application may hold at once (imageCount - minImageCount + 1)
    int image_count;
    int held = 0;
    std::vector<Sync> fence, semaphore;
    std::vector<R> acquire_script, present_script;
    size_t next_acquire = 0, next_present = 0;
    int recreations = 0, acquired = 0, presented = 0, skipped = 0;

    Wsi(int images, int max_held_) : max_held(max_held_), image_count(images) { Reset(); }

    void Reset() {
        fence.assign(image_count, Sync::Unsignaled);
        semaphore.assign(image_count, Sync::Unsignaled);
        held = 0;
    }
    R Scripted(std::vector<R>& script, size_t& next) {
        return next < script.size() ? script[next++] : R::eSuccess;
    }
    R Acquire(int fi) {
        if (fence[fi] != Sync::Unsignaled)
            throw SpecViolation("VUID-vkAcquireNextImageKHR-fence-01287: fence reused signaled/pending");
        if (semaphore[fi] != Sync::Unsignaled)
            throw SpecViolation("VUID-vkAcquireNextImageKHR-semaphore-01286/01779: semaphore reused");
        const R r = Scripted(acquire_script, next_acquire);
        if (!AcquiredImage(r)) return r;
        if (held >= max_held)
            throw SpecViolation("acquire would block forever: every acquirable image is held");
        ++held;
        ++acquired;
        fence[fi] = Sync::Pending;
        semaphore[fi] = Sync::Pending;
        return r;
    }
    R Wait(int fi) {
        if (fence[fi] == Sync::Unsignaled)
            throw SpecViolation("waited on a fence nothing will signal (hang)");
        fence[fi] = Sync::Signaled;
        if (semaphore[fi] == Sync::Pending) semaphore[fi] = Sync::Signaled;
        return R::eSuccess;
    }
    R ResetFence(int fi) {
        if (fence[fi] == Sync::Pending)
            throw SpecViolation("VUID-vkResetFences-pFences-01123: reset with a pending signal");
        fence[fi] = Sync::Unsignaled;
        return R::eSuccess;
    }
    /// Submit waiting on the acquire semaphore, then present.
    R SubmitAndPresent(int fi) {
        if (semaphore[fi] == Sync::Unsignaled)
            throw SpecViolation("submit waits on a semaphore with no signal");
        semaphore[fi] = Sync::Unsignaled; // consumed by the submit
        --held;
        ++presented;
        return Scripted(present_script, next_present);
    }
    void Destroy() {
        for (int i = 0; i < image_count; ++i)
            if (fence[i] == Sync::Pending)
                throw SpecViolation("VUID-vkDestroyFence-fence-01120: fence destroyed while pending");
        ++recreations;
        Reset(); // new swapchain, new semaphores and fences, every image released
    }
};

/// The runtime's Swapchain + Presenter policy over the model. `legacy` replays ac19171: no fence
/// work on SUBOPTIMAL, acquire even when recreation is pending, and a loading path that never
/// recreates.
struct Runtime {
    Wsi& wsi;
    bool legacy;
    int frame_index = 0;
    bool needs_recreation = false;

    bool AcquireNextImage() {
        if (!legacy && needs_recreation) return false;
        const int fi = frame_index;
        AcquireStep step;
        if (legacy) {
            const R r = wsi.Acquire(fi);
            step = {.action = r == R::eSuccess ? AcquireAction::Use : AcquireAction::Recreate,
                    .acquire_result = r};
            if (r == R::eSuccess) {
                wsi.Wait(fi);
                wsi.ResetFence(fi);
            }
        } else {
            step = Run(true, [&] { return wsi.Acquire(fi); }, [&] { return wsi.Wait(fi); },
                       [&] { return wsi.ResetFence(fi); });
        }
        assert(step.action == AcquireAction::Use || step.action == AcquireAction::Recreate);
        if (step.action == AcquireAction::Recreate) needs_recreation = true;
        return !needs_recreation;
    }
    bool Present() {
        const R r = wsi.SubmitAndPresent(frame_index);
        if (r != R::eSuccess) needs_recreation = true;
        frame_index = (frame_index + 1) % wsi.image_count;
        return !needs_recreation;
    }
    void Recreate() {
        wsi.Destroy();
        frame_index = 0;
        needs_recreation = false;
    }
    /// Presenter::Present.
    void GameFrame() {
        if (!AcquireNextImage()) {
            Recreate();
            if (!AcquireNextImage()) {
                ++wsi.skipped;
                return;
            }
        }
        if (!Present()) Recreate();
    }
    /// Presenter::PresentLoadingFrame.
    void LoadingFrame() {
        if (!AcquireNextImage()) {
            if (!legacy) Recreate();
            ++wsi.skipped;
            return;
        }
        const bool presented = Present();
        if (!presented && !legacy) Recreate();
    }
};

/// A deterministic mix: SUBOPTIMAL and OUT_OF_DATE on acquire and present at fixed periods.
std::vector<R> Pattern(int frames, int subopt_every, int ood_every) {
    std::vector<R> v;
    for (int i = 1; i <= frames; ++i)
        v.push_back(i % subopt_every == 0 ? R::eSuboptimalKHR
                    : i % ood_every == 0  ? R::eErrorOutOfDateKHR
                                          : R::eSuccess);
    return v;
}

std::string RunModel(bool legacy, bool loading, int images, int frames, std::vector<R> acquire,
                     std::vector<R> present, Wsi* out = nullptr) {
    Wsi wsi(images, images - 1);
    wsi.acquire_script = std::move(acquire);
    wsi.present_script = std::move(present);
    Runtime rt{wsi, legacy};
    try {
        for (int f = 0; f < frames; ++f) loading ? rt.LoadingFrame() : rt.GameFrame();
    } catch (const SpecViolation& e) {
        return e.what();
    }
    if (out) *out = wsi;
    return {};
}

void TestModel() {
    // Plain success for many wraparounds of the frame index (3 and 4 image swapchains).
    for (int images : {2, 3, 4}) {
        Wsi w(images, images - 1);
        CHECK(RunModel(false, false, images, 1000, {}, {}, &w).empty());
        CHECK(w.presented == 1000 && w.recreations == 0 && w.skipped == 0);
        CHECK(RunModel(false, true, images, 1000, {}, {}, &w).empty());
        CHECK(w.presented == 1000);
    }

    // SUBOPTIMAL on acquire, game path: fence settled, recreated, frame still presented.
    {
        Wsi w(3, 2);
        CHECK(RunModel(false, false, 3, 600, Pattern(600, 7, 1000000), {}, &w).empty());
        CHECK(w.recreations > 0 && w.skipped == 0 && w.presented == 600);
    }
    // SUBOPTIMAL / OUT_OF_DATE on acquire and present, both paths, many wraparounds.
    for (bool loading : {false, true}) {
        Wsi w(3, 2);
        const auto msg = RunModel(false, loading, 3, 3000, Pattern(4000, 11, 13),
                                  Pattern(4000, 17, 19), &w);
        if (!msg.empty()) std::fprintf(stderr, "unexpected violation: %s\n", msg.c_str());
        CHECK(msg.empty());
        CHECK(w.recreations > 300 && w.presented > 2000);
        std::printf("  model %s: %d frames, %d acquired, %d presented, %d recreations, %d skipped\n",
                    loading ? "loading" : "game   ", 3000, w.acquired, w.presented, w.recreations,
                    w.skipped);
    }
    // Back-to-back SUBOPTIMAL (the recreated swapchain is suboptimal again).
    {
        Wsi w(3, 2);
        CHECK(RunModel(false, false, 3, 50,
                       {R::eSuboptimalKHR, R::eSuboptimalKHR, R::eSuboptimalKHR,
                        R::eSuboptimalKHR},
                       {}, &w)
                  .empty());
        CHECK(w.skipped >= 1 && w.recreations >= 2);
    }

    // Negative controls: the ac19171 behaviour must violate the spec in the model.
    // F1: SUBOPTIMAL on acquire, game path -> the recreation destroys the pending fence.
    {
        const auto msg = RunModel(true, false, 3, 20, {R::eSuccess, R::eSuboptimalKHR}, {});
        std::printf("  legacy F1 (game, acquire SUBOPTIMAL): %s\n", msg.c_str());
        CHECK(msg.find("01120") != std::string::npos);
    }
    // F2: SUBOPTIMAL present on the loading path -> needs_recreation never clears, acquired
    // images pile up and the acquire semaphore is reused.
    {
        const auto msg = RunModel(true, true, 3, 20, {}, {R::eSuccess, R::eSuboptimalKHR});
        std::printf("  legacy F2 (loading, present SUBOPTIMAL): %s\n", msg.c_str());
        CHECK(!msg.empty());
    }
    // F2 via acquire: SUBOPTIMAL acquire on the loading path reuses the signaled fence.
    {
        const auto msg = RunModel(true, true, 3, 20, {R::eSuboptimalKHR}, {});
        std::printf("  legacy F2 (loading, acquire SUBOPTIMAL): %s\n", msg.c_str());
        CHECK(msg.find("01287") != std::string::npos);
    }
}

} // namespace

int main() {
    TestResults();
    TestModel();
    std::printf("vk-acquire-lifecycle-test: OK (%d checks)\n", checks);
    return 0;
}
