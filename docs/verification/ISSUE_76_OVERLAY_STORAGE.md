# Issue #76: game data duplicated under `user/order1886/mod-overlays`

Branch `fix/issue-76-overlay-storage`, from `release/v0.2.66` (`cebfd1a`, stable v0.2.66 =
`4e53af8` plus documentation). Worktree `~/Projects/order1886-issue76`.

Report: the installation grows from 33.9 GB to 68.9 GB with
`user\order1886\mod-overlays\overlay-4d57eb88bd994c2b8826e38671c09a0d` (Windows folder sizes).

## Root cause (source and measurement)

Production path, used by the standalone launcher, `Play The Order 1886` and RecompLauncher alike:
`order1886.main` → `scripts/order1886_mods.py` `build_overlay(game, state, mods..., extra=prompt files)`
→ the runtime mounts the returned folder as `/app0`.

1. **When an overlay exists.** Only when something replaces a game file: an enabled asset mod, or
   Xbox / keyboard-and-mouse button prompts (`order1886_prompts.prepare` returns the repainted
   files as `extra`). With PlayStation prompts and no mods the original folder is mounted directly
   and old overlays are removed.
2. **What it contains.** A full mirror of the game: every one of the dump's files (16,754 in the
   CUSA00785 dump used here, 33.35 GB) gets an entry, made by `make_link`: a hard link when the
   original is writable and `os.link` succeeds, otherwise a full copy (`shutil.copyfile`).
   Replaced files are copies.
3. **What that costs.**
   - Hard links: no extra data, but every file appears twice. Explorer and other folder-size
     tools add both names, so the installation shows about twice the game's size; this matches the
     report (33.9 → 68.9 GB, a 35 GB overlay).
   - Copies: a real second game. They happen whenever a hard link is impossible: originals marked
     read-only (deliberate: on Windows a hard link shares the read-only attribute), the game on
     another drive than the installation, file systems without hard links (FAT32/exFAT, many network
     shares).
   - Each Play builds a new generation (new UUID) and deletes the previous one, so a copy
     fallback copies the whole game again on every start.
   - Old generations do not accumulate: all but the active one are removed on each build.
4. **What the reporter has** cannot be told from the folder size alone. If the overlay is hard
   links, deleting the original folder (as the report suggests) frees nothing and breaks Play.

Measured on this machine (btrfs, `compress=zstd`), current code, `out/i76/measure.py`:

| Case | Overlay entries | Hard links | Copies | Logical size | Free-space change | Time |
| --- | --- | --- | --- | --- | --- | --- |
| Real dump CUSA00785, one-file mod, same file system, run 1 | 16,754 files, 41 folders | 16,753 | 1 | 33.35 GB | 0.0 GB | 0.71 s |
| same, run 2 (identical configuration) | rebuilt as a new generation | 16,753 | 1 | 33.35 GB | 0.0 GB | 1.14 s |
| Fixture 154 files / 156 MB, writable, same file system | 154 | 153 | 1 | 0.156 GB | 0.0 GB | 0.01 s |
| Fixture, originals read-only, same file system | 154 | 2 | 152 | 0.156 GB | 0.0 GB* | 0.01 s |
| Fixture, installation on another file system (tmpfs) | 154 | 0 | 154 | 0.156 GB | **0.156 GB** | 0.04 s |

\* btrfs clones the copied extents (`copy_file_range`), so the copies cost no space here; NTFS,
ext4 and exFAT have no such cloning, and the same copies take the full size.

The dump's original-file inventory (size, inode, link count, path) hashed before the
measurements: `a065065092182d0f4d4ddbac73b461212a4604a78063e538fcf5963de03b4ce5`.

The xbox prompts could not be built from this dump: its 1.02 update is extracted beside the base
game without merging (the prompt builder refuses it), so a byte-identical one-file asset mod
(`_data/1408209885/ps4/primary/3bf280d756aa4f4e/v1411677946/000000000003f1c5`) stood in for it;
both reach `build_overlay` as replacements.
