# EVIDENCE_INDEX
- E1 Install auth: ~/Downloads/Compressed/The Order 1886/package-manifest.json (source 8ced7cf, clean); runtime.bin sha256 49408e76…6126f MATCH.
- E2 Owner v0.2.78 boot logs today: user/order1886/logs/20261217T0710..T0724*-boot.log — "device 6 ch, game told 6" x4, "device 8 ch, game told 8" x1.
- E3 WirePlumber state: ~/.local/state/wireplumber/default-profile = HiFi 7+1 (mtime 2026-12-17 02:21:12); default-nodes history.
- E4 Live routing: wpctl status — SDL Application output_FC -> USB Audio:playback_FC.
- E5 Historical: ~/Projects/order1886-native-mouse-evidence/nm6r3/look4/findings-look4.md (Anomaly) + nm6r3/sessions/*/ *-boot.log layout lines.
- E6 Passive monitor levels (02:25, 20 s, game told 8): FC zero in 15/19 s windows; table in AUDIO-CP-001 §5. Raw audio deleted.
- E7 Source: src/runtime_audio.c @ 8ced7cf; commits 7b35d42, 79db21f.
