# Linux / AMD validation checklist (developer desktop) — consolidated candidate

For the next stable (provisionally v0.2.72). The R1/R2 cache work and the accepted
optimizations are **source- and Windows-runtime-verified on this machine** (NVIDIA RTX 5050
Laptop, Windows 11). They are **NOT verified on Linux/AMD** — no native Linux runtime was
built or run here. This checklist is what the developer must run on the Linux/AMD desktop
(RX 6600 / RX 9070 XT / RDNA, RADV, Mesa) before any release claim.

## Build
- [ ] `bash build.sh --test` on Linux passes all native checks (the R1 `blob-index-test`
      must build with the system miniz/fmt and the `tests/stubs` include order; it is
      platform-neutral but not yet run on a Linux toolchain).
- [ ] Runtime identity regenerated; record the Linux exe SHA256.

## Cache persistence (R1/R2) — the risky cross-platform surface
- [ ] `ORDER1886_BLOB_INDEX=1` (default): existing Linux shader/pipeline caches are read
      unchanged (no invalidation); warm-up replays the same pipeline count as before R1.
- [ ] `ORDER1886_BLOB_INDEX=0`: byte-identical legacy behavior (A/B).
- [ ] Clean exit (window close / quit, NOT `kill`): no hang, exit code 0, no crash;
      pending cache writes persist (compare the cache dir file count before/after; a
      forced `kill` still loses queued writes by design).
- [ ] `ORDER1886_BLOB_INDEX_STATS=1`: `Cache IO:` shows `dropped=0 failures=0` and a queue
      peak well under the bounds during a checkpoint-heavy load.
- [ ] Shutdown on a full/slow disk or read-only cache dir: writes fail (counted), no crash,
      no indefinite hang (POSIX `rename`/`fsync` semantics differ from Windows — verify).
- [ ] `tmp`+rename atomic replacement works on the target filesystem (ext4/btrfs); no
      `.tmp` left visible as a cache entry.
- [ ] Concurrent instances (multiplayer isolation): two runtimes sharing a cache dir do not
      corrupt each other; each sees the other's blobs only at next open.

## Engine / feature regressions (must match Windows)
- [ ] F1 menu opens/closes (F1, Insert, R3+L2); all tabs; live settings apply; persistence
      survives restart incl. exit with the menu open.
- [ ] F9 performance pill; input restored after closing.
- [ ] Single-player shadow correctness (SunUploadPieces path); no sun-shadow regression.
- [ ] Issue #91 draw-pipe synchronization guarantees (both publish directions).
- [ ] Deferred copy-batch flush, recorder thread, blit deferral, `frames_queued=1`,
      Enhanced Replay default-off.
- [ ] Shader Precompilation session + cache snapshot.
- [ ] Saves/mods/campaign progression; cinematics + QTEs.
- [ ] `ORDER1886_REPLAY_SRT_FALLBACK=1` behavior unchanged.

## Performance (report separately from correctness)
- [ ] A/B/C (v0.2.71 / 2083ef0 / candidate) on the target GPU, native 60, 1080p internal,
      FG off, equivalent save/route/cache; medians; checkpoint load separated from gameplay.
- [ ] Do not assume the Windows FPS deltas transfer; RADV/Mesa file-IO and driver behavior
      differ.

## Not claimed here
- No Linux/AMD runtime result exists for this candidate. Until the above is run on real
  Linux/AMD hardware, **Linux compatibility and the R1/R2 effect there are UNVERIFIED.**
