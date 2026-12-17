# DECISIONS
- D1 2026-12-17: Recovery docs live in docs/audio-hotfix/ so the repo's HANDOFF.md is untouched.
- D2 2026-12-17: Cross-release A/B deferred; runtime audio code is identical v0.2.61..v0.2.78, host layout test first.
- D3 2026-12-17: Passive sink-monitor capture kept only per-channel levels; raw audio deleted (no recordings committed).
- Open (supervisor): whether a fix is warranted and its shape (e.g. speaker-layout setting vs default) — not decided.
- D4 2026-12-17: CP-001a positive control treated as strong correlation, not causation (speaker count and listening device changed together).
- D5 2026-12-17 (proposal, pending supervisor): launcher "Speakers: Auto/Stereo/5.1/7.1" -> ORDER1886_AUDIO_SPEAKERS; Auto default unchanged; no runtime C change.
