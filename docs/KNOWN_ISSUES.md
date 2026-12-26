# Known Issues (`v0.2.85`)

## Deferred CLARITY Research
- **Intermittent Atrium geometry artifact (owner-reported, pre-existing):**
  - Reported during pre-`v0.2.85` gameplay checks; **not** introduced by Native Shader Look-Ahead L2.
  - Video evidence preserved by the owner.
  - **Deferred** to future CLARITY research. **No rendering code changes** were made in `v0.2.85` to address it.

## Other Pre-Existing Known Issues
- **Boot crash `632e6b636f6c` (exit code 3):** Pre-existing `v0.2.84` intermittent early startup crash (~1.5 s before menu). Repeating the launch starts normally.
- **Hung shader translator on shutdown:** If a shader translation never terminates, shutdown still waits for the worker thread (same exposure as `v0.2.84`).
- **Linux `RX 9070 XT` physical validation:** Not yet executed on this Windows host; required before public release (`docs/LINUX_RX9070XT_VALIDATION.md`).
- **FFmpeg / x264 / x265 GPL-3.0 binary distribution materials:** Full GPL-3.0 text, exact shipped `libx265` package version, and Corresponding Source offer required before public binary publication (`THIRD_PARTY_NOTICES.md`).
