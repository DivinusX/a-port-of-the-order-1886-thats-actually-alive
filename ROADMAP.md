# Development Roadmap — The Order: 1886: Actually Alive

Updated December 26, 2026 (UTC). The long-term engineering plan. The README carries the summary; this document holds the detailed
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

## Phase II — PROJECT NATIVE MOUSE: Native PC Mouse Experience (v0.2.77) — Released

- Direct native mouse camera input as an alternative to Legacy controller-stick emulation.
- Independent look and ADS sensitivity, configurable aim assist, menu pointer and input switching.
- Preserve QTEs, cinematics, settings and launcher behavior; special interaction routes remain subject to validation.
- Windows and Linux release qualification completed for this milestone.

Related community requests: [#34](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/34) and [#109](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/109). [Release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.77).

## Phase III — Campaign Progression, Widescreen, Audio & Interface (v0.2.78–v0.2.79) — Released

- v0.2.78: PlayGo metadata validation and serialized calls, Native Mouse chapter selection fix, and experimental 16:9 Vert+ framing without horizontal cropping. Chapter-loading reports [#40](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/40) and [#118](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/118) remain open pending reporter confirmation.
- v0.2.79: shared Speakers layout option (Auto / Stereo / 5.1 / 7.1), redesigned F1 interface and input-aware button prompts. Surround device coverage and native Windows gameplay qualification had limitations documented in the release notes.

[v0.2.78](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.78) · [v0.2.79](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.79). v0.2.80 is now the latest stable release.

## Phase IV — PROJECT AMM: Adaptive Memory Management (v0.2.80) — Released

Staging memory follows demand, idle buffers are reclaimed in bounded steps, and housekeeping runs at frame cadence, including during menus and loading. The Windows-only experimental [v0.2.80-go-preview.1](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80-go-preview.1) is publicly available as a manual download, not an automatic stable update.

- Windows RTX 5050 Laptop (8 GiB), three matched pairs: GPU dedicated + shared memory after reload fell by 576–800 MiB; process private memory fell by 587–809 MiB. Average FPS changes were +0.1% stationary and −1.7% on the route; no parity or universal savings claimed.
- Linux: memory savings reproduced; matched CI route average FPS was −5.8%, failing the pre-registered −5% release threshold. Further investigation estimated −3.1% with substantial uncertainty, and the proposed texture-eviction mechanism was contradicted. Cause remains unresolved; competing workloads were documented in later experiments but are not established as the cause of the CI result.
- The combined v0.2.80 release is available on Windows and Linux. Windows warm-cache GPU memory was 105–668 MiB lower in the tested pairs, with mixed process-memory results; cold-cache private memory was about 465 MiB lower. The maintainer accepted the failed Windows process-memory and Linux throughput gates. Linux CI passed but physical GPU requalification was not performed. See [full release qualification](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80).

## Phase V — PROJECT SMOOTH: Stuttering Resolution — Phase I Released (v0.2.85), Next Phases Planned

**Released in v0.2.85 — Native Shader Look-Ahead (Level 2, default ON, 4 workers, `0.25` compensation, rollback `ORDER1886_SHADER_LOOKAHEAD=0`):**

Controlled *The Puppet Queen* benchmarks (`SMOOTH-06D`, `n = 2`, Windows 11, RTX 5050 Laptop GPU driver `621.47`, prepared NVIDIA driver pipeline cache, engine-side metrics) reduced initial scene freeze `1,951 ms → 981.5 ms` (`-49.7%`), time lost to stuttering `1,291 ms → 871 ms` (`-32.5%`), cumulative missing-draw duration `305.4 s → 106.1 s` (`-65.3%`), and P99.9 frametime `131.7 ms → 92.6 ms` (`-29.7%`). Unrestricted multi-chapter soak (`SMOOTH-06E`, `19.8 min`, `69,548` frames) recorded `2,330` pixel shaders finished ahead with `0` late, failed, refused, F3 stutters, or errors. Physical Linux (`RX 9070 XT`) gameplay validation and direct owner visual/audio/input validation of the production RC remain unverified. [Release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.85).

**What's next (planned, not started):**
- **Native Frame Pacing (Phase II)** — target display-level frame-pacing consistency.
- **Native Performance Optimization (Phase III)** — target remaining CPU/GPU bottlenecks and pipeline-build stalls.

**Earlier stage — released in v0.2.80:**

Windows research identified a repeat-session shader compilation mechanism: conservative replay rules refused 402 of 713 cached SRT-fallback pipelines in the test cache. With Enhanced Replay enabled, all 713 were accepted; repeated warm-cache tests eliminated the observed compilation-related gameplay bursts.

- One controlled diagnostic comparison on RTX 5050 Laptop: shader translations 493 → 11 (−97.8%); measured gameplay hitches 23 → 0; route average FPS 49.75 → 54.02; route p99 frame time 53.97 → 26.36 ms. These are scenario-specific results, not a guarantee of all-game or all-hardware gains.
- Two additional alternating ON/OFF pairs reproduced zero route and initial-settle hitches with replay enabled; startup warm-up takes several seconds longer. A host slowdown affected one pair and stationary throughput is not fully characterized.
- The owner reported PASS for newspaper/photo/lantern/weapon prompts, textures, QTE, F1, Native Mouse and restart; runtime logs confirmed replay was enabled. Combined Windows qualification measured warm-cache freezes 8–12 → 0 in both tested pairs, route average FPS +14.6% and stationary +0.5%.
- Enhanced Replay defaults ON on Windows, with a one-time migration for older installations and later explicit Off choices respected. On Linux it remains opt-in (System → Advanced), due to historical performance trade-offs. Cold-cache compilation, periodic Linux hitching and intermittent black frames remain separate open problems.
- Preserve visual correctness, existing controls, settings, providers, saves, synchronization protections and updater compatibility. Windows first, Linux final; do not claim a stutter-free game. Release risk acceptance is documented in the [v0.2.80 notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80).

## Phase VI — PROJECT CLARITY: Rendering Correctness & Visual Integrity — Two stages released (v0.2.82, v0.2.83), open tracks remain

Four distinct investigation tracks; symptom similarity is not proof of a common cause. Start with reproducible evidence and protect AMM, SMOOTH and already qualified rendering behavior.

| Track | Scope | Community evidence |
| --- | --- | --- |
| CLARITY-01 | Full-scene black frames, intermittent lighting loss and presentation correctness | [#67](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/67); owner capture with FSR 1 |
| CLARITY-02 | Intermittent black facial spots during cinematics, close-ups and outdoor lighting; depth/precision and lighting-pass correctness. v0.2.83 removes the black polygons on characters on one tested NVIDIA system; confirmation on other GPUs is open | [#27](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/27) |
| CLARITY-03 | Geometry and texture flicker, z-fighting, missing models and pop-in; distinguish rendering defects from first-use shader compilation | [#117](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/117), [#67](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/67), [#64](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/64), [#61](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/61), [#125](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/125); related [#91](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/91) |
| CLARITY-04 | Intermittent shadows, lighting and effects; preserve existing qualified shadow fixes | [#64](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/64), [#67](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/67) |

Investigate on Windows first, validate on Linux last. Use targeted reproductions, frame-by-frame evidence and controlled A/B tests; verify fixes across affected scenes and preserve fidelity. No issue is declared resolved by this roadmap. NVIDIA Pascal and Intel/iGPU compatibility remain separately scoped.

## Phase VII — PROJECT VELOCITY: CPU/GPU Performance (proposed v0.2.82+) — Planned

After CLARITY, profile real CPU/GPU bottlenecks, command preparation, draw submission, resource transfers, shader execution and avoidable waits. Improve sustained FPS and frame pacing without lowering visual quality or reverting correctness protections. Start with the RTX 5050 Laptop (8 GiB dedicated VRAM), then qualify on Linux. No fixed performance gains or dates.

## Follow-up projects — no committed release version

### Native Mouse NM-5 — Specialized Camera & Input Compatibility — Active research

Investigate and validate mouse input in the Chapter II rifle tutorial and Chapter III monocular sequence. Preserve normal Native Mouse, ADS, controller input, cinematic/QTE behavior and settings. Not part of v0.2.80.

### PROJECT F1 INTEGRITY — Menu and Settings Lifecycle — Planned

Audit F1 availability, input binding, persistence, launcher/runtime synchronization and test coverage; prevent regressions in future integrations. No changes or release date promised.

## Parallel research — no committed release version

### PROJECT TSR — Temporal Upscaling & Image Quality — Ongoing research

Existing DLSS and FSR provider integration is distinct from full temporal super-resolution qualification. Investigate genuine temporal super resolution, internal render scaling and quality modes for
DLSS and FSR where technically feasible. Validate motion vectors, depth, jitter, exposure,
temporal history and image quality before claiming support. Existing antialiasing or provider
integration does not by itself establish true low-resolution temporal upscaling.

### Cinematic Control & Quality of Life — Research

Investigate safe cinematic skipping, fast-forward and checkpoint navigation. Preserve story events,
scripted transitions, interactive sequences, QTEs, streaming, audio and save integrity.
These are research objectives, not features promised for an upcoming release.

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

## Phase VIII — Next-Generation Rendering Architecture: Renderer 2.0 (proposed v0.3.0) — Flagship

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

## Phase IX — Local Co-op: Split-Screen Multiplayer — Long-term (experimental)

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
