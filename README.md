> [!WARNING]
> **Intel GPUs, integrated GPUs (iGPUs) and NVIDIA Pascal (GeForce GTX 10 series) are not 100%
> supported yet.** The game may not run or look right on them. If you play on one, please
> [report what you see](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues).

## Development Roadmap

The long-term plan for Actually Alive. Targets are provisional; full objectives and validation
requirements are in [ROADMAP.md](ROADMAP.md).

| Phase | Milestone | Target | Status |
| --- | --- | --- | --- |
| I | Performance, Runtime Stability & Vulkan Synchronization | v0.2.72–v0.2.76 | Released |
| II | Native PC Mouse Experience | v0.2.77 | Released |
| III | PlayGo & Game Progression | v0.2.78 | Released |
| IV | Adaptive Memory Management | v0.2.80 | Released (Dec 20, 2026) |
| V | Performance & Frame Pacing — stuttering resolution | v0.2.80+ | In progress (warm-cache replay in v0.2.80) |
| VI | **Next-Generation Rendering Architecture — Renderer 2.0** | v0.3.0 | Flagship goal |
| VII | Local Co-op — Split-Screen Multiplayer | — | Long-term · experimental |

**Near-term priorities:** investigate chapter-loading
and progression issues, reduce avoidable memory pressure, and prioritize consistent frametimes
and stuttering investigation.

**Parallel research:** temporal upscaling and image quality (DLSS/FSR super resolution), and
cinematic control and quality-of-life improvements. No release version is committed for these tracks.

**Ongoing compatibility and visual correctness:** facial rendering artifacts ([Issue #27](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/27)),
NVIDIA Pascal, Intel Arc and integrated graphics remain distinct validation targets. The hardware
warning above remains in effect.

**Renderer 2.0:** architectural research into dependency-aware parallel command preparation,
reduced serial CPU-side submission bottlenecks and better rendering scalability. Stable native
60 FPS on suitable hardware is a goal, not a guarantee.

**Local co-op:** the existing experimental split-screen prototype is not available in public
releases. Full two-player campaign compatibility remains a long-term research goal.

### Experimental Development Screenshots

<table>
  <tr>
    <td width="50%"><img src="docs/images/split-screen-independent-cameras.png" width="100%" alt="Experimental horizontal split-screen showing two independent camera perspectives rendering the same game world"></td>
    <td width="50%"><img src="docs/images/split-screen-london-plaza.png" width="100%" alt="Experimental two-player split-screen gameplay in the London plaza, each player with an independent camera"></td>
  </tr>
  <tr>
    <td align="center"><i>Independent camera perspectives within the same game world.</i></td>
    <td align="center"><i>Experimental split-screen gameplay in the London plaza.</i></td>
  </tr>
</table>

Original test hardware: Linux, AMD Ryzen 9 9900X, AMD Radeon RX 9070 XT. These shots show roughly
59–60 reported game FPS and 28–30 presented FPS — not native 60 FPS per player.

> These screenshots showcase an early experimental local split-screen implementation. The feature
> remains under development and is not available in public releases.

*Development priorities, version targets, hardware compatibility goals and planned features may
evolve based on technical feasibility, performance, stability and testing. No fixed release dates
are currently announced.*

---

<p align="center"><img src="docs/images/hero-london-plaza.jpg" width="100%" alt="Galahad in a sunlit London plaza beside a stone fountain, with real sun shadows and wet-stone specular"></p>

<h1 align="center">The Order: 1886 — Actually Alive</h1>

<p align="center"><i>A PC port of The Order: 1886 that keeps moving: Linux first, Vulkan, FSR 4, 60 FPS, no letterbox.</i></p>

<p align="center">
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest"><img src="https://img.shields.io/github/v/release/DivinusX/a-port-of-the-order-1886-thats-actually-alive?label=latest&color=d4bd75" alt="Latest release"></a>
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases"><img src="https://img.shields.io/github/downloads/DivinusX/a-port-of-the-order-1886-thats-actually-alive/total?color=2b2c24" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/platform-Linux%20x86--64-2b2c24" alt="Linux x86-64">
  <img src="https://img.shields.io/badge/graphics-Vulkan-a41e22" alt="Vulkan">
  <img src="https://img.shields.io/badge/upscaling-AMD%20FSR%204-ed1c24" alt="AMD FSR 4">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--2.0--or--later-blue" alt="GPL-2.0-or-later"></a>
</p>

<p align="center">
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest"><b>⬇ Download the latest build</b></a> ·
  <a href="CHANGES.md">Changelog</a> ·
  <a href="QUICKSTART.txt">Quick start</a> ·
  <a href="https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues">Report a problem</a>
</p>

---

## Why this exists

The Order: 1886 is one of the best-looking games of its generation, and it has been stuck on
the PS4 since 2015. Community work has already got it booting on PC. I wanted it to be
**playable and pleasant on my own machine**: a Linux desktop with an AMD card, a controller in
hand, no black bars and a steady 60.

So this repo is where I keep pushing it forward. I ship small, frequent releases, each one
fixing something you can actually see, and each one documented with how it was tested.

> **You need your own game.** No game files, firmware or saves are included. Use your own
> extracted PS4 copy of The Order: 1886. This is an unofficial fan project and is not
> affiliated with Sony or Ready at Dawn.

## Screenshots

<table>
  <tr>
    <td colspan="2"><img src="docs/images/launcher-home.png" alt="The launcher Home page: Running state, Borderless display, FSR 4 upscaling, 60 FPS, bars off, game installation CUSA00035 v01.02"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>The launcher: Borderless · <b>FSR 4</b> · <b>60 FPS</b> · <b>Bars off</b>, running a CUSA00035 v1.02 dump</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/gameplay-tunnel-60fps.jpg" alt="Galahad following a constable down a dark tunnel; the overlay reads game output 60.0 FPS, presentation 60.0 FPS"></td>
    <td width="50%"><img src="docs/images/cutscene-galahad-60fps.jpg" alt="Sir Galahad in a candle-lit cutscene; the overlay reads game output 60.0 FPS, 16.7 ms frame interval"></td>
  </tr>
  <tr>
    <td align="center"><sub>Gameplay at a locked 60.0 FPS (16.7 ms)</sub></td>
    <td align="center"><sub>Cutscene at 60.0 FPS, full 16:9 frame</sub></td>
  </tr>
</table>

## What this build does differently

| | |
| --- | --- |
| 🐧 **Linux first** | Built, tested and released on Linux (RX 9070 XT / Mesa RADV). The runtime and launcher ship as one self-contained package. |
| ✨ **AMD FSR 4** | FSR 4 (v07 ML model) replaces the game's own temporal anti-aliasing, with FSR 3.1 as the automatic fallback when a GPU can't run it. |
| 🌅 **HDR10** | Graphics → **HDR10 output** (v0.2.59): the sun, bright sky and lamps the game squeezes into SDR white come back brighter on an HDR display (BT.2020, PQ), while faces, the HUD and menus keep their SDR look. Paper white, peak brightness and highlight start are in the launcher and the F1 menu, and change live in game. |
| ☀️ **Sun, steady** | Draw-time HTILE expand brings back outdoor sun shadows and wet-stone reflections; staging sun-shadow readback sync (v0.2.17) ends the flicker in The Chase — 385 → 0 measured brightness flips. |
| 🎬 **No letterbox by default** | Graphics → **Cinematic bars** lets you choose. Bars are **off** by default, so the game renders the full 16:9 picture. Your game files are never touched. |
| 💬 **Subtitles and prompts that show** | With the bars off, the game's interface keeps its original 2.4:1 layout, centred on the 16:9 picture: subtitles, QTE and interaction prompts appear where they should, and subtitle letters are spelled right (v0.2.23). |
| 🎮 **Controllers that work** | Hot-plug detection, Xbox or PlayStation button prompts (both built from your own game files), keyboard prompts that follow your key bindings, and a built-in pad check that tells you *why* a pad isn't seen. |
| 🎵 **A launcher with a soul** | Background music with a volume bar, a clear Home strip showing your display, upscaler, frame rate and bars at a glance. |
| 📂 **Any dump, any case** | Dumps with mixed-case folder names (CUSA00035 and others) load correctly. |
| 🧊 **Warm pipelines on a fresh install** | The pipeline cache really lives in the package (v0.2.24), and a captured **shader cache seed** dropped in `shader-cache/` is hash-verified and replayed during boot instead of compiled mid-game (#17). |

## Release history

Every release has a full write-up in [CHANGES.md](CHANGES.md), with evidence in
[`docs/verification/`](docs/verification).

| Version | Date | Highlights |
| --- | --- | --- |
| **v0.2.87** | not published | **Release candidate — PROJECT FORGE**: *Native by Necessity. Performance by Design.* A reworked renderer path, on by default on both platforms, with a switch to turn it off: 56.9 to 61.6 FPS on Windows and 83.00 to 95.22 FPS on Linux in one demanding scene, FORGE off against on. Profile-guided builds for each platform, DLSS and FSR 3.1 super resolution that can be changed while playing (off by default), and cleaner exits. Tested on Windows with an NVIDIA GPU and on Linux with an AMD Radeon RX 9070 XT. [Notes](docs/releases/v0.2.87.md) |
| **v0.2.86** | Dec 28, 2026 | **Windows and Linux — Native Synchronization & Frame Pacing**: fixes a rare permanent freeze, and adds two optional, experimental features that are off by default: Native Frame Pacing (steadier in menu and loading tests; no gain during play shown yet) and Native Thread Synchronization (12 or more processor threads). Play on a physical Linux/AMD machine is not qualified yet, and the older start-up crash is still open ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.86)) |
| **v0.2.85** | Dec 26, 2026 | **Windows and Linux — Native Shader Look-Ahead**: translates pixel shaders ahead of their first draw on background threads to shorten the freezes of a first visit to a scene. On by default; `ORDER1886_SHADER_LOOKAHEAD=0` turns it off. Play on a physical Linux/AMD machine is not qualified yet ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.85)) |
| **v0.2.84** | Dec 22, 2026 | **Windows and Linux — Shader Cache Safety Hotfix**: *Clear shader cache* and the recovery after a start-up crash no longer delete copies or files a player keeps in the cache folder, and recovery sets aside the cache that really crashed, also after a rollback switch was changed; shader cache seeds and exports never write over other files. Launcher only; engine and both PROJECT CLARITY corrections as in v0.2.83. Physical Linux gameplay validation pending ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.84)). |
| **v0.2.83** | Dec 22, 2026 | **Windows and Linux — PROJECT CLARITY: Black Polygons on Character Skin**: removes the flickering black polygons and holes on Lycans, Galahad and other characters (`CLARITY-02`, related [#27](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/27)) by decoding bone weights exactly in every shader; on by default, rollback `ORDER1886_UNORM8_DECODE_N1=0`, own shader cache folder (rebuilt on first launch). Also repairs *Clear shader cache* and related launcher tools, broken since v0.2.82. Measured on one Windows system (RTX 5050 Laptop: holes 57 → 0, same frame time); physical Linux gameplay validation pending ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.83)). |
| **v0.2.82** | Dec 21, 2026 | **Windows and Linux — PROJECT CLARITY: Native by Necessity**: *Preserve the original vision. Replace the incompatibilities.* Fixes Atrium black-frame/shadow flickering (`CLARITY-01A`, `VS 0x1077f760`) and Chapter IV rainbow/chromatic geometry corruption (`CLARITY-01B`, `VS 0x5c48f680`) via default-ON per-invocation waterfall lowering with independent `=0` rollback selectors and isolated shader cache (`CUSA00785-vs1077pi-vs5c48pi`); adds permanent NbN docs. Windows clean-env qualified (`10m08s` cold+warm PASS, `74/74` native tests); physical Linux qualification pending ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.82)). |
| **v0.2.81** | Dec 20, 2026 | **Windows and Linux — Native Mouse Compatibility Hotfix**: Native Mouse now steers the view in Tesla's scoped-rifle tutorial (Chapter II) and the TS-28 monocular (Chapter III) — previously controller-only ([#121](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/121)) — with automatic recovery of normal native control afterwards; everything else from v0.2.80 unchanged. Owner-validated on Windows (15/15); Linux physical validation waived ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.81)). |
| **v0.2.80** | Dec 20, 2026 | **Windows and Linux — Adaptive Memory & Smoothness Update**: shader pipelines cached in earlier sessions are replayed in full (Enhanced replay on by default on Windows, opt-in on Linux) — in Windows warm-cache tests the 8–12 compile freezes after loading and on the route dropped to zero and route FPS rose up to 14.6 %; the staging-buffer pool now releases idle GPU memory in bounded steps. First-use shader compilation still stutters; memory results depend on cache state; Linux performance not fully validated ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.80)). |
| **v0.2.79** | Dec 17, 2026 | **Windows and Linux — Audio & Interface Update**: new **Speakers** setting (Auto / Stereo / 5.1 / 7.1) in the launcher and a new F1 Audio tab fixes distant, echoey dialogue when the output reports surround but only stereo speakers are heard (verified by ear on Linux in *Evidence*); redesigned F1 menu with the game's emblem from your own files and device-aware key prompts. Native Windows gameplay not qualified; DLSS not runtime-tested ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.79)). |
| **v0.2.78** | Dec 16, 2026 | **Windows and Linux — Campaign Progression & Widescreen Update**: **True 16:9 — No Black Bars. No Zoom. Real Vert+ FOV.** Experimental 16:9 Vert+ framing keeps the original horizontal view and extends the vertical view (PR #78 by Oreo81 restored; verified on CUSA00785 v01.02), selectable with previews and a side-by-side comparison in the launcher and F1; PlayGo campaign-progression handling rebuilt (#40; #40 and #118 open pending reporter confirmation); Native Mouse Chapter Select click fix; cinematic-fill option shown only when it applies. Windows gameplay checked under Wine only (maintainer-reported, not corroborated by recorded logs); DLSS not runtime-tested ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.78)). |
| **v0.2.77** | Dec 15, 2026 | **Windows and Linux — Native PC Mouse Input Update**: opt-in Native mouse mode drives the gameplay camera directly (Legacy stays the default for new installs); independent Look and ADS sensitivity; configurable Aim Assist; mouse capture and menu interaction improvements — cursor hover, click, scroll and right-click in the original menus in Native mode, and tutorial LOOK/Examine prompts completable with the mouse alone; seamless controller ↔ keyboard/mouse switching with no drift takeover; continuous focus/Examine hand-offs; Infinite Throwables keeps the last grenade; live F1 Controls with settings persisted and shared with the launcher. Validated natively on Windows and Linux; updater-compatible, saves and content unchanged ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.77)). |
| **v0.2.76** | Dec 12, 2026 | **Windows and Linux — Vulkan Stability Update**: fixes device loss at internal render widths above about 3100 (GAP-17: GDS operations limited to the 64 KiB GDS); adds the PKG-2A Vulkan synchronization corrections and a hardened swapchain acquire lifecycle; release builds now verify link-time optimization. Launcher, F1, controls and saves are unchanged ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.76)). |
| **v0.2.75** | Dec 9, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Vulkan Stability, Shader Correctness & Settings Persistence Update**: device-loss breadcrumbs and clean exit 23 in semaphore waits and swapchain paths, swapchain recreation under the submit lock, invalid vertex-stage SPIR-V `Flat` decorations removed, stage-gated `subgroupSize=64`, shader cache version 18 (older caches rebuilt once), F1 changes kept on fresh installs and runtime-owned settings kept across Play. Linux validated on an RX 9070 XT (cache migration under Vulkan validation, tarball upgrade from v0.2.74, F1 persistence across restart); frame pacing and memory equal to v0.2.74. Linux upgrades by extracting the tarball over the existing folder ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.75)). |
| **v0.2.74** | Dec 8, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Cheat Stability Hotfix**: no more crash to desktop when firing with Infinite Health enabled (#104); Enemy One-Hit Kill gets the same guard; nothing changes with cheats off ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.74)). |
| **v0.2.73** | Dec 7, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Windows Facial Rendering & Visual Stability Update**: reduced intermittent black facial artifacts in some Windows cinematics (#27 still open; Linux unchanged) and a new F1 Debugging tab with F7/F8/F10 local captures; v0.2.72 performance preserved ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.73)). |
| **v0.2.72** | Dec 5, 2026 | **Windows and Linux — Performance & Stability Update**: dedicated recorder thread, deferred copy-batch flush, small guest copies on copy threads, a deferred blit, an in-memory pipeline-cache index (R1) and cache persistence-reliability fixes (R2). Measured on specific Windows hardware: a demanding scene 29→49 FPS, a controlled ≈+15.6% rendered-flip improvement with better P99 and 1% low — limited samples, not a universal guarantee; heavy gameplay can remain CPU-thread-bound and cold shader compilation can still stutter. F1, shadows, Vulkan synchronization, Shader Precompilation, Enhanced Replay (off), `frames_queued=1`, saves/mods/updater and multiplayer isolation preserved. Linux validated by native CI build + regression tests + package verification (native AMD gameplay performance not yet measured). ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.72)) |
| **v0.2.71** | Dec 4, 2026 | **Windows and Linux — Runtime Stability & Diagnostics Update** (#40): corrected guest event-flag priority ordering, safer MsgDialog diagnostic tracing, and bounded aggregation of the exact repeated empty guest error. Opt-in loading evidence is available through the packaged worker. **Infinite chapter loading remains unresolved pending reporter validation**; Enhanced Replay remains experimental/off. F1, shadows, Vulkan synchronization, Shader Precompilation, content validation and updater compatibility are preserved ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.71)). |
| **v0.2.70** | Dec 4, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Shadow Stability Update**: the single-player shadow flicker on the Chapter I storefront street is fixed — a CPU write beside the game's cascade-fit slots could roll a stale page copy back over newer GPU shadow data every other frame; unchanged delivered words now stay on the GPU (the rule deferred readbacks already follow). Single-player only, no quality changes; `ORDER1886_SUN_UPLOAD_GUARD=0` remains as the A/B switch ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.70)). |
| **v0.2.69** | Dec 4, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Shader Precompilation & Compatibility Update**: the launcher gains **Precompile cached shaders** (#71) — it runs the game's own pipeline warm-up before you play, reports real `N/M pipelines` progress and records the result; a new **Enhanced replay (experimental)** setting (off by default) replays the cached shader variants the conservative policy refuses — measured on Chapter VI: translations 260 → 6, worst frame 1231 → 210 ms, at the cost of more frequent moderate drops because the full-fidelity variants now actually draw. Game content is validated by metadata before anything runs (#92): a DLC param.sfo in a base-game folder is refused with an actionable message instead of crashing later. F1, saves, mods, updater and all v0.2.68 behavior are preserved; RX 6600/Adrenalin and NVIDIA validation is requested via the issue comments ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.69)). |
| **v0.2.68** | Dec 3, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Vulkan stability & synchronization fix** (#91): a race in the multithreaded draw pipeline could let the GPU read stale staging memory and lose the device (exit 23); queued uploads are now published before command-buffer ownership passes between the rendering threads, in both directions, with no global serialization or extra blocking waits. SRT-fallback shader replay remains opt-in ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.68)). |
| v0.2.67 | Dec 2, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Mod overlays no longer copy the game** (#76): the overlay folder now holds only the replaced files — unchanged folders become folder links and the other files hard or symbolic links, with a full copy only where no link is possible and a free-space check first; identical configurations reuse the overlay, and old full mirrors are removed only when every file is provably regenerable ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.67)). |
| v0.2.66 | Dec 2, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Optional RecompLauncher support** (#85): the Windows zip and the Linux tarball carry `recomplauncher.json`, so RecompLauncher can set the game up from your own extracted folder and start the same direct play — same preparation, settings, logs and saves under `user/order1886`; F1 menu changes made during direct play are adopted into the launcher settings when the game ends ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.66)). |
| v0.2.65 | Dec 1, 2026 | 🪟 **Windows** + 🐧 **Linux**. **More detail in crash logs** (#83): when the game crashes, the report now records all CPU registers and the top of the stack, including the size of the failed memory request; the #83 crash was identified as the game's fixed 350 MB physics heap running out (not reproduced here, not fixed yet). Gameplay and rendering are unchanged ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.65)). |
| v0.2.64 | Dec 1, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Shader cache diagnostics** (#79): the log now says why each cached pipeline was refused at boot (`Pipeline warm-up refusals: …`) — SRT-fallback variants, 45-65% of real caches, are why shaders compile again every session; the opt-in `ORDER1886_REPLAY_SRT_FALLBACK=1` tests replaying them. Default rendering behaviour is unchanged ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.64)). |
| v0.2.63 | Nov 28, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Smoother FPS on 8 GB GPUs** (#71): the texture cache no longer treats normal gameplay as memory pressure on 8 GB cards (70% / 82% / 90% thresholds), cleanup is frame-paced and staging-cache limits were fixed; keeps the v0.2.62 4 GB headroom fix ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.63)). |
| v0.2.62 | Nov 28, 2026 | 🪟 **Windows** + 🐧 **Linux**. **4 GB GPU VRAM crash fix** (#73): pipeline creation no longer dies with `ErrorOutOfDeviceMemory` on 4 GB cards such as the RX 580 — live VMA budget tracking is enabled, discrete-GPU GC thresholds follow the driver's live budget, and VRAM is reclaimed before retrying pipeline creation ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.62)). |
| **v0.2.61** | Nov 27, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Surround sound** (#69): the game now gets the speaker count of your output device, so on 5.1 and 7.1 setups it mixes for the centre, subwoofer and surrounds instead of stereo. Stereo and headphones are unchanged ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.61)). |
| v0.2.60 | Nov 27, 2026 | 🪟 **Windows** + 🐧 **Linux**. **AMD FSR 4 no longer crashes after a few minutes** (#70): FSR 4 now frees a frame only after the GPU has finished it. **F1 menu settings are kept after a restart**, also when the game is closed with the menu open, including Output resolution and every Game frame rate choice ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.60)). |
| v0.2.59 | Nov 26, 2026 | 🪟 **Windows** + 🐧 **Linux**. **HDR10 output** (#66): the highlights the game squeezes into SDR white (sun, sky, lamps, metal glints) are shown brighter on an HDR display, natively (BT.2020, PQ), with paper white, peak brightness and highlight start in the launcher and the F1 menu. **A simpler launcher**: six pages with sections, one-line options and the diagnostics under System → Advanced. The F1 menu scrolls with the mouse ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.59)). |
| v0.2.58 | Nov 25, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Rugs and carpets no longer flicker or pop out at low angles** (#67): the face-spot fix's extra depth room now goes only to the player's face, picked by the game's own shader IDs; every other surface is drawn as before v0.2.56. Known issue: a rug can briefly turn black at the edge of the view, a separate bug under investigation ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.58)). |
| v0.2.57 | Nov 25, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Carpets, windows and frames no longer flicker indoors** and **cutscene camera cuts stutter less** (#67, #61): the v0.2.56 face-spot fix was set too high and let floors draw over carpets; it now uses a quarter of that, which keeps faces clean too. The wait for compiling shaders at a cut is capped at 33 ms ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.57)). |
| v0.2.56 | Nov 24, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Black spots on faces outdoors fixed** (#27) with a slope-scaled depth bias, and **faces no longer go black after cutscene camera cuts** (#61): the game waits briefly for compiling shaders. Built on v0.2.49 ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.56)). |
| ~~v0.2.50 – v0.2.55~~ | Nov 23–24, 2026 | **Withdrawn.** Frame generation (#47, #63) broke too much; v0.2.49 was re-published as the current release on Nov 24 and frame generation will return in a later release. |
| v0.2.49 | Nov 23, 2026 | 🪟 **Windows** + 🐧 **Linux**. The in-app updater no longer offers the Windows package to Linux players (#60 follow-up). Re-published on Nov 24 as the rollback from frame generation ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.49)). |
| v0.2.48 | Nov 23, 2026 | 🪟 **Windows** + 🐧 **Linux**. **The launcher's updater works again** (#60): Download update no longer collapses the panel ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.48)). |
| v0.2.47 | Nov 23, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Xbox button prompts are back** (#59), built from your own game files; dumps with mixed-case update folders no longer fail ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.47)). |
| v0.2.46 | Nov 23, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Intermittent exit 23 after a cutscene fixed** (#18), and **shader caches are isolated per build and heal themselves** after an update (#54) ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.46)). |
| **v0.2.45** | Nov 22, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Button-mash QTE presses no longer count for less above 30 FPS** (#43). The prologue guard sequence passed at 60 FPS on Linux ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.45)). |
| v0.2.44-go-preview.1 | Preview | Windows + Linux. Corrected an unflattened shader constant read. [Issue #27](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/27) remains open for Windows/NVIDIA retesting. |
| **v0.2.43** | Nov 20, 2026 | 🪟 **Windows** + 🐧 **Linux**. **DLSS fixed: the bridge and NVIDIA's runtime were never shipped, so DLSS could never start** (#46) — Windows packages now include both with a pipeline that refuses to ship without them ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.43)) |
| v0.2.42 | Nov 20, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Screenshots now save to a `Screenshots` folder in the game's own folder** (#42), and the F1 menu's band fill adapts to **any** window shape — 20:9, 21:9, streaming resolutions (#45) ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.42)) |
| v0.2.41 | Nov 20, 2026 | 🪟 **Windows** + 🐧 **Linux**. **A stuck session can no longer write a multi-GB log** (#40, partial): per-shader failure-line budget with one cap notice ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.41)) |
| v0.2.40 | Nov 20, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Fixed the prologue lift cutscene above 30 FPS** (#38, #33): the port holds 30 FPS for that scene only, then returns to your frame rate ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.40)) |
| v0.2.39 | Nov 20, 2026 | 🪟 **Windows** + 🐧 **Linux**. **DLC support** (#39): *The Knight's Arsenal* and *The Knight's Endurance* — choose your extracted DLC folder in the launcher (Game > DLC folder); the uniforms appear in La Armería / The Armory ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.39)) |
| v0.2.38 | Nov 19, 2026 | 🪟 **Windows** + 🐧 **Linux**. **DLSS stays in the in-game Upscaling list** after switching away (#33) ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.38)) |
| v0.2.37 | Nov 19, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Fixed a crash at startup while preparing shaders** (#35), caused by the FPS counter ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.37)) |
| v0.2.36 | Nov 19, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Render resolution, upscaling (FSR 1 / FSR 3.1 / FSR 4 / DLAA) and sharpening in the in-game menu**; upscaling now works at every render resolution ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.36)) |
| v0.2.35 | Nov 19, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Temporal AA On/Off** in the in-game menu (#29): turn off the game's frame blending for a sharp picture at native resolution; **HUD and text fixed above 1920 wide** (native 4K). Linux RX 9000: Mesa 26.3.1 crashes at 4K, use 26.2.x ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.35)) |
| v0.2.34 | Nov 18, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Mods in the in-game menu** (#24): infinite health, infinite ammunition, infinite throwables and enemy one-hit kill, applied automatically and kept between starts; **redesigned F1 menu**. Mods verified on CUSA00785 USA 1.02 ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.34)) |
| v0.2.33 | Nov 18, 2026 | 🪟 **Windows** + 🐧 **Linux**. **New performance overlay** (FPS, frame-time graph, GPU/CPU load and temperature, RAM/VRAM), **graphics presets** in the in-game menu (Steam Deck / Low / Medium / High: shadows, filtering, frame rate) with the menu's Unlocked/90+ FPS now going past 60, and **ultrawide 21:9 fill screen** (#30). Known bug: prompt button symbols ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.33)) |
| v0.2.32 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux**. **GTX 10 (Pascal): fix for the colour flicker, glowing characters and black patches** (#26), not yet confirmed on a real GTX 10. Other GPUs unchanged. Known bug: prompt button symbols ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.32)) |
| v0.2.31 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux**. **GTX 10 (Pascal) cards render correctly** (#26), **the launcher's file check passes** (#14), crash reports show the cause (#18), asynchronous shaders on by default again. Known bug: prompt button symbols ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.31)) |
| v0.2.30 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux**. **No GPU hang, faster.** The draw pipeline's constant ring bug behind the exit-23 hang is fixed, the ring is bigger (an interior went from ~63 to ~120 fps) and the draw pipeline is back on. **Known bug:** prompt button symbols can show as an empty circle ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.30)) |
| v0.2.29 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Mouse look feels like a PC game:** less input lag, small motion gets past the stick dead zone, diagonals keep their angle. Set the game's **Look / Aim / Scope sensitivity to 8 of 10** for the closest PC-shooter feel. Lost the mouse after Esc? Press **F6** (#15) ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.29)) |
| v0.2.28 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux** hotfix. **No more instant crash on launch (exit 139).** Replaying the shader cache at boot could hand one pipeline's leftover shaders to the next and crash the AMD driver; the replay now starts clean for every pipeline, and the launcher sets a cache aside by itself if its replay ever crashes a boot. **No more GPU hang mid-play (exit 23):** the two-stage draw pipeline that triggered it is off by default. Also ships the v0.2.27 prompt fix and repairs in-app updates on Windows ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.28)) |
| v0.2.27 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Interaction prompts stop depending on luck.** The constant ring silently skipped uploads when its tail was still in flight, so prompt sprites bound the previous draw's table — invisible or wrong glyph, per-session timing lottery. Allocation now resumes at the GPU-retired frontier; uploads are never skipped ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.27)) |
| v0.2.26 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux**. **World interaction prompts keep their button glyph.** Shaders whose descriptor-table flattening falls back were cached without recording that fact, so replays rendered the prompt disc empty — forever. The fallback is now recorded, never replayed (those variants always compile fresh, the path that renders correctly), and the cache format bump heals every existing install on first launch ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.26)) |
| v0.2.25 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux** hotfix. **Subtitles and button prompts restored** — v0.2.24 shipped a stale preparation script from the engine repository that dropped the v0.2.23 UI fix; the file is now correct in both packages **and** in the engine repo, with a release-time drift check so it cannot silently regress again ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.25)) |
| v0.2.24 | Nov 17, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Shader cache seeds** (#17): the pipeline cache now really lives in `user/order1886` (on Linux it was quietly falling back to a per-user folder), any pre-fix cache is adopted once, and a captured **seed bundle** dropped in `shader-cache/` is hash-verified and replayed at boot so a fresh install starts with warm pipelines. Same engine as v0.2.23 ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.24)) |
| v0.2.23 | Nov 16, 2026 | 🪟 **Windows** + 🐧 **Linux**. **Subtitles and button prompts now show with the bars off** (the interface is drawn in its original 2.4:1 band, centred on the full 16:9 picture), and **subtitle letters come out right** (no more "Eigan." for "Sigan."). Same binaries as v0.2.22, one preparation script changed ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.23)) |
| v0.2.22 | Nov 15, 2026 | 🪟 **Windows** + 🐧 **Linux**, one source revision built by CI. Windows gets everything Linux had since v0.2.19: the **black stripes on RX 6600-class GPUs** fixed (#4), **in-game menu on F1**, **game language** selector (21 languages incl. Español (Latinoamérica)), pre-patched copies accepted (#3). Linux: same as v0.2.21, built on Ubuntu 24.04 so it needs **glibc 2.39+** again ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.22)) |
| v0.2.21 | Nov 14, 2026 | 🐧 Linux. **In-game menu on F1**: change the frame rate (30/60/90/120/144/165/240/Unlocked), window mode, V-Sync and output resolution **while you play**. First engine built from this repository (`packaging/linux/build-engine.sh`) |
| v0.2.20 | Nov 14, 2026 | 🐧 Linux. **Choose the game's language**: Game & Content → Game language, 21 languages including **Español (Latinoamérica)** (before, every language came out in English). Search magnifier centred |
| v0.2.19 | Nov 14, 2026 | 🐧 Linux. **The game starts on Bazzite, Fedora and other distros**: every library now ships inside the package (the `libZydis.so.5` error, #5). Copies with the 60 FPS or 16:9 patch already applied are accepted, and 30 FPS really runs at 30 (#3). Needs glibc 2.44+ |
| **v0.2.18** | Nov 8, 2026 | 🪟 **Windows x86-64 package** with the same fixes as v0.2.17 ([release notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.18)) |
| v0.2.17 | Nov 8, 2026 | **The Chase sun flicker fixed** — staging sun-shadow readback sync; 20-frame bursts at the video's framing: 385 → 0 brightness flips |
| v0.2.16 | Nov 8, 2026 | Sun shadows and wet-surface specular restored (draw-time HTILE expand); brightness flicker measured at 3 → 0 flips |
| v0.2.15 | Nov 8, 2026 | **AMD FSR 4** replaces the game's TAA on Linux; FSR 3.1 selectable on Linux as fallback |
| v0.2.14 | Nov 7, 2026 | **Cinematic bars** option, bars removed by default |
| v0.2.13 | Nov 7, 2026 | Launcher adjustments; real pad-check diagnostics and CONTROLLERS docs |
| v0.2.12 | Nov 7, 2026 | Controller fixes: Steam grab and HID access guidance |
| v0.2.11 | Nov 7, 2026 | Hot-plug gamepad detection; Xbox controller verified |
| v0.2.10 | Nov 7, 2026 | Chapter I shadow flicker fixed |
| v0.2.9 | Nov 7, 2026 | Original button layout restored; keyboard prompts follow your key mapping |
| v0.2.8 | Nov 7, 2026 | Launcher background music; Linux runtime fix |
| v0.2.7-hotfix.1 | Nov 6, 2026 | Mixed-case game dumps fixed |

## Getting started

1. **Download** the latest `order1886-linux-x86_64-*.tar.gz` from
   [Releases](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/latest)
   and check it against the `.sha256` file.
2. **Extract** the whole archive to a writable folder. Keep the entry points and `bin/` together.
3. **Run** `The Order 1886` and pick your game folder on **Game & Content**. Pick the folder
   that directly contains `eboot.bin`, `archivemap.bin`, `_data`, `sce_sys` and `sce_module`.
4. Choose your settings (I play with Borderless + FSR 4 + 60 FPS + bars off) and press **Play**.

**Requirements:** x86-64 Linux, glibc 2.39+, a Vulkan GPU driver. The launcher window needs
WebKitGTK 4.1. Without it (for example on SteamOS), use
`Play The Order 1886 --game-dir /path/to/game` to play directly.

**Supported editions:** update 1.02 of CUSA00076, CUSA00035, CUSA00070, CUSA00100, CUSA00670
and CUSA00785. CUSA00035 is the one I play on.

Settings, caches, logs and saves live in `user/order1886` next to the launcher. Keep that folder
when you upgrade.

**Shader cache seeds (#17):** the runtime records the pipelines it compiles and replays them at
boot. If someone gives you a captured cache, put it at `shader-cache/CUSAxxxxx/` (a
`bundle.json` + `blobs/` next to the launcher) and the next launch on a fresh install imports and
replays it; on a GPU/driver the capture wasn't made for, the runtime rebuilds as before.
`python3 scripts/order1886_cache.py --export …` makes a bundle from your own cache (QUICKSTART).

Full setup, SteamOS notes and troubleshooting are in [QUICKSTART.txt](QUICKSTART.txt).

## Controllers

Plug the pad in before launching. The runtime logs `Runtime: gamepad connected: <name>`, and
`bin/order1886-runtime --gamepad` checks detection without starting the game. If something's
wrong, look for `Order1886: pad check:` warnings in the log. The usual causes are:

- **No kernel driver loaded.** Updating the kernel without rebooting is the classic cause.
- **Your user can't read the device.** Join the `input` group or install the shipped udev rule.
- **Steam is grabbing it.** Quit Steam, or turn off Steam Input for that controller family.

## Known limits

- 60 FPS is still experimental. Chapters 6 and 9 may softlock on QTEs; switch to 30 FPS for those.
- FSR 4 renders at the game's own size (keep Render resolution on *Original*). Sub-native
  quality modes aren't wired yet.
- With the bars off, a button prompt for an object at the very top or bottom of the picture stays at
  the edge of the 2.4:1 interface band.
- Full campaign progression and very long sessions aren't verified end to end.

Found a bug? [Open an issue](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues)
with your `last-run.json`, the matching session log, your GPU/driver and steps to reproduce.
Check logs for personal paths before you share them, and never upload game files or saves.

## How it works

The original PS4 x86-64 executable runs directly on your CPU. A compatibility runtime
reimplements the PS4 system interfaces the game uses, and a Vulkan video core translates the
PS4 GPU commands and shaders to SPIR-V. The launcher prepares a hash-checked copy of the game
executable (your originals are only read), applies the options you chose and manages
sessions, logs and save backups.

## Support the Project

The Order: 1886 — Actually Alive is a free, unofficial community project. If you enjoy it and
would like to support the time and resources behind development and testing, voluntary
donations are appreciated: **[Support via PayPal](https://www.paypal.me/javimanu)**. Donations
are entirely optional; all releases, updates, fixes and features remain freely available to
everyone.

## Credits and license

Licensed under [GPL-2.0-or-later](LICENSE).

This project stands on a lot of community work, and I want to name it:

- [JulioCacko/The-Order-1886_pc](https://github.com/JulioCacko/The-Order-1886_pc): the base
  runtime and launcher this project continues from
- [shadPS4](https://github.com/shadps4-emu/shadPS4): the graphics and PS4 API core
- [FelipePrado0/gow3_pc](https://github.com/FelipePrado0/gow3_pc): loader and build infrastructure
- [IgorAugustoHH/The-Order-1886-PC-Port](https://github.com/IgorAugustoHH/The-Order-1886-PC-Port)
  (TOport): renderer fixes, including the HTILE work
- [mateussmeneses/theorder1886-port](https://github.com/mateussmeneses/theorder1886-port):
  launcher structure and the sun-shadow investigation (#26)
- AMD FidelityFX / [FireBurn/FSR-Vulkan](https://github.com/FireBurn/FSR-Vulkan): the FSR 4 provider (MIT)

Full attribution is in [`notices/ATTRIBUTION.txt`](notices/ATTRIBUTION.txt).

*The Order: 1886* belongs to Sony Interactive Entertainment and Ready at Dawn. This project is
not affiliated with or endorsed by them. No game executable, dump or save is distributed.

---

<p align="center">
  <img src="docs/images/divinusx-avatar.png" width="120" alt="DivinusX: a pixel-art astronaut robot with a red scarf holding a game controller and giving a thumbs-up">
</p>
<p align="center">
  Maintained by <a href="https://github.com/DivinusX"><b>DivinusX</b></a><br>
  <sub>If this got the game running for you, a ⭐ helps others find it.</sub>
</p>
