# Testing and diagnostics

[Developer guide](README.md) · [Camera hand-off](CAMERA_HANDOFF.md) · [Known limitations](KNOWN_LIMITATIONS.md)

## Regression contract

Test both accepted and rejected input; an apparently responsive camera is not sufficient.

| Area | Required checks |
| --- | --- |
| Displacement | Equivalent accumulated counts at different update rates; signed axes; inversion; ADS multiplier; no double application |
| Capture | Focus loss, recapture, F1/text entry, absolute menu pointer, stale motion, no camera jumps |
| Guest adapter | Wrong build/call site fails safely; matching yaw/pitch; orphaned pitch dropped; original stick and buttons preserved |
| Camera transitions | Look/ADS/cover, scope enter/exit, Blacksight/focus, muted views, lease expiry and return to direct native input |
| Negative cases | Unknown/restricted flags, nonmatching response weights, nonzero state scalar, no unintended native admission |
| Interaction | Mouse-only tutorial, QTEs and interactive cinematics, physical controller, live switching, menus and settings persistence |

The released source includes [camera tests](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/tests/test_runtime_camera.c), [muted hand-off tests](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/tests/test_runtime_camera.c#L1288-L1331), and [input regression runner](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/tests/run_input_regressions.sh). From a configured source workspace, use the project's build/test instructions and the shared runner:

```sh
bash build.sh --test
bash tests/run_input_regressions.sh
```

These require the project's build dependencies and compatible shell/toolchain. A passing native suite is not a substitute for physical gameplay validation.

## A trace-driven reproduction recipe

1. Record the exact release/build, platform, game edition, chapter/scene, settings and effective input mode.
2. Compare mouse motion with physical right-stick or keyboard stick-emulation behavior in the same reached state. Include the entry and exit transitions and both axes.
3. Record camera update continuity, profile admission, application/discard decision, capture state and the pad hand-off. Distinguish an idle consumer from an active but rejecting consumer.
4. Check whether the input trace includes every field needed to prove the hypothesis. Missing telemetry is unknown, not zero. The v0.2.81 investigation did not trace every blend weight.
5. Use one narrow correction and a negative regression test; repeat the original scene, then test normal camera recovery and unrelated interactions.

The released source exposes diagnostic controls such as `ORDER1886_NATIVE_MOUSE_TRACE` and `ORDER1886_MENU_TRACE`. Inspect their implementation before use; record only a bounded session, retain originals unchanged, and redact paths before sharing. Do not distribute private traces, saves or game data.

## Evidence for the v0.2.81 reference

The [published qualification notes](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/docs/releases/v0.2.81.md) record Windows owner validation **15/15 PASS**, including both specialized views, scope magnification, mouse-driven and conventional QTEs, interactive cinematics, ADS, Aim Assist, F1, controller switching and persistence. The native suite and **62/62 mutation checks** passed. Linux CI build, native checks and package smoke passed; physical Linux gameplay validation was waived, not demonstrated.

These results support the tested cases, not every camera context or hardware configuration. The subsequent [Chapter IV report](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/121#issuecomment-7885987216) is an example of why field reports must remain part of the regression process.
