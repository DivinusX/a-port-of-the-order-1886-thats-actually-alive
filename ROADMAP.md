# Development Roadmap — The Order: 1886: Actually Alive

The long-term engineering plan. The README carries the summary; this document holds the detailed
objectives. Priorities, version targets and features may evolve with feasibility, performance,
stability and testing. No fixed release dates are announced.

## Phase I — Performance & Stability Update (v0.2.72) — Released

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

## Phase II — Facial Rendering & Visual Stability (target v0.2.73) — Next priority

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

## Phase III — Expanded GPU Compatibility — Planned (major compatibility initiative)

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

## Phase IV — Next-Generation Rendering Architecture: Renderer 2.0 (proposed v0.3.0) — Flagship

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

## Phase V — Local Co-op: Split-Screen Multiplayer — Final milestone (experimental)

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
Development resumes after Phase IV. The experimental multiplayer implementation is not publicly
available and is not in current releases.

### Experimental development screenshots

| Independent camera perspectives | London plaza split-screen |
| --- | --- |
| ![Independent camera perspectives within the same game world](docs/images/split-screen-independent-cameras.png) | ![Experimental split-screen gameplay in the London plaza](docs/images/split-screen-london-plaza.png) |

Test hardware: Linux, AMD Ryzen 9 9900X, AMD Radeon RX 9070 XT. Roughly 59–60 reported game FPS and
28–30 presented FPS (not native 60 FPS per player). Full campaign compatibility is not claimed.

*These screenshots showcase an early experimental local split-screen implementation. The feature
remains under development and is not available in public releases.*
