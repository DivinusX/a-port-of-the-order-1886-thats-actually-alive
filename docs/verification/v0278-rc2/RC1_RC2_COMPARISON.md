# RC1 (77244c8) vs RC2 (6016cf4) — package binary comparison (V278-CP-013)

Source delta: `launcher-go/frontend/package.json` + `package-lock.json` (vite 7.3.8, dev tooling, not packaged).
Expected result: identical code and data; only build metadata may differ. **Observed: confirmed.**

## Linux (752 vs 752 files; 747 byte-identical; no files added or removed)
Byte-identical: runtime ELF `bin/order1886-runtime.bin` (`49408e76…`), wrapper, `bin/gpu/libps4gpu.so` (`45d02a19…`),
`order1886_fsr3.so`, `order1886_fsr4.so`, UI binary `bin/order1886-launcher`, FSR 4 bundle (285), the worker executable, all frontend files.
| Differing file | Cause | Functional? |
|---|---|---|
| `bin/runtime-build.json` | `source_revision` 77244c8→6016cf4, `built_utc` | metadata |
| `package-manifest.json` | hashes of the metadata files + `built_utc` | metadata |
| `The Order 1886`, `Play The Order 1886` (identical Go entry binary, 167 bytes differ) | Go `-buildvcs` stamp `vcs.revision`/`vcs.time` + GNU build-id | metadata |
| `bin/order1886-worker/_internal/base_library.zip` | PyInstaller member order; 154/154 members with identical contents | no |

## Windows (664 vs 664 files; 655 byte-identical; no files added or removed)
Byte-identical: both launcher executables (`f9e981c9…`), `nvngx_dlss.dll`, `libZydis.dll`, FSR 4 bundle (285), frontend, licence.
| Differing file | Differing bytes | Location (pefile) | Functional? |
|---|---|---|---|
| `bin/order1886-runtime.exe` (118,746,624 B, same size) | 4 | COFF TimeDateStamp + 2 bytes of the `.buildid` debug-record timestamp | metadata |
| `bin/order1886_fsr3.dll` | 4 | same pattern (`.buildid`) | metadata |
| `bin/order1886_fsr4.dll` | 4 | same pattern (`.buildid`) | metadata |
| `bin/order1886_dlss.dll` (MSVC) | 4 | COFF TimeDateStamp + debug-directory timestamp in `.rdata` | metadata |
| `bin/order1886-worker.exe` | 6 | TimeDateStamp + `.rdata` debug timestamp + PE CheckSum | metadata |
| `bin/_internal/base_library.zip` | — | member order; 154/154 identical payloads (after the pyc header) | no |
| `bin/_internal/numpy-2.5.3.dist-info/RECORD` | 2 lines | hashes of pip-generated `Scripts/*.exe` stubs (not packaged) | no |
| `bin/runtime-build.json`, `package-manifest.json` | — | revision/time/hashes | metadata |
No code (`.text`) or data section differs in any PE. Conclusion: RC2 is functionally identical to RC1;
RC1 package-level results carry over, and the RC2 verification below was still run in full.
