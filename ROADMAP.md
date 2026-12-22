# Development Roadmap — The Order: 1886: Actually Alive

Updated December 15, 2026. The long-term engineering plan. The README carries the summary; this document holds the detailed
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

## Phase II — Native PC Mouse Experience (v0.2.77) — Released

v0.2.77 was published on December 15, 2026 with native mouse input for both platforms.
Linux and Windows native functional qualification are complete.
v0.2.81 (December 20, 2026) — Native Mouse compatibility hotfix: mouse control in Tesla's scoped
rifle tutorial and the TS-28 monocular scripted camera views (#121).

- Native mouse camera input rather than controller-stick emulation in Native mode.
- Independent look and ADS sensitivity, configurable aim assist and Legacy mode compatibility.
- Mouse capture recovery, menu interaction and switching between controller and keyboard/mouse.
- Preserve gameplay progression, QTEs, cinematics, saved settings and the original launcher.
- Cross-platform release verification completed before publication.

Related community requests: [#34](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/34)
and [#109](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/109).

## Phase III — PlayGo & Game Progression (proposed v0.2.78) — Planned

- Investigate chapter-loading and progression failures across supported game editions.
- Validate PlayGo metadata handling and fully installed local game layouts.
- Preserve legitimate chunk validation, saves, checkpoints and existing compatibility.
- Reproduce reported failures and validate targeted fixes before release.
- Related report: [#40](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/40).

## Cross-cutting — Community Contribution Integrity (proposed v0.2.78) — In progress

Git ancestry does not prove a merged contribution still exists in production: PR #78 (Oreo81,
true Vert+ FOV for 16:9) was an ancestor of the current baseline yet its bytes were dropped at a
lineage-join merge. Audit effective content, not history, and restore or close each item with
contributor credit.

- **PR #78 — Vert+ FOV (Oreo81):** restored on `research/v0278-vertplus` as the v0.2.78 candidate
  (byte-checked signatures for CUSA00785 01.02, all-or-nothing application, recipe-versioned cache
  invalidation; DivinusX unit tests recovered from `test/pr78-vert-fov`). Dependencies: none.
  Remaining risk: owner same-scene FOV measurement (horizontal coverage unchanged, vertical
  expanded) and HUD/ADS/cinematic checks at 21:9 and 32:9 before qualification.
- **Issue #40 PlayGo fix (kevnician):** superseded by the hardened WP-01 implementation on
  `research/v0278-playgo` (metadata precedence, malformed-vs-missing fail-closed, `archivemap.bin`
  PFS fallback, lifecycle and locking); reporter-specific CUSA00076 qualification stays separate
  from local CUSA00785 results. Credit: kevnician.
- **PR #59 Xbox button prompts (`877a68c`):** assets and tests present at the baseline; behavioral
  verification outstanding in the contribution audit.
- **PR #60 hide Linux updater (`2624b60`, `ff30ca9`):** `launcher-go/update.go` gates the updater
  to Windows, but the prebuilt `launcher-frontend` bundle shows no matching flag — determine
  whether the Go launcher rebuild superseded or silently dropped it before v0.2.78 ships.
- **Inherited `crazyquark` PRs #138/#140/#141/#143/#149/#151 (JulioCacko era):** ancestors of the
  baseline; effective-content inspection outstanding (`vk_rasterizer.cpp`, `buffer_cache.cpp`,
  launcher styles, `order1886_options.py`).
- **GoW3-era community PRs (FelipePrado0, 1M7md-CS, brunoweierich-ctrl, vitorinoluca, mv-estrela,
  hmathsan, weversonl, biologyscience):** classify individually as applicable or out-of-scope for
  this title.
- **Gate:** a deterministic pre-release contribution-integrity check
  (`tests/test_contribution_integrity.py`) wired into CI so approved features (PlayGo metadata and
  fallback, Vert+ FOV, UI band/glyph fixes, F1 menu, Xbox prompts) fail loudly if a future merge
  drops them, plus a persistent `docs/verification/COMMUNITY_CONTRIBUTIONS.md` ledger.

## Phase IV — Adaptive Memory Management (v0.2.80) — Released (Dec 20, 2026)

- Profile GPU allocations, VRAM budgets, host memory and resource lifetime.
- Investigate staging-buffer reuse, allocation pools, texture residency and safe reclamation.
- Reduce avoidable memory pressure without sacrificing fidelity or introducing GPU hazards.
- Benchmark sustained gameplay and memory-constrained configurations on both platforms.
- Publish measured results only after comparable validation.

## Phase V — Performance & Frame Pacing (v0.2.80+) — In progress

v0.2.80 includes the first stuttering-resolution result: full warm-cache shader-pipeline replay (Enhanced
replay on by default on Windows, opt-in on Linux), which removed warm-restart compile freezes in Windows matched tests. Open: first-use
(cold-cache) compilation, Linux periodic hitches and the Linux replay trade-off (#71), black-frame reports
(#67/#64/#117/#61), replay memory residency.

Stuttering investigation is an early engineering priority and may proceed alongside memory research;
the version targets describe proposed release sequencing, not a fixed investigation order.

- Identify CPU/GPU stalls, shader and pipeline compilation delays, synchronization and streaming costs.
- Measure frametime distributions, P99, 1% lows and cold versus warm cache behavior.
- Prioritize consistent frame delivery over isolated peak FPS.
- Validate improvements across representative hardware and demanding scenes without reducing fidelity.
- Preserve stability and avoid unverified performance promises.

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

v0.2.83 removes the black polygons on characters on the tested system (RTX 5050 Laptop, driver
621.47): the depth and colour passes now decode bone weights identically. Issue #27 stays open until
players confirm the result on other NVIDIA and AMD GPUs.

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
