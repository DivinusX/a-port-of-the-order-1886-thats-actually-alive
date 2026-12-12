# Native PC mouse roadmap (Issue #109)

Order: NM-4.4 (seamless ADS transitions) must pass the owner's physical test before any NM-5 work starts.
NM-4.3 (uncovered ADS) passed physically 9/10 on 2026-12-12; its one failure is NM-4.4.
All existing engineering, checkpoint, regression and release-authorization rules still apply.

## Protected references (owner-confirmed physical)

- NM-4 normal mouse look (commit 4948990): 8/8 PASS, "feels like a native PC shooter".
- NM-4.2 ADS from cover (runtime 3193254): horizontal, vertical, sensitivity 0.6, small corrections,
  flicks, shot/crosshair correspondence and repeated aim/release all PASS.

## NM-4.4 (current)

Keep the mouse live through aim entry/release blends (lockout was 300/500 ms, now <= 1 frame).
Protected references: NM-4 normal look, NM-4.2 covered ADS, NM-4.3 uncovered ADS.

## NM-4.3 (passed 9/10, protected)

Extend native ADS to aiming outside cover. Owner result for NM-4.2: "When I am in cover and aim,
it works well, but otherwise it does not."

## NM-5: owner-approved requirements, recorded 2026-12-12, scheduled after NM-4.4

### NM-5A: F1 Controls tab

- New tab in the existing F1 menu named "Controls", localized ("Controles" in Spanish).
- Keep the original F1 interface and every existing tab and function (the F1 menu is protected,
  see CLAUDE.md).
- Native mouse input on/off; normal mouse sensitivity; independent ADS multiplier (default 0.60);
  invert Y; restore control defaults; clear indication of native vs legacy mouse mode.
- Evaluate separate horizontal and vertical sensitivity, and input device preferences, where the
  existing architecture supports them.
- Apply immediately during gameplay whenever that is safe, without a runtime restart.

### NM-5B: Settings persistence

- Use the existing settings persistence; stay backward compatible with existing config files.
- Keep the launcher and in-game settings in sync, with one configuration source and no
  inconsistent values.
- Preserve the owner-confirmed normal mouse feel and covered ADS behavior.

### NM-5C: Original game menu pointer

- Investigate real mouse navigation in the pause menu, main menu, settings and chapter select.
  Do not assume touchscreen emulation is needed.
- First discover the UI architecture: focus management, selection state, action dispatch and
  hit testing. Implement no speculative UI hook before its correctness is established.
- Targets: visible cursor while in menus; hover selection; left-click activation; right-click or
  Escape for back; wheel scrolling; correct coordinate mapping across resolutions and aspect
  ratios; automatic cursor capture and release; no weapon fire or gameplay input leaking while in
  menus; works alongside keyboard, physical controllers and the F1 overlay.
- Prefer genuine pointer interaction over controller-button emulation where the architecture
  supports it.

### NM-5D: Launcher integration

- Expose the verified native mouse settings in the existing launcher, without redesigning it.
- One shared configuration model for Linux and Windows.
