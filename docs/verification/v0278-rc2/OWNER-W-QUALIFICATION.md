# v0.2.78-rc2 — Wine-simulated W-01…W-08 owner qualification (PREPARED; NOT LAUNCHED)

**Requires explicit owner launch authorization.** Results are Wine-simulated compatibility evidence only.
Native Windows gameplay qualification is **waived by the owner (not passed)**; NVIDIA/DLSS runtime is
**unverified** (AMD host; DLSS stays packaged). The 101 Linux owner checks are not repeated.

## Prepared environment (identities verified)
- Wine 11.23, fresh prefix `~/Projects/order1886-v078-evidence/rc2-ci/wineprefix` (no DXVK/vkd3d-proton overrides; Wine built-in vkd3d; host RADV).
- Package: `C:\rc2-qual\The Order 1886` = extracted `order1886-win-x86_64-v0.2.78-rc2.zip` (`db6e4c4b…`);
  664 files checked by `package-SHA256SUMS.txt` before every launch (the harness refuses a mismatch).
- State: `C:\rc2-qual\The Order 1886\user\order1886` (launcher default): savedata copied from the established
  provider-retest save, `settings.json` = game folder `Z:\home\pixel\Games\order1886-v0277-wine-qualification\CUSA00785`
  (reflink copy, originals untouched), Original framing, in-game menu on, Upscaling FSR 1. Seed hashes: `seed-state-SHA256SUMS.txt`.
- Known Wine caveats: the package must stay under `C:\` (a Z:\ home path trips the updater's linked-path guard);
  WebView2 may be missing in Wine, so the launcher window may not render (then use attempt 2/3; not a package defect).

## Run (physical desktop, manual — no automation or input injection)
```
~/Projects/order1886-v078-evidence/rc2-wine-qual/launch-w-qual.sh launcher   # attempt 1: authentic launcher
~/Projects/order1886-v078-evidence/rc2-wine-qual/launch-w-qual.sh play       # attempt 2: Play entry (saved config)
```
Each session is sealed into `results/<mode>-<UTC>/` with SHA256SUMS and SUMMARY.txt. Attempt 3 (direct runtime) is staged on demand: if attempts 1 and 2 show no usable window, tell me and I will
prepare and verify the exact `order1886-runtime.exe` invocation (v0.2.77 method) before you run it.

## Checklist (mark PASS / FAIL / NOT TESTED + short note; screenshots welcome)
| # | Do | Pass when |
|---|---|---|
| W-01 | Attempt 1; if no window, attempt 2 | Authentic launcher opens (or Play entry boots the game); note which attempt and any WebView2 message |
| W-02 | Let the game boot to the title screen | Game reaches the title; sealed log contains `PlayGo initialized; 100 chunks` |
| W-03 | Continue from the save, play ~1 minute, quit normally from the game menu | Gameplay renders; clean exit; launcher returns / process ends without error |
| W-04 | In the launcher (or F1 → Display) select **16:9 Vert+**, restart, load the save | Full-width image, no black bars, wider (not zoomed) view; in F1 the cinematic-fill row is hidden |
| W-05 | F1 → Cinematic framing preview; open View comparison | Preview images render and the comparison switches views |
| W-06 | Title → Chapter Select; left-click missions 2–5 | A left click selects/confirms each mission (no keyboard needed) |
| W-07 | Launcher → Upscaling **AMD FSR 3.1** → Play → reach gameplay → quit | Sealed log `Upscaler: fsr3 requested;` (+ execution line if reported); no crash. FSR 4 optional, same method |
| W-08 | In gameplay: mouse camera (Native), press F6, then controller/keyboard menu navigation | Camera follows mouse without drift; F6 toggles as on Linux; pad/keyboard navigate menus |
Restore Original/FSR 1 afterwards is not required (state is disposable). Afterwards leave everything on disk;
I will collect the sealed results and record them in TEST_MATRIX with the "Wine-simulated" label.
