# PROJECT FORGE: plan for cutting the CPU cost of each draw

2026-12-28. Plan only: no source changed, nothing built or run for it. Written by an AI agent from recorded evidence and
code reading. Not independently reviewed.

> **For agentic workers:** when a stage is approved, use superpowers:executing-plans on that stage only. Every stage ends at an owner gate.

**Goal:** raise the CPU frame-rate limit (about 46-52 FPS in the test street) by at least 3% per accepted change, with identical images.

**Approach:** find where both busy threads spend their time, try the change that needs no renderer logic first, and only then
consider restructuring. Each stage has a stop rule. FORGE may end after stage 1 or 2, and that is a valid result.

## 1. What limits the frame

| Fact | Value | Source |
|---|---|---|
| Frame, test street | 19.7 ms, about 2,600 draws | CP-021 timeline |
| Stage A (decodes GPU commands) | 15.5 ms work, includes polling | CP-021 |
| Stage B (prepares draws) | 15.1 ms work, about 5.8 us per draw | CP-021 |
| Recorder | 3.7 ms, idle 81% | CP-021 |
| GPU | 12.5 ms at 1920 | CP-021 |
| Share of a 1 ms delay that reaches the frame | stage B 0.35-0.45 ms, stage A 0.28 ms, recorder 0.80 ms | CP-021 |
| Stage B busy, with or without the compute pipe | 95-98% | TSR-CP-005 |

CP-021 predates Native Thread Sync (NTS). The shares may differ with it on.

**What this means**

- **Stage A and stage B are almost equally loaded.** Making only B faster returns well under half of what is saved.
- To gain 3% (about 0.6 ms) from B alone, B must lose about **1.3-1.7 ms, 9-11% of its work**. No earlier candidate came near that.
- Arithmetic ceilings for this scene at 1920: about 64 FPS if only B improved without limit, about 80 FPS for all CPU work.
  They are not targets.

**Where stage B's time goes** (sampled profiler, about 1% overhead, ms per second, CP-009/010)

| Part | ms/s | Code |
|---|---:|---|
| Textures and samplers | 293 | `Rasterizer::BindTextures`, `BindSamplers` |
| - barrier check per image | 93 | `Runtime::Transit`, `Image::GetBarriers` |
| - reading the texture description | 62 | `GetSharp` |
| - memo lookups | 81 | `CachedImageDescEntry`, `TextureBindingMemo` |
| Non-draw packets | 176 | `RunInOrder` tasks, dispatches |
| Buffers | 116 | `BindBuffers`, `BufferCache::ObtainBuffer` |
| Descriptors | 87 | `Pipeline::BindResources` |

About 1.1 million image bindings are resolved per second, and the main memo already hits 99%. An older Linux profile found
no function above about 5% and blamed cache misses. **That was never confirmed on this PC, and stage A has never been
profiled by function here.**

## 2. What is closed

| Idea | Result |
|---|---|
| Buffer lookup memo, descriptor pools, barrier fast path | -0.3%, +0.7%, -3.3% FPS: neutral or undecided |
| Bindless textures | No gain shown; two open defects |
| Emission split (work to the recorder) | 0.6% returned for 1.5 ms moved |
| Preparation workers (`ORDER1886_PREP_WORKERS`) | +1.2% at best; malformed descriptors seen |
| Per-draw texture helper thread | Slower: 34.1 to 32.4 FPS |
| Skipping sets equal to the previous draw's | Only about 13% of draws qualify |
| Compute pipe | -2.97% frame time, just under the bar |
| Memory walk | Never runs in the test street |

**Lesson:** small memos do not move the frame, and handing over work draw by draw costs what it saves, because both threads touch
the same data. FORGE does not repeat either pattern.

## 3. Options, ranked

| Rank | Option | Why | Main risk | Stage |
|---:|---|---|---|---|
| 1 | **Function profile of stages A and B** | Decides everything after it. Needs no change to the game program | None to players | 1 |
| 2 | **Profile-guided build (PGO)** | Speeds up A and B together, with no renderer logic change. **No Windows release has used it**: `build.sh` forces it off because the flags are GCC's. The MSYS2 clang here has the needed runtime and tools | Weak benchmark; a hidden bug could surface | 2 |
| 3 | **Trim the top costs in stage A and B** | Only if stage 1 finds a concentrated cost | Neutral, like earlier ones | 3 |
| 4 | **Split stage B so each thread owns its data** (textures and barriers on one, buffers on the other) | The only option with a large ceiling | High: the caches call each other; see below | 4 |

**What to expect from PGO.** In an older test (GCC, Linux, another game) PGO on top of LTO cut CPU time per draw by 3% (7.58 to 7.35 us)
and raised FPS by 2.6%. Refreshing the profile later changed nothing measurable. Expect about **2-3%** here, so it may miss the bar.

**Why rank 4 is last.** `BufferCache` calls into the texture cache in at least seven places (`ResolveReadbacks`,
`SynchronizeMemoryFromImage`, HTILE reads), `BindBuffers` invalidates images on writes, and `TextureCache` calls
`ObtainBufferForImage`. Barrier state is shared by both. Every one of those would need an ordering rule.

## 4. Rules for every stage

- Work on a new branch from `v0.2.86` (`4178fc9b`), in its own worktree. TSR and FORGE stay separate until the owner joins them.
- One change at a time, behind an OFF-by-default switch where it can be switched. Images must be identical.
- Measure with NTS on, in the demanding street, on mains power. Confirm an accepted change in a second gameplay scene.
- **Accept:** frame time falls by at least 3% and the 95% interval excludes 0. **Reject:** the interval rules out 3%. Otherwise add runs once, then stop.
- Before any acceptance: native and Python tests, Vulkan validation, matched screenshots, a 30-minute session, F1 and F7-F10,
  a run limited to 8 threads, and an independent AI review.
- Keep the six-core protection (`730899a2`): no unrestricted busy waiting.
- No push, merge, tag or release. Diagnostics stay private. Linux and AMD stay unqualified until that PC is available.

## 5. Stages

### Stage 1: find where the time goes (FORGE-CP-001)

**Files:** create `C:\Projects\order1886-forge-evidence\forge_sample.cpp` and `forge_report.py`. No repository source changes.

- [ ] **1. Sampler.** `forge_sample <pid> <seconds> <out.csv>`: finds the threads named `ps4:DrawRec` and
  `shadPS4:GpuCommandProcessor`, and 500 times a second suspends each, reads its registers, walks the frame-pointer chain up to
  16 frames and resumes it. It resumes the thread on every error path. It needs no administrator rights (same user). Output columns:
  `thread,sample,depth,address`, plus the module base.
- [ ] **2. Check the sampler** on a small test program that spends 70% and 30% of its time in two known functions. Pass: both within 5 points.
- [ ] **3. Report.** `forge_report.py` resolves addresses with `llvm-symbolizer` against the unstripped local build and prints,
  per thread, self and inclusive percentages by function and by source line, with waiting and polling listed separately.
- [ ] **4. Three 60 s samples** in the street, NTS on, plus three without the sampler. Pass: the top ten functions agree within 2 points
  between runs, and the sampler costs under 5% FPS.
- [ ] **5. Re-measure the shares with wake-ups on.** Use the kept CP-022 binary (`cp022-bin`, v0.2.85 based, `ORDER1886_WAKE=1`) and
  `ORDER1886_AB` with kinds `stage_a`, `stage_b` and `move` (amount 500, the rerun CP-021 suggested), two 120 s runs each, different seeds.
- [ ] **6. Report and stop.** State real work against polling for A, the ten largest costs, and how many ms each stage must lose for 3%.

**Stop rule:** none; stage 2 does not depend on the result. Stages 3 and 4 do.

### Stage 2: profile-guided build (FORGE-CP-002)

**Files:** modify `gpu/CMakeLists.txt` (PGO block), `build.sh` (Windows branch), `gpu/shim/ps4gpu.cpp` (`StartProfileWriter`).

- [ ] **1. Clang flags.** For Clang, `generate` uses `-fprofile-generate=<dir> -fprofile-update=atomic`; `use` uses
  `-fprofile-use=<dir>/order1886.profdata`. The GCC flags stay as they are for GCC.
- [ ] **2. Profile writer.** Under Clang, call `__llvm_profile_write_file()` then `__llvm_profile_reset_counters()` every 30 s, as the GCC
  version does. The game often ends through `_exit`, so the write at exit is not enough.
- [ ] **3. `build.sh`.** On Windows, honour `ORDER1886_PGO=generate|use|off`, default **off**. `use` without a profile is an error. Print
  the effective state, as LTO does. Test: an `off` build has the same compile commands as before the change.
- [ ] **4. Train** on play that is not the benchmark: Chapter II, a second street, a cutscene, loading and menus, about 10 minutes. Merge with
  `llvm-profdata merge`.
- [ ] **5. Compare** the same source with and without PGO, LTO on in both. This cannot be switched live, so alternate restarts: 8 pairs of
  45 s, up to 16 if undecided. From past spread, 8 pairs give roughly +-3% and 16 pairs +-2%.
- [ ] **6. Full checks** from section 4, only if the speed result passes. Report and stop.

**Stop rule:** below the accept rule, PGO stays off and the build support is kept on the branch only.

### Stage 3: trim measured costs (FORGE-CP-003, conditional)

Starts only if stage 1 shows a cost that is **not** in section 2, whose full removal would return at least 3% using the shares from stage 1.
Before writing the real change, estimate the return with a deliberately incomplete version that is never shipped. One prototype, one live A/B, then
stop. Its detailed steps are written after stage 1, because its target is not known yet.

### Stage 4: ownership split of stage B (FORGE-CP-004, conditional)

Starts only if stages 2 and 3 are finished, the shares show stage B still limits the frame, and the owner accepts a large, risky change.
First deliverable is a **design**, not code: the owner of every cache and flag, each cross-call from section 3 with its ordering rule, and
how often per frame the two halves must wait for each other. If they would have to meet more than about 70 times a frame (what A and B already do), stop there.

**If stages 1 to 3 give no accepted change and stage 4 fails its design check, close FORGE** and keep v0.2.86 behaviour with NTS as the CPU gain.

## 6. Risks and unknowns

- One laptop, mostly one street. Other PCs may be limited by the GPU and gain nothing.
- More CPU speed helps only when the GPU has room. At native 4K on this PC the GPU takes about 28 ms, so FORGE changes nothing there.
- PGO can expose undefined behaviour that a plain build hides, and a stale profile slowly loses value. Releases built on
  GitHub would need the profile committed or generated there; that is decided only if PGO passes.
- Startup still crashes about 1 launch in 13. Runs that hit it are repeated and logged.

## 7. Owner decisions

1. Approve stage 1, stages 1 and 2, or neither.
2. Keep the 3% bar for PGO? It changes no logic, so a lower bar could be reasonable, but it must be set **before** measuring. This plan keeps 3%.

## 8. Sources

CP-021, CP-022 reports (`order1886-npo-cp021/docs/npo`); CP-020 report (`order1886-npo-bindless/docs/npo`); CP-005, CP-010 to CP-014 reports
(`order1886-npo*/docs/npo`); TSR-CP-004 and CP-005 (`docs/tsr`); `docs/parallel_gpu.md`;
`docs/verification/WINDOWS_PERFORMANCE_OVERHAUL.md`; source at `b28409b1`.
