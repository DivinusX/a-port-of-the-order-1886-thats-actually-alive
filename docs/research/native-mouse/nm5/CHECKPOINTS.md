# NM-5 recovery checkpoints

Pattern: `amm-recovery-checkpoint` skill (bundle + light evidence + manifests, raw evidence outside
Git). Checkpoint records live in `C:\Projects\order1886-nm5-evidence\checkpoints\NM-CP-<n>\`.
Cadence for NM-5B onward: every 10-15 min of active runtime work, before/after each build,
before/after each owner session, before compaction or agent switch.

| CP | UTC | Branch @ HEAD | Contents | Restore verify |
|---|---|---|---|---|
| NM-CP-000 | 2026-12-20T02:38Z | research/nm5-specialized-input @ `e5b64a4280f06ff010081f9c14a2d037028fc5c6` | worktree creation + ancestry proof + baseline history; files `initial-identity.txt`, `baseline-history.txt` (evidence root) | `git -C C:/Projects/order1886-nm5 rev-parse HEAD` |
| NM-CP-001 | gate of NM-5A (this commit) | branch head after docs commits | NM-5A docs (this dir) + full branch bundle + MANIFEST/EVIDENCE hashes in `checkpoints/NM-CP-001/` (bundle SHA-256 recorded there, per pattern) | see commands below |
| NM-CP-002 | gate of NM-5B | branch head after diagnosis docs | diagnosis + updated matrix/status/handoff; evidence `nm5b/` (stage identity, session dir incl. final trace, sealed copies); bundle + MANIFEST in `checkpoints/NM-CP-002/` | same commands, NM-CP-002 dir |
| NM-CP-003 | gate of NM-5C | branch head after fix `fd37a00dd3` + docs | fix + tests + gates docs; evidence `nm5c/` (RED/GREEN suite logs, build log, new-binary hashes, kit identity); bundle + MANIFEST in `checkpoints/NM-CP-003/` | same commands, NM-CP-003 dir |
| NM-CP-004 | gate of owner validation | branch head `38b4c25a0d` + final results | validation results 15/15 (Tesla items owner-verbal, classified); owner leg-1 seals (`owner-leg1-SHA256SUMS.txt`); bundle + MANIFEST in `checkpoints/NM-CP-004/`; clone restore verified | same commands, NM-CP-004 dir |

## NM-CP-001 verification commands (raw, not RTK-condensed)
```bash
git -C C:/Projects/order1886-nm5 bundle verify C:/Projects/order1886-nm5-evidence/checkpoints/NM-CP-001/nm5-specialized-input.bundle
sha256sum -c C:/Projects/order1886-nm5-evidence/checkpoints/NM-CP-001/MANIFEST.sha256
git clone -n --no-hardlinks -b research/nm5-specialized-input <bundle> <tmp> && git -C <tmp> rev-parse HEAD
```
Restore identity must equal the branch HEAD named in the checkpoint record.

## Never committed / never bundled
Proprietary game files, original saves (`user/order1886`), credentials, diagnostic binaries,
multi-hundred-MB raw captures, shader caches (referenced by path + hash instead).
