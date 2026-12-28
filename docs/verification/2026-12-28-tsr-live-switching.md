# Verification: live upscaling changes (TSR-CP-003)

2026-12-28, RTX 5050 Laptop GPU, i5-13450HX, Windows 11, 1920x1080 display, output 3840x2160, image prepared at 3840.

| Check | Result |
| --- | --- |
| Street gameplay, 7 switches (DLSS, FSR 3.1, native; 1280 to 3840) | exit 0, picture correct |
| Chapter II cutscene with camera cuts, 7 switches | exit 0, picture and subtitles correct ([sheet](images/2026-12-28-tsr-live-cutscene.jpg)) |
| Every frame after a switch captured, title screen | one flash (46 against 22) before the fix, none after |
| 30 switches in a minute, title screen | video memory returns to the same values |
| Vulkan validation, 7 switches | 0 errors |
| Vulkan validation, 8 switches with the HDR preview and captures, title screen | 0 errors |
| Provider forced to fail (temporary code) | scene returns to the player's width |
| F1 with real keys in the package ([sheet](images/2026-12-28-tsr-live-f1.jpg)) | provider, mode, output and sharpening change and survive a restart |
| Native tests / Python tests | pass / 835 run, the same 4 failures as v0.2.86 |

Speed with nothing switching, DLSS Performance, street, 30 s each, order new, old, old, new:
new 49.6 and 45.6 FPS, sealed CP-002 build 47.2 and 47.1. No cost measurable; the spread between runs is larger than any difference.
Earlier gameplay runs in this checkpoint showed a brief brighter picture after some switches (30 against 24). It was present
in the last street run too; no wrong frame was seen in it, and its cause was not established.

Not covered: Linux, AMD, HDR display, 16:9 framing, ultrawide, long sessions with switching.
An independent AI review found no blockers; its fixes were tested but not reviewed again.
