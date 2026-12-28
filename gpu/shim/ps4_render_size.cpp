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
#include <thread>
#include <utility>
#include <vector>

#include "core/memory.h"
#include "video_core/amdgpu/liverpool.h"
#include "video_core/renderer_vulkan/vk_rasterizer.h"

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
    // The game's own whole resize (which would also open the display again) calls the same parts.
    {0x89ec5b, {0xe8, 0xc0, 0x8d, 0x05, 0x00, 0x89, 0xc3, 0x85, 0xdb, 0x0f, 0x85, 0x26, 0x02, 0x00, 0x00, 0x49}},
    {0x83e820, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xec}},
};

// The targets' memory is a stack that only grows: "free" does nothing, so targets made again would
// pile up behind the old ones until they leave the pool. A resize gives every target the memory it
// got when the game first made it, which is large enough for every size up to Capacity.
constexpr std::size_t AllocateSlot = 0x1651a00; ///< stack function table, entry +0x30
constexpr std::size_t AllocateRva = 0xca5fb0;
// Return addresses of the calls that allocate a depth target (tile metadata, then the planes);
// they do not have the target at hand, but a resize makes them in the order they were first made.
constexpr std::size_t DepthCalls[] = {0x873adb, 0x873b50};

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
    std::array<std::vector<Block>, 2> depth;
    std::array<std::size_t, 2> next_depth{};
    std::thread::id resizing{}; ///< the thread making targets again, none outside Apply
    int misses = 0;

    unsigned char* Allocate(unsigned char* stack, std::uint64_t alignment, std::uint64_t size,
                            std::uint64_t target, const unsigned char* caller) {
        const std::scoped_lock lock{mutex};
        const std::size_t call = std::size_t(caller - image);
        const std::size_t plane = call == DepthCalls[0] ? 0 : call == DepthCalls[1] ? 1 : 2;
        const bool again = resizing == std::this_thread::get_id();
        if (again) {
            const Block* block = nullptr;
            if (plane < 2) {
                if (next_depth[plane] < depth[plane].size()) {
                    block = &depth[plane][next_depth[plane]++];
                }
            } else if (const auto it = color.find({call, target}); it != color.end()) {
                block = &it->second;
            }
            if (block && size <= block->size && std::uint64_t(block->address) % alignment == 0) {
                return block->address;
            }
            ++misses;
        }
        const Block made{original(stack, alignment, size), size};
        if (!again && plane < 2) {
            depth[plane].push_back(made);
        } else if (!again) {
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
        for (const auto& planes : depth) {
            std::ranges::for_each(planes, add);
        }
        return (end + 15) & ~std::uint64_t{15};
    }

    /// A smaller texture at an old target's address would be taken for a view into that target's
    /// cached image, so the renderer has to drop those images first.
    void Forget() {
        std::vector<Block> blocks;
        {
            const std::scoped_lock lock{mutex};
            for (const auto& [key, block] : color) {
                blocks.push_back(block);
            }
            for (const auto& planes : depth) {
                blocks.insert(blocks.end(), planes.begin(), planes.end());
            }
        }
        auto* const rasterizer = Core::Memory::Instance()->GetRasterizer();
        for (const auto& block : blocks) {
            rasterizer->ForgetMemory(VAddr(block.address), block.size);
        }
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
std::atomic<int> wanted{0}, current{0}, capacity{0};
std::atomic<unsigned> changes{0};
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

[[gnu::noinline]] void Apply(unsigned char* device, int width) {
    if (!WaitIdle()) {
        return; // the next frame tries again
    }
    const auto start = std::chrono::steady_clock::now();
    const std::uint64_t w = std::uint64_t(width);
    const std::uint64_t frame[2] = {w, std::uint64_t(HeightFor(width))};
    const std::uint64_t scene[2] = {w, letterboxed ? std::uint64_t(SceneHeightFor(width)) : frame[1]};
    const auto old = Descriptions(device);
    release_targets(device);
    target_memory.Forget();
    {
        const std::scoped_lock lock{target_memory.mutex};
        target_memory.next_depth = {};
        target_memory.misses = 0;
        target_memory.resizing = std::this_thread::get_id();
    }
    const int result = resize(device, &scene[0], &scene[1]);
    std::memcpy(device + OutputSceneSize, scene, sizeof(scene));
    std::memcpy(device + OutputFrameSize, frame, sizeof(frame));
    {
        const std::scoped_lock lock{target_memory.mutex};
        target_memory.resizing = {};
    }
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
    ++changes;
    const int copies = RefreshCopies(old);
    std::printf("Render size: %d -> %dx%d (result %d, %d targets moved, %.1f ms)\n", before, width,
                HeightFor(width), result, target_memory.misses,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    std::fflush(stdout);
}

void TestCycle() {
    // ORDER1886_RENDER_SIZE_CYCLE=<seconds>:<width>/<width>/... (diagnostics)
    static const char* env = std::getenv("ORDER1886_RENDER_SIZE_CYCLE");
    if (!env) {
        return;
    }
    static const double period = std::atof(env);
    static const auto start = std::chrono::steady_clock::now();
    static const char* next = std::strchr(env, ':');
    static int done = 0;
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (next && t > period * (done + 1)) {
        ++done;
        Request(std::atoi(next + 1));
        const char* comma = std::strchr(next + 1, '/');
        next = comma ? comma : std::strchr(env, ':');
    }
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
    if (const int width = wanted.load(std::memory_order_relaxed);
        width && width != current.load(std::memory_order_relaxed)) {
        Apply(device, width);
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

void Request(int width) {
    const int limit = capacity.load();
    if (width >= 1280 && width % 16 == 0 && (limit == 0 || width <= limit)) {
        wanted = width;
    }
}
int Current() {
    return current.load(std::memory_order_relaxed);
}
int Capacity() {
    return capacity.load(std::memory_order_relaxed);
}
unsigned Changes() {
    return changes.load();
}

} // namespace Ps4RenderSize

extern "C" int ps4gpu_render_size_install(void* image, std::size_t size) {
    return Ps4RenderSize::Install(static_cast<unsigned char*>(image), size) ? 1 : 0;
}
