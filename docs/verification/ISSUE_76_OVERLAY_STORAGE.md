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

## Change (`ebbf1e4`, tests `56d7a6b`)

`scripts/order1886_mods.py` (`build_overlay`, new `_materialize`, `_share_file`,
`_link_directory`, `_key`, `_unlink_tree`, `_remove_generation(s)`, `_remove_legacy`,
`_active_record`; `make_link` removed) and `order1886.py` (`main` passes the status log).

| | v0.2.66 | this branch |
| --- | --- | --- |
| Overlay contents | every game file: hard link, else copy | real folders only on the path to a replaced file; unchanged folders are folder links (junction on Windows, symbolic link elsewhere); other files of a touched folder: hard link, else symbolic link, else copy |
| Copy fallback | silent, whole game, every Play | only files beside a replacement that cannot be linked; free-space check first; reason in the log |
| Identical configuration | new generation every Play | reused (key: touched game folders' listings + replacement sources) |
| Store | `user/order1886/mod-overlays` | `user/order1886/mod-overlays-v2` (an older launcher after an update rollback never meets a link) |
| Old full mirrors | — | removed after a successful build or when no overlay is needed, only if they mirror the current valid game folder (≥ 90 % of its files by path); otherwise left in place and logged |
| Removal | `rmtree` after refusing any link | never follows a link: links are unlinked as links |
| Writes | replacement copies only | same, plus a check that no folder on the way is a link |

Unchanged: when an overlay exists (mods or non-PlayStation prompts), mod validation and
precedence, the runtime (it already refuses every write below `/app0`: `runtime_file.c`
`game_path` guards open, rename, truncate, utimes, chmod, mkdir/unlink), packaging, launcher-go.

## Measurements after the change

`out/i76/measure.py` (throwaway); "logical" without following links is what a folder-size tool
that skips links reports; following links, the original folder is counted again.

| Case | Real folders | Folder links | Hard links | Symbolic links | Copies | Logical (no follow / follow) | Free-space change | Time |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Real dump CUSA00785, one-file mod, btrfs, run 1 (replaces the v0.2.66 overlay) | 6 | 8 | 6,259 | 0 | 1 | 1.944 / 33.351 GB | 0.0 GB | 1.32 s |
| same, run 2 | reused | | | | | | 0.0 GB | 0.32 s |
| Fixture, writable | 6 | 4 | 51 | 0 | 1 | 0.051 / 0.156 GB | 0.0 GB | 0.01 s |
| Fixture, originals read-only (Linux) | 6 | 4 | 51 | 0 | 1 | 0.051 / 0.156 GB | 0.0 GB | 0.01 s |
| Fixture, installation on tmpfs (another file system) | 6 | 4 | 0 | 51 | 1 | 0.000 / 0.156 GB | **−0.156 GB** (v0.2.66 copies removed) | 0.02 s |
| same, run 2 | reused | | | | | | 0.0 GB | 0.00 s |

Legacy migration: in each case the v0.2.66 overlay was built first with the v0.2.66 code
(`out/i76/build_legacy.py`); the next build removed it (real dump: 32 GB logical, hard links;
fixtures: 150 MB, of which read-only and tmpfs were copies) and logged it.

Remaining copies by design: Windows only, files in a folder that has a replacement when the
original is read-only or on another drive and symbolic links are not allowed (no Developer Mode).
In the CUSA00785 dump the largest such folder holds 9,106 files / 7.5 GB; the fallback copies at
most that folder, after the free-space check, never the game.

## Original game integrity

Inventory of the dump (size, inode, path) before the measurements and after all builds,
cleanups and the runtime runs: identical (`a065065092182d0f4d4ddbac73b461212a4604a78063e538fcf5963de03b4ce5`
with link counts normalised; the only difference is link counts while an overlay exists).
Files modified since 2026-12-01: 0.

## Runtime

This branch's backend (`order1886.py` from source) with the published v0.2.66 Linux runtime
(RX 9070 XT, RADV), CUSA00785, 75 s from start to the quit path, twice (`out/i76/runtime_smoke.py`):

| Mount | Exit | Files opened | Reads | Bytes read | Not found |
| --- | --- | --- | --- | --- | --- |
| original folder | 0 | 253 | 4,868 | 869,160,771 | 0 |
| v2 overlay (8 folder links, 6,259 hard links, 1 replacement) | 0 | 253 | 4,868 | 869,160,771 | 0 |

## Tests

`tests/test_order1886_mods.py`: 24 tests OK (7 new in `OverlayStorageTests`). Full suite: 667
tests, the same 2 failures and 7 errors as v0.2.66 on this host (missing boost headers,
Windows-Python glyph test), no new ones.

## v0.2.67 candidate (`ad8178c`, `productVersion` 0.2.67)

Built by the official workflows on the pushed branch, no tag and no release: Windows run
`46863711215` (workflow_dispatch, `package_version=v0.2.67-rc1`, FSR 4 bundle input as the release
uses), Linux run `46863713353` (push). Artifacts kept outside git in `out/i76/candidate/`:
`order1886-win-zip/order1886-win-x86_64-v0.2.67-rc1.zip`,
`order1886-go-linux-package/order1886-linux-x86_64.tar.gz` (the release workflow adds the FSR 4
bundle and the versioned name to the Linux package, and `recomplauncher.json` to the versioned
Windows zip, at tag time).

| Check | Result | Class |
| --- | --- | --- |
| Checksums of both artifacts | match | PACKAGE-VERIFIED |
| Windows: 669 files, every manifest hash, revision `ad8178c`, `source_dirty: false`; every path passes the released updater's `packagePath` allowlist; the frozen worker carries the v2 `order1886_mods.py` | yes | PACKAGE-VERIFIED |
| Linux: 445 files, revision `ad8178c`, `recomplauncher.json` listed; worker and `scripts/` carry the v2 code; portable smoke | passed | PACKAGE-VERIFIED |
| In-place update on Linux (`out/i76/upgrade_check.py`): published v0.2.66 package + disposable save + one-file mod played (full mirror: 16,754 files); candidate extracted over it, played twice | v0.2.66 mirror removed and logged; v2 overlay (8 folder links, 6,259 hard links, 1 copy) mounted, then reused; 298 opens / 1,156,531,627 bytes / 0 not found in all three runs; exit 0; settings kept; every save file kept; first pre-launch backup equals the original saves; F1 enabled | RUNTIME-VERIFIED (Linux) |
| Same install started as RecompLauncher starts it (`RECOMPLAUNCHER=1`, `--game-dir=`) | exit 0, the same v2 overlay, F1 enabled | RUNTIME-VERIFIED (Linux) |
| Original dump inventory after all of it | unchanged (`a065…ce5`), 0 files modified | RUNTIME-VERIFIED |

## Not verified

- **Windows**: the junction path, the read-only/other-drive copy fallback and the free-space
  message have not run on Windows (no Windows host); covered on Windows only by the code path's
  reasoning and the CI build. An in-app update from an installed v0.2.66 to v0.2.67 can only be
  tried once a release is published (the updater reads published releases). PENDING.
- **F1 by hand** on the candidate: not done (runtime and overlay unchanged; the F1 menu was enabled
  in every run). PENDING.
- **RecompLauncher application**: not run (as for v0.2.66). PENDING.
- **Gameplay** past the first 30–75 s with an overlay, and Xbox/keyboard prompts (this dump's
  update is not merged, so the prompt builder refuses it). PENDING.
- **Reporter's system**: whether their overlay was hard links or copies is unknown; v0.2.67 removes
  it either way when it mirrors their game folder, and logs what it did.
