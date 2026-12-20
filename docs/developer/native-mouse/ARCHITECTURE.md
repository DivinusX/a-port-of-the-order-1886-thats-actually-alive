# Architecture

[Developer guide](README.md) · [Implementation](IMPLEMENTATION_GUIDE.md) · [Camera hand-off](CAMERA_HANDOFF.md)

## Data flow

```mermaid
flowchart TD
    E[SDL relative motion] --> G{Capture and focus valid?}
    G -->|No| D[Disarm and discard pending native motion]
    G -->|Yes| A[Native displacement accumulator]
    G -->|Yes| S[Legacy mouse sampler]
    A --> C{Verified camera update and admitted profile?}
    C -->|Native owns motion| N[Add angular yaw and matching pitch]
    C -->|Rejected or stick owns motion| Q[Drain native displacement without applying]
    S --> P{Pad ownership gate}
    P -->|Legacy or measured hand-off or native idle| V[Merge mouse into virtual stick]
    P -->|Native owns motion| X[Do not merge mouse axes]
    N --> O[Guest camera]
    V --> O
```

The diagram abstracts logical ownership. Both samplers can receive the same host event; only one is allowed to apply mouse motion to the guest. The physical right stick and mouse buttons retain their own mappings. Native mode is not a separate unrestricted camera.

## Components in the released implementation

| Layer | Responsibility | Reference |
| --- | --- | --- |
| Window/input | SDL relative mode, capture, focus, F1/text blocking and absolute menu pointer routing | [window.cpp](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/window.cpp#L144-L192), [motion dispatch](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/window.cpp#L294-L303) |
| Displacement | Platform-independent producer/consumer accumulator; 16.16 fixed-point counts; atomic exchange; validation and timing reset | [ps4_native_mouse.h](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/ps4_native_mouse.h#L19-L101) |
| Guest integration | Verified build and call-site installation; admitted look/ADS/transition profiles; one yaw take and matching pitch | [runtime_camera.c](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_camera.c#L209-L249), [camera update](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_camera.c#L617-L732) |
| Ownership | Existing pad merge is suppressed during native control; explicit hand-off and idle recovery | [runtime_pad.c](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_pad.c#L332-L356) |
| Settings | Shared mode, sensitivity, inversion, ADS and aim-assist parsing | [ps4_mouse_settings.h](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/ps4_mouse_settings.h), [mouse controls definition](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/scripts/order1886_mouse_controls.def) |

## Mouse displacement, not velocity

A mouse report is displacement. Normal native look converts it to angle rather than treating it as stick velocity. The reference base is **0.066 degrees per count** at sensitivity 100, before per-axis tuning and ADS scaling. At 800 counts per inch, that is 52.8 degrees per inch at the base setting. This is a project calibration, not a recommended universal sensitivity.

The native core adds no stick dead zone, saturation curve, acceleration, smoothing or frame-time multiplier. The host can still have its own input behavior; the game's camera may apply additional constraints. The virtual-stick hand-off has different feel and is not direct angular input.

## Capture and safety

- On focus loss, mouse release, capture failure, F1/text entry or menu routing, reset/disarm motion as appropriate.
- On a new capture epoch or stale update, discard accumulated native motion rather than creating a camera jump.
- The reference rejects non-finite input and implausibly large deltas, and drops stale takes after a 0.25-second gap.
- Install the guest adapter only after executable identification and call-site verification; unsupported builds retain Legacy input rather than guessing addresses.
- Keep menu pointers separate from relative camera look. An overlay opening must not rotate the game behind it.

See the [reference accumulator](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/ps4_native_mouse.h#L50-L101) and [capture code](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/window.cpp#L149-L192).
