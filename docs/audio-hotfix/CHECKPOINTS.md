# CHECKPOINTS
- AUDIO-CP-000 2026-12-17: worktree created from 8ced7cf (tag v0.2.78 verified).
- AUDIO-CP-001 2026-12-17: historical recovery + assessment documented; STOP GATE. (commit: see git log on hotfix/voice-regression-v0278)
- AUDIO-CP-001a 2026-12-17: live positive control recorded (Sunshine stereo, game told 2, voices clear); solution recommended; STOP GATE.
- AUDIO-CP-002 2026-12-17: 97e7def launcher/backend; cc322c6 F1 + shared settings; 8ac54e0 review fixes; docs; STOP GATE.
- AUDIO-CP-003 2026-12-17 03:45: kit 70db5f9; condition A passed (owner: clear dialogue); F1 Audio tab 2a764cd (owner request); awaiting game quit to install the new library.
- AUDIO-CP-003 2026-12-17 03:50: B reproduced (Auto, told 8: owner "voices distant"); C fixed (Stereo forced on 8ch: owner "worked fine"). Game running (PID 50385, condition C). Next: F1 C screenshot, launcher Stereo screenshot, multi-setting persistence, return to Auto.
- AUDIO-CP-003 2026-12-17 03:55: Auto removes override (told 8, no env); multi-setting persistence OK; F1->launcher Stereo shown in open launcher. Game closed; launcher PID 45752 open; kit settings speaker_layout=stereo. Missing: Restart-badge shot, C-session F1 shot.
- AUDIO-CP-003 2026-12-17 04:00: Restart badge captured (f1-E), no auto restart; owner state authenticated unchanged; STOP GATE.
- 2026-12-17 04:30: commits 24af286, a1595fb, 3e740ef; full suite 796 run, no new failures; release commit for v0.2.79 next.
