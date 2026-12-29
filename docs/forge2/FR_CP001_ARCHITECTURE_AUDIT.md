# FR-CP-001 — Complete Host Renderer Architecture Audit

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Checkpoint:** FR-CP-001 (Audit Only — No Code Changes, No Builds, No Launches)  
**Date:** 2026-12-28  
**Branch / Base:** `research/forge2-renderer` @ `ab9443d9` (game code identical to `bd8116e5`, owner copy B `v0.2.86-tsr-preview.8`)  
**Author:** Antigravity (AI Senior Graphics Engineer)

**Evidence labels used throughout:**  
- **[C]** Confirmed directly in source code (`file:line` cited).  
- **[M]** Confirmed measurement from sealed reports or runtime logs.  
- **[O]** Owner observation (not a controlled benchmark average).  
- **[H]** Engineering hypothesis / inference (requires future controlled measurement).  
- **[U]** Unknown / missing evidence.

---

## 1. Executive Summary of Audit Findings

1. **Co-limiting two-stage CPU bottleneck [M + C]:** Both Stage A (`shadPS4:GpuCommandProcessor`) and Stage B (`ps4:DrawRec`) are near-equally saturated. In the owner's 700 s `preview.8` session (`20261229T041754.649285Z-boot.log:27234-27237`), Stage A consumed **81.3%** of one core and Stage B consumed **80.9%** of one core. Delay-injection sensitivity (FORGE-CP-001, street, NTS on) confirms **0.32 ± 0.06 ms/ms** for Stage A and **0.37 ± 0.06 ms/ms** for Stage B. Optimizing either stage alone hits an Amdahl wall near 32–37% return on saved work.
2. **Critical source discovery — `TextureSetMemo` is dead code on `preview.8` [C]:** `DefaultWorkerCount()` in `vk_draw_prep.cpp:50-58` returns `0` (disabled after speculative SRT snapshots caused malformed descriptors). Consequently, `prepared == nullptr` on 100% of draws. `Rasterizer::BindTexturesFromSet()` (`vk_rasterizer.cpp:3305`) immediately returns `false` when `!prepared`. The 32,768-slot `TextureSetMemo` (which previously delivered 84% hits and +5.6% FPS in `docs/parallel_gpu.md`) has a **0% hit rate** on `preview.8`, and Stage B redundantly re-fetches T#/S#/V# sharps, re-hashes T# descriptors, and rebuilds dynamic vertex inputs on every draw.
3. **Vulkan command recording (`ps4:VkRecorder`) is NOT the bottleneck [M + C]:** CP-021 measured 3.73 ms/frame of recorder work (81% idle). Its 67.3% CPU time in the 700 s boot log includes its 200 µs spin loop (`vk_scheduler.cpp:329-339`). Parallel Vulkan secondary command buffers would not meaningfully shorten the critical path and would add render-pass/barrier complexity.
4. **Cross-cache coupling blocks naive horizontal splits of Stage B [C]:** `BufferCache` and `TextureCache` call into each other across at least 7 paths (`SynchronizeMemoryFromImage`, `MaterializeHtile`, `ResolveReadbacks`, `InvalidateMemory`, `InvalidateMemoryFromGPU`, `ObtainBufferForImage`, `NoteMetaShaderWrite`) and share mutable `Runtime::barrier_tracker` and `Image::binding` state.
5. **TSR HUD replay introduces per-draw render-pass ping-ponging and full barriers [C + H]:** `OrderTsr::AfterDraw()` (`vk_order_tsr.cpp:312-483`) and `ReplayTsrDraw()` (`vk_rasterizer.cpp:1283-1342`) end the active dynamic render pass, emit an `eAllCommands` `VkMemoryBarrier2`, re-run `Pipeline::BindResources` + `UpdateDynamicState`, and open a separate render pass for each replayed HUD/tonemap/letterbox draw. This is a primary candidate hypothesis **[H]** for why DLSS Ultra Performance (44–46 FPS) trailed DLSS OFF (49 FPS) in the owner's "Oh, The Humanity!" observation **[O]**.
6. **Shutdown 2 s timeout is bounded but not proof of GPU completion [C]:** `FinishGpu()` (`gpu/shim/ps4gpu.cpp:233-249`) waits at most 2,000 ms for `Presenter::FinishForExit()` (`Scheduler::submit_mutex.lock(); device.waitIdle();`) on a detached thread, then calls `std::_Exit(0)`. If the 2 s timer expires, in-flight DLSS/GPU work can still fault `nvlddmkm`. Guest `exit()`, crash paths, and exit 23 bypass `FinishGpu()` entirely.

---

## 2. End-to-End Trace of One Representative Draw

Representative case: an indexed direct graphics draw (`PM4ItOpcode::DrawIndex2`) on `v0.2.86-tsr-preview.8` (`ORDER1886_DRAW_PIPE` on by default for ≥8 threads, `ORDER1886_PREP_WORKERS=0`, `ORDER1886_VK_RECORD_THREAD` on by default, Native Thread Sync on).

```mermaid
flowchart TD
    G["Guest Thread (main / Task Kernel)<br/>sceGnmSubmitCommandBuffers"] -->|"Copies DCB/CCB into GpuQueue<br/>locks m_access + submit_mutex<br/>notifies submit_cv"| A
    subgraph StageA["Stage A: shadPS4:GpuCommandProcessor"]
        A["Liverpool::Process() -> ProcessGraphics()<br/>liverpool.cpp:159, 829"]
        A --> A1["ApplyGraphicsRegisterPacket()<br/>updates regs, gfx_reg_checksum, pipe_dirty"]
        A1 --> A2["Rasterizer::Draw()<br/>vk_rasterizer.cpp:988"]
        A2 --> A3["PipelineCache::GetGraphicsPipeline()<br/>SearchBinaryInfo + RefreshFlatBuf + StageSpecialization"]
        A3 --> A4["Rasterizer::PostDraw()<br/>CollectRingBindings -> ConstantRing (256 MiB)<br/>packs dirty 32-word blocks + UD + flatbuf"]
    end
    A4 -->|"16 MiB SPSC DrawPipe ring<br/>vk_draw_pipe.h:Begin/Commit"| B
    subgraph StageB["Stage B: ps4:DrawRec"]
        B["Rasterizer::RunDrawPacket()<br/>applies RegDirty blocks to pipe_regs<br/>installs thread_local ud_snapshots"]
        B --> B1["Rasterizer::DrawRecord()<br/>vk_rasterizer.cpp:1058"]
        B1 --> B2["PrepareRenderState() + PrepareTsrDraw()<br/>FindTargetMemoized -> Image::binding.is_target"]
        B2 --> B3["BindResources(): BindBuffers + BindTextures + BindSamplers<br/>ObtainBuffer, FindImage/FindTexture, runtime.Transit"]
        B3 --> B4["BeginRendering() (BeginMemo fast path)<br/>Resolve/EmitVertexBuffers + IndexBuffer<br/>FlushResolveBarriers"]
        B4 --> B5["Pipeline::BindResources()<br/>pushConstants + pushDescriptorSet or updateDescriptorSets"]
        B5 --> B6["UpdateDynamicState() + scheduler.BeginRendering()<br/>scheduler.Record(bindPipeline + drawIndexed)<br/>ReplayTsrDraw() if post-tonemap TSR"]
    end
    B6 -->|"32 KiB RecordChunk batches<br/>recorder_mutex + recorder_cv"| R
    subgraph Recorder["Vulkan Recorder: ps4:VkRecorder"]
        R["Scheduler::RecorderThread()<br/>vk_scheduler.cpp:323<br/>chunk->Execute(current_cmdbuf)"]
    end
    R -->|"On frame end / Flush:<br/>DrainDrawPipe + submit_mutex +<br/>SyncRecording + WaitHostCopies"| S["vkQueueSubmit()<br/>signals timeline work_semaphore"]
    S --> P["shadPS4:PresentThread<br/>Presenter::Present() -> vkQueuePresentKHR"]
```

### Step-by-Step Source Trace

| Step | Thread | File & Function | Exact Operations Performed |
|---|---|---|---|
| 1. Ingestion | Guest (`main` / `Task Kernel`) | `liverpool.cpp` `SubmitGfx` | Copies guest DCB/CCB into `mapped_queues[0]` under `m_access`, increments `num_submits`, notifies `submit_cv`. (When `draw_prep->Enabled()` is false—default on preview.8—`Build`/`Enqueue` are skipped.) |
| 2. Dispatch loop | Stage A (`shadPS4:GpuCommandProcessor`) | `liverpool.cpp:159-261` `Liverpool::Process` | Wakes on `submit_cv`, drains `ProcessCommands()`, round-robins `mapped_queues[curr_qid]` coroutines (`Task::Handle`). On `submit_done`: `OnSubmit()`, `Flush()`, `DrainDrawPipe(ReasonSubmissionEnd)`, `WaitDeferredSignals()`, `work_retired = true`, `IrqC::Signal(GpuIdle)`. |
| 3. PM4 decode | Stage A | `liverpool.cpp:829-1066` `ProcessGraphics` | Walks Type-2/Type-3 PM4 packets. Calls `ApplyGraphicsRegisterPacket(regs, header, gfx_reg_checksum, &pipe_dirty)` (`liverpool.cpp:603-722`), which `memcpy`s register ranges, sets 32-word dirty bits in `pipe_dirty`, and folds every packet word into `gfx_reg_checksum`. Non-pipelined opcodes call `DrainDrawPipe()` + `WaitDeferredSignals()`. |
| 4. Pipeline lookup | Stage A | `vk_rasterizer.cpp:988-1026` `Draw` -> `vk_pipeline_cache.cpp:849-974` `GetGraphicsPipeline` | `prepared` is `nullptr` (workers=0). Calls `SeedWorkerCaches()`, `PublishShaders()`, `PublishGraphics()`, `PumpWarmUp()`, then `RefreshGraphicsKey(sel)`: calls `AmdGpu::GetParams()` -> `SearchBinaryInfo()` (`regs_shader.h:224-241`, word-by-word scan on every draw), refreshes `Info::flattened_ud_buf` (walking guest SRT pointers), builds `StageSpecialization` + `GraphicsPipelineKey`, looks up `graphics_pipelines` hash map. |
| 5. Constant capture & packing | Stage A | `vk_rasterizer.cpp:513-704` `CollectRingBindings`, `PostDraw` | Scans `pipe_dirty.blocks` bit-by-bit on Windows/libc++ (`vk_rasterizer.cpp:597-603`). For each shader stage, `CollectRingBindings` copies `Flatbuf` and read-only buffers `<= 16 KiB` (not GPU-modified, no pending write overlap) into `ConstantRing` (256 MiB host-mapped ring). Writes `DrawPacket` + dirty 32-word register blocks + `PacketStage` + `RingBinding[]` + `user_data` + `flattened_ud_buf` into the 16 MiB `DrawPipe` SPSC ring. Calls `Ps4Copy::FlushBatch()` and `published.store(..., seq_cst)`. |
| 6. Packet unpack | Stage B (`ps4:DrawRec`) | `vk_draw_pipe.h:189-275`, `vk_rasterizer.cpp:732-875` `RunDrawPacket` | Polls `published` (spins 200 µs on ≥12 threads, 50 µs on <12, then `wake.wait`). Copies dirty 32-word blocks into `pipe_regs`, installs `thread_local Shader::Info::ud_snapshots` and `ring_stages`, sets `stage_regs = &pipe_regs`. Dispatches to `DrawRecord`. |
| 7. Target & TSR prep | Stage B | `vk_rasterizer.cpp:1058-1120` `DrawRecord`, `PrepareRenderState`, `PrepareTsrDraw` | Polls `FrameCapture`, `scheduler.PopPendingOperations()` (throttled to 1/32 calls). `PrepareRenderState` resolves CB/DB targets via `FindTargetMemoized` (last-target + `target_memo` keyed by `RegistryGeneration`), sets `image.binding.is_target = 1`. Calls `OrderTsr::DrawJitter()` to compute sub-pixel jitter and LOD bias. |
| 8. Resource binding | Stage B | `vk_rasterizer.cpp:2599-3386` `BindResources`, `BindBuffers`, `BindTextures`, `BindSamplers` | **Buffers:** uses `RingBinding` if Stage A copied it; else `desc.GetSharp(stage)` -> `buffer_cache.ObtainBuffer()` -> `texture_cache.InvalidateMemoryFromGPU()` (if written) -> `runtime.IsBufferAccessed()`. **Textures:** `BindTexturesFromSet` returns `false` (`!prepared`); loops over all T#s, calls `image_desc.GetSharp(stage)` -> `CachedImageDescEntry` (2-way/4096) -> `texture_cache.FindImage`/`FindTexture` -> `UpdateImage` (lock-free fast path if clean & tracked) -> `runtime.Transit()`. **Samplers:** `texture_cache.GetSampler()`. |
| 9. Render pass & geometry | Stage B | `vk_rasterizer.cpp:3388-3869` `BeginRendering`, `Resolve/EmitVertexBuffers`, `FlushResolveBarriers` | `BeginRendering` checks `BeginMemo` (hits ~90% of draws); on miss runs `BeginRenderingFull` (proxies, HTILE draw expand, attachment transitions, `EndRendering` on mismatch). Resolves and emits vertex/index buffers. Flushes pending barriers via `runtime.FlushBarriers()`. |
| 10. Descriptors & dynamic state | Stage B | `vk_pipeline_common.cpp:33-104`, `vk_rasterizer.cpp:4122-4279` | `Pipeline::BindResources`: records `pushConstants`; if `uses_push_descriptors`, copies `WriteDescriptorSet` + info arrays into `RecordChunk` and records `pushDescriptorSetKHR`; else allocates from `desc_heap.Commit`, calls `vkUpdateDescriptorSets` synchronously on Stage B, and records `bindDescriptorSets`. `UpdateDynamicState` emits dirty dynamic-state closures via `DynamicState::CommitWith`. |
| 11. Draw emission & TSR replay | Stage B | `vk_rasterizer.cpp:1169-1263`, `1283-1342` | `scheduler.BeginRendering(state)`, records `bindPipeline` + `drawIndexed`. If `OrderTsr::Enabled()` and post-tonemap, `ReplayTsrDraw()` closes the pass, emits a full `eAllCommands` barrier, re-binds descriptors & dynamic state, opens a new pass on `OwnImage`, and re-draws at output resolution. Calls `ResetBindings(false)` and `scheduler.KickRecording()` (hands off `RecordChunk` at ≥32 KiB). Stamps `constant_ring->Stamp(packet.ring_end)`. |
| 12. Vulkan recording | `ps4:VkRecorder` | `vk_scheduler.cpp:323-365` `RecorderThread` | Spins up to 200 µs (20 µs on <12 threads), dequeues `RecordChunk` under `recorder_mutex`, executes all recorded Vulkan API lambdas into `current_cmdbuf`, recycles chunk to `free_chunks`. |
| 13. Queue submission | Stage A (on `submit_done`) or Stage B (on flush/pressure) | `vk_scheduler.cpp:460-531` `SubmitExecution` | Calls `DrainDrawPipe()`, locks global `Scheduler::submit_mutex`, invokes `on_submit` (`runtime.FlushBarriers()`, `buffer_cache.SubmitPendingArenaBinds()`), `EndRendering()`, `SyncRecording()`, `WaitHostCopies()` (waits for `ps4:Copy0..N`), `current_cmdbuf.end()`, `vkQueueSubmit` signaling timeline `work_semaphore`, allocates next `current_cmdbuf`, calls `PopPendingOperations()`. |
| 14. Presentation | `shadPS4:PresentThread` | `vk_presenter.cpp:1203-1339` `Presenter::Present` | Waits on swapchain acquire + frame timeline semaphore, blits/crops/overlays (`Ps4Overlay::Render`), flushes `present_scheduler`, acquires `Scheduler::submit_mutex` for `vkQueuePresentKHR` (and swapchain recreation if needed). |

---

## 3. Per-Draw Operation Classification (Audit Section 5.B)

Every operation executed during a direct draw is classified below with source evidence.

| Operation | Current Thread | Classification | Evidence & Rationale |
|---|---|---|---|
| PM4 packet framing & `ApplyGraphicsRegisterPacket` | Stage A | **Strictly sequential** | Register state is inherited across draws and command buffers; only 8% of DCBs start with `ClearState` (`docs/parallel_gpu.md:14`). |
| `HashRegisterPacket` (every register packet word) | Stage A | **Potentially redundant** | Only consumed by `draw_prep` (`vk_draw_prep.h:83`, `vk_pipeline_cache.cpp:818`), which is OFF (`worker_count == 0`). Still executes on every `SetContextReg`/`SetShReg` packet (`liverpool.cpp:721`)! |
| `AmdGpu::SearchBinaryInfo` (shader marker scan) | Stage A | **Cacheable across draws / frames** | Has an O(1) `0xBEEB03FF` fast path (`regs_shader.h:225-231`), but most draws miss it and scan linearly up to `0x4000` dwords (`regs_shader.h:232-241`), costing 14.2% of Stage A [M]. Guest shader code pages are **not** write-protected, so a Stage-A-local `(code_ptr -> {bininfo_offset, hash, length})` cache must validate the `BinaryInfo` header at `code + bininfo_offset` in O(1) on every hit (plus clear on `UnmapMemory`/`ForgetMemory`). |
| `Shader::Info::RefreshFlatBuf` (SRT walk) | Stage A | **Sequential state tracking with parallelizable derived work** (only *after* DMA/WriteData ordering) | Walks guest pointers from `user_data`. Earlier speculative workers (`vk_draw_prep.cpp`) hit malformed descriptors because guest memory was mutated concurrently. Safe only after Stage A reaches the draw in stream order (or with captured snapshot). |
| `StageSpecialization` & `GraphicsPipelineKey` lookup | Stage A | **Cacheable across draws** (dirty-register gated) / **Parallelizable after immutable state capture** | 10.7% of Stage A [M]. Recomputed from scratch every draw even when only a subset of context/SH registers changed. |
| `PostDraw` `pipe_dirty.blocks` bitset scan | Stage A | **Potentially redundant (suboptimal)** | 5.7% of Stage A on Windows/libc++ [M]: loops 1 bit at a time (`vk_rasterizer.cpp:597-603`) instead of 64-bit word `std::countr_zero`. |
| `CollectRingBindings` (constant copies) | Stage A | **Parallelizable after immutable state capture** (or batch-deduplicated) | 21.1% of Stage A [M]. Copies `Flatbuf` + small read-only buffers into `ConstantRing` (`desc.GetSharp`, `ClampRangeSize`, `CopySparseMemory`, `Flush`). Calls `buffer_cache.IsRegionGpuModified()` (which performs an unlocked 4 KiB bitset scan in `RegionManager::gpu` + lock-free `PendingReadback` check — **no `gpu_ranges_mutex` lock**, though Stage A reads non-atomic `RegionBits` concurrently with Stage B/guest writes). |
| `PrepareRenderState` (`FindTargetMemoized`) | Stage B | **Cacheable across draws** (already memoized) | `last_targets[]` + `target_memo` hit on repeated targets; mutates `image.binding.is_target` (unsafe to parallelize without per-draw scratch). |
| `BindTexturesFromSet` (`TextureSetMemo`) | Stage B | **Cacheable across draws** — **currently DEAD [C]** | Gated on `if (!prepared)` (`vk_rasterizer.cpp:3305`), which is always true when `ORDER1886_PREP_WORKERS=0`. Re-enabling via Stage A or Stage B hashing recovers ~84% hit rate without speculative workers. |
| `BindTextures` sharp fetch + `ImageDescHash` + `CachedImageDescEntry` | Stage B | **Parallelizable after immutable state capture** (pure part) / **Unsafe under current ownership** (cache mutation) | Pure T# extraction & hashing can run on immutable `flatbuf`; `FindImage`/`FindTexture`/`UpdateImage` touch `slot_images`, `image.binding`, and `texture_cache.mutex`. |
| `BindBuffers` (`ObtainBuffer`, `IsBufferAccessed`, `InvalidateMemoryFromGPU`) | Stage B | **Unsafe to parallelize under current ownership** | Mutates `BufferCache` arenas, `gpu_modified_ranges`, `TextureCache` invalidation, and `Runtime::barrier_tracker`. |
| `Runtime::Transit` & `FlushBarriers` | Stage B | **Strictly sequential** | Image layouts and `BarrierTracker` intervals depend on exact draw order across the single command stream (`vk_runtime.h:123-125`). |
| `BeginRendering` (`BeginMemo`) | Stage B | **Cacheable across draws** (already ~90% hits [M]) | Mutates `Scheduler::is_rendering` and `render_state`; strictly ordered with barriers. |
| `ResolveVertexBuffers` / `ResolveIndexBuffer` | Stage B | **Sequential state + parallelizable derived work** | V# extraction, `TrySurfaceFormat`, attribute/binding desc construction, and address range merging are pure; `ObtainBuffer` is sequential. |
| `Pipeline::BindResources` (`vkUpdateDescriptorSets` / push descriptor staging) | Stage B | **Parallelizable after immutable state capture** (for descriptor writes) / **Sequential** (for `bindDescriptorSets` order) | 10.1% of Stage B [M] (4.6% set allocation). On non-push-descriptor pipelines, `desc_heap.Commit` + `vkUpdateDescriptorSets` runs synchronously on Stage B (`vk_pipeline_common.cpp:95-99`). |
| `UpdateDynamicState` | Stage B | **Strictly sequential** (dirty-bit diff) | Fast dirty-flag diff against `Scheduler::dynamic_state` (`vk_scheduler.h:186-348`). |
| `ReplayTsrDraw` (`OrderTsr::AfterDraw`) | Stage B | **Potentially redundant (excessive barriers/passes)** | Emits `EndRendering()` + `eAllCommands` `MemoryBarrier2` + `BindResources` + `BeginRendering()` per HUD draw (`vk_order_tsr.cpp:474`, `vk_rasterizer.cpp:1325-1341`). |
| `RecorderThread` (`chunk->Execute`) | `ps4:VkRecorder` | **Independently parallelizable in theory, unnecessary in practice** | Only 3.73 ms/frame useful work (81% idle [M]). |

---

## 4. Vulkan Backend & External Synchronization Audit (Audit Section 5.D)

### Command Pools, Buffers, and Queues
- **Three `Scheduler` instances** exist in `Presenter` (`vk_presenter.h:155-158`): `draw_scheduler` (threaded recording ON, `ps4:VkRecorder`), `present_scheduler` (direct recording), and `flip_scheduler` (direct recording).
- Each `Scheduler` owns one `CommandPool` (`vk_resource_pool.h`) and one active primary `vk::CommandBuffer` (`current_cmdbuf`, `eOneTimeSubmit`). No secondary command buffers are used anywhere in the renderer **[C]**.
- **Vulkan External Synchronization (`VkQueue`, `VkCommandPool`, `VkCommandBuffer`, `VkDescriptorPool`):**
  - Per Vulkan 1.3 spec §6.1 / §5.4, `vkQueueSubmit`, `vkQueuePresentKHR`, and `vkQueueWaitIdle` require external synchronization on the `VkQueue` handle (`VUID-vkQueueSubmit-queue-00064`, `VUID-vkQueuePresentKHR-queue-01809`).
  - **Current enforcement:** All three schedulers and `Presenter::Present` / `RecreateSwapchain` / `FinishForExit` serialize queue access via the global `static std::mutex Scheduler::submit_mutex` (`vk_scheduler.cpp:29, 462`, `vk_presenter.cpp:1327, 1345`).
  - **Confirmed violation (existing review note):** `order1886_fsr4.cpp:398` calls `vkQueueWaitIdle` without holding `Scheduler::submit_mutex` (rare FSR 4 slot recovery path, inactive on RTX 5050).
  - **Command pool ownership:** `draw_scheduler`'s `current_cmdbuf` is mutated by `ps4:VkRecorder` during `chunk->Execute()` and ended/reset by the submitting thread only after `SyncRecording()` (`vk_scheduler.cpp:482`). Any future multi-threaded recording would require **strictly thread-local `VkCommandPool`s** (`VUID-vkBeginCommandBuffer-commandPool-00049` / external sync on `commandPool`) and **thread-local `VkDescriptorPool`s** if allocating descriptor sets concurrently.
  - **Render passes:** Uses `VK_KHR_dynamic_rendering` (`vkCmdBeginRendering` / `vkCmdEndRendering`). Secondary command buffers under dynamic rendering require `VK_RENDERING_CONTENTS_SECONDARY_COMMAND_BUFFERS_BIT` and cannot execute `vkCmdPipelineBarrier2` across attachments without ending the render pass, making secondary command buffers incompatible with intra-pass barrier flushes (`vk_rasterizer.cpp:3843-3868`).

### Synchronization Primitives & Barriers
- **Timeline semaphore:** `MasterSemaphore` (`vk_semaphore.h`) wraps a Vulkan timeline semaphore (`work_semaphore`) incremented per `SubmitExecution()`. Used for deferred resource destruction (`DeferOperation`, `DeferPriorityOperation`), `ConstantRing` retirement, and `OrderResolve` provider frame lifetime (`kTickRing = 8`).
- **Barriers:** `Runtime::barrier_tracker` tracks buffer/image hazards. `Runtime::Transit` accumulates `VkImageMemoryBarrier2` entries and `memory_barrier`; `FlushBarriers()` closes any open render pass (`EndRendering()`) and records `vkCmdPipelineBarrier2`.
- **Host copies:** `Ps4Copy` worker threads (`ps4:Copy0..N`) execute async guest-to-staging `memcpy`s. `Scheduler::WaitHostCopies()` joins both recorder-queued copies and `Ps4Copy::WaitAsync()` before `vkQueueSubmit` (`vk_scheduler.cpp:484`).

---

## 5. Temporal Reconstruction & "Oh, The Humanity!" Session Audit (Audit Section 5.F)

### Graphics Path Mapping
1. **Scene passes (R = reduced size, e.g., 1280×533 for DLSS Ultra Performance at 1920 output):**
   - `OrderTsr::DrawJitter()` (`vk_order_tsr.cpp:249-290`) applies Halton sub-pixel viewport jitter and negative texture LOD bias to depth-tested scene draws once the scene depth target is seen.
   - Half-resolution passes (e.g., 640×266 particles/HDR) receive `0.5×` jitter.
2. **Temporal Resolve interception (`CS 0x92311aca`, `vk_order_resolve.cpp`):**
   - Intercepts the game's temporal resolve compute dispatch. Runs `order_resolve_prep.comp` to unpack color, motion vectors, depth, and exposure into `Resolve::targets[0..2]`.
   - When `R == T` (native AA): invokes DLSS / FSR 3.1 immediately into `targets[3]`.
   - When `R < T` (super resolution): marks `pending = true` and defers provider execution until the tonemap draw (`UpscaleSceneForTonemap`), copying `targets[0]` back to the game's R-sized output so intermediate post-processing stays valid.
3. **Tonemap, FXAA skip, Letterbox, and HUD composition (`vk_order_tsr.cpp:312-483`):**
   - On `OrderHdr::TonemapPsHash`: runs DLSS/FSR 3.1 (`R -> T`), creates/ensures `OwnImage tone` at `T`, emits `Barrier(scheduler, tone)` (`EndRendering()` + `eAllCommands`), and replays the tonemap draw at `T`.
   - On `FxaaPsHash`: copies `tone -> ldr` via `vkCmdBlitImage` (nearest) with `Barrier(scheduler, ldr)` — skipping FXAA filtering.
   - On `LetterboxPsHash`: creates/ensures `OwnImage display` at output size, emits `Barrier(scheduler, display)`, and replays letterbox into `display`.
   - **On EVERY subsequent HUD draw targeting `ldr_id` or `display_id`:** `AfterDraw()` calls `Barrier(scheduler)` (`EndRendering()` + full `eAllCommands` `MemoryBarrier2`), and `ReplayTsrDraw()` re-runs `Pipeline::BindResources`, `UpdateDynamicState`, `BeginRendering(replay.state)`, and `drawIndexed`/`draw`.
4. **Presentation (`vk_order_tsr.cpp:485-502`):** `DisplayOverride()` substitutes `s.display.image` for the game's R-sized display buffer in `Presenter::PrepareFrame`.

### Audit of the 700 s `preview.8` Boot Log (`20261229T041754.649285Z-boot.log`)
- **Verified facts [M]:**
  - Runtime: `B-TSR-candidate\The Order 1886\bin\order1886-runtime.exe`, output `1920x1080`, `VSync off (Mailbox)`, `Native Thread Sync on`, `Native Frame Pacing off`, `frame limit 60 FPS`, `draw preparation workers: 0 (+1 scanner, 16 hardware threads)`.
  - First segment: `DLSS 310.9.16 / preset K` native `1920x800` for `16,200` reconstructed frames.
  - Live switch: `Render size: 1920 -> 1280x720 (result 0, 0 targets moved, 13 kept, 104.8 ms)` -> `DLSS` `1280x533 -> 1920x800` for `12,600` additional frames (`28,800` total in 700 s).
  - Thread CPU totals over 700 s: `shadPS4:GpuCommandProcessor` **81.3%**, `ps4:DrawRec` **80.9%**, `ps4:VkRecorder` **67.3%**, `main` **31.8%**, 4× `Task Kernel` **30.4–31.5%** each, 4× `ps4:Copy` **1.9–2.1%** each.
  - Clean exit: `Window: closed by user`, zero `still busy after 2 s` warning.
- **Missing evidence [U]:** The boot log does not record chapter/scene identifiers or per-second FPS/frame-time series. Scene identity ("Chapter VI, Scene 01 — Oh, The Humanity...") is confirmed by the owner **[O]**, not independently logged in the boot file.

---

## 6. Shutdown & DLSS Safety Audit (Audit Section 6)

Inspected in `gpu/shim/ps4gpu.cpp:233-249, 287-293` and `gpu/shadps4/video_core/renderer_vulkan/vk_presenter.h:114-117`:

```cpp
// gpu/shim/ps4gpu.cpp:233-249
static void FinishGpu() {
    if (!presenter) return;
    static std::atomic<bool> done{false};
    std::thread([] {
        presenter->FinishForExit(); // Scheduler::submit_mutex.lock(); device.waitIdle();
        done = true;
    }).detach();
    for (int ms = 0; ms < 2000 && !done; ++ms) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (!done) {
        std::printf("GPU: still busy after 2 s, closing anyway\n");
        std::fflush(stdout);
    }
}
```

### Exact Behavior When the 2-Second Timeout Expires [C]
1. `ps4:window` logs `GPU: still busy after 2 s, closing anyway`, flushes `stdout`, and immediately calls `std::_Exit(0)`.
2. The detached helper thread is **still blocked** either waiting to acquire `Scheduler::submit_mutex` (if Stage A/B or `PresentThread` is mid-submission) or inside `vkDeviceWaitIdle()`.
3. **Critical invariant violated on timeout:** Process teardown proceeds **while GPU/DLSS command buffers remain in flight**. On NVIDIA Windows drivers, abrupt process termination with active DLSS/optical-flow/compute queues is the exact mechanism behind `nvlddmkm` events 153/13 (and probable cause of the 2026-12-28 0x119 BSOD). **A 2 s timeout is NEVER proof that GPU work completed.**
4. **Uncovered exit paths [C]:** Guest `exit()`, `exit(23)`, signal/crash handlers, and external process termination do not call `FinishGpu()`.
5. **Re-entrancy/deadlock hazard:** Because `FinishForExit()` takes `Scheduler::submit_mutex` and never releases it, if any thread is blocked on a host resource held by `ps4:window` while holding `submit_mutex`, the detached thread will deadlock until the 2 s timeout fires.

---

## 7. Summary of Confirmed vs. Suspected Bottlenecks

| Bottleneck | Status | Evidence |
|---|---|---|
| Stage A + Stage B co-limiting CPU critical path | **Confirmed [M]** | 81.3% / 80.9% core usage in 700 s preview.8 log; 0.32 / 0.37 delay shares (FORGE-CP-001). |
| `TextureSetMemo` dead on `preview.8` (`!prepared`) | **Confirmed [C]** | `vk_draw_prep.cpp:57` (`return 0`), `vk_rasterizer.cpp:3305` (`if (!prepared) return false`). |
| Stage A `CollectRingBindings` (21.1%), `SearchBinaryInfo` (14.2%), `StageSpecialization` (10.7%), libc++ bitset scan (5.7%) | **Confirmed [M + C]** | FORGE-CP-001 & Stage 3 gate samples; `regs_shader.h:224`, `vk_rasterizer.cpp:513, 597`. |
| Stage B texture binding (31%), buffer binding (13%), image barriers (10.5%), descriptor binding (10%) | **Confirmed [M + C]** | FORGE-CP-001 & Stage 3 gate samples; `vk_rasterizer.cpp:2599-3386`, `vk_pipeline_common.cpp:33-104`. |
| Unnecessary `HashRegisterPacket` on every register write when `draw_prep` is OFF | **Confirmed [C]** | `liverpool.cpp:721` hashes every packet unconditionally. |
| TSR HUD replay per-draw `EndRendering` + `eAllCommands` barrier overhead | **Confirmed in code [C]; ms impact unmeasured [H]** | `vk_order_tsr.cpp:474`, `vk_rasterizer.cpp:1283-1342`. Candidate cause of DLSS UP (44–46 FPS) < DLSS OFF (49 FPS) in OTH. |
| `ps4:VkRecorder` / Vulkan recording throughput | **Refuted as primary bottleneck [M]** | 3.73 ms/frame useful work, 81% idle (CP-021). |
| GPU rasterization at 1080p / DLSS Ultra Performance | **Refuted in street [M]; unconfirmed in OTH [U]** | Street GPU busy 12.5 ms at 1920, 15.3 ms at 4K DLSS UP; OTH requires controlled `BENCH-CH06-S01-OTH` timeline. |
