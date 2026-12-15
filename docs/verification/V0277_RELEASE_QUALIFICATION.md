# v0.2.77 — private release qualification

**STRICT NO-GO (NM-6-R3-B, CP-113).** Of the three owner-confirmed defects (Prologue Turning Point, Chapter I LOOK tutorial, the scripted United India House focus/zoom), BUG-01 and BUG-03 are implemented (`fa1eb42ce8`, `2fb07c2ce6`, `187718f74c`) with unit, mutation and focused Python coverage and an independent review, and now need the owner physical acceptance gate on kit `~/Games/order1886-nm6r3-b-owner-test/` (manifest `b6c7b9eb`, source `187718f74c`, ELF `1b6e2e9c`, GPU `10cfb2a4`); BUG-02 remains open. The Linux archive below and the CP-104/Windows artifacts are invalid as final release candidates and stay protected as historical references; their qualification does not carry over to modified source. Historical candidate source `53efcee2af9e2ab134239325774eb172275d97aa`, tree `813be7dbbcc21f943f9fd4ec6dbf2da07a59eddf`. Base is the exact public v0.2.76 Vulkan Stability tag and release branch `77321152650e4ee0d4f1a6cf354361377f75cb23`.

## Linux

Accepted physical baseline is CP-091: `ca31bdfe7beffb358f182302dda24b2280f64835`, recovery `8617ec08afe4c97f4bf6cd0c0357d468b84933b5`, owner NM-6-R1 9/9; prior NM-5D 8/8. See [NM-6 qualification](../research/native-mouse/NM6_QUALIFICATION.md) for telemetry, scope and the archived classification of 54 broad Python failures/errors. R2 is deferred and has no shipped code. The v0.2.77 artifact was not used in a new gameplay session.

`$E/nm6/v0277.ugdTyp/noble-work/final/order1886-linux-x86_64-v0.2.77.tar.gz` plus `.sha256`. `$E` is the private evidence directory in [OMP_RESUME.md](../research/native-mouse/OMP_RESUME.md). The package came from a clean independent Ubuntu 24.04 build (glibc 2.39, Clang/LLVM 18, SDL3 3.2.30, Go 1.25.5, Python 3.13.18) with LTO verified on 163 objects, PGO off, six pinned submodules, bundled 118-library closure. FSR 3.1/4 provider builds and all 285 pinned FSR 4 files staged. The ELF, runtime wrapper and worker byte-match CP-090; the GPU library omits the calibration motion injector. Opt-in passive diagnostics remain.

| File | SHA-256 |
|---|---|
| Linux archive | `7b29b6805cf0455556110b6e7518adc0c1fc8dfb0f6a62ab13c425610e14677d` |
| Runtime ELF | `1d88b1c74c27678e7b20ce1e221250352eb1b509400f2c9aa42e64b645eeecf0` |
| Linux runtime wrapper | `7d368b75930fa8b1241c87dc5631da01704380f7aeb00a9b807f4d9fa4d857c2` |
| `bin/gpu/libps4gpu.so` | `fd839e167c7772f6ee9734e39a38fb23e7efd72bffd1be3081c61354f604e8ae` |
| Go launcher | `b83c048410d78bacd24547237d5da133a3157edbf89a9ab099acf9c79e5af4a2` |
| WebKit-free entry | `d179f52d2383db56fd3a946dde58a270615a5306b0a1ad8b631dd1714bfdd158` |
| Frozen worker executable | `3568275cefd342d3bb64ec641b7f164a60b129b36bbe6eec5ebc700901e3da8d` |
| FSR 3.1 provider | `c5828f9a5cc0f8239603b01ef192b31071359144f029457c9b1c4d75f0829b8c` |
| FSR 4 provider | `a0ce0f044eb6ab53f3a331fea3811c14c221301434edf0f62b9c762112aba5d0` |
| Runtime build receipt | `ebe0ecfb828ceacf6d4910ccf3cb4e5b8c6eb7acbe1fa334dcaef73e71b0cc96` |
| Package manifest | `6fec6b44e31906a8cf690cd9d686bf868a8e18ebf6b8499d31eec9e827d2a2de` |

- `focused.log`: shared input/camera/Aim Assist/menu/pointer/pad tests and camera mutants, settings C++ test, 81 focused Python passes. `package.log`: both native-inventory Python skips from the first invocation executed and passed with the fixture (83/83 combined); tests include launcher/F1/runtime settings, worker, packaging and release receipts. `go-check.log` and `go-updater-check.log`: launcher, pkgpath, updatehost and updater passed; the updater package needed the Python venv on PATH for its two actual interop cases.
- `package.log`: clean manifest and runtime receipt agree on exact source, runtime ABI `order1886-native-1`, update ABI `order1886-update-2`; 757 managed entries, no player data or proprietary game files. Portable checks pass on the staged package and re-extracted archive; both path relocation and updater preflight verified without gameplay. No claim of a new physical confirmation of Auto/On, controller handoff or launcher round trip.
- `update-order.log`: isolated deterministic discovery probe uses unchanged stable updater code. A published v0.2.77 with the later publication timestamp beats v0.2.76 and binds the correct simulated receipt; a later draft and preview do not win. Not an actual Windows forward update or a live v0.2.77 asset.
- Defaults remain Legacy and Aim Assist Auto. F7/F8/F10 artifact capture and F9 FPS handlers are unchanged by source inspection. Stable graphics providers/configuration and update/overlay paths are not replaced. No renderer requalification claim.
- `rebuild.log`: a second independent clean Noble checkout reproduced the runtime ELF, raw GPU ELF and both FSR providers byte-for-byte. Packaged GPU SHA differs from the raw `caf4a25ea4d80246d8812680824a728252990d54806c146f46379e61b773006d` after package relocation. The archive and receipts contain build timestamps; this is not a claim of identical tarball bytes across dates.

## Pending Windows and publication

[NM-7-CI status and Wine results](../research/native-mouse/NM7_WINE.md). Owner-authorized native Windows artifact run `49208945089` was dispatched on the isolated qualification branch at the exact Linux build SHA. Independent test-only fixes do not change either artifact source. CP-099 Wine PE probes and v0.2.76 baseline smoke do not qualify a Windows release archive, forward update, paired receipt or owner gameplay.

[Draft release body](../releases/v0.2.77.md). Add the actual release history and CHANGES.md entries only at the separate publish gate. Only the temporary branch and artifact dispatch were authorized; no release tag, public branch merge, PR, publication or production install.
