# Copy B: two faults in the owner's play test

**Superseded by [TSR-CP-006](TSR_CP006_OWNER_FAULTS_FIXED.md):** both are fixed, and the cause suspected here for fault 2 was wrong.

2026-12-28, 21:51 to 21:54, `v0.2.86-tsr-preview.7`, runtime `4e0ccf3ef146c15b`. Diagnosed from logs only: nothing was reproduced or changed.

## 1. Exit 23 at startup with 1920x1080 output (release blocker)

Two of two starts failed after 5 to 6 s: `sceGnmInsertWaitFlipDone`, `sceVideoOutGetBufferLabelAddress call failed`.

- Settings: DLSS Ultra Performance, output 1920x1080, render width 1920. The launcher prepares the game at 1920 and the runtime resizes it to 1280 at once.
- Right after that resize the game opens the display a second time, which fails, and then uses the bad handle.
- All saved logs: prepared at 1920 and resized at startup, 2 of 2 failed. Prepared at 2560 or 3840 and resized, 112 of 112 started.
  Starts without a startup resize: 390 logs without this failure, 1 with it (an early live-switching build that ran the game's complete resize).
- Not known: why the game reopens the display only when prepared at 1920. 1920 is the game's own width, so a comparison with that size is likely.
- Missed before: every TSR test used 3840 output.
- Way round it, from the logs: output 3840x2160. This is not the old random startup crash as far as the logs show: it follows the setting.

## 2. Graphics driver fault while playing (release blocker, cause not proven)

- The first session (3840 output) ran 163 s. Windows logged nvlddmkm 153 at 21:54:09.6, then event 13 "MMU Fault" in shader units, and a LiveKernelEvent 141.
- The owner closed the window at about 21:54:13; exit 0. The runtime logged no lost device.
- Super resolution was changed twice shortly before: to 1920 (DLSS native) at about 21:53:50 and to Quality at 3840 at about 21:53:54, about 15 s before the fault.
  Memory still used by the GPU after a live change is the first thing to check. No other nvlddmkm event in the 14 days before.
- Changing modes while playing was on the list of checks not made on this build.

Logs: `C:\Projects\order1886-forge-evidence\owner-exit23`.
