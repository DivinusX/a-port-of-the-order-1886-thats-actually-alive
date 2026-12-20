# NM-5D owner validation — experimental Windows package (R01 + R02 fix)

Kit: `C:\Games\order1886-nm5c-experimental\The Order 1886\` — copy of the stable v0.2.80 package
with rebuilt runtime + GPU library from `research/nm5-specialized-input`. The installed stable
package and its `user/` are never modified; this kit carries its own copied saves and settings.
No updater, no publish, no automatic update (kit-local only).

Setup once: launcher → Controls → Mouse Input = **Native** → Play. Everything else default.

Rate each item PASS / FAIL / NOT TESTED; note the first deviation. Do not switch modes mid-item.

| # | Check | How | Expected |
|---|---|---|---|
| 1 | Normal third-person Native mouse | Any gameplay stretch, ~30 s | 1:1 feel as in v0.2.77/78/79/80 acceptance; no drift/jumps |
| 2 | **R01 Tesla rifle tutorial** | Ch. II Sc. 2, lab → TS-27 → sniper tutorial: normal scope aim AND magnified view, mouse only | View turns with the mouse in both; magnification unchanged; tutorial advances without arrows |
| 3 | **R02 TS-28 monocular** | Ch. III Sc. 6, horizontal + vertical sweeps, mouse only | Monocular view follows the mouse smoothly |
| 4 | Conventional ADS (rifle/pistol, cover + open) | Enter/hold/release ×3 each | ADS multiplier applies; transitions remain continuous |
| 5 | Aim Assist Auto with mouse | Encounter with target near reticle | Same suppression behavior as accepted v0.2.77 |
| 6 | Scope/monocular exit recovery | After 2 and 3, immediate normal mouse look | Native look resumes within one frame; no stale spin, no double-turn at the boundary |
| 7 | Interactive cinematic | One dialogue/cutscene with camera follow (e.g. Ch. II evidence scene) | Camera behaves as before; if the mouse now turns a cutscene camera like a controller stick, note it (expected Legacy-equivalent, see register) |
| 8 | QTE | One QTE (Prologue Turning Point + any gameplay QTE) | QTE prompts/completion unchanged; mouse does not sabotage stick/directional prompts |
| 9 | Transition into/out of scripted views | Play through lab → tutorial → gameplay | No stuck input after any transition |
| 10 | Native↔Legacy switch | F1 → Controls, switch both ways, restart where required | Live switch works when started Native; legacy unchanged otherwise |
| 11 | Controller | Pad plugged, right stick + buttons during any of the above | Physical stick always wins/works; no conflict with mouse hand-off |
| 12 | Menus | Title/pause/settings/chapter-select mouse nav (NM-5C-S behaviors) | Hover/click/scroll/right-click as shipped |
| 13 | F1 & persistence | Change sensitivity + ADS in F1 mid-session; close; restart; check launcher | Live apply, saved, launcher shows same values; F7/F8/F9/F10 work |
| 14 | Save/checkpoint | Save-and-quit from one of the scenes; relaunch; continue | Progression intact; no corruption |
| 15 | Shutdown | Normal exit via menu | Clean exit, log shows no faults |

Any FAIL: record the item, scene, and what happened; keep the game state and report before
further attempts (no retest-then-forget). Kit logs: `user\order1886\logs\*.log`.
