# Native Mouse — Developer documentation

**Actually Alive · Reference implementation: [v0.2.81](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.81)**

This guide shares the architecture, implementation lessons and regression strategy behind Native Mouse for other compatibility-runtime, emulator and game developers. It documents the released code, not a universal patch or an SDK.

Native Mouse is direct angular camera input, rather than mouse displacement converted into a virtual right stick. Some scripted views only accept the original controller input; those require a carefully gated hand-off. The two paths coexist so that native aiming does not break the rest of the game.

## Read the guide

| Document | What you will learn |
| --- | --- |
| [Architecture](ARCHITECTURE.md) | Event capture, displacement accumulation, camera integration and input ownership |
| [Implementation guide](IMPLEMENTATION_GUIDE.md) | A portable design, pseudocode and integration sequence |
| [Camera hand-off](CAMERA_HANDOFF.md) | Why certain cameras lose mouse input, and how the released fix restores it |
| [Testing and diagnostics](TESTING.md) | Unit tests, mutation tests, trace-driven reproduction and gameplay coverage |
| [Known limitations](KNOWN_LIMITATIONS.md) | What is verified, platform coverage and unresolved cases |

## Scope and reuse

The accumulation and ownership principles are portable; the guest adapter, calling conventions, camera signatures and action maps are specific to the supported executable. Do not copy offsets or assume these signatures identify cameras in another title.

The reference is pinned to the published v0.2.81 tag (source commit `25600cbc92bce86e2b359994d16423b05418e7cf`) so the links remain reproducible. The project's source carries [GPL-2.0-or-later notices](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/ps4_native_mouse.h#L1) and the repository [GPL license](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/LICENSE). Respect applicable source licenses and attribution when reusing code. The pseudocode explains the design; no game binaries, proprietary assets, saves or private traces are included.

Community history: [Native Mouse issue #109](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/109), [specialized camera issue #121](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/121). Contributions and reports are welcome; see the [main project](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive).
