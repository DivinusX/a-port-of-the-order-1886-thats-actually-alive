# Known limitations and scope

[Developer guide](README.md) · [Testing](TESTING.md)

This guide describes the published v0.2.81 reference and the evidence available for it.

| Area | Status |
| --- | --- |
| Normal gameplay Native Mouse | Direct angular input path; subject to game camera rules and valid capture |
| Tesla scoped rifle, Chapter II | Fixed and owner-tested on Windows |
| TS-28 monocular, Chapter III | Fixed and owner-tested on Windows |
| Special camera feel | Uses original stick steering during hand-off; not the same raw angular curve as normal native look |
| Chapter IV hospital/library encounter | [Reported still losing Native Mouse in v0.2.81](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/121#issuecomment-7885987216); not resolved by this guide |
| Chapter IV lantern | [Reported earlier](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/121#issuecomment-7851599307); confirmation after the hotfix remains outstanding |
| Linux | CI checks passed; physical hotfix gameplay not qualified |
| Other camera profiles, chapters, editions and hardware | Coverage is incomplete; do not infer compatibility from shared weights or a successful build |

No claim is made that Native Mouse fixes shader compilation, rendering artifacts or general frame pacing. This is an input architecture, not a renderer optimization or a standalone library, and it depends on the supported guest executable and its input semantics.

When adapting it, use your own validated camera signatures and test the original controller path before choosing a hand-off. Avoid changing game constraints to force native input.

Report issues with exact version, platform, scene, effective mode, relevant settings, concise reproduction steps and redacted log excerpts via [GitHub Issues](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues). No proprietary executable, assets, saves or credentials should be attached.
