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

## Final safety gate (`2705186`, tests `27ca7d6`)

Review of `_remove_legacy`, `_unlink_tree`, `_remove_generation(s)`, `_owned_root`:

| Requirement | Result |
| --- | --- |
| Only launcher-owned generated overlays | `_owned_root`: marker file with the exact owner text and one link, only generation folders (`overlay-<32 hex>`), `active.json`/`active.tmp`; anything else raises and, for v1, is logged and left alone. Generation folders are checked not to be links before removal. |
| No user or unrecoverable file deleted | **Changed.** The previous rule (≥ 90 % of the game's paths present) authorised deletion on its own. Now (`_legacy_unrecoverable`) every file must be a hard link to the current game file at that path, or byte-identical to it or to the current replacement for that path; one other file keeps the whole generation and the log says which and that it can be deleted by hand. The new tests "file of its own", "differing copy" and "interrupted removal" fail on the previous code. |
| Never follows links | v1 generations: `_tree` refuses any symbolic link or reparse point before anything is compared or deleted (planted junction/symlink: generation kept, target intact; tested). v2: `_unlink_tree` uses `lstat` and removes a link as a link (`os.unlink`, `os.rmdir` fallback for Windows directory links); never recurses into one, never chmods. |
| Active overlays | All removal runs inside `build_overlay`, under the backend's session lock (`order1886.session_lock`, also used by v0.2.66), after the new generation is published or when none is needed. The v2 active generation is kept (`keep=`); v1 generations are never mounted by this version. A second launcher (old or new) on the same state cannot hold an overlay at that time. |
| Original files | Removal only unlinks names; content and attributes of originals are never written. Checked by file inventory and modes in tests and on the real dump. |
| Interrupted migration | v1: `rmtree` per generation, then `active.json`; a cut-off run leaves owned remains whose files still qualify, removed by the next run (tested). v2: a failed build removes its own generation and keeps the published one (tested). |
| Insufficient space | Before a copy fallback, if space is short, verified-regenerable v1 overlays are removed first (same check as above; not separately tested); if still short, the build stops with the size and reason, and the published overlay stays (tested). |

Manual recovery when a v1 overlay is kept: the session log names the reason; with the game not
running, deleting `user/order1886/mod-overlays` is safe (nothing reads it; the next Play builds a
v2 overlay).

## Windows

No Windows machine is available. With Windows CPython 3.13.1 (embeddable, the version the Windows
worker is built with) under Wine 11.22:

- `tests/test_order1886_mods.py`: 29 tests, OK, 1 skipped (the planted-symlink test needs
  Developer Mode on Windows).
- A direct probe built an overlay whose unchanged folder was a **junction**
  (`IO_REPARSE_TAG_MOUNT_POINT`), read through it, and removed it with the original intact.
- Wine allows symbolic links without privilege; Windows without Developer Mode does not, so the
  read-only and other-drive fallbacks there end in copies (checked for free space). The read-only
  test accepts either.

Classification: Wine, **not native Windows**. Still unverified on Windows: junctions on NTFS
across drives and to network/exFAT locations (`CreateJunction` refuses non-local targets; the
code then shares files one by one or copies), deletion of junctions by the frozen worker, the
copy fallback's real cost, and the game reading through junctions.

## Release candidate rc3 (`278dca1`, branch `release/v0.2.67`)

- **rc2 (`788bd57`) failed** the official package smoke on Windows (run `46870752884`) and Linux
  (run `46870754508`): `ModuleNotFoundError: No module named 'filecmp'` in the frozen worker.
  PyInstaller bundles only standard modules the analysed worker code imports; `scripts/` ship as
  data, and the system Python used by the unit tests has every module. Fixed in `278dca1`
  (`_same_bytes`); every other import of `order1886_mods.py` is already bundled.
- **rc3** built by the official workflows: Windows run `46873162367` (workflow_dispatch,
  `package_version=v0.2.67-rc3`), Linux run `46873164260` (push of `release/v0.2.67`). No tag, no
  release. Artifacts (outside git): `out/i76/candidate/order1886-win-zip/order1886-win-x86_64-v0.2.67-rc3.zip`
  (199,459,625 bytes), `out/i76/candidate/order1886-go-linux-package/order1886-linux-x86_64.tar.gz`
  (186,993,436 bytes).

| Check | Result | Class |
| --- | --- | --- |
| Checksums | match | PACKAGE-VERIFIED |
| Windows: 669 files, every manifest hash, revision `278dca1`, `source_dirty: false`; no path a released updater (`packagePath`) refuses; worker carries the final `order1886_mods.py` | yes | PACKAGE-VERIFIED |
| Linux: 445 files (the release run adds the FSR 4 bundle), revision `278dca1`, `recomplauncher.json` listed, final code; portable smoke (worker protocol included) | passed | PACKAGE-VERIFIED |
| In-place update on Linux: v0.2.66 package (the `-go-preview.1` tarball, same code as stable v0.2.66) + disposable save + one-file mod, then rc3 extracted over it, two plays | v0.2.66 mirror (16,754 files) checked and removed; v2 overlay mounted, then reused; 298 opens / 1,156,531,627 bytes / 0 not found in all runs; exit 0; settings and every save file kept; F1 enabled | RUNTIME-VERIFIED (Linux) |
| Same install started as RecompLauncher does | exit 0, same v2 overlay, F1 enabled | RUNTIME-VERIFIED (Linux) |
| Original dump inventory | unchanged (`a065…ce5`), 0 files modified | RUNTIME-VERIFIED |

Updater compatibility: the Windows package keeps the archive contract (same top-level files, no
`recomplauncher.json`; the tag workflow adds that only to the versioned zip) and the launcher-go
updater code is unchanged since v0.2.66. Staging by an installed launcher needs a published
release (it reads GitHub releases): **not yet tried**. A `v0.2.67-go-preview.N` pre-release would
reach only Preview-channel launchers and allow it.

## Native Windows validation (GitHub Actions `windows-latest`)

Windows Server 2025 (10.0.26100), NTFS `C:` and `D:`, plus a 64 MB NTFS VHD (`R:`) and a 512 MB
exFAT VHD (`X:`) attached with `diskpart`; CPython 3.13.17 (the packaging version line). Synthetic
game folders only (83 files, 80 MB, names with spaces, `ü` and `日本`). The runner account is an
administrator, so symbolic links work there; the "no symbolic links" cases patch `os.symlink` to
fail with `ERROR_PRIVILEGE_NOT_HELD` (1314), as on Windows without Developer Mode. Branch-only
workflow `ci/issue-76-windows-validation` (`.github/issue76/validate_windows.py`), never part of a
release. Run `46880043657` (code `9933ed5`); the result lines are quoted from its log.

| Case | Result |
| --- | --- |
| Unit tests (`test_order1886_mods`, `test_order1886_recomplauncher`) | 34 OK, 1 skipped (planted symlink). The first run failed five tests on fixture paths (`TEMP` = `C:\Users\RUNNER~1`, an 8.3 name; four tests predate #76); fixtures now resolve their roots (`9933ed5`), no product change |
| Same NTFS volume, writable | 3 folder junctions (`IO_REPARSE_TAG_MOUNT_POINT`), 21 hard links, 1 copy (the replacement); 0.0 MB used; reused on the next build; removed with the originals' bytes, modes and read-only attributes unchanged |
| Same volume, read-only originals, no symbolic links | 3 junctions; 21 files copied ("because the original files are read-only"), 19.0 MB used; otherwise as above |
| Game on `C:`, installation on `D:`, no symbolic links | junctions across volumes; 21 files copied ("The system cannot move the file to a different disk drive"), 19.0 MB; otherwise as above |
| Installation on exFAT, no symbolic links | no junctions possible: every file shared one by one, all copied (82 + the replacement), 79.6 MB, after the free-space check; reads, reuse, removal and originals as above |
| Reading through junctions | Python (CreateFileW) and `certutil -hashfile` read files through every junction with the original hashes. The first run's `powershell Get-FileHash` call exited 1 without captured output; the second run used `certutil` first, so PowerShell's result there was not recorded |
| Insufficient space (64 MB volume, copies needed) | stopped with the size and reason, no partial overlay, no space used, originals unchanged. Its message read "21 game files (0.0 GB) ... only 0.1 GB is free"; sizes under 1 GB now print in MB and the 256 MB kept free is named (`fdbaa42`) |
| Migration of overlays built natively by the v0.2.66 code | hard-link mirror: removed, 0 MB; mirror with copies of read-only originals: removed, 79.0 MB freed; originals unchanged; an old overlay with a file of its own kept, with the reason logged |
| Planted junction from the overlay into the game | overlay removed, nothing behind the junction touched |
| Updater: v0.2.66's own launcher as the helper applies the rc3 updater package to a v0.2.66 installation (versioned zip, so `recomplauncher.json` present) with disposable player data and a v0.2.66 overlay folder (`TestPackagedHelperBinaryApplies`, existing e2e test, unchanged) | PASS: phase `applied`, every player file byte-identical, rollback restores the installation |

This is native Windows for the file-system and updater behaviour. It is **not** a run of the
game: the runner has no GPU, so the runtime reading assets through junctions, F1 and gameplay on
Windows were not exercised.

## Xbox and keyboard prompts (Linux, real game)

On a disposable btrfs reflink copy of the CUSA00785 dump (0 MB used) with its 1.02 update merged
by `scripts/order1886_merge_update.py --apply` (the original dump untouched), this branch's
backend with the v0.2.66 runtime, 60 s from start to the quit path:

| Prompts | Built | Overlay | Runtime |
| --- | --- | --- | --- |
| Xbox | 131 bitmaps | 2 replaced files; 12 folder links, 424 hard links | exit 0; 253 opens, 868,838,469 bytes, 0 not found |
| Keyboard and mouse | 185 bitmaps | 4 replaced files; 12 folder links, 422 hard links | exit 0; 253 opens, 868,838,469 bytes, 0 not found |

## Final candidate rc4 (`fdbaa42`, branch `release/v0.2.67`)

`fdbaa42` changed only message wording after rc3 (`_size`), so rc4 was built and every check
repeated on it. Windows run `46880473801` (workflow_dispatch, `v0.2.67-rc4`), Linux run
`46880475988`. Artifacts outside git: `out/i76/candidate/order1886-win-zip/order1886-win-x86_64-v0.2.67-rc4.zip`
(199,458,493 bytes), `out/i76/candidate/order1886-go-linux-package/order1886-linux-x86_64.tar.gz`
(186,996,055 bytes).

| Check | Result | Class |
| --- | --- | --- |
| Checksums; Windows 669 files, every manifest hash, revision `fdbaa42`, `source_dirty: false`, no path a released updater refuses, no `filecmp`; Linux 445 files, revision `fdbaa42`, profile listed; official smoke on both | pass | PACKAGE-VERIFIED |
| Native Windows (`windows-latest`, run `46883725840` on `fdbaa42` + the validation script): 34 unit tests; 72 PASS lines, all scenarios of the table above; space error now "has to copy 21 game files (20 MB) ... leaves 268 MB free on the drive, but only 54 MB is free in R:\state" | ALL PASS | native Windows (file system, no game) |
| Native Windows: v0.2.66's launcher as the helper applies the **rc4** updater package to a v0.2.66 installation with disposable player data; rollback | PASS | native Windows |
| Linux in-place update v0.2.66 → rc4 with a mod (`out/i76/upgrade-result-rc4.txt`) | ALL PASS (mirror removed, v2 mounted and reused, saves/settings kept, F1 enabled, 298 opens / 0 not found) | RUNTIME-VERIFIED (Linux) |
| Original dump inventory | unchanged, 0 files modified | RUNTIME-VERIFIED |

## Release status

Not tagged, not published (no `v0.2.67*` tag, no pre-release). Blockers for the stable release:

1. **The game on Windows**: the runtime reading assets through junctions, with mods and with
   Xbox/keyboard prompts, has not run on Windows (the CI runner has no GPU). PENDING.
2. **F1 by hand** on the candidate (open/close, live settings, input after closing, persistence,
   closing with the menu open). PENDING (developer).
3. **RecompLauncher application** install and play. PENDING (developer); unchanged since v0.2.66.

The in-app update path from v0.2.66 is covered without publishing: the installed launcher's own
helper applied the candidate's updater package natively on Windows. Release discovery (which
release the launcher offers) is unchanged code and was verified live for v0.2.66.

## Published: v0.2.67 (2 December 2026)

Published on the owner's explicit authorization, with the blockers above accepted and listed in
the release notes.

- Release: https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.67
  (Stable, Latest). Tag `v0.2.67` (annotated, DivinusX) on `0324783`; code identical to `fdbaa42`
  (rc4), only documentation after it. Release workflow run `46884995402`: windows/build,
  linux/package, publish succeeded.

| Asset | Size | SHA-256 |
| --- | --- | --- |
| `order1886-win-x86_64-v0.2.67.zip` | 199,462,349 | `e8f7e43fe481c56be5b95c4f3e25bac4fb6aad1d36ecc771ff291d55af2764fc` |
| `order1886-go-windows.zip` | 199,459,535 | `97006852c9294d93a0c174fd261921c7ef4870e9070dd4588d939c172d868d4c` |
| `order1886-linux-x86_64-v0.2.67.tar.gz` | 201,318,917 | `0206bed38bb0aa709b8ee71cdc892162b3c8f3255cdee73ec015a91527629346` |
| `release-verification.json` | 2,784 | `6f8f4e76dd46b384db86a5f7a6a8738c8b9b0dc08c594c6fe3004b5a2fe27417` |

| Check on the published files | Result |
| --- | --- |
| Each asset against its `.sha256` and GitHub's digest | match |
| Versioned Windows zip = updater zip + `recomplauncher.json`, other files byte-identical; updater zip has no path a released updater refuses | yes |
| Windows: 669 files, every manifest hash, revision `0324783`, `source_dirty: false`, runtime + FSR 3.1/4 + DLSS; worker carries the #76 code | yes |
| Linux: profile listed, executables, FSR 4 bundle, same revision; portable smoke | passed (`source_dirty: true` as in every Linux package since v0.2.65) |
| Co-op strings in `libps4gpu.so` and both runtimes | none |
| Installed-launcher updater code (unchanged since v0.2.66), Windows build under Wine, live: Stable and Preview channels | both select `v0.2.67`, download and stage 669 files, revision `0324783` |
| GitHub `releases/latest` | `v0.2.67` |

Still not verified (accepted for publication): the game on Windows reading through junctions,
F1 by hand on this build, the RecompLauncher application.
