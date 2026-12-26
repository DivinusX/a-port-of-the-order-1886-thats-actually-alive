<h1 align="center">The Order: 1886 PC Port — Actually Alive</h1>

<p align="center">
  <img src="docs/images/actually-alive-brand.png" alt="The Order: 1886 — Actually Alive, unofficial PC project" width="100%">
</p>

<p align="center"><b>An unofficial community PC port of The Order: 1886 for Windows and Linux.</b><br>
  <sub>Preserving the original visual identity while improving playability, rendering and performance.</sub>
</p>

<p align="center">
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest"><img alt="Latest stable release" src="https://img.shields.io/github/v/release/DivinusX/a-port-of-the-order-1886-thats-actually-alive?label=stable&color=b49a64&style=flat-square"></a>
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases"><img alt="Total downloads" src="https://img.shields.io/github/downloads/DivinusX/a-port-of-the-order-1886-thats-actually-alive/total?label=downloads&color=333333&style=flat-square"></a>
  <img alt="Windows and Linux" src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux-343434?style=flat-square">
  <img alt="Vulkan renderer" src="https://img.shields.io/badge/renderer-Vulkan-742a2a?style=flat-square">
  <a href="LICENSE"><img alt="GPL-2.0-or-later" src="https://img.shields.io/badge/license-GPL--2.0--or--later-343434?style=flat-square"></a>
</p>

<p align="center">
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest"><b>Download latest stable release</b></a> ·
  <a href="https://divinusx.github.io/a-port-of-the-order-1886-thats-actually-alive/"><b>Project website</b></a> ·
  <a href="#getting-started">Installation</a> ·
  <a href="ROADMAP.md">Roadmap</a> ·
  <a href="CHANGES.md">Changelog</a> ·
  <a href="docs/developer/native-mouse/README.md">Developer guide</a> ·
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues">Report a problem</a>
</p>

---

> [!IMPORTANT]
> **You need your own extracted PS4 copy of The Order: 1886.** No game executable, game files, firmware or saves are included. Actually Alive is an unofficial community project, not affiliated with Sony Interactive Entertainment or Ready at Dawn.

> [!NOTE]
> **Latest stable release: [v0.2.85 — Native Shader Look-Ahead](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.85)** · Windows and Linux. **PROJECT SMOOTH — Phase I** enables **Native Shader Look-Ahead** (Level 2, 4 bounded workers, `0.25` compile-wait compensation) by default to reduce first-visit scene-load stalls while preserving shader-cache compatibility and safe synchronous fallback (`ORDER1886_SHADER_LOOKAHEAD=0` rolls back instantly). In controlled *The Puppet Queen* benchmarks on Windows (`n = 2`, prepared NVIDIA driver cache, RTX 5050 Laptop GPU driver `621.47`, engine-side metrics): initial scene freeze `1,951 ms → 981.5 ms` (`-49.7%`), time lost to stuttering `1,291 ms → 871 ms` (`-32.5%`), cumulative missing-draw duration `305.4 s → 106.1 s` (`-65.3%`), P99.9 frametime `131.7 ms → 92.6 ms` (`-29.7%`). Physical Linux gameplay validation and direct owner visual/audio/input validation of the production RC remain unverified. v0.2.84 fixed shader-cache safety, v0.2.83 removed black polygons on characters on the tested NVIDIA system, and v0.2.82 fixed Atrium flicker and Chapter IV rainbow geometry.


## Native by Necessity — More than a port

**More than a port. An ongoing native evolution.**

Actually Alive is not simply about making The Order: 1886 run on PC. It is about progressively adapting its technology to modern PC hardware while preserving the original artistic vision and gameplay experience.

Through our **Native by Necessity** philosophy, we identify architectural incompatibilities, investigate their root causes, and develop targeted native solutions where they provide measurable benefits. From deterministic shader decoding and rendering corrections to native mouse input, each implementation is a step toward a more reliable, responsive PC experience.

These are targeted implementations within the existing compatibility runtime, not a claim that the entire game or engine has been rewritten natively. Our work builds on the contributions of the original community projects and is guided by technical research, controlled benchmarks, and real gameplay validation.

> **Preserve the original vision. Replace the incompatibilities.**


## Download & play

| Windows | Linux |
| :--- | :--- |
| [Latest Windows release — select x86-64 ZIP](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest) | [Latest Linux release — select x86-64 tar.gz](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest) |
| Existing installations can use the launcher's updater. | Update manually — no in-app updater. Keep your `user` folder. |

Enhanced Replay — PROJECT SMOOTH is **on by default on Windows** (one-time migration for existing installations; subsequent Off choices are respected). On Linux it is **opt-in** under **System → Advanced → Enhanced Replay — PROJECT SMOOTH**. First launch may rebuild the shader cache. [Release notes and compatibility limits](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80).

## The experience

<p align="center"><img src="docs/images/hero-london-plaza.jpg" width="100%" alt="Actual gameplay capture: Galahad in a sunlit London plaza"></p>
<p align="center"><sub>Actual gameplay capture from the project.</sub></p>

| Feature | What it means for players |
| :--- | :--- |
| **Windows & Linux** | Self-contained platform packages with an integrated launcher, settings, logs and save handling. |
| **Vulkan rendering** | A continuously maintained graphics backend with targeted synchronization and shader correctness improvements. |
| **Native mouse & controller** | Direct gameplay camera input in Native mode, separate ADS sensitivity, Legacy mode, controller support and configurable prompts. |
| **In-game F1 settings** | Change supported settings during play; launcher and runtime share settings with restart indicators where required. |
| **Display and image quality** | Original cinematic framing or experimental 16:9 Vert+, HDR10 output, FSR options and DLSS where supported. Provider capabilities vary by hardware; full low-resolution temporal scaling is not implied. |
| **Frame-rate options** | 30/60/90/120 FPS choices where supported. Higher rates are experimental and may affect QTEs; stable 60 FPS is not guaranteed. |

## Engineering milestones

| Project | Focus | Status |
| :--- | :--- | :--- |
| **PKG-1 / PKG-2** | Runtime stability and Vulkan synchronization | Released through v0.2.76 |
| **NATIVE MOUSE** | Native PC input and ADS | Released in v0.2.77; specialized-view hotfix v0.2.81 |
| **CAMPAIGN / INTERFACE** | PlayGo, widescreen, audio and interface | Released in v0.2.78–79 |
| **AMM** | Adaptive Memory Management | Released in v0.2.80 · Windows & Linux |
| **SMOOTH** | Stuttering Resolution | Phase I (Native Shader Look-Ahead) released in v0.2.85 · Windows & Linux default on; Enhanced Replay Windows default on / Linux opt-in |
| **CLARITY** | Rendering Correctness & Visual Integrity | Phase I released in v0.2.82, character skin in v0.2.83; investigation continues |
| **VELOCITY** | CPU / GPU throughput | Planned |
| **RENDERER 2.0** | Next-generation architecture | Long-term flagship goal |

[Read the full engineering roadmap →](ROADMAP.md)

### Measured progress — v0.2.80

<p align="center"><img src="docs/images/actually-alive-v0280-benchmark.svg" width="100%" alt="Windows v0.2.80 qualification: warm-cache compile freezes fell from 8–12 to zero in both tested pairs; average route FPS +14.6%, stationary +0.5%."></p>

The combined Windows build was qualified against v0.2.79 on an RTX 5050 Laptop (8 GiB), Intel i5-13450HX, 32 GB RAM. On fresh cache, first-use compilation can still cause hitches. Warm-cache GPU memory was 105–668 MiB lower in the tested pairs; memory results vary with cache state. Linux shipped with maintainer acceptance of the earlier performance-gate failure, without new physical GPU qualification. [Full qualification and trade-offs](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80).

<details>
<summary>Earlier AMM and SMOOTH research benchmarks</summary>


<p align="center"><img src="docs/images/actually-alive-performance.png" width="100%" alt="Windows research: AMM GPU dedicated plus shared memory reduced 576–800 MiB and private memory 587–809 MiB; SMOOTH translations 493 to 11 and gameplay hitches 23 to zero in one warm-cache diagnostic comparison"></p>

| Project | Evidence on the RTX 5050 Laptop (8 GiB) |
| :--- | :--- |
| AMM | Three matched Windows preview pairs vs v0.2.79: dedicated + shared GPU memory **576–800 MiB lower** after reload and process private memory **587–809 MiB lower**. Mean route FPS −1.7%; no parity claim. |
| SMOOTH | One warm-cache diagnostic comparison: shader translations **493 → 11 (−97.8%)**, gameplay hitches **23 → 0**, route p99 frame time **53.97 → 26.36 ms**. Longer startup warm-up; first-use compilation can still hitch. Two further alternating test pairs reproduced zero route and initial-settle hitches with replay on. |

These are **separate earlier research results**, not measurements of the final combined v0.2.80 package or universal performance guarantees. Linux AMM CI measured −5.8% route FPS against a −5% release threshold; later estimates remain uncertain. See [the preview report](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80-go-preview.1) and [technical roadmap](ROADMAP.md).

</details>

## Gallery

<table>
  <tr>
    <td colspan="2"><img src="docs/images/launcher-home.png" width="100%" alt="Actually Alive launcher screenshot"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Launcher — screenshot from an earlier build; layout may vary by version.</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/gameplay-tunnel-60fps.jpg" width="100%" alt="Gameplay capture in a dark tunnel with a 60 FPS overlay"></td>
    <td width="50%"><img src="docs/images/cutscene-galahad-60fps.jpg" width="100%" alt="Cinematic capture with a 60 FPS overlay"></td>
  </tr>
  <tr>
    <td align="center"><sub>Gameplay</sub></td>
    <td align="center"><sub>Cinematic</sub></td>
  </tr>
</table>

<sub>Screen captures represent specific tested sessions, not guaranteed frame rates.</sub>

## Experimental Research — Local Co-op

An early internal split-screen prototype renders two independent camera perspectives in the same game world.

<table>
  <tr>
    <td width="50%"><img src="docs/images/split-screen-independent-cameras.png" width="100%" alt="Experimental horizontal split-screen with independent camera perspectives"></td>
    <td width="50%"><img src="docs/images/split-screen-london-plaza.png" width="100%" alt="Experimental two-player split-screen gameplay in the London plaza"></td>
  </tr>
  <tr>
    <td align="center"><sub>Independent cameras</sub></td>
    <td align="center"><sub>Local co-op prototype — London plaza</sub></td>
  </tr>
</table>

<sub>Original test hardware: Linux · AMD Ryzen 9 9900X · Radeon RX 9070 XT. The captures show approximately 59–60 reported game FPS and 28–30 presented FPS, not native 60 FPS per player.</sub>

> **Research preview only.** Local co-op is experimental and is not included in public releases, including v0.2.80. Full two-player campaign compatibility remains a long-term research goal.

## Getting started

1. Download the correct **stable** Windows ZIP or Linux tarball from [Releases](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest). Compare its SHA-256 with the provided checksum when available.
2. Extract the entire package into a writable folder; keep its launcher and `bin/` together.
3. Open `The Order 1886.exe` on Windows or `The Order 1886` on Linux.
4. Select the folder directly containing `eboot.bin`, `archivemap.bin`, `_data`, `sce_sys` and `sce_module`.
5. Choose your display, controls and graphics settings, then press **Play**. Back up `user/order1886` before upgrading.

| | Windows | Linux |
| :--- | :--- | :--- |
| System | Windows 10/11 x86-64 | x86-64; glibc 2.39+ |
| Graphics | Vulkan-compatible GPU and supported driver | Vulkan-compatible GPU and supported driver |
| Launcher dependencies | WebView2 runtime for the GUI | WebKitGTK 4.1 for the GUI; direct play is available without it |

For SteamOS/Steam Deck and Linux direct-play instructions, see [QUICKSTART.txt](QUICKSTART.txt). Supported edition coverage varies by feature; update 1.02 editions CUSA00076, CUSA00035, CUSA00070, CUSA00100, CUSA00670 and CUSA00785 are listed in the [project reference](PROJECT_REFERENCE.md).

> [!WARNING]
> NVIDIA Pascal (GTX 10 series), Intel GPUs and integrated graphics are **not fully supported**. These systems may fail to start or display graphics incorrectly. Report your GPU and driver if testing them.

## Release history

| Version | Date | Highlights |
| :--- | :--- | :--- |
| [**v0.2.84**](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.84) | Dec 22, 2026 (UTC) | **Shader Cache Safety Hotfix** — the launcher's shader cache clean-up and crash recovery leave the player's own files alone; no engine or rendering change; Windows and Linux (Linux: automated checks passed, gameplay not yet validated) |
| [v0.2.83](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.83) | Dec 22, 2026 (UTC) | **PROJECT CLARITY: Black Polygons on Character Skin** — exact bone-weight decode (related [#27](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/27)) and repaired launcher shader cache tools; Windows and Linux (Linux: automated checks passed, gameplay not yet validated) |
| [v0.2.82](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.82) | Dec 21, 2026 (UTC) | **PROJECT CLARITY: Native by Necessity** — Atrium black-frame and shadow flicker, Chapter IV rainbow geometry; Windows and Linux (Linux: automated checks passed, gameplay not yet validated) |
| [v0.2.81](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.81) | Dec 20, 2026 (UTC) | **Native Mouse Compatibility Hotfix** — Tesla scoped rifle and TS-28 monocular ([#121](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/121)); Windows and Linux |
| [v0.2.80](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80) | Dec 20, 2026 (UTC) | **Adaptive Memory & Smoothness Update** — AMM + SMOOTH; Windows and Linux |
| [v0.2.80-go-preview.1](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80-go-preview.1) | Dec 19, 2026 | Windows-only experimental AMM preview, manual download |
| [v0.2.79](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.79) | Dec 17, 2026 | Audio & Interface Update |
| [v0.2.78](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.78) | Dec 16, 2026 | Campaign Progression & Widescreen Update |
| [v0.2.77](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.77) | Dec 15, 2026 | Native PC Mouse Input Update |
| [v0.2.76](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.76) | Dec 11, 2026 | Vulkan Stability Update |
| [v0.2.75](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.75) | Dec 9, 2026 | Vulkan Stability, Shader Correctness & Settings Persistence |

[Complete changelog](CHANGES.md) · [Historical README and technical reference](PROJECT_REFERENCE.md) · [All releases](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases)

## What's next

**PROJECT SMOOTH** is the next research focus: the stutter on a first visit, which v0.2.80 did not solve. Research has not started; there is no date and no promised gain. **PROJECT CLARITY** fixed the Atrium flicker, the Chapter IV rainbow geometry and the black polygons on characters; the reports below remain open. Native Mouse specialized camera compatibility is being investigated separately. v0.2.81 fixes the rifle tutorial and monocular; the Chapter IV library encounter reported in [#121](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/121) remains open.

| Investigation | Open community evidence |
| :--- | :--- |
| Black frame flickering | [#67](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/67), owner FSR 1 capture |
| Facial artifacts | [#27](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/27) |
| Geometry and texture integrity | [#117](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/117), [#67](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/67), [#64](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/64), [#61](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/61), [#125](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/125), [#91](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/91) |
| Lighting and shadow stability | [#64](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/64), [#67](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/67) |

PROJECT VELOCITY, PROJECT F1 INTEGRITY, PROJECT TSR, cinematic control, expanded GPU compatibility and Renderer 2.0 remain on the [roadmap](ROADMAP.md). Experimental local co-op is a long-term research goal and **is not available in public releases**. No feature dates or universal gains are promised.

## Known limits & support

- Higher frame rates and experimental framing may have QTE or UI edge cases. Switch to 30 FPS if a timing-sensitive sequence fails.
- Shader compilation on first use can cause hitches. Visual artifacts and chapter progression reports remain under investigation.
- FSR 4 and DLSS provider behavior depends on supported hardware; temporal resolve integration is not a claim of sub-native resolution presets.
- Full campaign behavior and long sessions are not exhaustively verified on every supported edition or configuration.

Please [open an issue](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues) with your release version, operating system, GPU and driver, exact chapter/scene, relevant settings, reproduction steps and `last-run.json` plus the matching session log. Redact personal paths and do not upload game files, saves or credentials.

[Quick start](QUICKSTART.txt) · [Controller troubleshooting and historical technical reference](PROJECT_REFERENCE.md) · [Changelog](CHANGES.md)

## How the project works

The original PS4 x86-64 executable runs through a compatibility runtime that reimplements the required system interfaces. The Vulkan video core translates GPU commands and shaders to SPIR-V. The launcher prepares a checked copy of the game executable, manages settings and sessions, and keeps original game files read-only during preparation.

## Developer resources

- [Native Mouse — architecture and implementation guide](docs/developer/native-mouse/README.md): direct angular input, camera ownership, specialized views, regression tests and known limitations. Includes source references pinned to v0.2.81 for developers adapting the design to their own projects.

## Support the project

Actually Alive is free. If you wish to support continued development, [voluntary donations via PayPal](https://www.paypal.me/javimanu) are welcome; every release, feature and update remains freely available.

## Credits & license

This project continues community work. Its distinct identity does not replace the original authors' contributions.

- [JulioCacko/The-Order-1886_pc](https://github.com/JulioCacko/The-Order-1886_pc) — base runtime and launcher.
- [shadPS4](https://github.com/shadps4-emu/shadPS4) — graphics and PS4 API core.
- [FelipePrado0/gow3_pc](https://github.com/FelipePrado0/gow3_pc) — loader and build infrastructure.
- [IgorAugustoHH/The-Order-1886-PC-Port](https://github.com/IgorAugustoHH/The-Order-1886-PC-Port) — renderer fixes including HTILE work.
- [mateussmeneses/theorder1886-port](https://github.com/mateussmeneses/theorder1886-port) — launcher structure and sun-shadow research.
- AMD FidelityFX / [FireBurn/FSR-Vulkan](https://github.com/FireBurn/FSR-Vulkan) — FSR 4 provider (MIT).
- Community reporters, contributors and maintainers who share reproducible evidence and feedback.

Licensed under [GPL-2.0-or-later](LICENSE). Full attribution: [ATTRIBUTION.txt](notices/ATTRIBUTION.txt).

*The Order: 1886* belongs to Sony Interactive Entertainment and Ready at Dawn. Actually Alive is unofficial and is not endorsed by them. No game executable, game data or save is distributed.

---

<p align="center">Maintained by <a href="https://github.com/DivinusX"><b>DivinusX</b></a><br><sub>Independent community development · Evidence-driven engineering · Windows and Linux</sub></p>
