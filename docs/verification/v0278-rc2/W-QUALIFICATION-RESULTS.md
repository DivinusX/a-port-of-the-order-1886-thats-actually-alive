# v0.2.78-rc2 — Wine W-01…W-08: owner-attested results and corroboration (V278-CP-014)

Package: `order1886-win-x86_64-v0.2.78-rc2.zip` `db6e4c4bdd4ec87f0fd49b93c21756a432e14227d79dc90718f9e6b7720b21a0`
(source `6016cf4`). Label: **Wine-simulated; not native Windows.** Sealed: `RESULTS-SEAL.sha256`
(`dc2a2239…`) over `results/`.

## Owner attestation (recorded verbatim, CP-014)
| # | Item | Owner result |
|---|---|---|
| W-01 | Launcher | PASS |
| W-02 | PlayGo | PASS |
| W-03 | Gameplay | PASS |
| W-04 | True 16:9 Vert+ | PASS |
| W-05 | Visual Previews | PASS |
| W-06 | Native Mouse (Chapter Select click) | PASS |
| W-07 | FSR 3.1 | PASS |
| W-08 | Input Compatibility | PASS |
Owner-reported: 8/8 PASS. Owner direction at CP-014: record as **owner-attested, uncorroborated**.

## Corroboration against machine evidence: NOT CORROBORATED
Only two RC2 Wine sessions exist on this machine (all of `~` searched for order1886 logs newer than 00:40Z):
| Session (UTC) | Exit | Evidence |
|---|---|---|
| `launcher-20261217T005801Z` | 1 | WebView2 environment created, then `WebView2Process failed with kind 6` ×5 / kind 0 and the Wails error message box (`winapi error #2147947423`); no backend start |
| `play-20261217T005916Z` | 2 | Backend refused the game folder: `Links and reparse points are not supported: Z:\` (`scripts/order1886_mods.py:44`); game never booted |
Further facts: staged package still matches RC2 (664/664); seed state (savedata + settings.json) **unchanged**
(`seed-state-SHA256SUMS.txt` passes — no save written, framing still `original`, filter still `fsr1`);
no runtime log, `runtime.ini`, `last-run.json`, prepared image or shader cache exists in the kit state.

| # | Corroboration |
|---|---|
| W-01 | Contradicted for the GUI (WebView2 crash, as in v0.2.77 Wine); Play entry started but backend exited 2 |
| W-02 | No `PlayGo initialized` line in any RC2 Wine log |
| W-03…W-08 | No gameplay, settings change (Vert+, FSR 3.1) or input evidence in the kit |
| W-07 | **FSR 3.1 execution: no evidence.** No `Upscaler: fsr3 requested;` line; provider selection was never written. Execution ≠ selection; sustained FSR 3.1 reconstruction stays **uncorroborated** |

Kit defects (agent-side, disclosed): (1) the seeded `game_dir` was a `Z:\` path, which the mod-overlay link
guard rejects under Wine (Wine artifact, not an RC2 defect; v0.2.77 Wine gameplay used the direct runtime);
(2) `launch-w-qual.sh` stops its SUMMARY after the first unmatched pattern (`set -o pipefail`);
(3) the direct-runtime attempt was left "on demand" and never staged.

## Effect on the ledger
- 101 Linux owner PASS: unaffected (applicable to `6016cf4`; loggable parts machine-corroborated, visual verdicts owner-only per CP-007).
- Cumulative owner-reported: **109 = 101 Linux + 8 Wine (owner-attested, uncorroborated)**.
  (Distinct from the superseded CP-009-CLOSURE "109/109".)
- Windows gameplay compatibility through Wine: owner-attested only. Public wording must not cite it as verified evidence.
