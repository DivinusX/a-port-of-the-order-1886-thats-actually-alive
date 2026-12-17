# v0.2.78 — Final release readiness audit (V278-CP-014)

Candidate: **v0.2.78-rc2**, source `integration/v0.2.78` @ `6016cf4358b53886f66614325419e2efeb88d947`
(tree `0783f9172e6b0b084e96af493a38baacf0569b1d`). Public release: **STRICT NO-GO** pending the owner decision.
Every row below was re-checked at CP-014 (fresh command output), nothing was rebuilt.

## 1. Source and artifact audit
| Item | Evidence (CP-014) | Result |
|---|---|---|
| Frozen source | `git rev-parse HEAD` = 6016cf4, tree 0783f917, worktree clean | PASS |
| Remote branch | `ls-remote` `refs/heads/integration/v0.2.78` = 6016cf4; no `v0.2.78*` tag; release workflow never run for v0.2.78 (last: v0.2.77 run 49690977658) | PASS |
| CI 49941078361 preview checks (push) | success, headSha 6016cf4 | PASS |
| CI 49941078389 Linux package (push) | success, headSha 6016cf4 | PASS |
| CI 49941161056 Windows package (dispatch, v0.2.78-rc2) | success, headSha 6016cf4 | PASS |
| Linux package `41d0c385…0b022` | hash re-matched; tree 752/752 vs full manifest; verifier re-run **17/17** | PASS |
| Windows package `db6e4c4b…b21a0` | hash re-matched; tree 664/664 vs full manifest; verifier re-run **18/18** | PASS |
| Vite security | `npm audit --audit-level=high`: 0 vulnerabilities; package.json + lock = vite 7.3.8 | PASS |
| Original launcher + updater | 12/12 authentic frontend files, retired bundle absent; updater ABI `order1886-update-2` | PASS |
| F1 previews + contextual visibility | verifier: framing previews embedded, cinematic-fill visibility code present (both platforms) | PASS |
| FSR 4 resources | 285/285, no extras (both platforms) | PASS |
| DLSS + NVIDIA licence | `order1886_dlss.dll`, `nvngx_dlss.dll`, `notices/NVIDIA-DLSS-LICENSE.txt` | PASS (packaged; runtime unverified) |
| Runtime / prepared image / shader cache | `order1886-native-1` / `PS4BOOT5` / `native-ps4-v1`, unchanged from v0.2.77 | PASS |
| PlayGo correction | WP-01 commits in HEAD; `PlayGo initialized` + `playgo-chunk.dat` strings in both runtimes; CI `services test: ok` | PASS |
| Native Mouse Chapter Select correction | `57173e5` (INPUT-01) in HEAD; owner INPUT-01 12/12 (Linux) | PASS |
| RC1 vs RC2 | Linux 747/752 identical, Windows 655/664; diffs = revision/time metadata, PE timestamps/checksum, zip ordering; no code/data change | PASS |
| Release environment | `Release`: required reviewer DivinusX, admins cannot bypass, deployment policy tag `v*` | PASS |
| Tag ruleset restricting `v*` creation | none (only a disabled `main` branch ruleset) | ADVISORY (docs/agents/release.md recommends one; pre-v0.2.76 branches carry the ungated workflow) |
| `launcher-go/wails.json` productVersion | `0.2.77` at 6016cf4 | ACTION at release prep (procedure: set `0.2.78` on the release branch) |

## 2. Qualification summary
| Area | Status |
|---|---|
| Linux physical owner qualification | **101 owner-reported PASS**, applicable to 6016cf4 (82 component + 12 integrated + 7 refined). Machine-corroborated: boot logs, settings/persistence, prepared-profile records; visual, HUD and click verdicts are owner-only (CP-007 §1) |
| Wine W-01…W-08 (RC2 Windows package) | **8/8 owner-attested PASS, NOT corroborated** — the only sealed RC2 Wine sessions show a WebView2 launcher crash (exit 1) and a backend refusal of the Z:\ game folder (exit 2) before boot; seed settings/saves unchanged; no PlayGo, Upscaler or gameplay log. Owner direction: record as uncorroborated. Details: `v0278-rc2/W-QUALIFICATION-RESULTS.md` |
| Cumulative owner-reported | **109 = 101 Linux (machine evidence supports the loggable parts) + 8 Wine (owner-attested, uncorroborated)** |
| Windows native CI | build, native tests, LTO, smoke, focused regressions, updater-contract gate: PASS |
| Wine non-gameplay (CP-013) | runtime help/info, worker smoke ×2, update recover, backend help, CFG: PASS (Wine-simulated) |
| Native Windows gameplay | **WAIVED by the owner — not passed** |
| NVIDIA/DLSS runtime | **UNVERIFIED** (no NVIDIA hardware; DLSS stays packaged) |
| FSR 1 | execution verified |
| FSR 3.1.4 / FSR 4 | loading + selection verified; **sustained reconstruction uncorroborated** (no new evidence: the Wine sessions never selected FSR 3.1) |
| FSR quality presets | not implemented (native-resolution temporal only); resolution scaling = PROJECT SR, future roadmap |

## 3. Remaining blockers (publication)
1. **Owner publication authorization** (final decision; agents never approve the `Release` environment).
2. **Preview-image redistribution decision.** The gameplay-derived framing screenshots are embedded in
   both packages (launcher JPGs, F1 PNGs in libps4gpu). Approval ships them; refusal requires a
   production change and a new RC.
3. **Wine evidence acceptance.** Publishing on the owner's uncorroborated W-01…W-08 attestation is an
   owner decision; public wording in the drafts says only "checked by the maintainer under Wine".
4. **#40 / #118:** stay open; the notes ask reporters to confirm (no "fixed" claim).
5. **Release documentation** per AGENTS.md at publication (drafts ready: `v0278-release-drafts/`), with
   the actual date and resolving links.
6. **Release-prep commit** (productVersion 0.2.78 + docs) and its tag-built packages, verified against RC2
   (§ procedure), then owner approval.

## 4. Accepted limitations (to remain stated)
Linux physical qualification complete for the accepted scope; Windows package compiled and tested on
native Windows CI; Windows gameplay compatibility via Wine owner-attested only; native Windows gameplay
waived (not passed); DLSS runtime unverified; sustained FSR 3.1/FSR 4 reconstruction uncorroborated;
no FSR resolution-scaling presets; Vert+ experimental and verified on CUSA00785 01.02 only; inherited
non-blockers (stale Windows dispatch defaults, Windows focused list lacks the framing tests, aspect-test
cleanup removes its own cwd under Windows/Wine, 7 Python baseline failures).
