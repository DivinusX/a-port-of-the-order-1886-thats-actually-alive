# NM-7 — v0.2.77 native Windows qualification

**Target:** Lenovo LOQ, Windows x64, RTX 5050 Laptop GPU. **State:** authorized for private qualification; native build and owner test pending. Not a release authorization. No Wine, no headless gameplay, no production paths or existing install updates.

## Build the exact candidate

Candidate `53efcee2af9e2ab134239325774eb172275d97aa`, tree `813be7dbbcc21f943f9fd4ec6dbf2da07a59eddf`, directly descended from published v0.2.76 (`77321152650e4ee0d4f1a6cf354361377f75cb23`). Use the same revision as the Linux build, not the later qualification documentation commit. The GitHub Windows workflow can build only a GitHub-visible ref; neither this SHA nor a v0.2.77 ref was published. Run the following on a separate native Windows build machine or an isolated Windows build checkout. Do not push a branch or create a tag to obtain a package without authorization.

1. Transfer `order1886-v0.2.77-source.bundle` and its `.sha256` from `$E/nm6/v0277.ugdTyp/windows-handoff/`. Compare `Get-FileHash -Algorithm SHA256` to `98589eed386f405aadfaab17a98919be993a77e8dc2b439d2995b79e251972dc`. In a new directory, from PowerShell:
   ```powershell
   $Bundle = (Resolve-Path .\order1886-v0.2.77-source.bundle).Path
   $Source = '53efcee2af9e2ab134239325774eb172275d97aa'
   $Tree = '813be7dbbcc21f943f9fd4ec6dbf2da07a59eddf'
   git -c core.longpaths=true clone -c core.autocrlf=false -c core.longpaths=true --branch release/v0.2.76 https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive.git v0277-nm7-src
   Set-Location v0277-nm7-src
   git bundle verify $Bundle
   if ($LASTEXITCODE) { throw 'Invalid source bundle' }
   git fetch --no-tags $Bundle refs/heads/research/native-pc-mouse
   if ($LASTEXITCODE) { throw 'Cannot import candidate source' }
   git switch --detach $Source
   if ((git rev-parse HEAD) -ne $Source -or (git rev-parse 'HEAD^{tree}') -ne $Tree) { throw 'Wrong source' }
   git submodule update --init --recursive -- gpu/third_party/imgui gpu/third_party/magic_enum gpu/third_party/miniz gpu/third_party/xbyak third_party/LibAtrac9 gpu/third_party/fsr-vulkan
   if ($LASTEXITCODE -or (git status --porcelain)) { throw 'Incomplete or dirty checkout' }
   ```
2. Use the [`windows-2025` package recipe](../../../.github/workflows/order1886-go-package.yml) and the [native input workflow](../../../.github/workflows/order1886-input-regressions.yml) as the toolchain contract: MSYS2 CLANG64 with listed dependencies, MSVC Developer PowerShell, Go from `launcher-go/go.mod`, Node 22 and native Python 3.13. In the checkout's CLANG64 shell, run `ORDER1886_LTO=ON ORDER1886_PGO=off bash build.sh --test` and require `LTO requested ON, effective ON`; run `CC=clang CXX=clang++ bash tests/run_input_regressions.sh`. Keep logs and `pacman -Q`. The latter tests the Microsoft x64 host ABI. Run the workflow's focused Python patterns plus launcher Controls, F1 persistence, setting plumbing and SDL input inventory. `test_order1886_input.py` looks for `out/gpu/pad-map-test.exe`; if missing, copy `out/input-regressions/pad-map-test.exe` there before running it with CLANG64 DLLs on PATH.
3. Follow the Windows workflow's **Stage FSR 4** and **Build DLSS bridge** steps. The pinned v0.2.56 Linux asset used for FSR 4 has SHA-256 `c724a8b521529804bc56052328ec99dc62d1a5ad97bd1128a68e99e4b867227e` and 285 provider assets. Preserve the official DLSS DLLs/licence and FSR 3.1 fallback. In native PowerShell, run `./packaging/windows/order1886-go-build.ps1 -Runtime ./out/order1886-runtime.exe -DependencyRoot C:/msys64/clang64/bin -Python python -Fsr4Assets out/fsr4-assets -PackageVersion v0.2.77` (substitute the installed CLANG64 and Python paths). The builder runs portable smoke with no game. Require package and runtime manifests to agree on the candidate SHA, `source_dirty: false`, `order1886-update-2` / `order1886-native-1`; check `(Get-Item '.../The Order 1886.exe').VersionInfo.ProductVersion` resolves to `0.2.77` (Windows resource may append `.0`). Run `go test ./...` from `launcher-go` on Windows. Save ZIP and generated SHA-256, package manifest, build receipt and version info.
4. Copy the raw ZIP to `order1886-go-windows.zip`; never add `recomplauncher.json` to that archive. Follow the [release workflow](../../../.github/workflows/order1886-release.yml) to add it only to the separate versioned ZIP and checksum both. Generate the paired receipt with `packaging/order1886_release_receipt.py --tag v0.2.77 --windows <raw-updater-zip> --linux <exact-linux-tarball> --workflow-run <actual-run-or-local-NM7> --out <new-evidence-dir>/release-verification.json`. Recheck ZIP contents and hashes: no `user/`, prepared game, game/update dumps, saves, credentials or copied production settings.
5. Test the real v0.2.76 forward update without touching an installed game: download [the exact updater ZIP](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/download/v0.2.76/order1886-go-windows.zip), require SHA-256 `26836c94859f8eaaf8df5fc165ebdeec9e91700172c7a216df3d4571f85c13`, unzip into a disposable directory, and run native `python .github/issue91/validate_windows_update.py --old '<disposable old root>/The Order 1886' --candidate <raw-updater-zip> --work <new-e2e-dir> --evidence <new-evidence-dir> --source-revision $Source`. The script seeds synthetic player data in `--old`. Its final message still names v0.2.67; record the actual v0.2.76 old ZIP and launcher hashes. This checks staging, apply, overlays/player bytes and rollback, not live GitHub discovery. Never run this test against production. Repeat official CI on the same SHA only if separately authorized; the publication workflow also checks the older helper contract.

## Owner smoke (10–15 minutes, after native package gates pass)

Verify the handed-off ZIP checksum and extract to a new folder owned by the current user. Start `The Order 1886.exe` from that copy. Use a verified **copy** of the supported game/update paths, with separate writable `user/order1886` and a disposable save that can access a chapter list and a normal rifle encounter. Do not point writable state at the production install. Use a physical controller and mouse; disconnect other/virtual controllers. Leave graphics at the normal working configuration and record driver and display mode. Log each item as PASS, FAIL, or NOT TESTED with details; do not replace a skipped step with a pass.

| # | Step | Expected |
|---|---|---|
| 1 | Start launcher, open Controls on clean state. | Legacy and Aim Assist Auto by default; normal launcher layout and graphics options. |
| 2 | Set Native and Play. | F1 shows Native active, not just requested. |
| 3 | Move horizontally and vertically in gameplay. | Both axes respond directly. Toggle inversion briefly if useful; restore it. |
| 4 | While rotating, enter ADS, keep sweeping, release, repeat once. | Motion and ADS scaling recover in both directions without lockout. |
| 5 | With retail Aim Assist On, pass near a target and change F1 Off → Auto → On. | Hot settings; Off disables conventional assistance, Native Auto resolves Off and On forces it. Record actual feel separately from F1 badges; no target or effect observed is not a physical aim-effect pass. |
| 6 | With Auto, switch to deliberate controller aim then back to mouse. | Controller inherits the retail setting; Native resolves Off again. Verify real aim input, not just button prompts. |
| 7 | In title/pause Settings, hover, click and wheel; back with right click. | Cursor follows the current row; expected activation and scrolling only. |
| 8 | Open chapter selection; click Next repeatedly, Previous repeatedly, then alternate and reopen. | Only chapter changes; endpoints and locks hold; no launch/checkpoint activation. |
| 9 | Click Resume twice in quick succession, then look/ADS. | No shot or accidental ADS from the clicks; look and ADS recover. |
| 10 | Change sensitivity/ADS in F1, close and exit normally, reopen the launcher without resetting. | Launcher shows F1 values and effective ADS. If already testing an existing non-default, verify it survives too. |
| 11 | Request Legacy in F1 from a Native boot (restart badge), exit and relaunch; if time permits, restore Native via launcher. | Request does not change effective mode mid-game. Legacy drives the existing stick path; next Native boot activates normally. |
| 12 | Shut down and relaunch once normally. | Controls persisted and normal startup/shutdown. Record any device loss, crash, prompt or unexpected graphics change. |

Return checklist, archive SHA, runtime/GPU/launcher/worker hashes, source SHA, `runtime.ini` (redact personal paths), and launcher/runtime log excerpts. A badge or startup record is not telemetry of aim term transfer. Only if Windows exposes a defect, capture the minimal reproducer and opt-in passive trace for that symptom. No full Linux retest or further research.
