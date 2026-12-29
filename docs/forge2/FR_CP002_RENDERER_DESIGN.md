# FR-CP-002 — Host Renderer Modernization Architecture Design

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Checkpoint:** FR-CP-002 (Design Only — No Code Changes, No Builds, No Launches)  
**Date:** 2026-12-28  
**Base:** `research/forge2-renderer` (post-FR-CP-001)  
**Author:** Antigravity (AI Senior Graphics Engineer)

---

## 1. Architectural Verdict: Targeted Hybrid Modernization (CONDITIONAL GO)

**Do NOT rewrite `BufferCache`, `TextureCache`, `PipelineCache`, or `Scheduler` from scratch.**

The FR-CP-001 audit demonstrates that the CPU frame limit is **not** caused by Vulkan command recording (`ps4:VkRecorder` is 81% idle) or by a lack of a full frame-graph, but by **symmetric, coupled saturation of Stage A (81.3%) and Stage B (80.9%)** driven by:
1. Redundant per-draw work on Stage A (`SearchBinaryInfo` 14.2%, `CollectRingBindings` 21.1% with per-buffer mutex checks, `StageSpecialization` 10.7%, libc++ 1-bit `pipe_dirty` scan 5.7%, unconditional `HashRegisterPacket` while `draw_prep` is off).
2. Dead `TextureSetMemo` (`BindTexturesFromSet` = 0% hit rate because `ORDER1886_PREP_WORKERS=0`) and un-templated descriptor/sharp work on Stage B (textures 31%, buffers 13%, barriers 10.5%, descriptors 10%).
3. Per-draw `EndRendering` + `eAllCommands` barrier ping-ponging in `OrderTsr::AfterDraw` / `ReplayTsrDraw` for HUD composition.
4. An unbounded-risk 2 s timeout in `FinishGpu()` during DLSS shutdown.

Therefore, the recommended architecture is **Candidate E (Hybrid Data-Oriented Stage A/B Modernization + Safe Post-Capture Batch Prep)** behind an OFF-by-default experimental switch `ORDER1886_FORGE_RENDERER=1` (verified unused in the repository).

---

## 2. Evaluation of Architectural Candidates

| Candidate | Summary | Verdict | Evidence-Based Rationale |
|---|---|---|---|
| **A. Parallel Draw Preparation** | Worker pool prepares draw descriptors/sharps concurrently | **PARTIAL (Post-capture batched only)** | Speculative pre-Stage-A workers (`vk_draw_prep.cpp`) failed due to guest SRT memory races (malformed descriptors, +1.2% max). Post-capture workers operating on Stage A's *already-validated* `flattened_ud_buf` in batches of 16–32 draws are memory-safe, but only worthwhile if Stage A/B data-oriented work leaves sufficient pure prep on the critical path. |
| **B. Parallel Vulkan Recording** | Multiple threads record secondary `vk::CommandBuffer`s via worker-local `VkCommandPool`s | **NO-GO** | `ps4:VkRecorder` uses only 3.73 ms/frame (81% idle [M]). Secondary command buffers under `VK_KHR_dynamic_rendering` cannot issue cross-attachment `vkCmdPipelineBarrier2` without closing the render pass and incur driver overhead. Wrong bottleneck. |
| **C. Dependency-Aware Scheduling** | Build a per-frame DAG of read/write resource dependencies to reorder/parallelize passes | **NO-GO (Full DAG) / KEEP LIGHTWEIGHT** | `BufferCache` and `TextureCache` alias across ≥7 cross-calls (`RESOURCE_OWNERSHIP.md §2`), and guest DMA/WriteData mutate memory mid-frame. Building/validating a 2,600-draw dependency graph costs more CPU than it saves. Coarse batch boundaries between drains/barriers suffice. |
| **D. Data-Oriented Processing** | Eliminate redundant scans/hashing/locks, revive `TextureSetMemo` without speculation, pre-compile descriptor templates, batch TSR HUD replays | **PRIMARY CORE (GO)** | Attacks **both** Stage A and Stage B simultaneously with zero cache-ownership risk, zero speculative-memory races, and full preservation of CLARITY, sun-sync, HTILE, and TSR semantics. |
| **E. Hybrid Replacement (D + Optional Batched A + Safe Shutdown)** | Replace the Stage A -> Stage B draw-preparation and handoff layer with a data-oriented, versioned, batch-capable pipeline; preserve core caches and recorder | **RECOMMENDED (CONDITIONAL GO)** | Best balance of critical-path recovery, correctness, maintainability, Linux/Windows & NVIDIA/AMD portability, and rollback safety. |

---

## 3. Recommended Architecture (`ForgeRenderer` Pipeline)

```mermaid
flowchart LR
    subgraph StageA["Stage A: shadPS4:GpuCommandProcessor (Ordered Decode & Capture)"]
        A1["PM4 Decode + Word-Mask RegDirty (u64 countr_zero)<br/>Skip HashRegisterPacket when workers=0"]
        A2["Shader BinaryInfo Page-Tracked Cache<br/>(code_ptr -> {hash, length}, invalidated on unmap/fault)"]
        A3["Incremental GraphicsPipelineKey<br/>(dirty-group gated StageSpecialization)"]
        A4["Lock-Free GPU-Modified Fast Check +<br/>ConstantRing Reservation & Batch Copy"]
        A1 --> A2 --> A3 --> A4
    end

    A4 -->|"Contiguous 16 MiB DrawPipe Batch<br/>(DrawPacket + validated FlatBuf + T#/S#/V# hashes)"| Prep

    subgraph Prep["Optional Stage A.5: Post-Capture Batch Prep (8+ threads only; inline on <=8T)"]
        P1["Pure Immutable Snapshot Transform<br/>T# ImageDescHash + TextureSetMemo Key +<br/>Vertex Input Descs (zero guest memory reads!)"]
    end

    Prep -->|"Batched Immutable PreparedBatch"| StageB

    subgraph StageB["Stage B: ps4:DrawRec (Ordered Cache & Barrier Owner)"]
        B1["Revived TextureSetMemo (32K slots, ~84% hit)<br/>Keyed from validated FlatBuf / T# hashes"]
        B2["Pre-Built Per-Pipeline Descriptor Templates<br/>(memcpy template + patch handles only)"]
        B3["Preserved BufferCache + TextureCache +<br/>Runtime::BarrierTracker + BeginMemo"]
        B4["Batched TSR HUD Composition<br/>(single pass on OwnImage per HUD target group)"]
        B1 --> B2 --> B3 --> B4
    end

    B4 -->|"32 KiB RecordChunk"| Rec["ps4:VkRecorder (Preserved)"]
    Rec --> Q["vkQueueSubmit under submit_mutex (Preserved)"]
```

### 3.1 Components to Replace / Rewrite (Behind `ORDER1886_FORGE_RENDERER=1`)
1. **Stage A Shader & Key Front-End (`regs_shader.h`, `vk_pipeline_cache.cpp`):**
   - **Shader `BinaryInfo` Memo:** Direct-mapped or flat hash cache `code_ptr -> {shader_hash, length, page_gen}` invalidated whenever `Rasterizer::InvalidateMemory` / `UnmapMemory` / `ForgetMemory` touches a page marked as containing cached shader code. Eliminates the 14.2% `SearchBinaryInfo` linear scan completely (vs. the -1.9% SIMD loop in FORGE-CP-004).
   - **Word-Bitmask `RegDirty`:** Replace `std::bitset` 1-bit loop (`vk_rasterizer.cpp:597-603`) with `u64[]` word array + `std::countr_zero` on all compilers (eliminating the 5.7% Windows/libc++ penalty).
   - **Conditional `HashRegisterPacket`:** Skip register checksum hashing (`liverpool.cpp:721`) unless speculative `draw_prep` is explicitly enabled.
   - **Dirty-Group Incremental `GraphicsPipelineKey`:** Track dirty bitmasks per state group (blend, depth/stencil, rasterizer, shader stage pointers, CB/DB formats) so `RefreshGraphicsKey` only updates groups whose registers changed since the previous draw.
2. **Stage A Constant Ring & GPU-Modified Fast Path (`vk_rasterizer.cpp`, `buffer_cache.h`):**
   - Replace per-buffer `gpu_ranges_mutex` lock in `CollectRingBindings` (`buffer_cache.IsRegionGpuModified`) with an atomic page-granularity or generation-stamped bitmap (`gpu_modified_pages` atomic bitset, cleared/set when `gpu_modified_ranges` mutates). Only take `gpu_ranges_mutex` on a bitset hit!
   - Deduplicate identical `(address, size)` constant copies within the same draw/submission epoch when no intervening write occurred.
3. **Stage B `TextureSetMemo` Revival & Descriptor Templates (`vk_rasterizer.cpp`, `vk_pipeline_common.cpp`):**
   - **Remove the `if (!prepared)` dead-code gate** in `BindTexturesFromSet` (`vk_rasterizer.cpp:3305`). Compute T# hashes directly from Stage A's validated `FlatUserData()` (either inline on Stage B for ≤8T or in a pure post-capture batch step on 12–16T — **never reading mutable guest memory speculatively**).
   - **Pre-built per-pipeline `vk::WriteDescriptorSet` templates:** `dstBinding`, `dstArrayElement`, `descriptorCount`, `descriptorType` are invariant per `Pipeline`. Pre-allocate a fixed template array on `Pipeline` construction; `BindResources` only fills `VkDescriptorBufferInfo` / `VkDescriptorImageInfo` arrays in contiguous scratch memory.
4. **TSR HUD Replay Batching (`vk_order_tsr.cpp`, `vk_rasterizer.cpp:1283-1342`):**
   - Instead of calling `EndRendering()` + `eAllCommands` `MemoryBarrier2` + `BeginRendering(replay.state)` on every single HUD draw, keep the `OwnImage` (`ldr` / `display`) dynamic render pass open across consecutive HUD draws that share the same target and have no intervening guest target readback or depth-mask switch, emitting barriers only on actual target/mask transitions.
5. **Deterministic GPU Shutdown State Machine (`gpu/shim/ps4gpu.cpp`, `vk_presenter.h`, `order1886_fsr4.cpp`):**
   - Replace the detached 2 s `FinishGpu()` poll with an explicit atomic `g_shutting_down` gate:
     1. Set `g_shutting_down = true` (Stage A, Stage B, and `PresentThread` stop issuing new `vkQueueSubmit`s immediately).
     2. Drain `DrawPipe` and `SyncRecording` (bounded by lock-free progress).
     3. Acquire `Scheduler::submit_mutex`, wait on `draw_scheduler` + `present_scheduler` + `flip_scheduler` timeline semaphores (with explicit timeout diagnostic that distinguishes *progressing GPU* vs *hung GPU/device lost*), then `vkDeviceWaitIdle()`.
     4. Never treat a timeout as GPU completion: log `UNSAFE_SHUTDOWN_GPU_ACTIVE` explicitly if device is hung, and wire the shutdown gate into `atexit`, guest `exit()`, and `exit(23)` paths as well as `ps4:window` close.
     5. Guard `order1886_fsr4.cpp:398` `vkQueueWaitIdle` with `Scheduler::submit_mutex`.

### 3.2 Components Explicitly Preserved Unchanged
- `BufferCache` core arena management, page tracking (`PageManager`), sun-sync (`KeepPageSynchronized` / `SunUploadPieces`), and deferred readbacks.
- `TextureCache` core image/view/alias/GC/HTILE semantics and `UpdateImage` lock-free fast path.
- `Runtime::BarrierTracker` and `Scheduler` single-recorder thread (`ps4:VkRecorder`) + `StagingBufferPool` adaptive retention policy.
- `PipelineCache` async shader compilation (`ps4:ShaderCapture` / `ps4:ShaderCompile`), Shader Look-Ahead, and CLARITY NbN shader lowering (`VS 0x1077f760`, `VS 0x5c48f680`).
- DLSS / FSR 3.1 / FSR 4 provider ABI, live F1 resolution/quality switching, 1920-output startup fix (`device + 0x13664`), Native Thread Sync, Native Frame Pacing, Native Mouse, F1 menu & F6–F10 hotkeys, and 6-core backoff (`730899a2`).

---

## 4. Scalability Across CPU Classes (Brief Section 7)

| CPU Class | Logical Threads | Recommended FORGE II Configuration | Rationale |
|---|---:|---|---|
| **4c / 8t** (Steam Deck, handhelds, quad-core) | 8 | Stage A + Stage B (`DrawPipe` ON, 50 µs spin), **0 extra prep workers** (Stage A/B data-oriented path inline), NTS OFF (<12T rule), `Ps4Copy` 2 threads | Avoids oversubscribing 4 guest `Task Kernel` + `main` + A + B + Recorder; all data-oriented gains apply with zero extra threads. |
| **6c / 12t** (mid-range desktop/laptop) | 12 | Stage A + Stage B (`DrawPipe` ON, 200 µs spin), **0–1 post-capture batch worker** (opt-in if ≥3% measured), NTS ON, `Ps4Copy` 3–4 threads | Preserves `730899a2` 6-core protection; no unrestricted busy waiting. |
| **8c / 16t & Hybrid P/E** (i5-13450HX, high-core desktop) | 16+ | Stage A + Stage B + **1–2 post-capture batch workers** (batched 16–32 draws, only if proven ≥3%), NTS ON, `Ps4Copy` 4 threads | Keeps critical Stage A/B threads on P-cores (normal priority, no `SCHED_IDLE` starvation); batch workers yield via OS wait when idle (low power/thermal). |
| **Fallback (<8 threads)** | <8 | Single-thread `DrawPipe` OFF (existing `DrawPipeWanted()` rule), all data-oriented optimizations (`BinaryInfo` cache, `TextureSetMemo`, dirty-group key, lock-free GPU-mod check, TSR HUD batching) still active! | Every data-oriented win works even on 4-core/4-thread or 6-thread CPUs without extra worker threads. |
