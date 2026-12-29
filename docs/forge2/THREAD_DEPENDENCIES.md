# FR-CP-001 — Thread Architecture & Dependency Map

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Date:** 2026-12-28  
**Base:** `research/forge2-renderer` @ `ab9443d9`

---

## 1. Complete Thread Inventory

| Thread Name | Created In | Responsibility | Input Queue / Trigger | Output Queue / Target | Shared Mutable State | Blocking Dependencies & Locks |
|---|---|---|---|---|---|---|
| `main` + 4× `Task Kernel` | Guest runtime (`src/runtime_thread.c`) | Guest game logic, Gnmx command buffer building, `sceGnmSubmitCommandBuffers` / `sceGnmSubmitDone` | Guest OS/scheduler | `Liverpool::mapped_queues[0..N]` | Guest memory, `mapped_queues[q].m_access`, `submit_mutex` | Blocks on `sceGnmSubmitDone` (`IrqC::GpuIdle` / `work_retired`), guest `WaitRegMem` labels, page faults (`mprotect` / `Rasterizer::OnWriteFault`) |
| `shadPS4:GpuCommandProcessor` (**Stage A**) | `liverpool.cpp:87` | PM4/CE/ASC decoding, register file (`liverpool->regs`), `PipelineCache::GetGraphicsPipeline`, `CollectRingBindings` -> `ConstantRing`, `PostDraw` packing | `mapped_queues[].submits`, `command_queue` (`submit_mutex` + `submit_cv`) | `DrawPipe` 16 MiB SPSC ring (`published` atomic) | `liverpool->regs`, `pipe_dirty`, `pending_fences`, `pending_writes`, `PipelineCache`, `ConstantRing` (producer), `RegionManager::gpu` (unlocked read — non-atomic `RegionBits` hazard) | `DrawPipe::Drain()` (spin 4096 + yield on `consumed`/`flushed`), `ConstantRing::WaitForStamp`, `WaitDeferredSignals()`, `Scheduler::submit_mutex` (on `Flush`) |
| `ps4:DrawRec` (**Stage B**) | `vk_draw_pipe.h:40` | Owns caches & Vulkan state while packets are in flight: `DrawRecord`, `DispatchRecord`, `BindResources`, `BeginRendering`, barriers, descriptor updates, `ReplayTsrDraw` | `DrawPipe` ring (`published`, spins 200 µs / 50 µs then `wake.wait`) | `Scheduler::recorder_queue` (32 KiB `RecordChunk`s), `ConstantRing::stamps` (producer), `Ps4Copy` thread-local batch | `pipe_regs`, `BufferCache`, `TextureCache`, `Runtime::barrier_tracker`, `Scheduler::dynamic_state`, `OrderTsr::State`, `OrderResolve::State` | `recorder_mutex` (chunk handoff), `TextureCache::mutex` (slow path), `BufferCache::gpu_ranges_mutex`, `Scheduler::submit_mutex` (on mid-frame flush), `WaitHostCopies()` |
| `ps4:VkRecorder` (**Recorder**) | `vk_scheduler.cpp:37` | Replays `RecordChunk` closures into `draw_scheduler.current_cmdbuf` | `recorder_queue` (spins 200 µs / 20 µs, then `recorder_cv`) | `vk::CommandBuffer` (`current_cmdbuf`), `free_chunks` | `current_cmdbuf` (exclusive until `SyncRecording`) | `recorder_mutex`, `recorder_cv`, `recorder_idle_cv` |
| `ps4:Copy0..N` (4 threads on 16T) | `ps4_copy.cpp` | Async guest-to-staging `memcpy` batches & parallel large uploads (`CopySparseMemory`) | `Ps4Copy` MPSC/batch queue | Staging buffer mapped memory, `AfterCopies` callbacks | Staging buffers | Joined by `Scheduler::WaitHostCopies()` before `vkQueueSubmit` |
| `shadPS4:PresentThread` | `videoout/driver.cpp` | Acquires swapchain image, runs `Presenter::Present` (blit, FSR 1/RCAS, F1 `Ps4Overlay`), `vkQueuePresentKHR` | VideoOut flip queue | Swapchain / WSI | `Presenter::free_queue` (`free_mutex`), `Swapchain` | `waitForFences(present_done)`, `Scheduler::submit_mutex` (for `Flush` and `vkQueuePresentKHR` / `Recreate`) |
| `ps4:window` | `gpu/shim/ps4gpu.cpp:274` | SDL3 event loop, input polling, clean exit (`FinishGpu` -> `std::_Exit(0)`) | OS window events | Input state, `Ps4Overlay` | `g_window` | `SDL_Delay(2)`; on close: 2 s poll on detached `FinishForExit()` thread |
| `ps4:ShaderCapture0..5` & `ps4:ShaderCompile0..5` | `vk_pipeline_cache.cpp:436-445` | Async GCN->SPIR-V translation & `vkCreateGraphicsPipelines` | `capture_compiler` / `compiler` queues | `pending_programs`, `pending_graphics` (published on Stage A) | `worker_pipeline_caches[i]` (per-worker `VkPipelineCache`) | Worker queue mutexes; Stage A polls `PublishShaders`/`PublishGraphics` |
| `ps4:LookAhead0..N` | `vk_pipeline_cache.cpp:448` | Background shader look-ahead pre-compilation | Look-ahead scan queue | `PipelineCache` | Read-only guest code scan | Low-priority background |
| `shadPS4:GpuSchedPriorityPendingOpsRunner` | `vk_scheduler.cpp:45` | Runs priority deferred ops (F12 screenshot readback, raw dumps) once `work_semaphore` reaches `gpu_tick` | `priority_pending_ops` (`priority_pending_ops_mutex` + CV) | Disk I/O, VMA destroy | `work_semaphore` | `work_semaphore.Wait(op.gpu_tick)` |
| `bb:DrawScan` (0 `bb:DrawPrep` workers) | `vk_draw_prep.cpp:50-58` | **Inactive on `preview.8`** (`DefaultWorkerCount() == 0`) | None (no submissions enqueued when `!Enabled()`) | None | None | Idle |

---

## 2. Critical Path & Synchronization Graph

```mermaid
sequenceDiagram
    participant Guest as Guest (main/Task Kernel)
    participant A as Stage A (GpuCommandProcessor)
    participant B as Stage B (ps4:DrawRec)
    participant Rec as ps4:VkRecorder
    participant Copy as ps4:Copy0..3
    participant GPU as Vulkan Queue (RTX 5050)

    Guest->>A: SubmitGfx(DCB, CCB)
    loop ~2,600 draws/frame
        A->>A: Decode PM4 + SearchBinaryInfo + GetGraphicsPipeline + CollectRingBindings
        A->>B: DrawPipe::Commit(DrawPacket)
        B->>B: Unpack regs + BindBuffers + BindTextures + BeginRendering + BindResources
        B->>Copy: QueueCopy (staging uploads)
        B->>Rec: KickRecording (32 KiB RecordChunk)
        Rec->>Rec: vkCmd* into current_cmdbuf
    end
    Note over A,B: Drains on DumpConstRam, ProcessCommands, unmet WaitRegMem, SubmitDone
    Guest->>A: SubmitDone()
    A->>B: DrainDrawPipe(ReasonSubmissionEnd)
    A->>Rec: SyncRecording()
    A->>Copy: WaitHostCopies()
    A->>GPU: vkQueueSubmit() under submit_mutex
    A->>Guest: IrqC::Signal(GpuIdle)
    GPU-->>GPU: Execute frame (~12.5 ms street)
```

---

## 3. Queue Capacity, Backpressure, and Lock Ordering

### Backpressure & Capacity
1. **`DrawPipe` ring (`vk_draw_pipe.h:177`):** 16 MiB contiguous ring buffer. If full, Stage A spins in `WaitForSpace()` (`__builtin_ia32_pause()`). With typical packets of ~0.5–2 KiB, 16 MiB holds ~8,000–32,000 packets (>3 full frames), so ring full is rare; instead, Stage A blocks at `DrainDrawPipe()` boundaries.
2. **`ConstantRing` (`vk_constant_ring.h:30`):** 256 MiB host-visible stream buffer, 1,024-entry `stamps` ring. Stage A retires stamps at half-full (512 entries); if full, waits on `scheduler.Wait(stamp.tick)`.
3. **`Scheduler::recorder_queue`:** Unbounded `std::deque<std::unique_ptr<RecordChunk>>` with `free_chunks` recycling; bounded in practice by `SyncRecording()` at submission end.
4. **Frame-in-flight bound (`Presenter::present_frames`):** Bounded by swapchain/frame pool (`frames queued 1` in `preview.8` log) via `free_cv` and `waitForFences(frame->present_done)`.

### Observed Lock Hierarchy (Deadlock-Free Invariant)
Any new renderer design **must** preserve this lock order:
1. **Never hold `Scheduler::submit_mutex` while calling `DrainDrawPipe()`:** `SubmitExecution()` explicitly calls `DrainDrawPipe()` *before* acquiring `submit_mutex` (`vk_scheduler.cpp:461-462`), because Stage B may call `SubmitExecution()` on cache pressure or readback.
2. **Never hold `recorder_mutex` while allocating `RecordChunk`:** `AcquireChunk()` releases `recorder_mutex` before `std::make_unique<RecordChunk>()` (`vk_scheduler.cpp:225-236`) because page faults can re-enter recording.
3. **`TextureCache::mutex` vs `BufferCache::gpu_ranges_mutex`:** Guest fault handlers (`OnWriteFault` -> `InvalidateMemory`) acquire `mapped_ranges_mutex` (shared), then `TextureCache::mutex` / `BufferCache::gpu_ranges_mutex`. Stage A calls `buffer_cache.IsRegionGpuModified()` inside `CollectRingBindings()`, which does **not** lock `gpu_ranges_mutex` (it reads `RegionManager::gpu` unlocked and checks `has_pending_readbacks` atomically), but this creates a latent data race on non-atomic `RegionBits` words mutated by Stage B/guest threads that should be hardened with atomic word operations.

---

## 4. Useful Execution Time vs. Blocked/Polling Time [M]

| Thread | Raw CPU Share (700 s preview.8 log) | Waiting / Polling Share (FORGE-CP-001 / Stage 3 gate) | Useful Work Share (estimated from CP-021 + Stage 3 gate) | Critical-Path Sensitivity (ms frame / ms thread) |
|---|---|---|---|---|
| **Stage A** (`GpuCommandProcessor`) | 81.3% | 11–13% waiting (drains + `submit_cv`) | ~70–87% of active time (~13.5 ms/frame pre-PGO) | **0.32 ± 0.06** |
| **Stage B** (`ps4:DrawRec`) | 80.9% | 18–22% waiting/polling (`DrawPipe` spin/wait) | ~78–82% of active time (~12–15 ms/frame pre-PGO) | **0.37 ± 0.06** |
| **Recorder** (`ps4:VkRecorder`) | 67.3% | ~81% idle/spinning (CP-021: 3.73 ms work / 19.69 ms frame) | ~19% of frame time | **0.80** (only when saturated; currently non-limiting) |
| **Guest** (`main` + 4× `Task Kernel`) | 30.4–31.8% each | Yields: 18.4M yields (3.54M sleeps @ 538 µs) | ~31% per thread | Not saturated on 16T; sensitive on 6-core CPUs (`730899a2`) |

> **Key conclusion:** Aggregate CPU utilization (26% across 16 threads in the 700 s log, 36–42% in the owner's OTH screenshots) does **not** indicate unused single-thread headroom. The frame is serialized by the coupled Stage A <-> Stage B pipeline, with ~1.5–2 cores of useful work tightly chained in stream order.
