# Issue #40 — Infinite chapter loading

## Scope and baseline (2026-12-04)

Investigation branch: `fix/issue-40-infinite-chapter-loading`, dedicated worktree
`~/Projects/order1886-issue40-loading`. Latest public release verified through GitHub:
[v0.2.70](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.70),
published 2026-12-04 04:05:53 UTC, stable/non-prerelease. Annotated tag peels to
`69bc506684d8ac8464ffc9d9ba31ca761fd6b769`; `c00c400` is subsequent publication documentation,
not the published runtime source. Branch starts at the exact tag, not divergent main.
All existing worktrees were inspected non-destructively. Existing untracked `build.log`
in the v63 recovery tree and `launcher-go/build/entry/` in Issue #77 remain untouched.
No AGENTS.md or PHASE2_STATUS.md is tracked in this production source. CHANGES.md is on
the separate public-documentation lineage; its v0.2.70/v0.2.69 entries were read without merging it.

Local machine: Ryzen 9 9900X, CachyOS Linux 7.3.7, RX 9070 XT (RADV GFX1201).
Reporter: kevnician, Linux/RTX 5070 Ti, CUSA00076 APP_VER 01.02. Local game is CUSA00785
APP_VER 01.02, INSTALL_DIR_SAVEDATA CUSA00035. Reporter checkpoint has **not** been supplied.
Raw issue/upstream evidence and all private artifacts live outside source:
`~/Projects/order1886-issue40-evidence/`.

## Reporter evidence (not a local reproduction)

Read the complete issue and comments, including
[Nov30 report](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/40#issuecomment-7272393641)
and [latest reproduction](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/issues/40#issuecomment-7369015725).
Chapter I, Elementary, My Dear Perceval: after cutscene/autosave, transition never completes.
Affected Nov30 00:22:06 checkpoint subsequently hangs on Continue. Earlier Ever Watchful
checkpoint worked on v0.2.63. Reproduced at 30 FPS, async shaders on, anisotropy 1.
Latest log: read-only Playthrough00 mount line 1981; first empty error line 2027;
MsgDialog progress opens line 30029. Thus error flood **precedes** dialog opening.
202,018,621 errors and 4.6 GB reported; no device loss, compilation failure, fatal archive
failure or PrEfIxArchive text. F1/F9 and spinner remain active. These observations do not
establish a shader, dialog, GPU or particular synchronization cause.

## First-error emitter — STATIC-VERIFIED

Ghidra analysis of the local unmodified extracted eboot ELF, SHA256
`6dc44b3c959cc2ad5444bd50da56119b2faa32b52ba669c953f14a46dbb3da60`:

- String `\nEncountered an error:` at ELF virtual address/RVA `0x149dedf`.
- Its direct cross-reference is inside unnamed guest function `FUN_007f61f0`
  (`0x7f61f0`–`0x7f64eb`), not the shader-recompiler logger.
- Function ignores error handles 0 and -1; for other handles, severity bit 8 prints
  the prefix via `FUN_008062c0` / `FUN_00806380`, then dispatches through an error
  object's virtual methods. Static callers span multiple guest functions.
- Nearby `PrEfIxArchive Error:` string alone does not prove this is an archive failure.
- Actual *failing runtime caller*, error handle, thread and preceding host operation
  remain unconfirmed until the error is observed dynamically. Addresses above apply
  only to this identified ELF, not assumed to every edition.

## Release boundaries

No v0.2.71 publication, tag, PR or issue closure authorized. Preserve v0.2.70 shadows,
bidirectional host-copy publication, shader precompile/replay policy, content validation,
F1, saves, mods and launcher/updater behavior. Independent Issue #77, Policy B, recovery
and multiplayer branches are excluded. No save repair or guest-instruction bypass.
