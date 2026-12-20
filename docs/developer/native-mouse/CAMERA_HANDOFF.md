# Specialized cameras and input ownership

[Developer guide](README.md) · [Implementation](IMPLEMENTATION_GUIDE.md) · [Testing](TESTING.md)

## The failure mode

The gameplay camera may continue updating while a scripted camera is visible. A native integration that rejects the current gameplay-camera state can still consume and discard every mouse report. If the virtual stick is suppressed merely because Native mode is active, the player loses mouse control even though a controller still works.

This occurred in two sequences fixed by v0.2.81:

- Chapter II, *A Great Mind*: Tesla's scoped-rifle tutorial.
- Chapter III, *The Eyes in the Sky*: TS-28 monocular.

The investigation recorded continuous camera integrator calls in both views, no admitted native profile, and no idle interval long enough to trigger fallback. The monocular was demonstrably stick-steered. This was an ownership problem, not a sensitivity adjustment.

## The released correction

The reference recognizes a narrowly measured muted-camera signature: the first two response weights are near zero (absolute value under 0.0025), the measured state scalar is zero, and the **normalized** input profile is 0x00 or 0x10. It evaluates this only when normal native look/ADS/transition and the existing Blacksight/focus paths have not already claimed the update. The third blend weight is deliberately not required by this predicate. These are game-specific observations, not a reusable camera identifier.

The hand-off extends the existing 100 ms stick-ownership lease while the signature holds. A subsequent non-hand-off update clears the lease. Independently, a 250 ms native-update idle rule handles contexts without a current native consumer.

| State | Native addition | Mouse axes merged into guest stick |
| --- | --- | --- |
| Native available, admitted normal gameplay | Yes, when valid and not already stick-owned | No |
| Measured muted/Blacksight/focus hand-off | No | Yes |
| Native camera idle | No active consumer; pending motion is protected from replay | Yes |
| Legacy or unavailable adapter | No | Yes |
| Rejected unknown profile while still active | No | Not by rejection alone |

The table describes camera/pad arbitration during captured gameplay, not menu routing. A transition may discard a sample intentionally rather than apply it twice.

## Mutual exclusion is essential

The pad layer clears the mouse sample when a native-to-stick ownership period begins. Each stick sample notifies the adapter to drop pending native movement at its next update. When normal native look returns, the hand-off is cleared and native movement resumes without applying the prior stick-owned displacement again. Mouse buttons and the physical controller mapping remain independent.

Do not fix a dead mouse by globally allowing all native camera states or by combining both mouse paths. First prove which original consumer steers the view; then restore only that route. A shared muted profile is not proof that every scripted view can be handled identically.

References: [muted predicate and idle rule](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_camera.c#L485-L518), [camera hand-off and take](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_camera.c#L617-L732), [pad arbitration](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_pad.c#L332-L356), [predicate tests](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/tests/test_runtime_camera.c#L1288-L1331).

See [Known limitations](KNOWN_LIMITATIONS.md) for the remaining Chapter IV report.
