Thanks for the log. One important discrepancy is that the selected folder is named `CUSA00785`, but its detected metadata says **The Knight's Endurance DLC**, `CUSA00035`, with no `APP_VER`. Both title IDs are legitimate game editions; the folder name alone doesn't establish what the contents are. This may indicate overwritten or incorrectly combined game/DLC metadata, but I haven't confirmed that on your installation.

I've confirmed and locally corrected a launcher validation gap that allowed DLC metadata with a supported title ID to be accepted as a base game. **That correction is not released yet, and it does not establish the cause of your exit code 3.** Your runtime hash matches the official v0.2.67 Windows runtime; that identifies the executable, not necessarily every installed launcher component.

For a safe comparison:
1. Select the extracted **base-game root** containing `eboot.bin`, `archivemap.bin`, `_data`, `sce_sys` and `sce_module`.
2. Use an intact base installation or a correctly merged compatible base/update installation. Don't edit title IDs, invent application versions or replace `param.sfo` with DLC metadata. Already merged installations do not need to be separated.
3. Temporarily clear the optional DLC directory; DLC can be configured separately again after the base game works.
4. Restore the default graphics settings and original post-processing effects.
5. Test at **30 FPS and Original cinematic aspect ratio**. These are diagnostic controls, not permanent restrictions or a repair for metadata.
6. Retry with the latest published stable release, [v0.2.68](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.68). Don't delete saves, caches or original game files.

Please also attach the actual runtime log **`20261203T044120.417202Z-boot.log`** and **`last-run.json`** from `user/order1886/logs` inside the installation (or `<your chosen player-data directory>/logs`). After a new crash, attach the matching pair before starting another session; if the original report has been replaced, please say which run the new files describe.

Does the game close immediately, or only after the title screen appears? A screenshot/text listing of the selected directory's top-level entries would help. If available, share only the `TITLE`, `TITLE_ID`, `CATEGORY`, `CONTENT_ID`, `APP_VER` and `VERSION` metadata fields—not game files or an executable dump. Exit code 3 alone does not identify the fatal runtime error, so this report remains open.
