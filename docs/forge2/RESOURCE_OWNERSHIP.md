# FR-CP-001 — Memory & Resource Ownership Audit

**Project:** PROJECT FORGE II — Native Renderer Modernization  
**Date:** 2026-12-28  
**Base:** `research/forge2-renderer` @ `ab9443d9`

---

## 1. Resource Subsystem Ownership Matrix

| Subsystem | Source Files | Current Sole Mutator (Active Frame) | Concurrent Readers / Fault Callers | Synchronization Mechanism | Safe for Independent Workers Today? |
|---|---|---|---|---|---|
| **`BufferCache`** | `video_core/buffer_cache/buffer_cache.{h,cpp}` | **Stage B** (`ObtainBuffer`, `SynchronizeMemory`, `SubmitPendingArenaBinds`) | **Stage A** (`IsRegionGpuModified` reads `RegionManager::gpu` unlocked + atomic `has_pending_readbacks`), **Guest threads** (`InvalidateMemory`, `ReadMemory`, `ExtendWriteFault`) | `gpu_ranges_mutex`, `synchronized_mutex`, `PageManager` locks; `ObtainBuffer` is **unlocked** (assumes single GPU-side thread); `RegionManager::gpu` `RegionBits` should be made atomic for Stage A reads | **NO.** Arena tables, `stream_buffer`, `pending_binds`, `image_miss_cache`, `unaligned_copies` have zero internal locking. |
| **`TextureCache`** | `video_core/texture_cache/texture_cache.{h,cpp}` | **Stage B** (`FindImage`, `FindTexture`, `FindRenderTarget`, `UpdateImage`, `PublishAliasWrite`, GC) | **Guest threads** (`InvalidateMemory`, `ResolveReadbacks`, `UnmapMemory`, `NoteBackingWrite`) | `TextureCache::mutex` + atomic `image.flags` + `registry_generation` (acquire/release) + `has_backing_writes` | **NO.** `slot_images`, `PageTable`, `Image::binding` bitfields, `Image::usage`, `view_memo`, and `TileManager` are single-threaded. |
| **`PipelineCache`** | `renderer_vulkan/vk_pipeline_cache.{h,cpp}` | **Stage A** (`GetGraphicsPipeline`, `PublishShaders`, `PublishGraphics`, `RefreshGraphicsKey`) | **Async compiler workers** (read immutable snapshots, write `worker_pipeline_caches[i]`) | Single-threaded map ownership on Stage A; `Shader::Info` mutated in-place on Stage A (`pgm_base`, `user_data`, `flattened_ud_buf`) | **PARTIAL.** `graphics_pipelines` lookup is read-only after steady state, **except** `Shader::Info` is mutated in-place per draw (currently worked around via `thread_local ud_snapshots` on Stage B). |
| **`Runtime` & `BarrierTracker`** | `renderer_vulkan/vk_runtime.{h,cpp}`, `vk_barrier_tracker.{h,cpp}` | **Stage B** (`Transit`, `AccessBuffer`, `IsBufferAccessed`, `FlushBarriers`, transfers) | None (Stage A drains before calling) | Single-threaded; `access_memo[512]` and `image_barriers` are unsynchronized | **NO.** Layout and hazard tracking is strictly stream-ordered. |
| **`ConstantRing`** | `renderer_vulkan/vk_constant_ring.h` | **Stage A** (allocates/copies/retires); **Stage B** (publishes `Stamp`) | GPU reads via Vulkan | Lock-free SPSC `stamps_head`/`stamps_tail` atomics + `work_semaphore` timeline | **YES (SPSC).** Already cleanly split between Stage A and Stage B. Can be extended to per-worker sub-rings if needed. |
| **`StagingBufferPool`** | `renderer_vulkan/vk_staging_buffer_pool.{h,cpp}` | **Stage B** (allocates upload/download slices) | `ps4:Copy0..N` (write into allocated staging slices) | Single allocator thread (Stage B); adaptive retention policy (`staging_pool_policy.h`, 128 MiB upload floor) | **NO** (allocator is single-threaded; slices themselves are thread-safe once handed out). |
| **`DescriptorHeap`** | `renderer_vulkan/vk_resource_pool.{h,cpp}` | **Stage B** (`desc_heap.Commit` in `Pipeline::BindResources`) | None | Single-threaded pool allocation, retired by `work_semaphore` | **NO** as shared pool; **YES** if partitioned into per-worker `VkDescriptorPool`s. |
| **`OrderTsr` & `OrderResolve`** | `vk_order_tsr.cpp`, `vk_order_resolve.cpp` | **Stage B** (`DrawJitter`, `AfterDraw`, `UpscaleSceneForTonemap`) | `Presenter` (`DisplayOverride`, `CompletedPresentations`) | Function-local `static State` (`S()`); `Switch()` drains `DrawPipe` + `scheduler.Finish()` | **NO** (single-threaded state machine). |

---

## 2. Bidirectional Cache Coupling (`BufferCache` <-> `TextureCache`)

A critical constraint discovered in PROJECT FORGE and confirmed in source (`buffer_cache.h:187-188`, `vk_rasterizer.cpp:2800-2803, 3636-3665, 3930-4068`):

1. **`BufferCache` -> `TextureCache` (at least 7 call sites):**
   - `BufferCache::SynchronizeMemoryFromImage()`: when a texel/storage buffer overlaps a cached image, copies image -> buffer and transitions image layout.
   - `BufferCache::MaterializeHtile()`: reads HTILE metadata tracked in `TextureCache`.
   - `BufferCache::InvalidateMemory()` / `ReadMemory()` paired with `TextureCache::ResolveReadbacks()` and `NoteMetaShaderWrite()`.
   - `Rasterizer::BindBuffers()` (`vk_rasterizer.cpp:2800-2803`): on any `desc.is_written` buffer, calls `texture_cache.InvalidateMemoryFromGPU(vsharp.base_address, size)`.
   - `Rasterizer::CopyBuffer()` / `FillBuffer()`: calls `texture_cache.FindImageFromRange`, `HtileReadValue`, `InvalidateMemoryFromGPU`, `FillMeta`, `NoteMetaShaderWrite`.
2. **`TextureCache` -> `BufferCache`:**
   - `TextureCache::RefreshImage()` / `UploadImage()` calls `buffer_cache.ObtainBufferForImage()` when uploading/downloading GPU-modified memory that aliases a buffer.
   - `Rasterizer::BeginRenderingFull()` (`vk_rasterizer.cpp:3636-3665`): HTILE touch and draw-time HTILE expand call `buffer_cache.ObtainBuffer()` + `runtime.FillBuffer()`.

**Architectural consequence:** Splitting Stage B into a "Texture Thread" and a "Buffer Thread" (FORGE Rank 4) would require cross-thread synchronization on every storage-buffer write, every aliased image, every HTILE clear, and every shared `Runtime::barrier_tracker` mutation. As `docs/forge/FORGE_PLAN.md:142` noted, meeting >70 times per frame destroys scaling — and storage writes + barriers occur hundreds of times per frame.

---

## 3. Resource Invalidation, Aliasing, and Lifetime

- **Guest write tracking (`PageManager` + `mprotect` / `ExtendWriteFault`):** Guest CPU writes to GPU-tracked pages fault into `Rasterizer::OnWriteFault()` (`vk_rasterizer.cpp:4033`), which calls `DrainDrawPipe()` (if on Stage A; guest threads take cache locks), `InvalidateMemory()`, and unprotects a 256 KiB window (`ORDER1886_FAULT_WINDOW`).
- **Deferred destruction:** Vulkan objects (`UniqueImage`, views, buffers) are retired via `scheduler.DeferOperation([old = std::move(...)] {})`, polled in `PopPendingOperations()` once `work_semaphore.IsFree(gpu_tick)`.
- **Sun-sync & deferred readbacks (`buffer_cache.h:107-115, 229-250`):** `KeepPageSynchronized` + `SunUploadPieces` protect GPU-written sun-shadow cascade slots from being overwritten by dirty 4 KiB page uploads. Any new renderer **must** preserve `BufferCache`'s exact page-tracking, sun-sync, and deferred-readback semantics.
- **Image aliasing (`PublishAliasWrite` / `SynchronizeAlias`):** Images sharing guest addresses set `ImageFlagBits::Aliased`, bypassing the lock-free `UpdateImage` fast path (`texture_cache.h:190`).

---

## 4. What CAN Be Owned Safely by Independent Workers

To parallelize work safely **without** breaking `BufferCache`/`TextureCache` single-threaded invariants:
1. **Immutable draw snapshots (read-only after Stage A capture):**
   - `AmdGpu::Regs` dirty blocks + `user_data` + `flattened_ud_buf` (already captured by Stage A!).
   - Pure extraction of T#/S#/V# sharps, `ImageDescHash`, `TextureSetMemo` keys, `vk::VertexInputAttributeDescription2EXT` / `BindingDescription2EXT`, and merged vertex stream ranges.
   - Pure `ConstantRing` copies into **pre-reserved slices** of `ConstantRing` (Stage A reserves offset/size in `ConstantRing` atomically or sequentially, and a worker or `Ps4Copy` performs the `CopySparseMemory` + `Flush` before `vkQueueSubmit`!).
2. **Thread-local scratch arenas:**
   - Per-worker `FlatArena` / scratch buffers with zero heap allocation per draw.
3. **What MUST stay single-threaded (ordered):**
   - PM4 register state updates (`ApplyGraphicsRegisterPacket`).
   - `BufferCache` and `TextureCache` mutations (`ObtainBuffer`, `FindImage`, `UpdateImage`, `InvalidateMemoryFromGPU`).
   - `Runtime::Transit` / `BarrierTracker` / `BeginRendering` / `EndRendering`.
   - `vkQueueSubmit` / `vkQueuePresentKHR` (under `Scheduler::submit_mutex`).
