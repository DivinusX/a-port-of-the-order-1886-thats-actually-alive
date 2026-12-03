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
