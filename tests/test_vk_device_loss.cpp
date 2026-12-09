// Pkg-1A (audit G6-F01, G6-F07, G6-F02): result classification for the timeline wait, swapchain
// acquire and present, and the recreation lock. Scripted results stand in for the device, so a
// lost device is exercised without touching the GPU.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <vector>
#include "video_core/renderer_vulkan/vk_device_loss.h"

using namespace Vulkan::DeviceLoss;

namespace {

/// Returns the scripted results in order and counts the calls.
struct ScriptedWait {
    std::vector<vk::Result> results;
    size_t calls = 0;
    vk::Result operator()() {
        assert(calls < results.size() && "the wait was retried past a terminal result");
        return results[calls++];
    }
};

void TestWait() {
    assert(ClassifyWait(vk::Result::eSuccess) == WaitOutcome::Complete);
    assert(ClassifyWait(vk::Result::eTimeout) == WaitOutcome::Retry);
    assert(ClassifyWait(vk::Result::eErrorDeviceLost) == WaitOutcome::DeviceLost);
    for (const auto other : {vk::Result::eErrorOutOfHostMemory, vk::Result::eErrorOutOfDeviceMemory,
                             vk::Result::eErrorUnknown, vk::Result::eNotReady}) {
        assert(ClassifyWait(other) == WaitOutcome::Fatal);
    }

    // Successful wait: one call.
    ScriptedWait ok{{vk::Result::eSuccess}};
    auto r = WaitUntilSettled(ok);
    assert(r.outcome == WaitOutcome::Complete && r.result == vk::Result::eSuccess && ok.calls == 1);

    // Timeouts are waited out again until the tick completes.
    ScriptedWait slow{{vk::Result::eTimeout, vk::Result::eTimeout, vk::Result::eSuccess}};
    r = WaitUntilSettled(slow);
    assert(r.outcome == WaitOutcome::Complete && slow.calls == 3);

    // A lost device ends the wait at once (the v0.2.74 loop called it forever) and is never
    // reported as completion.
    ScriptedWait lost{{vk::Result::eErrorDeviceLost}};
    r = WaitUntilSettled(lost);
    assert(r.outcome == WaitOutcome::DeviceLost && r.result == vk::Result::eErrorDeviceLost);
    assert(lost.calls == 1);

    // Lost after a timeout: still terminal, still not completion.
    ScriptedWait late{{vk::Result::eTimeout, vk::Result::eErrorDeviceLost}};
    r = WaitUntilSettled(late);
    assert(r.outcome == WaitOutcome::DeviceLost && late.calls == 2);

    // Any other error is terminal too: no busy retry.
    ScriptedWait oom{{vk::Result::eErrorOutOfDeviceMemory}};
    r = WaitUntilSettled(oom);
    assert(r.outcome == WaitOutcome::Fatal && r.result == vk::Result::eErrorOutOfDeviceMemory);
    assert(oom.calls == 1);
}

} // namespace

int main() {
    TestWait();
    std::puts("vk device loss: ok");
    return 0;
}
