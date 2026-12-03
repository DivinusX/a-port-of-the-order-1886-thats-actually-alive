// SPDX-License-Identifier: GPL-2.0-or-later
// Issue #91 regression: guest-to-staging copies queued on the draw recording thread (stage B)
// must be done when a submission's host-copy wait returns.
//
// Production path: BufferCache::SmallGuestCopy queues the copy with Ps4Copy::QueueCopy into the
// calling thread's batch. Scheduler::SubmitExecution on the GPU command thread (stage A) first
// drains the draw pipe (Rasterizer::DrainDrawPipe -> DrawPipe::Drain), then waits for host copies
// (Scheduler::WaitHostCopies -> Ps4Copy::WaitAsync), which runs only the submitting thread's batch
// and waits for the copy pool. Without DrawPipe::Run handing stage B's batch to the pool after
// each packet, the copy is never started and the GPU reads the stale staging bytes.
//
// This drives the real DrawPipe and Ps4Copy with a packet handler that queues the copy the way
// SmallGuestCopy does, and does stage A's two steps in SubmitExecution's order. It does not run
// Scheduler::SubmitExecution itself (Vulkan): that it drains before WaitHostCopies() is read from
// the source, not tested here.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "ps4_copy.h"
#include "video_core/renderer_vulkan/vk_draw_pipe.h"

namespace {

constexpr std::size_t Size = 8192; // the hanging upload in issue #91: 8 KiB
constexpr unsigned char Stale = 0xEE;

struct CopyPacket {
    Ps4Copy::Item item;
};

void RunGuestCopy(const Ps4Copy::Item& item) {
    std::memcpy(reinterpret_cast<void*>(item.destination),
                reinterpret_cast<const void*>(item.source), item.size);
}

// Stage B: binding the buffer queues its upload in this thread's batch, as
// BufferCache::SmallGuestCopy does while the scheduler records directly.
void RunPacket(void*, const u8* data, u32 size) {
    if (size != sizeof(CopyPacket)) {
        std::fprintf(stderr, "draw pipe copies: packet of %u bytes\n", size);
        std::abort();
    }
    CopyPacket packet;
    std::memcpy(&packet, data, sizeof(packet));
    Ps4Copy::QueueCopy(packet.item);
}

struct Submission {
    const std::vector<unsigned char>& staging;
    std::vector<unsigned char>& consumed;
};

// A submission nested in a stage-B packet cannot run stage A's thread-local batch.
void SubmitOnStageB(void* context, const u8*, u32) {
    auto& submission = *static_cast<Submission*>(context);
    Ps4Copy::WaitAsync();
    submission.consumed = submission.staging;
}

bool Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    return ok;
}

} // namespace

int main() {
    // One copy thread is enough; with none QueueCopy() copies inline and there is no batch.
    setenv("ORDER1886_COPY_THREADS", "2", 1);
    if (!Ps4Copy::Enabled()) {
        std::puts("draw pipe copies: copy pool disabled (toggle), nothing to test; FAIL");
        return 1;
    }

    std::vector<unsigned char> guest(Size), staging(Size, Stale);
    for (std::size_t i = 0; i < Size; ++i) {
        guest[i] = static_cast<unsigned char>(i * 7 + 1);
    }

    Vulkan::DrawPipe pipe{&RunPacket, nullptr};
    const CopyPacket packet{.item = {
        .run = &RunGuestCopy,
        .context = nullptr,
        .source = reinterpret_cast<unsigned long long>(guest.data()),
        .destination = reinterpret_cast<unsigned long long>(staging.data()),
        .size = Size,
        .extra = 0,
    }};
    std::memcpy(pipe.Begin(sizeof(packet)), &packet, sizeof(packet));
    pipe.Commit(sizeof(packet));

    // Stage A, Scheduler::SubmitExecution: drain the pipe, then wait for host copies.
    pipe.Drain();
    Ps4Copy::WaitAsync();

    // What the GPU would read from the staging buffer now.
    bool ok = Check(staging == guest, "stage B's queued upload is in staging after drain + host-copy wait");
    std::size_t differ = 0;
    for (std::size_t i = 0; i < Size; ++i) {
        differ += staging[i] != guest[i];
    }
    if (differ) {
        std::printf("  %zu of %zu staging bytes differ from guest memory (stale)\n", differ, Size);
    }
    // Mirror direction: a non-pipelined command queues uploads on stage A, then a later
    // pipelined packet submits on stage B. Drain does not run stage A's batch; capture what
    // that submission consumed before doing any stage-A host-copy wait.
    std::vector<unsigned char> command_staging(Size, Stale), consumed;
    Submission submission{command_staging, consumed};
    auto command_copy = packet.item;
    command_copy.destination =
        reinterpret_cast<unsigned long long>(command_staging.data());
    Ps4Copy::QueueCopy(command_copy);
    ok &= Check(command_staging == std::vector<unsigned char>(Size, Stale),
                "command-thread upload remains batched before handoff");
    {
        Vulkan::DrawPipe submitting_pipe{&SubmitOnStageB, &submission};
        submitting_pipe.Begin(0);
        submitting_pipe.Commit(0);
        submitting_pipe.Drain();
        ok &= Check(consumed == guest,
                    "stage B's nested submission sees stage A's earlier upload");
    }
    // Clean up even under the negative control; do not repair the captured consumption.
    Ps4Copy::WaitAsync();
    std::puts(ok ? "draw pipe copies: ok" : "draw pipe copies: FAILED");
    return ok ? 0 : 1;
}
