# R1 — Pipeline-cache in-memory blob index: architecture review & contract

Branch `perf/stutter-frame-pacing`, from verified checkpoint `b79f00d` (engine baseline
`2083ef0`). Authorized scope: R1 only. R2 (deferred writes) is reviewed separately at the
end and NOT implemented. No renderer investigation is reopened; the `fmt::format`
attribution flag is explicitly out of scope for this milestone.

## 1. What the code actually does today (evidence-gated)

`gpu/shadps4/video_core/cache_storage.cpp` (`Storage::DataBase`, a process singleton):

- **Save** (`WriteVector`, lines 140-178): enqueues a `packaged_task` to a single IO worker
  (`ProcessIO`, `io_worker` jthread). The worker writes `name.ext.tmp` then
  `std::filesystem::rename` into place. **Writes are already off the caller thread.** The
  per-blob tmp-create/write/close/rename is the ETW Create/Rename/Delete storm during
  checkpoint loads (new pipelines/shaders registered while the guest streams).
- **Load** (`LoadVector`, lines 180-200): runs **synchronously on the caller thread**
  (game thread during replay, warm-up reader thread during background warm-up). Per call:
  `IOFile{path, Read}` (one open syscall, **even when the blob is absent**), `GetSize()`
  (`fs::file_size` → one metadata query), `Read`, close. Absent blobs are common during
  warm-up of refused/new variants and pay the full open/close cost.
- **CountBlobs** (242-259) and **ForEachBlob** (265-298): full `directory_iterator` scans
  on the caller thread, every call. `ForEachBlob` additionally opens+reads each blob.
  Callers: `WarmUp` (1044/1060) and `StartBackgroundWarmUp` (1209/1210) in
  `vk_pipeline_serialization.cpp`.
- **Clear** (300-312): directory scan + remove each file (boot-time, incompatible profile).
- Non-archived mode is the only mode this runtime uses
  (`EmulatorSettings.IsPipelineCacheArchived()` returns false in the shim).

ETW (`2026-12-05-etw-stall-attribution.md`) confirmed ~2 500 create/close cycles, ~3 400
metadata queries and thousands of directory enumerations inside the 2.86 s checkpoint
window. This is a **confirmed runtime-side amplifier of load stalls**, not the sole cause
(guest streaming + shader-count churn dominate). R1 targets the synchronous Load metadata
cost and the repeated enumerations; it does not change write deferral (that is R2).

## 2. R1 design

Add a per-`DataBase` in-memory index, gated by `ORDER1886_BLOB_INDEX` (default **on**;
`0` restores the exact legacy path). No new dependency, no on-disk format change, no
migration. `std::unordered_map` per `BlobType` keyed by blob stem (the `name` passed to
Save/Load, before extension).

Entry tri-state + size:
- **Absent** — key not in map (and index complete): Load returns empty with **no syscall**.
- **Pending** — Save enqueued, worker has not renamed yet: Load falls through to a real
  open (preserves today's read-after-write race semantics exactly).
- **Present(size)** — file confirmed on disk (initial scan, or worker post-rename): Load
  opens+reads but **skips `GetSize()`**, resizing to the indexed size; a short read or
  failed open returns empty and **self-heals** the entry to Absent.
- **Unknown** — index disabled, archived mode, or capacity overflow: legacy filesystem path.

### Ownership & lifetime
- The index is a member of `DataBase`, lives exactly as long as the singleton. Built once
  in `Open()` (one directory scan replaces all later scans). Cleared in `Close()`/`Clear()`.
- Rebuilt on every `Open()` → clean restart semantics; a second `Open()` without `Close()`
  is a no-op (existing `opened` guard).

### Initialization & refresh
- `Open()` (non-archived, index on): single `directory_iterator` pass → insert
  Present(stem, type-from-extension, size). `.tmp` files and unknown extensions are ignored
  (they are not valid blobs). If the directory exceeds the capacity cap, the index is
  marked incomplete and **all** operations fall back to the filesystem (bounded memory).
- Worker post-rename success → `MarkPresent(stem, type, bytes_written)`.
- Worker write failure → `MarkAbsent(stem, type)` (never leave a stale Present).
- `Save` enqueue → `MarkPending(stem, type)` (so an immediate Load does a real open).
- `Clear` → clear maps (file removal loop unchanged; it is boot-time, not hot).
- Load self-heal on open-failure/short-read → `MarkAbsent`.

### Thread-safety
- One `std::mutex` guards the maps. Every critical section is O(1) (lookup/insert/erase/
  count) or a name-list snapshot (`ForEachBlob` copies stems under lock, then reads files
  **outside** the lock). No filesystem call ever holds the lock. Contention is negligible
  versus the syscalls removed; this is not a global IO lock.
- Callers: game threads (Load/Save), IO worker (MarkPresent/Absent), warm threads
  (Load/CountBlobs/ForEachBlob), main (Clear). All serialized by the one mutex.

### Save / Load semantics (unchanged externally)
- Save still returns true on enqueue; data still lands via tmp+rename. Duplicate Save of
  the same stem overwrites (Pending → Present with new size); last writer wins, exactly as
  the filesystem rename does today.
- Load still returns the blob bytes or empty. The index only removes redundant syscalls;
  it never fabricates data. Content/version/corruption validation stays in the callers
  (`LoadShaderMeta`, `LoadPipelineStage`) unchanged.

### Consistency guarantees (the hard rule)
The index must never report a nonexistent, incomplete, incompatible or corrupted blob as
valid:
- Absent → empty, no open. Present → real open+read; any failure → empty + self-heal.
- Pending → real open (file may not exist yet) → empty if absent. No "valid" claim.
- Size mismatch / short read → treated as corrupt → empty + self-heal.
- The index stores no content and makes no compatibility judgement; version refusal is
  unchanged caller-side.

### External filesystem modifications & concurrent instances
- The index is authoritative **for the session**. External mid-session **deletions**
  self-heal on next Load (open fails → Absent). External mid-session **additions** are not
  visible until the next `Open()` (restart) — documented limitation; correctness is
  preserved (a miss simply recompiles and re-Saves). This matches the precompile/seed flow,
  which writes through Save or copies the cache before Open.
- Concurrent runtime instances (e.g. experimental multiplayer) each keep their own index;
  cross-process new blobs are seen at next Open only. Atomic rename still prevents partial
  reads. No shared-memory index, no cross-process locking introduced. Isolation preserved.

### Shader precompilation compatibility
- Precompile/Enhanced-replay write through `Save` (index updated) and read through
  `Load`/`ForEachBlob` (index served). The launcher cache-seed copy happens before `Open()`,
  so the initial scan sees it. Existing on-disk caches are read unchanged — **no user cache
  is invalidated** by R1. `Clear()` still only fires on an incompatible profile (unchanged).

### Error & recovery
- Failed write → entry erased → subsequent Load recompiles. Failed open/short read →
  self-heal → recompile. Capacity overflow → full filesystem fallback (legacy behavior).
  Index disabled (`ORDER1886_BLOB_INDEX=0`) → byte-for-byte legacy path.

### Memory bound
- Entries ∝ blobs on disk at Open + blobs saved this session. Soft cap 262 144 entries
  (~tens of MB worst case); on overflow the index disables itself and falls back. Realistic
  caches (~10 k blobs) are far below the cap.

## 3. Diagnostic control & measurability
- `ORDER1886_BLOB_INDEX=0` → legacy path (independent A/B).
- Lightweight counters (absent-skips, size-skips, pending-fallbacks, unknown-fallbacks,
  directory scans performed, CountBlobs/ForEachBlob served from index) logged at `Close()`
  when the index is on. These give the filesystem-operation reduction without a new ETW
  round; checkpoint-load duration and frame tails come from the focused benchmark.

## 4. R2 — deferred writes: separate review (NOT implemented)

Writes are **already deferred** to the IO worker. The remaining R2 questions:
- **Which writes can leave the critical path**: all blob Saves already do. The caller-thread
  cost that remains is the `std::vector` copy in `WriteVector`'s `[=]` capture and the
  `fmt::format` name construction — micro-costs, not the storm.
- **Immediate visibility callers**: `CheckCacheProfile` Saves the profile then returns;
  `LoadShaderMeta`/replay may Load a just-Saved blob in the same session → Pending state
  already forces a real open, preserving read-after-write. No caller requires synchronous
  durability today.
- **Immutable blob ownership**: blobs are write-once by stem (rename overwrite); a pending
  queue would hold `vector<u8>` by move (no aliasing).
- **Bounded queue / backpressure**: today `req_queue` is **unbounded**. A bounded queue must
  not block gameplay indefinitely: on full, either drop-with-recompile (acceptable, cache is
  an optimization) or spill synchronously with a budget. Recommend drop-with-count, never
  block the game thread.
- **Flush/shutdown**: `Close()` requests stop and joins, but `ProcessIO` breaks on stop
  **without draining** `req_queue` (the code comment at line 154-156 acknowledges queued
  writes can be lost at exit). R2 must drain pending writes on clean shutdown (bounded wait)
  so shader/pipeline data is not silently lost; on crash, tmp+rename already prevents
  truncated blobs.
- **Atomic replacement**: already tmp+rename. Keep.
- **Disk-full / permission errors**: worker currently logs and returns; the blob is simply
  absent next session (recompile). R1's MarkAbsent-on-failure makes this coherent. Keep.
- **Interrupted writes / crash recovery**: tmp files never renamed are ignored by the scan
  (R1 ignores `.tmp`); a stale `.tmp` is harmless. Optionally sweep stale `.tmp` at Open.

**R2 recommendation: GO, conditionally** — but as a *separate* acceptance: (a) drain the
queue on clean `Close()` with a bounded timeout; (b) bound the queue with drop-with-recompile
backpressure (never block gameplay); (c) move the `WriteVector` capture to move semantics.
None of these are required for R1's measured win, and R1 must not implement them. R2 is
**not** authorized for implementation in this milestone.

## 5. Validation plan (focused, repeated)
- Native: new `blob-index-test` (deterministic, stub-compiled `cache_storage.cpp` +
  `io_file.cpp` against a temp cache dir) covering index construction, save→load, duplicates,
  enumeration consistency, missing/deleted files, corrupt/incomplete entries, failed writes,
  concurrent access, invalidation, clean shutdown/restart. Plus the existing 61 native checks.
- Runtime: focused repeated checkpoint-load benchmark (continue route, warm + cold cache)
  vs checkpoint `b79f00d`, index on/off, measuring checkpoint-load duration, file-op counts
  (internal counters), CPU in persistence, main-thread blocking, p99/p99.9, frames >100 ms,
  throughput, RAM. Checkpoint loading distinguished from active gameplay.
- Protections re-checked: F1/F9/Insert, shadows, #91 sync, deferred flush/recorder/blit,
  replay default-off, frames_queued=1, saves/mods/settings, campaign, multiplayer isolation.

## 6. Measured results (implementation complete)

Implementation: `cc60d87` (+ stats-print follow-up). Native suite **62/62** including the 10
new `blob-index-test` sub-tests (construction, save→load, duplicate, enumeration+stop,
missing/deleted self-heal, corrupt/incomplete guard, failed-write→absent, concurrent access,
clear/invalidation, shutdown/restart rebuild). On-disk format unchanged; existing caches read
as-is; `Clear()` still fires only on an incompatible profile (no user cache invalidated).

Focused A/B (`scripts/bench_blob_index.py`, continue route, 1080p/60, warm seed + cold pair,
alternating, 180 s cooldowns; medians; one ON run lost to the exit-3 dark-boot family):

| group | n | FPS | p50 | p99 | 0.1% low | ckpt-sum ms | ckpt-worst ms |
|---|---|---|---|---|---|---|---|
| warm ON | 2 | 50.65 | 19.48 | 24.55 | 28.15 | 3168 | 2296 |
| warm OFF | 3 | 52.5 | 18.83 | 23.67 | 29.3 | 3386 | 2370 |
| cold ON | 1 | 52.6 | 18.82 | 23.75 | 38.0 | 3455 | 2519 |
| cold OFF | 1 | 52.3 | 18.95 | 23.81 | 36.1 | 3061 | 2370 |

The matched warm pair p2 is 52.4 (ON) vs 52.5 (OFF) FPS; the warm-ON median is depressed by
one noisy 48.9 run. **Checkpoint-load differences are inconsistent across warm/cold and within
the ±25 % machine noise → no reliable checkpoint-load improvement.** Steady throughput, p99
and lows show **no regression**. This confirms the ETW verdict: the checkpoint pause is
guest-bound (streaming + shader churn), not file-IO-bound.

Filesystem-operation reduction (index ON, `ORDER1886_BLOB_INDEX_STATS=1`, one warm continue
load, counters emitted by the IO worker):

```
Blob index: absent-skips=0 size-skips=2256 pending=0 unknown=0 scans=1 count-served=1 foreach-served=1
```

- **2256 `GetSize()` metadata queries eliminated** (present blobs sized from the index).
- `CountBlobs` and `ForEachBlob` served from the index → directory scans reduced to the single
  `Open()` build (`scans=1`); legacy re-enumerated on each call.
- `absent-skips=0` in this warm run (every loaded blob exists); the open-on-miss skip is
  available for cold/partial caches and refused variants.

Honest scope correction to the ETW reading: the ~2 500 Create/Close cycles in the checkpoint
window are dominated by the **write** path (IO-worker tmp-create + rename + old-file delete),
which is *already asynchronous* and is **not** changed by R1. R1 is a read-side index: it
removes the redundant metadata queries and enumerations (measured above), not the write storm.
Bounding/draining the write queue is R2. Removing the read-side redundancy did not shrink the
guest-bound pause, exactly as the ETW verdict predicted.

## 7. Verdict

- **R1: SAFE, implemented, default-on, independently measurable** (`ORDER1886_BLOB_INDEX=0`
  restores the exact legacy path). Measured win = 2256 metadata queries + enumeration reduction
  per checkpoint load, zero regression, full deterministic coverage. It is an efficiency /
  disk-contention improvement, **not** a checkpoint-pause fix (the pause is guest-bound).
- **R2: GO, conditional, separate acceptance** (drain-on-close, bounded drop-with-recompile
  queue, move-capture). Not implemented here.
- Final verified checkpoint: see HANDOFF (R1 implementation + docs commits on
  `perf/stutter-frame-pacing`). Nothing pushed/merged/tagged; raw evidence under
  `C:\Projects\order1886-perf-evidence\r1-blob-index`.

## 8. R2 implementation (authorized separately, 2026-12-05)

Commits `0910898` + `04ad9c3`. Reliability improvements to the existing async write path:

- **Drain on clean shutdown**: `ProcessIO` now drains accepted writes after stop is requested
  (bounded by a 30 s deadline; remainder dropped + counted, regenerable only). `Close()` sets a
  `shutting_down` flag before joining; the flag is also set on the stop path inside `ProcessIO`,
  so the guard covers the **io_worker jthread destructor at process exit** as well.
- **Race-free enqueue/shutdown**: `WriteVector` rejects enqueues when `shutting_down` is set
  (checked under `m_request`); the flag stays true after `Close()` until the next `Open()`, so a
  `Save` racing past the `opened` check cannot enqueue into a joined worker (no use-after-free).
- **Bounded queue**: item count (`ORDER1886_CACHE_QUEUE_ITEMS`, default 2048) and total bytes
  (`ORDER1886_CACHE_QUEUE_BYTES`, default 128 MiB). A full queue drops the regenerable write
  (counted) and marks the index Absent — never blocks the gameplay thread.
- **Move payloads**: `WriteVector` lambda captures `v = std::move(v)` (was a `[=]` copy).
- **Preserved**: async IO worker, atomic tmp+rename, FIFO same-key ordering, read-after-write
  (R1 Pending → real open), on-disk format. Index consistent on success (Present), failure
  (Absent + counter) and reject (Absent + counter).
- **Counters** (`Cache IO:` line, `GetCacheIOStats()`): dropped, drop-bytes, drain-dropped,
  failures, max-items, max-bytes, drain-ms.

Correctness: **62/62 native checks**, 5 new R2 regression tests (clean-shutdown drain,
duplicate-key ordering, queue-capacity bound + drop consistency, concurrent enqueue/shutdown,
interrupted persistence + later writes). Precompilation/existing caches compatible (warm-up
replayed 371/668 pipelines from the seeded cache; no invalidation).

Focused runtime smoke (warm continue, index on, `ORDER1886_BLOB_INDEX_STATS=1`, 150 s):
`Cache IO: dropped=0 failures=0 max-items=42 max-bytes=847987 drain-ms=0`; FPS 54.1, p50 17.3,
p99 24.38 — **no regression**. Queue peak 42 items / ~828 KiB is far below the bounds, so normal
play never drops; the bounds/drain are safety nets exercised by the deterministic tests.

**Remaining limitations (honest):**
- `DataBase::Close()` / `PipelineCache::Sync()` has **no caller** in the renderer shutdown
  (`~PipelineCache` only stops warm-up + finishes compilations). The drain therefore fires via
  the `io_worker` jthread destructor on **normal process exit**, not an explicit `Close()` call.
  Wiring `Close()` into `~PipelineCache` was deliberately NOT done: `StopWarmUp` documents that
  joining parked threads at exit crashed in ntdll (`RtlWakeAllConditionVariable`), so adding a
  join there is a separate, risk-bearing shutdown change outside this focused scope.
- `drain-ms=0` in the smoke because the bench **kills** at timeout (no destructors). Drain
  duration on clean exit is validated by `TestShutdownDrain` (all pending writes persisted),
  not by a killed run. A forced kill still loses queued writes — inherent to termination.
- No FPS improvement is claimed: the checkpoint pause remains guest-bound (worst ~2.2 s in the
  smoke, unchanged). R2 is reliability/efficiency, not throughput.
