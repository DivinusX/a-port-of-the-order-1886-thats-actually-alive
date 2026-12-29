# PROJECT FORGE: closed

2026-12-28, by the owner. No further optimization, benchmark, training or stage 4 work. Nothing was pushed, merged, tagged or released.

**Accepted result: the Windows build with LTO and a profile of real play (PGO).** Off by default in the build script.

| Work | Result |
|---|---|
| Stages 1 and 2, PGO on v0.2.86 | accepted: frame time -8.4% in the street ([report](FORGE_CP001_CP002_REPORT.md)) |
| Test copy B: TSR, LTO, PGO | -10.9% against the previous copy B, sustained play ([report](FORGE_CP003_TEST_COPY.md)) |
| Stage 3, faster shader marker search | -1.9%, under the 3% rule, reverted ([report](FORGE_CP004_MARKER_SEARCH.md)) |
| Stage 4, draw preparation on two threads | not started, not planned |

Owner copy B: `C:\Projects\order1886-tsr-owner-test\2-B-TSR-CANDIDATE.cmd`, `v0.2.86-tsr-preview.7`, runtime `4e0ccf3ef146c15b`, source `503d9f08`, profile
`87f1016f3974`. Package, profile and source bundle: `C:\Projects\FORGE-CP-003-RECOVERY-20261228`. All its 750 files match the sealed package.

## Mandatory before a release

1. The owner plays copy B and accepts it. First test: [two faults](../tsr/TSR_OWNER_TEST_FAULTS.md) to fix, exit 23 at 1920 output and a GPU fault on closing. Both [fixed](../tsr/TSR_CP006_OWNER_FAULTS_FIXED.md), in copy B since preview.8.
2. The checks not yet made on this program: 30 minutes, F1 settings over a restart, 8 threads, switching super resolution while playing.
3. A release build that can be traced and repeated: PGO, LTO and the profile's hash in `runtime-build.json`, the profile kept with the source, a stale
   profile detected, and the Windows workflow building with it and failing if it is missing.
4. Linux: a passing build, tests and package from the combined source, with PGO off. It was never built on Linux.
5. An independent review of the final release diff.
6. Version, README, CHANGES and release notes, with Linux/AMD play and the startup crash (about 1 launch in 13) stated as limitations.
7. The owner's approval to push, tag and publish.

Items 3 and part of 5 fall away if PGO is left out of the release.

## Optional

- Play on a physical Linux/AMD machine, unless the owner makes it mandatory. v0.2.86 shipped with it stated as a limitation.
- The startup crash: old, not caused by this work.
- `compute-pipe-test` in the Windows test list. The pipe is off by default; add the test before recommending it.
- PGO on Linux; a cleanup of the 4 known Python failures and the intermittent `blob-index` test.
