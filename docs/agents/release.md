# Releasing the Go launcher

A release publishes two packages from one commit of `main`: the Windows zip (which the launcher's
own updater installs) and the Linux tarball. Both must come from the same source revision, and
the release must carry a receipt the updater can verify. Preview 9 (`docs/verification/2026-10-21-preview9-release.md`)
is the worked example; every step below exists because skipping it once broke a release.

## Tag and channel

- Stable: `vX.Y.Z`. Preview: `vX.Y.Z-go-preview.N`, published as a GitHub pre-release. The updater
  (`launcher-go/internal/updates/release.go`) ignores any other tag form, and its stable channel
  skips preview tags.
- Set `productVersion` in `launcher-go/wails.json` to `X.Y.Z` in the release branch.

## 1. Release branch

1. Branch `release/<tag>` from the current `origin/main`. Only release documentation, version and
   packaging fixes go on it; land it through a pull request like any other change.
2. `bash build.sh --test` and `python -m unittest discover -s tests` must pass on the branch.

## 2. Windows package

1. Build from an LF clone, not a worktree of the CRLF main checkout:
   `git clone -c core.autocrlf=false <repo> <dir>` and check out the release commit. In a CRLF
   checkout the Wails build rewrites `launcher-go/go.mod`, git reports it modified, the manifest
   says `source_dirty: true`, and the updater refuses the package.
2. In the clone: `ORDER1886_LTO=ON ORDER1886_PGO=use bash build.sh --test`, then from Git Bash (not the MSYS2 shell, whose git sees the tree
   as dirty) `powershell -File packaging/windows/order1886-go-build.ps1 -Runtime out/order1886-runtime.exe`.
3. Run `packaging/windows/order1886-go-smoke.py` on the package.
4. Check `bin/runtime-build.json` in the zip: `source_dirty` is `false` and `source_revision` is the
   release commit.

## 3. Linux package

1. Run the `order1886-go-linux-package` workflow on the release branch
   (`gh workflow run order1886-go-linux-package.yml -R JulioCacko/The-Order-1886_pc --ref <branch>`),
   download its artifact, and note the run id.
2. Its smoke test checks that every bundled library loads from `bin/gpu` without
   `LD_LIBRARY_PATH`. Also extract it on a clean distribution (WSL Ubuntu) and run `ldd` on the
   runtime and the launcher.

## 4. Receipt

```sh
python packaging/order1886_release_receipt.py --tag <tag> \
  --windows <dir>/order1886-go-windows.zip --linux <dir>/order1886-linux-x86_64.tar.gz \
  --workflow-run <run id> --check native_tests="56 pass" --check ... --out <dir>/release-verification.json
```

The script refuses a dirty build, mismatched revisions and a tag the updater would not accept.
Write a `<asset>.sha256` file next to each package.

## 5. Proof

- Play the packaged Windows runtime, not a development build: `tools/order1886_step1_evidence.py
  --runtime <package>/bin/order1886-runtime.exe` with a copied save. Record FPS and p50/p99 frame
  times, and take window shots (game client area only, never the desktop).
- Linux under WSL has only software Vulkan: show that it starts and reaches the title menu, and say
  that gameplay on Linux was not run.
- Write `docs/verification/<date>-<tag>-release.md`: artifacts with sizes and SHA-256, checks,
  proof, fixes made during the release, and what was not covered.

## 6. Publish

1. **Documentation gate (mandatory).** Every new stable release must update the README.md
   Release history table, CHANGES.md, and relevant release documentation. A release must not be
   considered complete until its public documentation accurately reflects the published version:
   newest release first in the table, actual publication date, concise summary, issue numbers,
   a working link to the release notes, and supported platforms. Verify every release link
   resolves. Never advertise unreleased work.
2. `gh release create <tag> --target <release commit> --title ... --notes-file ...` with
   `order1886-go-windows.zip`, `order1886-linux-x86_64.tar.gz`, both `.sha256` files,
   `release-verification.json`, `QUICKSTART.txt` and `README-Order1886.txt`. Add `--prerelease`
   only for preview tags.
3. Confirm the updater accepts it:
   `go test -tags live ./internal/updates -run TestPublishedPreviewStages -count=1 -v` in
   `launcher-go` (it stages the newest published package exactly as the launcher does).
4. Update the README's download section and screenshots in the release pull request.

## Approval gate (`order1886-release.yml`)

A tag push builds both packages and **stages a draft release**. The `publish` job waits on the
`release` environment and promotes the draft only after the owner approves it. It rebuilds nothing.
Before promoting, it re-checks the draft against the digests the staging job recorded, and checks:
- the tag commit;
- the receipt: source revision and `order1886-update-2`;
- both Windows manifests, and that `recomplauncher.json` is only in the versioned zip;
- the Linux manifest.

Rejecting, cancelling or any failed check leaves the draft unpublished.

**One-time repository setup (owner):** create the environment `release` under Settings →
Environments:
- **Required reviewers:** the owner.
- **Prevent self-review:** off. The sole owner both pushes the tag and approves.
- **Allow administrators to bypass configured protection rules:** **off**. Otherwise the gate can be forced.
- **Deployment branches and tags:** selected tags, pattern `v*`.

Without the environment, GitHub creates an unprotected one on first use. **Never push a release tag
before the environment exists with these settings.**

**Approving:**
- Approve only after downloading the draft's assets and checking them against the dry run.
- Approve in the GitHub web UI as the owner. An agent holding the owner's token can approve through the
  API, so agents must never approve a pending deployment.

**Older tag workflows:** release branches before v0.2.76 carry the old, ungated
`order1886-release.yml`. A `v*` tag pushed on one of those commits would publish without the
gate. A tag ruleset restricting who may create `v*` tags closes that path.

## RecompLauncher profile (#85)

`recomplauncher.json` (repository root) must reach players in the packages RecompLauncher installs:
the versioned Windows zip `order1886-win-x86_64-<tag>.zip` and the Linux tarball (it picks those
names over `order1886-go-windows.zip`). The Linux packager copies it and the smoke requires it. The
tag workflow (`order1886-release.yml`, "Windows assets") adds it to the versioned Windows zip only:
`order1886-go-windows.zip`, the in-app updater's archive, must stay without it, because every
released updater refuses a top-level file it does not own (`internal/updates/archive.go`
`packagePath`). A manual release has to do the same. Keep the profile's settings in step with
`launcher/order1886_options.py`; `tests/test_order1886_recomplauncher.py` fails when they drift.
