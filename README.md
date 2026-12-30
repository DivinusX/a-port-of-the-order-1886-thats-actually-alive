<h1 align="center">The Order: 1886 — Actually Alive</h1>

<p align="center"><b>Unofficial community PC port · Windows &amp; Linux</b><br>
Native by Necessity. Preserve the original vision. Replace the incompatibilities.</p>

<p align="center">
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest"><img alt="Latest stable release" src="https://img.shields.io/github/v/release/DivinusX/a-port-of-the-order-1886-thats-actually-alive?label=stable&color=b49a64&style=flat-square"></a>
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases"><img alt="Total downloads" src="https://img.shields.io/github/downloads/DivinusX/a-port-of-the-order-1886-thats-actually-alive/total?label=downloads&color=333333&style=flat-square"></a>
  <img alt="Windows and Linux" src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux-343434?style=flat-square">
  <img alt="Vulkan renderer" src="https://img.shields.io/badge/renderer-Vulkan-742a2a?style=flat-square">
</p>

<p align="center">
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest"><b>Download latest stable release</b></a> ·
  <a href="#getting-started">Installation</a> ·
  <a href="CHANGES.md">Changelog</a> ·
  <a href="ROADMAP.md">Roadmap</a> ·
  <a href="https://divinusx.github.io/a-port-of-the-order-1886-thats-actually-alive/">Website</a>
</p>

## Recent breakthroughs

The project is evolving beyond basic PC compatibility: smoother gameplay, corrected rendering, modern graphics options and faster execution, without changing the game's artistic direction.

| Improvement | What it means in practice |
| :--- | :--- |
| **PROJECT CLARITY — Clearer character skin** | Black polygons and holes on faces and skin corrected on the tested NVIDIA system; **5,039 → 0** rejected skin pixels and **57 → 0** measurable holes in the captured Lycan test. [Before/after evidence and scope](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.83). |
| **PROJECT CLARITY — Rendering fixes** | Corrected the targeted Atrium black-frame/shadow flicker and Chapter IV rainbow geometry corruption. [Technical details](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.82). |
| **PROJECT SMOOTH — Less shader stutter** | Native Shader Look-Ahead enabled by default. In controlled Windows tests: **32.5% less time lost to stuttering**, **49.7% shorter initial scene freeze** and **29.7% lower P99.9 frametime**. [Benchmark methodology](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.85). |
| **Native Mouse & controls** | Direct mouse camera control, separate ADS sensitivity, controller support and configurable input via the in-game F1 menu. [Native Mouse update](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.81). |
| **Native synchronization & frame pacing** | Optional experimental CPU thread synchronization (12+ threads) and steadier engine-side pacing in tested menus/loading; a rare guest-mutex deadlock fixed. [v0.2.86](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.86). |

<sub>CLARITY and SMOOTH figures are from specific Windows/NVIDIA tests, not universal guarantees. First-use shader compilation may still hitch.</sub>

## PROJECT FORGE — v0.2.87

> **Release candidate — awaiting final release approval.** The current public stable release remains [v0.2.86](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.86).

**Native by Necessity. Performance by Design.** FORGE modernizes the CPU-side rendering hot path, reuses validated shader and texture data, reduces redundant processing, and introduces platform-specific ThinLTO + PGO builds. The release candidate has FORGE enabled by default on Windows and Linux.

<p align="center"><img src="https://raw.githubusercontent.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/ac74756eb21068ce4f066bb8e98e5aad9e2fcd1f/docs/images/releases/project-forge-v0.2.87-performance.png" width="100%" alt="PROJECT FORGE performance: Windows 56.9 to 61.6 FPS (+8.3%); Linux 83.00 to 95.22 FPS (+14.7%); Windows 1% low up 8.8%; frame time down 7.7% on Windows and 12.8% on Linux."></p>

<sub>FORGE OFF vs ON, Chapter VI: Oh, The Humanity!, 1080p with upscaling disabled. Windows RC2 (i5-13450HX / RTX 5050 Laptop) and Linux Clang 20.1.2 (Ryzen 9 9900X / RX 9070 XT); Windows RC3 retained 61.3 FPS in a separate parity test. These are not comparisons against v0.2.86. Actual gains depend on hardware and workload.</sub>

### Modern graphics & stability

- **DLSS and FSR 3.1 super resolution — coming in v0.2.87:** Native AA, Quality, Balanced, Performance and Ultra Performance, with live settings through F1 on supported hardware. The internal width floor is 1280 pixels; lower presets may share the same resolution at 1080p. Upscaling helps most when GPU-limited.
- **AMD FSR 4:** provider support, with real v07 execution verified on an RX 9070 XT in the Linux release candidate; restart required for FSR 4.
- **Safer rendering and exits:** corrected mixed MSAA color-sample counts and improved GPU shutdown under load; no Vulkan validation errors in the final targeted Windows and Linux tests.

[Read the FORGE release preview](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/ac74756eb21068ce4f066bb8e98e5aad9e2fcd1f/docs/releases/v0.2.87.md) · [Full changelog](CHANGES.md)

## The PC experience

| Feature | Support |
| :--- | :--- |
| Platforms | Windows & Linux · Vulkan |
| Display | Original cinematic framing, experimental 16:9 Vert+, HDR10 where supported |
| Graphics | DLSS, FSR 1/3.1/4 where supported; super resolution improvements in v0.2.87 |
| Controls | Native/Legacy mouse, ADS sensitivity and controllers |
| In-game settings | F1 menu, live supported graphics/input settings, persistent preferences |
| Frame rate | 30/60/90/120 FPS options; higher rates remain experimental |

## Getting started

> [!IMPORTANT]
> You need your own extracted PS4 copy of The Order: 1886. No game executable, game data, firmware or saves are included.

1. Download the latest stable [Windows ZIP or Linux tarball](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest). Verify its SHA-256 checksum when provided.
2. Extract everything to a writable folder. Keep the launcher and `bin/` together.
3. Open `The Order 1886.exe` (Windows) or `The Order 1886` (Linux).
4. Select the folder containing `eboot.bin`, `archivemap.bin`, `_data`, `sce_sys` and `sce_module`.
5. Choose settings and press **Play**. Back up `user/order1886` before upgrading.

| Windows | Linux |
| :--- | :--- |
| Windows 10/11 x86-64, Vulkan driver, WebView2 | x86-64, glibc 2.39+, Vulkan driver, WebKitGTK 4.1 for the GUI |
| In-app updater available | Manual updates; preserve the `user` folder |

[Quick start & SteamOS instructions](QUICKSTART.txt) · [Supported editions, controls and troubleshooting](PROJECT_REFERENCE.md)

> [!WARNING]
> NVIDIA Pascal (GTX 10 series), Intel GPUs and integrated graphics are not fully supported. First launch may rebuild the shader cache. If a QTE fails at high FPS, try 30 FPS. Some visual artifacts and campaign progression issues remain under investigation.

## Native by Necessity

The original PS4 x86-64 executable runs through a compatibility runtime that reimplements required system interfaces. A Vulkan graphics backend translates GPU commands and shaders. Native by Necessity means targeted improvements where the evidence justifies them, **not** a claim that the entire engine or game has been rewritten.

**Next: PROJECT FOUNDATION** — planned investigation into runtime architecture, CPU overhead, scheduling and synchronization. Local co-op remains experimental and is not available in public releases. No release dates or universal gains are promised.

[Engineering roadmap](ROADMAP.md) · [Native Mouse developer guide](docs/developer/native-mouse/README.md) · [All releases](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases)

## Report a problem

[Open an issue](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues) with your version, OS, GPU and driver, exact chapter/scene, settings, reproduction steps, `last-run.json` and the matching boot/session log. Redact personal paths and do not upload game files, saves or credentials.

## Support & credits

Actually Alive is free. If you enjoy it, [voluntary donations via PayPal](https://www.paypal.me/javimanu) are welcome; all features and releases remain freely available.

This project continues community work:

- [JulioCacko/The-Order-1886_pc](https://github.com/JulioCacko/The-Order-1886_pc) — base runtime and launcher.
- [shadPS4](https://github.com/shadps4-emu/shadPS4) — graphics and PS4 API core.
- [FelipePrado0/gow3_pc](https://github.com/FelipePrado0/gow3_pc) — loader and build infrastructure.
- [IgorAugustoHH/The-Order-1886-PC-Port](https://github.com/IgorAugustoHH/The-Order-1886-PC-Port) — renderer fixes including HTILE work.
- [mateussmeneses/theorder1886-port](https://github.com/mateussmeneses/theorder1886-port) — launcher structure and sun-shadow research.
- AMD FidelityFX / [FireBurn/FSR-Vulkan](https://github.com/FireBurn/FSR-Vulkan) — FSR 4 provider (MIT).
- Community reporters, contributors and maintainers who share reproducible evidence and feedback.

Licensed under [GPL-2.0-or-later](LICENSE). [Full attribution](notices/ATTRIBUTION.txt). *The Order: 1886* belongs to Sony Interactive Entertainment and Ready at Dawn. Actually Alive is unofficial and not affiliated with or endorsed by them.

<p align="center">Maintained by <a href="https://github.com/DivinusX"><b>DivinusX</b></a></p>
