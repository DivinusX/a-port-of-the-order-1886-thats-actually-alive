// SPDX-License-Identifier: GPL-2.0-or-later
// ORDER1886_GPU_BREADCRUMBS=1 - which game draw or dispatch the GPU was running when the device
// was lost. Each one writes its sequence number into a host-visible buffer when the command
// processor reaches it and again once it has completed (VK_AMD_buffer_marker). On a lost device
// the last numbers and the commands they name are printed: a GPU hang names the work that never
// finished (issue #91). Off by default; then nothing is recorded and the extension is not enabled.
// ORDER1886_GPU_BREADCRUMBS_CAPTURE=<hex cs hash>[,...] also copies the first 256 bytes of every
// buffer those dispatches bind, just before them, and prints the copies of the unfinished ones.

#pragma once

#include <array>
#include <atomic>
#include <span>
#include <vector>

#include "common/types.h"
#include "video_core/buffer_cache/buffer.h"
#include "video_core/renderer_vulkan/vk_common.h"

namespace Vulkan {

class Instance;

class Breadcrumbs {
public:
    /// ORDER1886_GPU_BREADCRUMBS=1 (read once; decides whether the device enables the extension).
    static bool Wanted();
    static void Init(const Instance& instance);
    /// The breadcrumbs when wanted and the device has VK_AMD_buffer_marker, else null.
    static Breadcrumbs* Get() noexcept {
        return instance_ptr;
    }
    /// Prints the last started and completed commands; does nothing when off.
    static void ReportDeviceLost();

    /// Names the next command (recording thread); returns its sequence number.
    u32 Note(const char* kind, u64 shader0, u64 shader1, u32 a, u32 b, u32 c);
    /// Records the marker writes around a command (inside the command buffer recording).
    void Started(vk::CommandBuffer cmdbuf, u32 id) const;
    void Completed(vk::CommandBuffer cmdbuf, u32 id) const;
    /// Whether dispatches of this compute program have their buffers captured.
    bool Captures(u64 shader) const;
    /// Records copies of the start of `buffers` (inside the recording, outside a render pass).
    void Capture(vk::CommandBuffer cmdbuf, u32 id,
                 std::span<const vk::DescriptorBufferInfo> buffers);
    /// The guest memory a captured binding mirrors, as the recording thread saw it when it bound
    /// the dispatch (`bytes` null: no guest address), and whether the GPU had modified it.
    void CaptureGuest(u32 id, u32 index, VAddr address, bool gpu_modified, const u8* bytes);

private:
    explicit Breadcrumbs(const Instance& instance);
    void Report();
    void PrintCapture(u32 id);

    struct Entry {
        const char* kind;
        u64 shader0, shader1;
        u32 a, b, c;
        u32 captured; ///< buffers copied into the capture slot of this id (0: none)
    };
    static constexpr u32 RingSize = 8192;
    static constexpr u32 CaptureSlots = 16, CaptureBuffers = 16, CaptureBytes = 256;

    static inline Breadcrumbs* instance_ptr = nullptr;
    VideoCore::Buffer buffer;   ///< u32 [0]: last started, [1]: last completed
    VideoCore::Buffer captures; ///< CaptureSlots x CaptureBuffers x CaptureBytes
    std::vector<u64> capture_shaders;
    std::array<u32, CaptureSlots> slot_owner{}; ///< the id whose copies a slot holds
    struct Guest {
        VAddr address;
        bool gpu_modified, valid;
        std::array<u8, CaptureBytes> bytes;
    };
    std::array<Guest, CaptureSlots * CaptureBuffers> guest{}; ///< written at record time
    std::array<u32, CaptureSlots> guest_owner{};
    std::array<Entry, RingSize> ring{};
    std::atomic<u32> next{1};
};

} // namespace Vulkan
