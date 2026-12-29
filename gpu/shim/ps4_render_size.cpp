// SPDX-License-Identifier: GPL-2.0-or-later
// See ps4_render_size.h.
#include "ps4_render_size.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "core/memory.h"
#include "video_core/amdgpu/liverpool.h"
#include "video_core/renderer_vulkan/vk_order_tsr.h"
#include "video_core/renderer_vulkan/vk_rasterizer.h"
#include "ps4_settings.h"

extern std::unique_ptr<AmdGpu::Liverpool> liverpool;

namespace Ps4RenderSize {
namespace {

#define GUEST_ABI __attribute__((sysv_abi))
using BeginFrameFn = void(GUEST_ABI*)(unsigned char* device);
using ReleaseTargetsFn = int(GUEST_ABI*)(unsigned char* device);
using ResizeFn = int(GUEST_ABI*)(unsigned char* device, const std::uint64_t* width,
                                 const std::uint64_t* height);
using ViewResizedFn = void(GUEST_ABI*)(unsigned char* view);

// CUSA00785 01.02 (image offsets).
constexpr std::size_t BeginFrameSlot = 0x1644880; ///< device function table, entry +0x10
constexpr std::size_t BeginFrameRva = 0x8f73c0;
constexpr std::size_t ReleaseTargetsRva = 0x8f6f10; ///< before a resize: drops the old targets
constexpr std::size_t ResizeRva = 0x8f6f30; ///< targets, device size, subsystems
// The device's sizes, each a pair of 64-bit width and height. The scene covers what the aspect
// setting leaves of the 16:9 frame (2.4:1 for Original).
constexpr std::size_t SceneSize = 0x12dc0;     ///< the resize sets it
constexpr std::size_t OutputSceneSize = 0x13280; ///< the output's: scene
constexpr std::size_t OutputFrameSize = 0x132d0; ///< the output's: 16:9 frame
// Set only in a game prepared at its own 1920: every frame it compares the display's size with
// OutputFrameSize and, when they differ, opens the display again, which fails.
constexpr std::size_t FollowDisplaySize = 0x13664;
// Up to four views of the object that holds the device carry the frame size as floats.
constexpr std::size_t ViewsInDevice[] = {0x13608, 0x13610, 0x13618, 0x13620};
constexpr std::size_t ViewSize = 0xa0, ViewAppliedSize = 0xa8, ViewResizedMethod = 0xc8;

struct Code {
    std::size_t rva;
    std::array<unsigned char, 16> bytes;
};
constexpr Code Verified[] = {
    {BeginFrameRva, {0x48, 0x8b, 0xb7, 0xc0, 0x2d, 0x01, 0x00, 0x48, 0x8b, 0x97, 0xc8, 0x2d, 0x01, 0x00, 0x48, 0x8d}},
    {ReleaseTargetsRva, {0x55, 0x48, 0x89, 0xe5, 0x48, 0x81, 0xc7, 0xa0, 0x3e, 0x00, 0x00, 0xe8, 0x60, 0x78, 0xf4, 0xff}},
    {ResizeRva, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x53, 0x49, 0x89, 0xd6, 0x49, 0x89}},
    {0x89f439, {0x83, 0xbb, 0xa4, 0x36, 0x01, 0x00, 0x00, 0x0f, 0x84, 0xc6, 0x01, 0x00, 0x00, 0xc5, 0xfa, 0x7e}},
    // The game's own whole resize (which would also open the display again) calls the same parts.
    {0x89ec5b, {0xe8, 0xc0, 0x8d, 0x05, 0x00, 0x89, 0xc3, 0x85, 0xdb, 0x0f, 0x85, 0x26, 0x02, 0x00, 0x00, 0x49}},
    {0x83e820, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xec}},
};

// The targets' memory is a stack that only grows: "free" does nothing, so targets made again would
// pile up behind the old ones until they leave the pool. A resize gives every target the memory it
// got when the game first made it, which is large enough for every size up to Capacity.
constexpr std::size_t AllocateSlot = 0x1651a00; ///< stack function table, entry +0x30
constexpr std::size_t AllocateRva = 0xca5fb0;
// Return addresses of the calls that allocate a depth target (tile metadata, then the planes) and
// the two buffers of lights per tile; they do not have the target at hand, but a resize makes them
// in the order they were first made.
constexpr std::size_t OrderedCalls[] = {0x873adb, 0x873b50, 0xc7bf3d};
constexpr std::size_t Ordered = std::size(OrderedCalls);

struct TargetMemory {
    using AllocateFn = unsigned char*(GUEST_ABI*)(unsigned char*, std::uint64_t, std::uint64_t);
    struct Block {
        unsigned char* address;
        std::uint64_t size;
    };
    AllocateFn original{};
    const unsigned char* image{};
    std::mutex mutex;
    std::map<std::pair<std::size_t, std::uint64_t>, Block> color; ///< by call and target object
    std::array<std::vector<Block>, Ordered> ordered;
    std::array<std::size_t, Ordered> next{};
    std::thread::id resizing{}; ///< the thread making targets again, none outside Apply
    int misses = 0;

    unsigned char* Allocate(unsigned char* stack, std::uint64_t alignment, std::uint64_t size,
                            std::uint64_t target, const unsigned char* caller) {
        const std::scoped_lock lock{mutex};
        const std::size_t call = std::size_t(caller - image);
        const std::size_t kind = std::size_t(std::ranges::find(OrderedCalls, call) - std::begin(OrderedCalls));
        const bool again = resizing == std::this_thread::get_id();
        if (again) {
            Block* block = nullptr;
            if (kind < Ordered) {
                if (next[kind] < ordered[kind].size()) {
                    block = &ordered[kind][next[kind]++];
                }
            } else if (const auto it = color.find({call, target}); it != color.end()) {
                block = &it->second;
            }
            if (block && size <= block->size && std::uint64_t(block->address) % alignment == 0) {
                return block->address;
            }
            ++misses;
            const Block made{original(stack, alignment, size), size};
            if (!made.address) {
                return nullptr; // the stack is full: the remembered block stays good for its size
            }
            // Remembered from now on, or every such change would take more of the stack.
            if (block) {
                *block = made;
            } else if (kind < Ordered) {
                ordered[kind].push_back(made);
                ++next[kind];
            } else {
                color[{call, target}] = made;
            }
            return made.address;
        }
        const Block made{original(stack, alignment, size), size};
        if (kind < Ordered) {
            ordered[kind].push_back(made);
        } else {
            color[{call, target}] = made;
        }
        return made.address;
    }

    /// The first 16-byte aligned address after all targets.
    std::uint64_t End() {
        const std::scoped_lock lock{mutex};
        std::uint64_t end = 0;
        const auto add = [&](const Block& block) {
            end = std::max(end, std::uint64_t(block.address) + block.size);
        };
        for (const auto& [key, block] : color) {
            add(block);
        }
        for (const auto& planes : ordered) {
            std::ranges::for_each(planes, add);
        }
        return (end + 15) & ~std::uint64_t{15};
    }

    std::vector<Block> Blocks() {
        const std::scoped_lock lock{mutex};
        std::vector<Block> blocks;
        for (const auto& [key, block] : color) {
            blocks.push_back(block);
        }
        for (const auto& planes : ordered) {
            blocks.insert(blocks.end(), planes.begin(), planes.end());
        }
        return blocks;
    }
} target_memory;

unsigned char* GUEST_ABI AllocateTarget(unsigned char* stack, std::uint64_t alignment,
                                        std::uint64_t size, std::uint64_t target,
                                        const unsigned char* caller) {
    return target_memory.Allocate(stack, alignment, size, target, caller);
}

/// The calls keep the target object in r12.
[[gnu::naked]] void AllocateEntry() {
    __asm__("movq %%r12, %%rcx\n\tmovq (%%rsp), %%r8\n\tjmp %P0" ::"i"(&AllocateTarget));
}

BeginFrameFn begin_frame{};
ReleaseTargetsFn release_targets{};
ResizeFn resize{};
std::atomic<int> current{0}, capacity{0};
unsigned applied_generation = 0; ///< render thread only
int busy_tries = 0;              ///< render thread only
std::atomic<int> held_flips{0};
bool letterboxed = true; ///< the scene is 2.4:1 inside the frame

/// Everything the game submitted has run, including fences the runtime deferred: the memory of
/// the old targets is unused.
bool WaitIdle() {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    while (!liverpool->IsGpuIdle()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    return true;
}

// Render target manager in the device: two lists of targets (color, depth), 0x48 bytes an entry
// with the target's address at +8. A target has up to two texture descriptions.
constexpr std::size_t TargetLists[][2] = {{0x3ea0 + 0x40, 0x3ea0 + 0x68}, {0x3ea0 + 0x80, 0x3ea0 + 0xa8}};
constexpr std::size_t TargetEntrySize = 0x48, TargetInEntry = 8;
constexpr std::size_t DescriptionsInTarget[] = {0x3b0, 0x818};

struct Description {
    std::array<std::uint32_t, 8> words;
    const unsigned char* source;
};

std::vector<Description> Descriptions(const unsigned char* device) {
    std::vector<Description> result;
    for (const auto& [array, count] : TargetLists) {
        const unsigned char* entries;
        std::uint64_t n;
        std::memcpy(&entries, device + array, sizeof(entries));
        std::memcpy(&n, device + count, sizeof(n));
        for (std::uint64_t i = 0; entries && i < n; ++i) {
            const unsigned char* target;
            std::memcpy(&target, entries + i * TargetEntrySize + TargetInEntry, sizeof(target));
            for (const auto offset : DescriptionsInTarget) {
                Description d{.words = {}, .source = target + offset};
                if (target) {
                    std::memcpy(d.words.data(), d.source, sizeof(d.words));
                }
                if (d.words[0] != 0) {
                    result.push_back(d);
                }
            }
        }
    }
    return result;
}

/// A smaller texture at an old target's address would be taken for a view into that target's
/// cached image, so the renderer has to drop those images. Targets that are as they were (shadow
/// maps, the exposure of the last frame) keep their contents.
int ForgetChanged(const std::vector<TargetMemory::Block>& blocks, const std::vector<Description>& old) {
    auto* const rasterizer = Core::Memory::Instance()->GetRasterizer();
    int kept = 0;
    for (const auto& block : blocks) {
        bool described = false, same = true;
        for (const auto& d : old) {
            const std::uint64_t at = (std::uint64_t(d.words[1] & 0x3f) << 32 | d.words[0]) << 8;
            if (at >= std::uint64_t(block.address) && at < std::uint64_t(block.address) + block.size) {
                described = true;
                same = same && std::memcmp(d.source, d.words.data(), sizeof(d.words)) == 0;
            }
        }
        if (described && same) {
            ++kept;
        } else {
            rasterizer->ForgetMemory(VAddr(block.address), block.size);
        }
    }
    return kept;
}

/// The post-processing passes copied the descriptions of the targets they read into tables of
/// their own when they were made, and the game never refreshes those (it never resizes). Replaces
/// every exact copy in the graphics heap the targets and those tables come from.
int RefreshCopies(const std::vector<Description>& old) {
    std::uint32_t low = ~0u, high = 0;
    for (const auto& d : old) {
        low = std::min(low, d.words[0]);
        high = std::max(high, d.words[0]);
    }
    const std::uint64_t begin = target_memory.End();
    const std::uint64_t size = Core::Memory::Instance()->ClampRangeSize(begin, 0x80000000);
    int copies = 0;
    for (std::uint64_t at = begin; at + sizeof(Description::words) <= begin + size; at += 4) {
        std::array<std::uint32_t, 8> words;
        std::memcpy(words.data(), reinterpret_cast<const void*>(at), sizeof(words[0]));
        if (words[0] < low || words[0] > high) {
            continue;
        }
        std::memcpy(words.data(), reinterpret_cast<const void*>(at), sizeof(words));
        const auto it = std::ranges::find(old, words, &Description::words);
        if (it != old.end()) {
            std::memcpy(reinterpret_cast<void*>(at), it->source, sizeof(words));
            ++copies;
        }
    }
    return copies;
}

/// The GPU has finished everything (WaitIdle).
[[gnu::noinline]] void Apply(unsigned char* device, int width) {
    const auto start = std::chrono::steady_clock::now();
    const std::uint64_t w = std::uint64_t(width);
    const std::uint64_t frame[2] = {w, std::uint64_t(HeightFor(width))};
    const std::uint64_t scene[2] = {w, letterboxed ? std::uint64_t(SceneHeightFor(width)) : frame[1]};
    const auto old = Descriptions(device);
    const auto blocks = target_memory.Blocks();
    release_targets(device);
    {
        const std::scoped_lock lock{target_memory.mutex};
        target_memory.next = {};
        target_memory.misses = 0;
        target_memory.resizing = std::this_thread::get_id();
    }
    const int result = resize(device, &scene[0], &scene[1]);
    std::memcpy(device + OutputSceneSize, scene, sizeof(scene));
    std::memcpy(device + OutputFrameSize, frame, sizeof(frame));
    std::memset(device + FollowDisplaySize, 0, sizeof(std::uint32_t));
    {
        const std::scoped_lock lock{target_memory.mutex};
        target_memory.resizing = {};
    }
    // On this thread, as the game's own unmaps: the buffer cache sends commands and waits for them.
    const int kept = ForgetChanged(blocks, old);
    const float size[2] = {float(width), float(HeightFor(width))};
    for (const auto offset : ViewsInDevice) {
        unsigned char* view;
        std::memcpy(&view, device + offset, sizeof(view));
        if (view) {
            unsigned char* methods;
            ViewResizedFn resized;
            std::memcpy(view + ViewSize, size, sizeof(size));
            std::memcpy(&methods, view, sizeof(methods));
            std::memcpy(&resized, methods + ViewResizedMethod, sizeof(resized));
            resized(view);
            std::memcpy(view + ViewAppliedSize, size, sizeof(size));
        }
    }
    const int before = current.exchange(width);
    held_flips = 3;
    const int copies = RefreshCopies(old);
    std::printf("Render size: %d -> %dx%d (result %d, %d targets moved, %d kept, %.1f ms)\n", before, width,
                HeightFor(width), result, target_memory.misses, kept,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    std::fflush(stdout);
}

/// Changes the provider, its output size and the scene's width; false when the GPU stays busy.
bool Change(unsigned char* device, int upscaler, int output_width, int width) {
    if (!WaitIdle()) {
        return false;
    }
    liverpool->SendCommand<true>([&] {
        // A new render size also starts the history again.
        Vulkan::OrderTsr::Switch(*Core::Memory::Instance()->GetRasterizer(), upscaler,
                                 std::uint32_t(output_width));
    });
    if (width != current) {
        Apply(device, width);
    }
    return true;
}

/// Applies the menu's upscaling choices (Ps4Settings::ChangeUpscaling) once they have settled:
/// scrolling through a list must not rebuild everything at each step.
[[gnu::noinline]] void ApplyChoices(unsigned char* device, unsigned generation) {
    auto& s = Ps4Settings::Get();
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::steady_clock::now().time_since_epoch()).count();
    if (now - s.upscaling_changed_ms < 400) {
        return;
    }
    auto next = Ps4Settings::WantedUpscaling();
    const bool can_start = next.upscaler == Ps4Settings::UpscalerOff ||
                           (s.upscaler_live_mask >> next.upscaler & 1u);
    const bool fits = next.render_width <= capacity;
    const bool rebuilds = next.output_width > next.render_width;
    if ((!can_start && s.running_tsr > 0) || (!fits && rebuilds)) {
        applied_generation = generation; // F1 says it needs a restart
        return;
    }
    if (!can_start) {
        next.upscaler = s.running_upscaler; // only the width changes now
        next.output_width = 0;
    }
    const int width = next.render_width == 0 || !fits ? current.load() : next.render_width;
    if (!fits && next.output_width == next.render_width) {
        next.output_width = width; // native AA at the size that runs
    }
    const bool provider = next.upscaler != s.running_upscaler || next.output_width != s.running_tsr ||
                          s.upscaler_failed;
    if (!provider && width == current) {
        applied_generation = generation;
        return;
    }
    if (!Change(device, next.upscaler, next.output_width, width)) {
        s.upscaling_changed_ms = now + 1600; // tried again in two seconds, five times
        const bool stop = ++busy_tries >= 5;
        std::printf("Upscaling: the GPU did not finish in time; %s\n", stop ? "not changed" : "trying again");
        std::fflush(stdout);
        if (!stop) {
            return;
        }
    }
    busy_tries = 0;
    applied_generation = generation;
}

/// The provider could not start: the game's own anti-aliasing would leave the small scene
/// stretched, so the scene goes back to the player's own size, without super resolution.
[[gnu::noinline]] void LeaveSuperResolution(unsigned char* device) {
    auto& s = Ps4Settings::Get();
    const int native = s.sr_native_width;
    if (Change(device, s.running_upscaler, 0, native > 0 ? std::min(native, capacity.load()) : current.load())) {
        std::printf("Upscaling: super resolution is off, its provider could not run\n");
        std::fflush(stdout);
    }
}

void TestCycle() {
    // ORDER1886_UPSCALING_CYCLE=<seconds>:<upscaler>+<mode>/... (diagnostics): the menu's choices
    static const char* env = std::getenv("ORDER1886_UPSCALING_CYCLE");
    if (!env) {
        return;
    }
    static const double period = std::atof(env);
    static const auto start = std::chrono::steady_clock::now();
    static const std::string steps = std::strchr(env, ':') ? std::strchr(env, ':') + 1 : "";
    static std::size_t at = 0;
    static int done = 0;
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (steps.empty() || t <= period * (done + 1)) {
        return;
    }
    ++done;
    const std::size_t end = std::min(steps.find('/', at), steps.size());
    const std::string step = steps.substr(at, end - at);
    at = end < steps.size() ? end + 1 : 0;
    const std::size_t plus = std::min(step.find('+'), step.size());
    auto& s = Ps4Settings::Get();
    for (int u = 0; u < Ps4Settings::UpscalerCount; ++u) {
        if (step.substr(0, plus) == Ps4Settings::UpscalerName(u)) {
            s.requested_upscaler = u;
        }
    }
    if (plus < step.size()) {
        s.sr_mode = Ps4Settings::SrModeFromKey(step.substr(plus + 1));
    }
    std::printf("Upscaling cycle: %s\n", step.c_str());
    Ps4Settings::ChangeUpscaling();
}

void GUEST_ABI BeginFrame(unsigned char* device) {
    if (current.load(std::memory_order_relaxed) == 0) {
        std::uint64_t size[2];
        std::memcpy(size, device + SceneSize, sizeof(size));
        const int width = int(size[0]);
        letterboxed = int(size[1]) < HeightFor(width);
        current = capacity = width;
        std::printf("Render size: live changes ready up to %d\n", width);
    }
    TestCycle();
    if (const unsigned generation =
            Ps4Settings::Get().upscaling_generation.load(std::memory_order_acquire);
        generation != applied_generation) {
        ApplyChoices(device, generation);
    } else if (Ps4Settings::Get().upscaler_failed.load(std::memory_order_relaxed) &&
               Ps4Settings::Get().running_tsr > 0 && Ps4Settings::Get().sr_mode != Ps4Settings::SrUnmanaged) {
        LeaveSuperResolution(device);
    }
    begin_frame(device);
}

} // namespace

bool Install(unsigned char* image, std::size_t size) {
    if (size < BeginFrameSlot + 8) {
        return false;
    }
    for (const auto& code : Verified) {
        if (std::memcmp(image + code.rva, code.bytes.data(), code.bytes.size())) {
            return false;
        }
    }
    unsigned char *method, *allocate;
    std::memcpy(&method, image + BeginFrameSlot, sizeof(method));
    std::memcpy(&allocate, image + AllocateSlot, sizeof(allocate));
    if (method != image + BeginFrameRva || allocate != image + AllocateRva) {
        return false;
    }
    target_memory.original = reinterpret_cast<TargetMemory::AllocateFn>(allocate);
    target_memory.image = image;
    const auto entry = &AllocateEntry;
    std::memcpy(image + AllocateSlot, &entry, sizeof(entry));
    begin_frame = reinterpret_cast<BeginFrameFn>(method);
    release_targets = reinterpret_cast<ReleaseTargetsFn>(image + ReleaseTargetsRva);
    resize = reinterpret_cast<ResizeFn>(image + ResizeRva);
    const auto replacement = &BeginFrame;
    std::memcpy(image + BeginFrameSlot, &replacement, sizeof(replacement));
    return true;
}

int Current() {
    return current.load(std::memory_order_relaxed);
}
int Capacity() {
    return capacity.load(std::memory_order_relaxed);
}
bool HoldFlip() {
    return held_flips.load(std::memory_order_relaxed) > 0 && held_flips.fetch_sub(1) > 0;
}

} // namespace Ps4RenderSize

extern "C" int ps4gpu_render_size_install(void* image, std::size_t size) {
    return Ps4RenderSize::Install(static_cast<unsigned char*>(image), size) ? 1 : 0;
}
