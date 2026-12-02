# Order asset mods

Choose the mods folder in Advanced, explicitly enable the desired folders, and
save before starting the game. New folders are disabled. Changes apply on the
next launch. Relative mods paths use the installation directory in both the
launcher and direct play, regardless of the process working directory.

Each mod has its own folder containing paths relative to the original game:

```text
mods/
  My asset mod/
    _data/...
    archivemap.bin
```

Only `_data` assets and the optional `archivemap.bin` asset index are supported.
Executable and system replacements, script injection, directory links, reparse
points, and ambiguous filename case are rejected. Extract archives separately.
An accepted file layout does not establish that an asset is compatible with the
selected game build.

The last selected mod wins when multiple mods replace the same file. The launcher
shows these conflicts; the loader does not merge file contents.

Preparation and executable verification use the original game. The runtime mounts
a separate generation under the selected state's `mod-overlays-v2` directory while
holding the normal session lock. Game files and mod sources are preserved.
Disabling mods restores the original mount. Failed construction preserves the
previous complete generation, and a later successful build removes owned leftovers.
The same game folder and mod list reuse the published generation.
Managed overlay directories cannot themselves be selected as the original game.

An overlay is not a copy of the game (#76). It holds copies of the replaced files
only. Folders without a replacement are links to the original folders (directory
junctions on Windows, which need no administrator rights or Developer Mode;
symbolic links elsewhere). The other files of a folder that has a replacement are
hard links, or symbolic links where hard links are impossible; on Windows,
read-only originals and files on another drive are copied unless symbolic links
are allowed. Before copying, the launcher checks free space and the session log
says how many files were linked or copied and why. Folder-size tools that follow
links count the game twice; the drive's free space is what changes.

The overlay depends on the original game folder: keep it. Nothing in the overlay
is ever written through a link, and cleanup removes links without following them.
Full copies made by v0.2.66 and earlier (`mod-overlays`) are removed by the next
Play, but only when they mirror the current game folder; anything else is left
in place and named in the session log.

The implementation adapts the GPL-2.0-or-later overlay approach in
`Jgamrot/bloodborne_pc`, commit `52e4988f54b0626447563874bf8695633b1a4302`,
for Order's asset layout and validation requirements.
