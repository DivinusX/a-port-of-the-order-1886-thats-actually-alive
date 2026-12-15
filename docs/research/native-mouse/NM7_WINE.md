# NM-7-WINE — v0.2.77 Windows package qualification from CachyOS

**Paused by NM-6-R3 (CP-105).** Owner-confirmed scripted-input defects make v0.2.77 a strict NO-GO ([NM6_R3.md](NM6_R3.md)). The packages below are protected historical references, not final candidates: a corrected source needs a new frozen commit, both platform builds, aligned submodules, real hashes and tool-generated receipts. Windows CI needs separate authorization. CI, Wine and native Windows results stay separate.

**NO-GO for publication.** The owner stopped the local Windows MSVC installation after exit 1602 and moved qualification to Wine (CP-097). CP-095/096 and prior Linux acceptance are unchanged. No feature work, weapon cycling, gameplay automation, or changes to the candidate. Build and validate both archives from `53efcee2af9e2ab134239325774eb172275d97aa` (tree `813be7dbbcc21f943f9fd4ec6dbf2da07a59eddf`). Windows independently verified the 32 CP-096 transfer files, Git objects, exact tree, six gitlinks, clean source and v0.2.76 ancestry. The **complete** Git bundle is `ac8676ea02ab02621c5cb9f5aa86d058f5de9e47e95274b34f79472620fefb63`, not the historical thin bundle.

## NM-7-CI (CP-100/101)

The owner authorized the dedicated `qualification/nm7-v0.2.77` ref and
[`windows-2025` artifact run 49208945089](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/49208945089).
The run uses the original CP-095 source. No tag, public branch update, merge, PR
or publication. An approved artifact source change would require rebuilding
both platform archives; do not edit either platform's receipt to force a match.

Local commits `5ad6e1e21c` and `3eac7f7d08` fix only test fixtures. The Aim
Assist/menu harnesses now declare their actual SysV ABI; the settings test
uses `std::int64_t` rather than LLP64 `long`; the scripted pad button uses
trailing whitespace so Windows distinguishes two same-second writes by size.
Both Linux ELF and Wine PE passed all four corrected tests. Assertions and
production code are unchanged. The pending artifact run has none of those
commits. `pad-map-test` Wine timeout, the two pre-existing launcher test
fixtures and Wine junction cleanup remain separate from the fixed cases.

Private CI evidence: `~/Projects/order1886-nm7-wine-evidence/nm7-ci/`.

## Supported build route

Use the existing `windows-2025` [`order1886-go-package.yml`](../../../.github/workflows/order1886-go-package.yml) on the owner-authorized ref. It builds the runtime, statically linked GPU code and FSR providers with MSYS2 CLANG64 + LTO, the DLSS bridge with x64 MSVC `/MT` against pinned NVIDIA SDK 310.9.16, the resource-stamped Wails launcher and the Python 3.13 PyInstaller worker. It checks imports, ABI and provider presence, runs portable smoke and tests the older packaged helper. v0.2.76 CI is not candidate evidence.

Only after the owner authorizes a ref upload and dispatch, check the remote SHA and run the artifact-only workflow (not the tag/release workflow):

```bash
repo=DivinusX/a-port-of-the-order-1886-thats-actually-alive
ref='<owner-authorized branch name>'
sha=53efcee2af9e2ab134239325774eb172275d97aa
test "$(git ls-remote "https://github.com/$repo.git" "refs/heads/$ref" | cut -f1)" = "$sha" || exit 1
fsr=https://github.com/$repo/releases/download/v0.2.56/order1886-linux-x86_64-v0.2.56.tar.gz
gh workflow run order1886-go-package.yml -R "$repo" --ref "$ref" \
  -f package_version=v0.2.77 -f fsr4_bundle_url="$fsr"
```

The [shared input workflow](../../../.github/workflows/order1886-input-regressions.yml)
is present on the release lineage but **not registered** on the public repository's
default branch (workflow API 404). Do not assume a direct dispatch works. Use its
`tests/run_input_regressions.sh` on an approved Windows build runner, or its workflow
on a separately authorized CI ref where it is registered. Keep the package workflow
and the input results as separate gates; a green package run cannot waive input failures.

Download only the run whose `headSha` matches. Preserve `order1886-win-zip` and `order1886-go-package-evidence` (build, runtime receipt, MSYS2 package versions, DLSS provenance, prior updater test) and the shared input logs. The DLSS SDK ZIP pin is `418d6c685b062855f970d55d1e172eff834658a17b3483aaffddf44d5b0cb026`, and the official `nvngx_dlss.dll` pin is `d00b5b0ab29c3ca101b70c3a5ecb3a01b7ef33766a3383a28a18623083e6123e`. Keep both DLSS DLLs, license, FSR 3.1, FSR 4 and its 285 assets. Do not reuse a previously built bridge, replace DLLs with Linux binaries or remove a provider.

The Linux CMake cross-build is a diagnostic, not the package route. The exact candidate runtime build stopped in `io_file.cpp` (`CreateFileMapping2` undeclared in this SDK configuration) and `path_util.cpp` (mixed-case `Shlobj.h` absent in the case-sensitive sysroot). This does not establish a native CLANG64 failure. The DLSS CMake target rejects non-MSVC and needs the matching MSVC static CRT and SDK static library; installed `clang-cl`/`lld-link` alone are not the supported environment. The frozen worker needs Windows PyInstaller and the release CFG handling. No equivalent full cross package was built.

## Observed results on the frozen source

| Evidence | Result |
|---|---|
| Windows-targeted compilation | FSR 3.1 and FSR 4 AMD64 PE DLLs and Go launcher cross-probe built. Both FSR DLLs export `order1886_fsr_get_api`; imports inspected, no provider rendering. No candidate runtime/GPU release binary, MSVC DLSS bridge, version-stamped launcher or frozen worker. |
| C/C++ PE execution under Wine | **8 passed, 4 failed, 1 did not compile.** Passed: mouse transfer, 785 input vectors, native accumulator, guest ABI, ISA stub, runtime camera, menu mirror/chapter actions and pointer isolation. `pad-map-test` printed PASS then timed out; `pad-test` failed the virtual-controller ownership assertion at line 253. Aim Assist stub and original-menu hook tests failed at a defective test ABI boundary. `mouse-settings-test` did not compile: `long` cannot bind to `std::int64_t&` on Windows. |
| Go PE execution under Wine | Package paths 3/3 and updater host 7/7 passed. Launcher 15/17: two fixtures with no installation root hit the Windows recovery guard instead of the intended state/startup assertion. Updater 41/42: stage-junction test failed on Wine `TempDir` cleanup; stable selection, digest/staging tests, recovery and Python session-lock interop passed. These are not a packaged forward update. |
| Windows Python PE execution under Wine | 54 focused candidate source tests passed (launcher Controls, F1 persistence, settings plumbing, worker/protocol). Not a frozen candidate worker. |
| Published baseline v0.2.76 only | 670 file hashes and provider identities verified. Existing portable smoke passed under Wine with both launcher entry points, frozen worker, clean updater recovery and relocated state. Nothing was updated to v0.2.77. |
| Wine gameplay / native Windows | **Not run.** No candidate archive, updater receipt, or launchable owner kit. |

CP-099 identified the mismatch between default MS x64 declarations and SysV assembly in the Aim Assist and original-menu test harnesses. The repair verified above did not change any production guest code. The original broad Linux Python classification remains 37 failures, 17 errors, nine skips.

Cross-probe SHA-256s: FSR 3.1 `d8f76624d76a0fe6ee311b00197476d4d5ae1959b6f1ea80dcc1088b8ab4af70`; FSR 4 `1d8bece7ed2982507b9e727d0eb2dd291cbd7c3d62f44fa5d11e07b1f268a8d0`; Go launcher `427b9605186724264157086be2e94989267c774bb7e976a3c4109f12ba17b9b8`. These are not release package identities. See the private evidence `cross-runtime.log`, `cross-fsr-pe-contract.log`, `pe-input-wine.log`, `pe-sdl-wine.log`, `pe-input-link.log`, `pe-go-wine.log`, `pe-python-wine.log` and `v0.2.76/pe-package-smoke.log`.

## Package, updater and receipt gates

1. Check that `package-manifest.json` and `bin/runtime-build.json` bind `order1886-update-2` / `order1886-native-1`, exact clean source and six pins; verify PE architecture, runtime/GPU static linkage, launcher resources `0.2.77` (Windows may display `0.2.77.0`), worker, DLL import closure and DLSS/FSR provenance. Verify all hashes and exclude game/update dumps, private saves, credentials and diagnostic payloads. The bare updater ZIP must exclude `recomplauncher.json`; add it only in the separate versioned distribution ZIP per the release workflow.
2. Stage the official [v0.2.76 updater ZIP](https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/releases/download/v0.2.76/order1886-go-windows.zip) in a disposable copy. Official sidecar, receipt, asset API and actual ZIP agree on `26836c94859f8eaaf8df0f5fc165ebdeec9e91700172c7a216df3d4571f85c13`. Run the packaged-helper fixture (`.github/issue91/validate_windows_update.py` and `TestPackagedHelperBinaryApplies`, [native instructions](NM7_WINDOWS.md)) against the real candidate ZIP, using actual Windows binaries in the isolated prefix. Preserve synthetic player/game/update/mod data, verify staging and replacement, and prove rollback. This is a local fixture, not a public download or an updated production installation. The fixture uses `--no-relaunch`; verify resulting launcher/worker startup separately without starting gameplay.
3. Generate `release-verification.json` with `packaging/order1886_release_receipt.py --tag v0.2.77` only after the same-source Windows updater ZIP is available and verified. Use the untouched CP-095 Linux archive SHA-256 `7b29b6805cf0455556110b6e7518adc0c1fc8dfb0f6a62ab13c425610e14677d`, and record the actual Windows package run/observations. Do not fabricate missing fields or use v0.2.76 to fill the Windows side.

## Isolated Wine environment and owner checklist

Installed Wine 11.23, dedicated 64-bit prefix `~/Projects/order1886-nm7-wine/prefix`, no added DXVK/VKD3D overrides. Host session Wayland with XWayland available; AMD Radeon RX 9070 XT, RADV Mesa 26.3.2-arch3.1, Vulkan 1.4.363. Wine and dependency evidence: `~/Projects/order1886-nm7-wine-evidence/`. The host cannot qualify actual NVIDIA DLSS execution. Wine PE execution does not qualify native Windows loader, input, WebView2, driver or GPU behavior.

**Owner kit gate:** after a verified candidate ZIP exists, extract it into a new `~/Games/order1886-nm7-wine-qualification/` subdirectory. Use only that package and the designated prefix. Use a separate writable `user/order1886` with a disposable copied save and copied game/update configuration; keep original installs and prefixes untouched. Preserve default Legacy and Auto on first boot. Do not start the game here until the owner does so. Mark each item PASS, FAIL, or NOT TESTED and capture the exact package hash and scoped log excerpts.

| # | Owner check | Expected |
|---|---|---|
| 1 | Start Windows launcher under Wine | Controls open; initial Legacy and Auto; startup without touching production paths |
| 2 | Enable Native and start the game | Native effective, not just requested |
| 3 | Sweep both mouse axes | Direct horizontal and vertical movement; invert works if sampled |
| 4 | Rotate through ADS entry and release | Continuous movement and correct ADS scaling on entry/release |
| 5 | Near a target with the retail setting On, cycle Off, Auto and On in F1 | Hot settings; record actual aim behavior separately from status badges |
| 6 | Alternate deliberate mouse and physical controller aiming in Auto | Ownership follows input; idle drift does not take over |
| 7 | Hover, left-click, wheel and right-click in original menus | Native menu navigation without leaked gameplay input |
| 8 | Repeat Next/Previous and alternate, then reopen chapters | Steps acknowledged in order, no accidental activation or checkpoint movement |
| 9 | Pause/Resume including quick repeated click on Resume | Capture returns without fire or ADS; camera recovers |
| 10 | Change Gamma and volume | Sliders behave and confirm normally |
| 11 | Open F1/Insert/R3+L2, change Controls, restart | Runtime settings persist; F7/F8/F10 captures and F9 FPS keep their existing purpose; hot cheats still respond |
| 12 | Compare launcher Controls and F1 in both directions | One shared saved setting; launcher does not overwrite newer F1 values |
| 13 | Request Legacy in F1 and relaunch | Restart required, effective Legacy path works, controller still works |
| 14 | Shut down and relaunch normally | Persisted values, shutdown, and working graphics options |

No use of the isolated setup as a gameplay kit until the complete Windows archive exists. No Wine gameplay or native Windows acceptance is claimed. Even if the Wine gates later pass, document the native Windows hardware/driver/WebView2 and NVIDIA DLSS test gap for the final owner decision.
