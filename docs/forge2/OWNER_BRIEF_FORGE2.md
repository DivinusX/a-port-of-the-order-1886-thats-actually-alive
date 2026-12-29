<!-- The owner's instruction of 2026-12-28, word for word. AUTHORIZED, NOT STARTED: see AGY_MASTER_HANDOFF.md. -->

# PROJECT FORGE II — NATIVE RENDERER REWRITE
# FR-CP-001 / FR-CP-002
# ARCHITECTURAL AUDIT AND REPLACEMENT DESIGN

The owner has authorized the beginning of a major
architectural modernization of our PC graphics processing
and Vulkan translation backend.

This is a new engineering initiative following the closure
of PROJECT FORGE and the installation of TSR preview.8.

The objective is to address structural CPU-side rendering
limitations through architectural improvements rather than
continue pursuing isolated micro-optimizations indefinitely.

You are authorized to perform a comprehensive architectural
audit and produce an implementation-ready replacement design.

Production renderer replacement is NOT authorized during
these first two checkpoints.

## 1. REQUIRED CONTEXT

Read and reconcile:

- HANDOFF.md
- PHASE2_STATUS.md
- AGENT_RESUME.md
- All relevant NPO checkpoint reports.
- PROJECT SMOOTH documentation.
- Native Frame Pacing implementation and qualification.
- Native Thread Synchronization implementation.
- PROJECT FORGE plan.
- FORGE CP-001 through CP-004 reports and closure.
- TSR CP-001 through CP-007.
- Existing renderer architecture documentation.
- Previous parallelization experiments.
- Relevant Vulkan synchronization and memory reports.
- AMM and CLARITY findings relevant to renderer correctness.
- Existing profiling and timeline evidence.

Verify actual branch names, commit identities, worktrees,
binary receipts and recovery checkpoints before proceeding.

Do not assume that historical branch names or paths remain
current.

Use existing installed engineering skills where appropriate,
including Superpowers, Ponytail and RKT.

Do not sacrifice technical depth, correctness or investigation
quality for token savings.

## 2. PRESERVE THE CURRENT WORKING IMPLEMENTATION

The current owner-test candidate is:

v0.2.86-tsr-preview.8

Its documented recovery checkpoint is:

TSR-CP-007
Report commit: 62deeca3

Verify the actual runtime source commit independently.

Preserve:

- Native DLSS Super Resolution.
- Native FSR 3.1 Super Resolution.
- Existing FSR 4 integration and capability restrictions.
- Live resolution and quality switching.
- Temporal reconstruction correctness.
- Native Thread Synchronization.
- Native Frame Pacing.
- LTO and accepted PGO improvements.
- Guest mutex correction.
- DLSS shutdown synchronization fix.
- 1920-output startup correction.
- Native Shader Look-Ahead.
- Asynchronous shaders.
- Enhanced Replay.
- Existing shader-cache compatibility and isolation.
- Native Mouse and Legacy input.
- F1 menu, persistence and diagnostics.
- F6, F7, F8, F9 and F10.
- Existing CLARITY fixes and diagnostic tools.
- Windows and Linux compatibility.
- NVIDIA and AMD compatibility requirements.
- Cinematics, QTEs, HUD, subtitles and gameplay behavior.

Keep experimental multiplayer completely isolated.

Create an isolated research branch and worktree for
PROJECT FORGE II.

Do not modify the installed owner-test copy.

Do not modify existing sealed evidence or original saves.

## 3. CURRENT OWNER OBSERVATIONS

Hardware:

- Intel Core i5-13450HX.
- 16 logical CPU threads.
- NVIDIA RTX 5050 Laptop GPU.
- Windows.
- 1920x1080 output.
- Native Thread Synchronization enabled.

Mission:

"Oh, The Humanity!"

DLSS OFF:

- 49 FPS.
- 20.5 ms frame time.
- GPU utilization 43%.
- CPU utilization 42%.

DLSS Ultra Performance:

- 44 FPS captured.
- Owner reports a sustained ceiling of approximately 46 FPS.
- 22.9 ms frame time.
- GPU utilization 32%.
- CPU utilization 36%.

These are owner observations, not controlled benchmark
averages.

Do not assume that low aggregate GPU utilization proves
a specific CPU bottleneck.

Distinguish between:

- Guest workload limitations.
- Host CPU translation overhead.
- Renderer command processing.
- GPU starvation.
- Submission dependencies.
- Synchronization stalls.
- Temporal reconstruction overhead.
- Presentation and frame limiting.
- Power, frequency and thermal limitations.

The architectural investigation must determine which
limitations can actually be addressed by our backend.

## 4. PREVIOUS FINDINGS — DO NOT REPEAT CLOSED WORK

Existing findings include:

- Stage A and Stage B both influence frame completion.
- Previous execution percentages included waiting and must
  not be treated as useful CPU work.
- Moving emission work across the existing Stage B and
  recorder boundary produced insufficient improvement.
- Native Thread Synchronization recovered measurable time.
- PGO reduced frame time by approximately 8.4% in the
  qualified non-TSR street comparison.
- Compute pipe achieved approximately 2.97% and was rejected
  under the existing acceptance threshold.
- Shader marker search optimization achieved approximately
  1.9% and was reverted.
- Bindless rendering was previously closed with unresolved
  correctness concerns.
- Repeated per-draw memory checks were inactive in the
  previously measured street.

Verify these findings from their reports.

Do not repeat these experiments without a materially
different architectural hypothesis.

Do not reintroduce rejected optimizations as part of the
new backend without explicit technical justification.

## 5. FR-CP-001 — COMPLETE RENDERER ARCHITECTURE AUDIT

Trace the complete host-side graphics execution path,
from incoming guest graphics commands through presentation.

Identify actual files, functions, classes, ownership,
threads and synchronization primitives.

Audit the following areas.

### A. Command processing

- Guest command ingestion.
- Command decoding.
- Register and context state tracking.
- Draw and dispatch processing.
- Graphics and compute ordering.
- Packet dependencies.
- Barriers and synchronization points.
- Indirect operations.
- Resource updates.
- Deferred work.
- Command queue drains.
- CPU/GPU synchronization.
- Presentation boundaries.

### B. Draw preparation

Determine exactly what happens for every draw.

Include:

- Shader discovery and lookup.
- Shader translation and compilation.
- Pipeline selection.
- Pipeline cache lookup.
- Descriptor preparation.
- Descriptor allocation and reuse.
- Resource binding.
- Buffer lookup.
- Texture lookup.
- Image layout tracking.
- Memory aliasing checks.
- Dynamic state updates.
- Render-target preparation.
- Uniform and constant-buffer handling.
- Resource lifetime management.
- Draw submission preparation.

Classify each operation as:

- Strictly sequential.
- Sequential state tracking with parallelizable derived work.
- Independently parallelizable.
- Parallelizable after immutable state capture.
- Cacheable across draws.
- Cacheable across frames.
- Potentially redundant.
- Unsafe to parallelize under current ownership.

Provide evidence for every classification.

### C. Thread architecture

Document every relevant thread and worker pool.

For each thread identify:

- Responsibility.
- Work ownership.
- Input queues.
- Output queues.
- Shared mutable state.
- Blocking dependencies.
- Locks and condition variables.
- Atomic operations.
- Fence dependencies.
- Queue capacity and backpressure.
- Command-buffer ownership.
- Resource lifetime responsibilities.

Separate useful execution time from blocked time.

Identify actual critical paths and determine how much
independent work can overlap.

Do not equate CPU utilization with parallelization potential.

### D. Vulkan backend

Audit:

- Command pools and command buffers.
- Primary and secondary command-buffer usage.
- Recording ownership.
- Queue submission architecture.
- Timeline and binary semaphores.
- Fences.
- Memory barriers.
- Pipeline barriers.
- Image transitions.
- Resource visibility.
- Descriptor lifetimes.
- Staging transfers.
- Readbacks.
- Render-pass boundaries.
- Dynamic rendering where applicable.
- Swapchain and presentation.
- Shutdown and device-loss behavior.

Explicitly identify Vulkan external synchronization
requirements relevant to any proposed multithreading.

Consult official Vulkan documentation and applicable
specification requirements.

### E. Memory and resource management

Audit:

- Buffer cache.
- Image and texture cache.
- Pipeline cache.
- Shader cache.
- Memory allocation.
- Host-visible mapping.
- Resource invalidation.
- Resource aliasing.
- Lifetime tracking.
- Deferred destruction.
- VRAM pressure.
- Temporary allocations.
- Lock contention.
- Cross-thread resource access.

Determine whether the existing ownership model can
support independent workers safely.

### F. Temporal reconstruction

Map the complete graphics path into:

- Native rendering.
- DLSS.
- FSR 3.1.
- Existing FSR 4 integration.
- Motion vectors.
- Depth buffers.
- Jitter.
- Exposure.
- Temporal history.
- HUD composition.
- Final presentation.

Identify any unnecessary CPU/GPU serialization introduced
by these paths.

Inspect the existing "Oh, The Humanity!" session evidence
if available.

Do not launch another game instance.

## 6. FR-CP-002 — NEW ARCHITECTURE DESIGN

Using the audit findings, design a replacement architecture
for the portions of the host renderer that are demonstrated
to limit throughput.

Evaluate at least the following approaches.

### Candidate A — Parallel draw preparation

Keep ordered command decoding where required.

Capture sufficient immutable draw state to allow independent
workers to prepare eligible work concurrently.

Investigate:

- Immutable state snapshots.
- Compact draw descriptions.
- Resource versioning.
- Batched work submission.
- Worker-local scratch allocation.
- Deterministic ordered consumption.
- Safe handling of stateful operations.
- Explicit dependency boundaries.

### Candidate B — Parallel Vulkan recording

Investigate whether recording commands concurrently can
reduce critical-path time.

Evaluate:

- Worker-local command pools.
- Primary versus secondary command buffers.
- Recording batches.
- Ordered execution.
- Render-pass compatibility.
- Dynamic-rendering compatibility.
- Synchronization overhead.
- Command-buffer recycling.
- Descriptor management.
- Driver overhead.
- Workload granularity.

Do not assume secondary command buffers are automatically
faster.

### Candidate C — Dependency-aware scheduling

Investigate a lightweight dependency-aware execution model.

Evaluate:

- Resource read/write dependencies.
- Graphics and compute dependencies.
- State changes.
- Independent preparation tasks.
- Dependency tracking cost.
- Explicit synchronization boundaries.
- Safe batching.
- Backpressure.
- Deterministic ordering.
- Resource lifetime.
- Memory aliasing.

Avoid introducing a full dependency graph if a simpler
architecture achieves equivalent correctness and throughput.

### Candidate D — Data-oriented processing

Investigate reducing the CPU cost of preparing graphics work
through structural changes to data organization.

Evaluate:

- Contiguous command descriptions.
- Reduced pointer chasing.
- Cache-friendly state representation.
- Preallocated worker scratch memory.
- Reduced heap allocations.
- Reduced lock contention.
- State deduplication.
- Immutable shared resources.
- Generation-based invalidation.
- Safe pipeline and descriptor reuse.

### Candidate E — Hybrid replacement

Evaluate a combination of the strongest evidence-supported
approaches.

Do not select the most complex design by default.

Select the architecture with the best demonstrated balance
of performance potential, correctness, maintainability,
portability and implementation risk.

## 7. SCALABILITY REQUIREMENTS

The future backend must scale across different CPU classes.

Design for:

- 4-core / 8-thread systems.
- 6-core / 12-thread systems.
- 8-core / 16-thread systems.
- Higher-core desktop processors.
- Hybrid P-core / E-core processors.
- Handheld gaming PCs.

Consider:

- Existing game and runtime threads.
- Worker oversubscription.
- Logical versus physical cores.
- Scheduler contention.
- Worker wake-up latency.
- Work stealing overhead.
- Low-core fallback.
- Power consumption.
- Thermal constraints.

Do not blindly allocate one renderer worker per logical CPU.

The proposed architecture must include an appropriate
fallback for systems where additional workers are harmful.

## 8. BACKWARD-COMPATIBLE MIGRATION

The current renderer must remain available and recoverable
throughout development.

Design the new backend behind an experimental switch,
OFF by default.

Suggested internal switch:

ORDER1886_FORGE_RENDERER=1

Confirm naming consistency with existing project conventions
before implementation.

The original renderer must remain selectable.

Preserve existing configuration behavior.

Avoid maintaining permanently duplicated implementations
when safe shared components can be reused.

Define clear integration boundaries and rollback procedures.

No public launcher toggle is required during the initial
research stages.

## 9. CORRECTNESS REQUIREMENTS

No performance improvement may depend on:

- Removing graphical effects.
- Reducing visual quality.
- Skipping required graphics commands.
- Ignoring memory dependencies.
- Removing required synchronization.
- Fabricating motion vectors.
- Disabling validation to conceal errors.
- Increasing frame latency without disclosure.
- Artificially lowering internal resolution.
- Disabling gameplay functionality.

The design must preserve:

- Draw and dispatch semantics.
- Graphics and compute ordering.
- Resource updates and visibility.
- Shader behavior.
- Temporal reconstruction.
- Lighting and shadows.
- Fog, particles and transparencies.
- Cinematics.
- HUD and subtitles.
- Correct shutdown.
- Device-loss recovery requirements.

Pay special attention to the recent DLSS shutdown fault.

Determine what happens when the existing two-second
shutdown wait expires.

Never assume that a timeout means GPU work completed.

Do not intentionally reproduce the previous driver crash
or Windows blue screen.

## 10. PERFORMANCE MODEL

Before implementation, calculate a realistic performance
budget using available evidence.

For reference:

44 FPS = approximately 22.73 ms/frame.
50 FPS = 20.00 ms/frame.
60 FPS = 16.67 ms/frame.

Reaching 60 FPS from 44 FPS requires recovering approximately
6.06 ms from the critical path.

Determine:

- Measured useful work per relevant thread.
- Actual critical-path contribution.
- Maximum theoretically recoverable time.
- Realistically recoverable time after overhead.
- Expected synchronization cost.
- Expected worker scheduling cost.
- Memory and cache overhead.
- Potential latency impact.
- Expected scaling limitations.

Use Amdahl's law and critical-path analysis where applicable.

Do not add overlapping thread durations as independent
frame-time savings.

Provide conservative, expected and optimistic scenarios
only when supported by evidence.

Clearly distinguish measurements, estimates and unknowns.

Do not promise 60 FPS.

## 11. EFFICIENT VALIDATION STRATEGY

The owner does not want another sequence of redundant,
multi-hour benchmark campaigns.

Design a staged validation strategy that reuses existing
evidence wherever applicable.

Future validation should include:

- Focused equivalence tests.
- Targeted mutation tests where useful.
- Vulkan validation.
- Synchronization validation.
- Visual comparisons.
- Short controlled gameplay comparisons.
- CPU-heavy and GPU-heavy scenarios.
- Actual owner gameplay.
- Loading and checkpoint transitions.
- Resolution and provider changes.
- Shutdown correctness.
- Low-core behavior.
- Memory usage and frame pacing.

Include "Oh, The Humanity!" as a candidate CPU-heavy scene
alongside the earlier street benchmark.

Do not classify the mission as CPU-bound until confirmed.

Use previous captures and telemetry first.

Long stability tests should only be introduced when a
candidate demonstrates sufficient value to justify them.

## 12. REQUIRED DELIVERABLES

Produce:

docs/forge2/FR_CP001_ARCHITECTURE_AUDIT.md

docs/forge2/FR_CP002_RENDERER_DESIGN.md

docs/forge2/THREAD_DEPENDENCIES.md

docs/forge2/RESOURCE_OWNERSHIP.md

docs/forge2/PERFORMANCE_BUDGET.md

docs/forge2/MIGRATION_AND_ROLLBACK.md

docs/forge2/IMPLEMENTATION_ROADMAP.md

Include clear architecture diagrams, dependency tables,
relevant source references and implementation boundaries.

Update:

- HANDOFF.md
- PHASE2_STATUS.md
- AGENT_RESUME.md

Use incremental local Git commits.

Create recoverable checkpoints every 10–15 minutes of
active work when reasonable.

Preserve all previous recovery seals.

Obtain an independent engineering review of the proposed
architecture if available.

Address material review findings before finalizing.

## 13. FINAL DECISION

Return a structured recommendation containing:

1. Current architecture and demonstrated limitations.
2. Actual bottlenecks versus suspected bottlenecks.
3. Which components should be rewritten.
4. Which components should remain unchanged.
5. Recommended architecture.
6. Expected performance opportunity.
7. Major correctness and portability risks.
8. Proposed implementation phases.
9. The smallest meaningful first prototype.
10. Estimated engineering effort.
11. GO, CONDITIONAL GO or NO-GO recommendation.
12. Verified commits and recovery locations.

If the evidence supports a substantial rewrite, explain
precisely why.

If the evidence supports replacing only specific components,
recommend that instead.

Do not manufacture justification for a rewrite simply
because the owner is interested in one.

## 14. EXECUTION RESTRICTIONS

During FR-CP-001 and FR-CP-002:

- Do not launch or close any game process.
- Do not interrupt owner gameplay.
- Do not run new benchmark campaigns.
- Do not perform PGO retraining.
- Do not rebuild the game.
- Do not modify production renderer source code.
- Do not modify the installed preview.8 package.
- Do not modify original game files or saves.
- Do not push, merge, tag or release.
- Do not start unrelated projects.

You may inspect source code, existing logs, profiles,
documentation and historical evidence.

You may create research documentation and local commits
inside the isolated research worktree.

Proceed autonomously through both authorized checkpoints.

Finish with a verified local commit and recovery seal.

Stop before renderer implementation and present the
architecture for owner approval.

BEGIN PROJECT FORGE II.
