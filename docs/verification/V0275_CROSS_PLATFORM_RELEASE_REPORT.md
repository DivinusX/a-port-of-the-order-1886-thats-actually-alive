# v0.2.75 Cross-Platform Release Report

**Published:** 2026-12-09 21:43:40 UTC —
<https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/tag/v0.2.75>
(public, not a draft, not a pre-release, marked **Latest**; page answers HTTP 200 anonymously).

**Tag:** `v0.2.75` (annotated `9ee741a`) → commit **`a3b27d4`** on `release/v0.2.75`, the commit that
carries the completed Linux validation. Both platform packages were built by
[release run 48408337634](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/48408337634)
(21:22–21:43 UTC; jobs `plan`, `windows / build`, `linux / package`, `publish` all success). No
`docs/releases/v0.2.75.platforms` file: the workflow built and required both platforms; the publish
job verified every asset with `sha256sum -c` while the release was still a draft.

## Assets (downloaded anonymously and re-verified)

| Asset | Bytes | SHA-256 |
|---|---|---|
| `order1886-go-windows.zip` (in-app updater archive) | 194,916,818 | `b5b0d8097e97cd432a6c9a788b102b6753b4dddec591e34fdb523c825dcaa238` |
| `order1886-win-x86_64-v0.2.75.zip` (versioned, RecompLauncher) | 194,919,632 | `92de75194d6aba0edffee744272eec701a770306c0ad60940ef97e1552c9b789` |
| `order1886-linux-x86_64-v0.2.75.tar.gz` | 201,757,849 | `01576e531d3543dbb3269d04fdf226e8947dbaf490471a7c173fe43d607875fe` |
| three `.sha256` files, `release-verification.json` | — | `sha256sum -c` OK for all three packages |

## Single-source identity

- `release-verification.json`: `source_revision` `a3b27d4…` for the Windows archive, its runtime
  build and the Linux tarball; `source_dirty: false`; `update_abi` `order1886-update-2`;
  `platforms: [windows, linux]`; Windows `source_files_sha256` `5bb888f2…` — the same value as the
  Windows-validated candidate (`b20b84b`, W1/W2), so the Windows native sources are byte-identical
  to what was validated on the RTX 5050.
- Linux package manifest: `source_revision` `a3b27d4…`, `source_dirty: false`, `linux-x86_64`.
  The CI runtime ELF (`688b09eb…`) differs from the local CachyOS build (`aac9f823…`) only because
  of the build host and path; both are built from the same native trees.
- Changes after the Windows-validated `b20b84b`: documentation, and `619cfd2` (Linux packager only).

## Archive inspection

- **Windows** (both ZIPs): 671 / 672 members, 0 backslash paths, manifest and
  `bin/runtime-build.json` at `a3b27d4` clean, `The Order 1886.exe` `ProductVersion` 0.2.75, FSR 4
  bundle 285 files; `recomplauncher.json` only in the versioned ZIP (the updater archive must not
  carry it). No game, save, credential, Royal Archives or multiplayer content.
- **Linux**: 857 entries, entry points and libraries executable, FSR 4 bundle 285 files (injected by the release
  step), `recomplauncher.json` present; no game, save, credential, Royal Archives or multiplayer
  content.

## Post-publication checks (CachyOS, RX 9070 XT)

- **Portable smoke on the published tarball** (`packaging/linux/order1886-go-smoke.py`, fresh
  extraction): PASS — manifest and hashes, ELF entry points, missing-WebKitGTK report, update ABI,
  Unicode relocation, restricted PATH, worker protocol, update preflight.
- **Play smoke of the published Linux package** (fresh extraction, reflinked game folder, copied
  saves, packaged worker, headless gamescope): runtime `7d368b75…` (the package's wrapper) started,
  title screen, F1 opened and closed, overlay reports "Radeon RX 9070 XT", clean stop, 0 device-loss
  or `VK_ERROR` lines.
- **Windows update availability**: `TestPublishedPreviewStages` compiled **for Windows** and run
  under Wine: PASS — v0.2.75 found, downloaded, size matches the receipt, staged 670 files from
  `a3b27d4`. The same test built for Linux fails with `path is not package-owned: "Play The Order
  1886.exe"` because `pkgpath.Play()` is the Linux name there; that is the test host, not the
  package (the Linux updater is disabled by design).
- **Linux metadata**: the Linux in-app updater stays disabled (`updaterPlatformSupported`); release
  notes, CHANGES and README document the tarball upgrade, verified locally from v0.2.74.

## Documentation gate

- On the tag: `docs/releases/v0.2.75.md` (release body), `CHANGES.md`, README "What's new".
- `main`'s README Release history table and `CHANGES.md` stop at v0.2.72 (v0.2.73 and v0.2.74 were
  published from release branches, like this one). A docs-only pull request to `main` adds the
  v0.2.73, v0.2.74 and v0.2.75 rows and entries; per repository rules the owner merges it.

## Not covered

- Live Windows GPU fault injection; Windows gameplay on the CI-built package (Windows evidence is
  the RTX 5050 W1/W2 runs on byte-identical native sources).
- FSR 4 on RADV in a run (the provider enables only when selected; not selected in these runs).
