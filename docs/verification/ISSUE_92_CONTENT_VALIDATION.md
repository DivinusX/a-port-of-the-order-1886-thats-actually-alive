# Issue #92 — content identity and exit code 3

## Scope and baseline

Dedicated branch `fix/issue-92-content-validation`, isolated from the released production worktree and all unrelated development. Baseline: `53a7974a25dbb8899261546d9dbefea455991565`; latest stable checked is v0.2.68, tagged source `4ed5fadf880d5ac919fd88f2ccb1143be790213f`. No release/tag changes are part of this task.

## Reporter evidence, not a crash diagnosis

[Issue #92](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/92) supplies a launcher log. The explicitly selected directory is named CUSA00785, but the logged metadata is TITLE `The Knight's Endurance DLC`, TITLE_ID `CUSA00035`, APP_VER absent and VERSION `01.00`. Both title IDs are supported base-game editions; neither the directory name nor TITLE alone establishes content type. CATEGORY and CONTENT_ID were not printed in the supplied log and have not been obtained from the reporter.

The runtime hash is `eb21aec617b18550b6e661999c6665ecdf9c8317da5fcac4aacbebfccd672470`. The backend reused a prepared image, built keyboard prompts and a linked overlay, reported no independently configured DLC, started the runtime, then returned exit 3. The fatal runtime details are not in this launcher log. The matching `20261203T044120.417202Z-boot.log` and `last-run.json` remain required; no renderer/CPU/crash cause is inferred from this exit code.

Raw reporter evidence stays outside tracked source. Personal installation paths, game assets, executables and saves are not included here.

## Confirmed source-level validation defect

`order1886.inspect_game` reads exactly the selected root's `sce_sys/param.sfo`, not a recursive/nested SFO search. Before this correction it checked required-file existence, membership of TITLE_ID in the six supported editions, and `_data`/`archivemap.bin`. It did not check CATEGORY or consistency of CONTENT_ID. Consequently, add-on metadata with a supported title ID can pass as a base game when executable/modules/data are present. This is a validation defect independently of the reporter's unknown exit-3 cause.

The common launcher preflight, Python worker readiness/start and backend/direct-play path already converge on `inspect_game`. `prepare_game` calls it before checking the cached image. Existing prepared identity includes the selected root path, root SFO/executable/modules hashes, preparation tools/options and the prepared output hash. Cache reuse does not prove metadata is base-game metadata; a consistently misclassified installation can have a consistently keyed cache. No missing SFO fingerprint or shader-cache defect has been demonstrated.

Hypotheses: overwritten root metadata or incorrectly combined base/update/DLC remain plausible but unconfirmed. A nested-SFO selection bug is not supported by the production selection code. Stale prepared identity is not established by the supplied log. Title-ID-only content classification is confirmed in source.

## Format and compatibility constraints

[OpenOrbis LibOrbisPkg ParamSfo](https://github.com/OpenOrbis/LibOrbisPkg/blob/master/LibOrbisPkg/SFO/ParamSfo.cs) defines structured PSF text/integer entries and distinct default `gd` application and `ac` add-on metadata; its add-on default omits APP_VER. The existing runtime DLC scanner accepts CATEGORY `ac` (or an absent category with a usable CONTENT_ID), derives its entitlement label from the final 16 CONTENT_ID characters, and does not impose a same-title-ID restriction. This behavior must remain unchanged.

The locally available, already merged CUSA00785 installation has CATEGORY `gp`, APP_VER `01.02`, VERSION `01.00` and a matching embedded title ID in CONTENT_ID. Complete merged installations must remain accepted; update metadata by itself is not a complete playable installation. Missing APP_VER alone is not treated as proof of DLC. Optional-field handling must not fabricate metadata or rewrite original files.

No changes to renderer synchronization, F1, updater, overlay materialization or independent Issue #77 development are justified by the current evidence.

## Final verification (local)

### Regression suites (after the correction, `21a3ead`/`6a15773`)

- Focused run (content validation, backend, native content, worker/protocol, RecompLauncher,
  mods/overlays, menu settings, run report): **142 tests, 0 failures, 0 errors, 2 skips.**
  Skips: the Windows case-insensitive path case (native Windows volume unavailable here) and
  the actual-order native SFO case (fixture path not present in this worktree). The documented
  baseline-broken cache fixture was excluded, not weakened.
- Negative control against the isolated original code (`53a7974`): the two key regression methods
  produce **4 genuine subtest failures, all `AssertionError: ValueError not raised`** — the DLC
  root and the three invalid-metadata cache-reuse cases were accepted. The corrected versions
  pass. Evidence: `negative-control.log`, `final-focused-tests.log` in the evidence directory.
- Actual CLI preflight: `python order1886.py --game-dir <synthetic ac root>` exits 2 with the
  explicit "contains DLC metadata (CATEGORY ac …)" message before preparation; no `prepared/`
  directory is created (`cli-invalid-preflight.json`).

### Runtime verification on the actual merged installation

Using the published v0.2.68 package runtime with the corrected launcher, against the real local
merged CUSA00785 installation (CATEGORY `gp`, APP_VER 01.02):

- The new validation accepted the merged installation; the run reused the existing prepared
  image ("Prepared image verified; reusing cached image.") and exited 0 with no device loss.
- F1 smoke (screenshots retained): Graphics and Mods tabs, FPS counter toggle, F9, input capture
  while open, pause menu and resume after closing. Changing the FPS counter to Off and exiting
  with F1 open persisted `show_fps=0`; a direct restart of the actual saved `runtime.ini`
  showed FPS counter Off in the menu, exit 0.
- Original-file integrity: `eboot.bin`, root SFO and both module hashes still match the
  pre-run prepared fingerprints; all preparation-tool hashes are unchanged
  (`original-source-integrity.json`). Overlay unit tests passed unchanged.

### Preserved compatibility

- All six regional title IDs, renamed/mixed-case folders and localized TITLE strings remain
  accepted (synthetic tests); the actual CUSA00785 installation runs.
- Complete merged `gp` installations are accepted; update-only/incomplete `gp` selections are
  rejected with a merge-oriented message. A `gd` base without APP_VER remains accepted.
- Independently configured DLC is unchanged: native cross-edition and missing-CATEGORY add-on
  mounting tests pass; `--addcont` command semantics are covered.
- Prepared-image cache reuse and invalidation behave as before; no fingerprint or shader-cache
  ABI change (parser and editions modules untouched).
- RecompLauncher unit tests and the 12 stable-discovery/transaction updater contracts pass
  (62 test/subtest results, no skips).
- Experimental multiplayer isolation: the branch diff touches only `order1886.py`, four test
  files and two documents. The `order1886-engine` and `feat/issue-77-separate-update-folder`
  worktrees are unmodified; policy B remains at `04e7347`.

### Not established

- **The reporter's exit code 3 cause.** Exit 3 has multiple emitters (Windows fatal-exception
  path and guest-requested statuses); the matching boot log and `last-run.json` are required
  before any claim. The content-validation correction is not released and is not claimed to
  fix their crash.
- Native Windows case-insensitive path behavior and native Windows gameplay remain untested
  locally.
- GitHub posting is blocked in this environment: the managed browser is signed out and no
  authenticated relay/CDP session or API credential is available. The verified follow-up is
  preserved ready-to-post in `ISSUE_92_GITHUB_RESPONSE.md`; nothing was claimed as posted.

Raw reporter evidence, logs, screenshots and integrity records stay in
`~/Projects/order1886-issue92-evidence/`, outside tracked source. No proprietary game files,
saves or credentials are committed.
