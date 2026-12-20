# Implementation guide

[Developer guide](README.md) · [Architecture](ARCHITECTURE.md) · [Camera hand-off](CAMERA_HANDOFF.md)

This is a design recipe for developers with legitimate access to their own engine or compatibility runtime. It is not a binary patch for another game.

## 1. Establish the input contract

Identify the host input producer, the guest camera consumer, the original stick path, the menu/overlay input path, and the source of truth for settings. Prefer a supported engine camera interface when available; a compatibility runtime may need a build-specific adapter. Do not assume that every camera consumes the same input.

## 2. Accumulate relative counts

Use one producer and a well-defined consumer lifecycle. The released implementation stores fixed-point counts atomically, clears them on capture-state changes, and exchanges the pending totals to zero once per yaw update. Pitch is retained only for the matching controller update and discarded if orphaned.

Conceptual pseudocode (not a drop-in thread-safe implementation):

```text
on_relative_motion(dx, dy):
    if armed and finite_and_plausible(dx, dy):
        accumulate_relative_counts(dx, dy)

on_yaw_update(controller, context, now):
    owner = classify(context, adapter_health, recent_input)
    dx, dy = exchange_pending_counts_to_zero()
    if new_capture_epoch or stale(now) or owner != NATIVE:
        clear_pending_pitch()
        return original_yaw_step
    yaw = dx * radians_per_count_x * context_sensitivity
    pitch = dy * radians_per_count_y * context_sensitivity * inversion
    store_pitch_for_matching_update(controller, pitch)
    return original_yaw_step + apply_guest_yaw_sign(yaw)

on_pitch_update(controller):
    return original_pitch_step + take_matching_pitch_once(controller)
```

Scale with mouse sensitivity, inversion and an ADS multiplier only for the appropriate camera state. Do not multiply displacement by delta time. Keep unknown, blocked and transition states conservative. The actual implementation also checks whether the stick already owned the mouse before applying native input.

## 3. Verify the guest boundary

A direct native adapter must preserve the original call semantics, register/ABI requirements and original input step, including physical controller input. The reference validates build identity, image bounds and required instruction sites before emitting and installing stubs. Do not generalize addresses or machine-code sequences across builds. Use deliberate failure-to-Legacy behavior when verification fails.

## 4. Route each context deliberately

- Normal admitted gameplay/ADS: native angular movement; no mouse-to-stick merge.
- Measured stick-steered camera: temporary hand-off to the original path, with no native addition.
- No native consumer for a bounded interval: restore stick routing.
- Unknown camera state: do not blindly enable the camera hook or broaden an allowlist.
- Menu, overlay, focus loss: respect input capture and route absolute UI input independently.

See [Camera hand-off](CAMERA_HANDOFF.md) for the actual arbitration and its failure mode.

## 5. Integrate settings and game actions

Persist requested Native/Legacy mode, normal sensitivity, ADS sensitivity, inversion and aim-assist policy; expose effective availability separately from the request. In the reference, `ORDER1886_NATIVE_MOUSE` can override the saved mode at startup, and unavailable Native falls back to Legacy. Do not make a test flag a public default. Keep the launcher and F1 settings consistent, and let the existing game actions govern tutorials, interactions and QTEs.

Aim Assist is not a substitute for camera routing: Off disables, On permits, Auto preserves original assistance when native does not own the aiming update. Validate the actual policy in your own engine. The reference includes a specific LOOK-action bridge so normal mouse turning can satisfy the game's look tutorial without stealing real stick input.

## Source references

- [Accumulator contract and conversion](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/ps4_native_mouse.h#L19-L101)
- [Build verification and installation](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_camera.c#L209-L249)
- [Guest camera and LOOK action](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_camera.c#L703-L744)
- [Settings parsing](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/gpu/shim/ps4_mouse_settings.h#L55-L100)
- [Pad arbitration](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/blob/v0.2.81/src/runtime_pad.c#L332-L356)

Next: [Testing and diagnostics](TESTING.md).
