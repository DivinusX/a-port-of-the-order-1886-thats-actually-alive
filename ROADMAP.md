# Development Roadmap — The Order: 1886: Actually Alive

Updated December 17, 2026. The long-term engineering plan. The README carries the summary; this document holds the detailed
objectives. Priorities, version targets and features may evolve with feasibility, performance,
stability and testing. No fixed release dates are announced.

## Phase I — Performance & Stability (v0.2.72–v0.2.76) — Released

Shipped, evidence-based improvements (see the
[v0.2.72 release](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.72)
and `docs/verification/2026-12-05-consolidated-windows-validation.md`):

- Dedicated recorder thread (multithreaded rendering efficiency).
- Deferred copy-batch flush (reduced CPU-side rendering overhead).
- Small guest copies retained on copy threads (optimized guest-memory copy operations).
- Blit deferral (improved GPU command preparation / fewer recorder stalls).
- Improved pipeline-cache indexing (R1) and cache persistence reliability (R2).
- Improved frame pacing; shared cross-platform rendering improvements; original fidelity preserved.

Measured on specific Windows hardware (a demanding scene 29→49 FPS; a controlled comparison
≈+15.6% on the rendered-flip metric with better P99 / 1% low). These are limited samples, not
universal guarantees; heavy gameplay can remain CPU-thread-bound and cold shader compilation can
still stutter. No promise of sustained 60 FPS.

Subsequent releases through v0.2.76 continued runtime stability and Vulkan synchronization work.
See the [published release history](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases) for shipped changes.

## Phase II — Native PC Mouse Experience (v0.2.77) — Final qualification

Native mouse input is the focus of the next release. Linux functional qualification is complete;
Windows release verification is pending. This milestone is not yet a published release.

- Native mouse camera input rather than controller-stick emulation in Native mode.
- Independent look and ADS sensitivity, configurable aim assist and Legacy mode compatibility.
- Mouse capture recovery, menu interaction and switching between controller and keyboard/mouse.
- Preserve gameplay progression, QTEs, cinematics, saved settings and the original launcher.
- Complete cross-platform release verification before publication.

Related community requests: [#34](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/34)
and [#109](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/109).

## Phase III — PlayGo & Game Progression (proposed v0.2.78) — Planned

- Investigate chapter-loading and progression failures across supported game editions.
- Validate PlayGo metadata handling and fully installed local game layouts.
- Preserve legitimate chunk validation, saves, checkpoints and existing compatibility.
- Reproduce reported failures and validate targeted fixes before release.
- Related report: [#40](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/40).

## Phase IV — Adaptive Memory Management (proposed v0.2.79) — Research

- Profile GPU allocations, VRAM budgets, host memory and resource lifetime.
- Investigate staging-buffer reuse, allocation pools, texture residency and safe reclamation.
- Reduce avoidable memory pressure without sacrificing fidelity or introducing GPU hazards.
- Benchmark sustained gameplay and memory-constrained configurations on both platforms.
- Publish measured results only after comparable validation.

## Phase V — Performance & Frame Pacing (proposed v0.2.80+) — Planned

**Priority: High.** Owner-approved engineering sequence: complete and validate Adaptive Memory
Management (AMM) first, then investigate and resolve gameplay stuttering, and only then advance
PROJECT SMOOTH. Do not start the next workstream until the preceding one has been validated and
consolidated. Windows is the primary performance investigation platform (RTX 5050 Laptop, 6 GB VRAM);
Linux is reserved for final cross-platform validation. Version targets remain provisional.

### Phase V-A — Stuttering investigation and resolution — High priority

- Identify CPU/GPU stalls, shader and pipeline compilation delays, synchronization and streaming costs.
- Measure frametime distributions, P99, 1% lows and cold versus warm cache behavior.
- Prioritize consistent frame delivery over isolated peak FPS.
- Validate improvements across representative hardware and demanding scenes without reducing fidelity.
- Preserve stability and avoid unverified performance promises.

### Phase V-B — PROJECT SMOOTH — High priority, queued after stuttering resolution

- Assess and improve sustained frame pacing and consistency using measured cold/warm-cache baselines.
- Audit and build on existing shader-cache and pipeline replay infrastructure (issue #17), including
  unresolved pipeline replay limitations where evidence warrants investigation.
- Evaluate hardware-aware shader and pipeline preparation before gameplay, persistent cache reuse,
  and controlled compilation budgets. Use VODKA's preparation approach as architectural research,
  not a direct implementation transplant; preserve compatibility with the native Vulkan renderer.
- Validate improvements with comparable A/B metrics and actual gameplay; no universal stutter-free
  guarantee or committed release date.
- Begin only after Phase V-A is complete; no new work is authorized while AMM remains in progress.

## Parallel research — no committed release version

### Temporal Upscaling & Image Quality

Investigate genuine temporal super resolution, internal render scaling and quality modes for
DLSS and FSR where technically feasible. Validate motion vectors, depth, jitter, exposure,
temporal history and image quality before claiming support. Existing antialiasing or provider
integration does not by itself establish true low-resolution temporal upscaling.

### Cinematic Control & Quality of Life

Investigate safe cinematic skipping, fast-forward and checkpoint navigation. Preserve story events,
scripted transitions, interactive sequences, QTEs, streaming, audio and save integrity.
These are research objectives, not features promised for an upcoming release.

## Cross-cutting — Facial Rendering & Visual Stability — Open

Resolve intermittent flickering black spots on the main playable character's face
([Issue #27](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/27)).

Objectives:
- Investigate and resolve Issue #27.
- Correct the intermittent flickering black spots on the character's face.
- Investigate depth and shader-precision discrepancies.
- Improve rendering correctness across NVIDIA and AMD GPUs.
- Prevent regressions on carpets, windows, shadows and other surfaces.
- Preserve all accepted performance optimizations and original fidelity.

Not resolved yet; the artifact is not claimed to affect only the main character on every
configuration.

## Cross-cutting — Expanded GPU Compatibility — Planned

A dedicated milestone for hardware beyond the modern AMD/NVIDIA path. Distinct validation targets,
not assumed to share one root cause:
- NVIDIA Pascal architecture / GeForce GTX 10 series.
- Intel Arc discrete graphics.
- Intel integrated graphics, where hardware and driver capabilities permit.

Objectives:
- Collect existing compatibility reports and reproduction evidence.
- Establish a hardware and driver capability matrix.
- Identify unsupported Vulkan features/extensions and shader translation/compilation failures.
- Investigate driver-specific rendering corruption, and depth/stencil/synchronization/resource
  management where evidence supports it.
- Improve hardware capability detection; add safe capability-aware rendering paths where justified.
- Provide meaningful diagnostics for unsupported configurations.
- Improve VRAM management on memory-constrained GPUs; reduce hardware-specific crashes.
- Preserve graphical correctness; maintain Windows and Linux compatibility; avoid regressions on
  currently supported hardware.

Stages: collect reports → capability matrix → identify incompatibilities → targeted corrections →
rendering/gameplay validation → cross-platform regression → publish verified improvements.

Do not assume missing capabilities can always be emulated efficiently; do not promise support for
every Intel GPU or every GTX 10 configuration. The existing hardware compatibility warning stays
until actual testing justifies updating it.

## Phase VI — Next-Generation Rendering Architecture: Renderer 2.0 (proposed v0.3.0) — Flagship

The most ambitious initiative: an architectural evolution to overcome the serial CPU-side
submission bottleneck and improve scalability, not another set of incremental tweaks.

Objectives:
- Modernize CPU-side graphics command processing.
- Investigate dependency-aware parallel command preparation and immutable command structures.
- Reduce serial rendering bottlenecks and synchronization overhead.
- Improve multicore CPU utilization, GPU utilization and rendering throughput.
- Improve frame-time consistency and reduce rendering-related stuttering.
- Target stable native 60 FPS on suitable mid-range hardware without Frame Generation or reduced
  quality.
- Improve scalability across CPU architectures; maintain one unified Windows/Linux engine;
  preserve fidelity and verified hardware-compatibility improvements.

Stages: architecture research/feasibility → critical-path & dependency analysis → design →
isolated experimental prototype → concurrency & memory correctness validation → performance &
scalability benchmarking → cross-platform gameplay validation → production integration only if
justified by evidence. Research-driven; no guaranteed gains or dates.

## Phase VII — Local Co-op: Split-Screen Multiplayer — Long-term (experimental)

An early experimental split-screen implementation already exists (independent camera perspectives
in the same world). Long-term goal: a fully playable two-player local co-op campaign.

Current prototype capabilities (distinct from future objectives):
- Horizontal split-screen rendering.
- Independent camera perspectives.
- Local player input routing.
- Experimental companion possession and control.
- Two perspectives rendered in the shared world.

Future objectives:
- Two-player local campaign gameplay; independent characters, health, weapons/combat and animations.
- Independent keyboard/mouse/controller input; support for different local input configurations.
- Shared campaign progression; cinematic and QTE compatibility.
- Optimized split-screen rendering; stable gameplay across campaign chapters.

The experimental companion-control implementation is not yet two fully independent gameplay actors.
Production integration remains a long-term objective, after the foundational rendering work and subject to feasibility. The experimental multiplayer implementation is not publicly
available and is not in current releases.

### Experimental development screenshots

| Independent camera perspectives | London plaza split-screen |
| --- | --- |
| ![Independent camera perspectives within the same game world](docs/images/split-screen-independent-cameras.png) | ![Experimental split-screen gameplay in the London plaza](docs/images/split-screen-london-plaza.png) |

Test hardware: Linux, AMD Ryzen 9 9900X, AMD Radeon RX 9070 XT. Roughly 59–60 reported game FPS and
28–30 presented FPS (not native 60 FPS per player). Full campaign compatibility is not claimed.

*These screenshots showcase an early experimental local split-screen implementation. The feature
remains under development and is not available in public releases.*
