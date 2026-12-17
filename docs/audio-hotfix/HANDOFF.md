# HANDOFF — PROJECT AUDIO (dialogue regression, v0.2.78)
Worktree ~/Projects/order1886-audio-hotfix, branch hotfix/voice-regression-v0278, base 8ced7cf (v0.2.78, verified).
Read AUDIO-CP-001.md first. Leading hypothesis: user-selected UCM 5.1/7.1 profile -> runtime tells game 6/8 speakers (#69, 7b35d42)
-> dialogue on centre -> centre output not heard. Audio code unchanged since v0.2.61.
The 2026-12-15 look4 "dialogue inaudible" anomaly (native-mouse) was the same layout (6 ch), not gdb.
Do not touch the owner's PipeWire/WirePlumber settings or user/order1886 state.
CP-001a: Sunshine stereo stream (game told 2, runtime fold-down) -> voices clear; same build. Strong correlation for centre-channel cause.
Shell ORDER1886_AUDIO_SPEAKERS does not reach the runtime via the launcher (order1886.py:495). Proposed fix: launcher Speakers setting (DECISIONS D5).
CP-002: settings.json "speaker_layout" (auto|stereo|5.1|7.1) is the one value; launcher Game > Audio > Speakers and F1 first tab > Audio > Speakers.
Launcher exports ORDER1886_AUDIO_SPEAKERS only for explicit layouts; launch adds a missing key to an existing settings.json.
F1 shows requested vs effective (ps4gpu_audio_speakers report) + Restart badge. Build: deps env from ~/Projects/order1886-deps/install, CC=clang.
Do not edit build.sh while build.sh is running (bash reads it incrementally).
