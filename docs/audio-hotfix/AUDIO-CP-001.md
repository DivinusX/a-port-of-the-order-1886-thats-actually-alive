# AUDIO-CP-001 — Historical recovery and dialogue regression assessment

Date: 2026-12-17 (static investigation, Linux). Status: **STOP GATE — awaiting supervisor review.**
No runtime code changed. No global audio configuration changed. No gameplay launched by the agent.

Tags: **[V]** verified from source, logs or a measurement. **[H]** hypothesis. **[O]** owner observation.

## 1. Historical incident (recovered)

- **[V] NM-6-R3-E "look4" session, 2026-12-15 06:40Z** (Native Mouse project, CP-128).
  `~/Projects/order1886-native-mouse-evidence/nm6r3/look4/findings-look4.md` records:
  *"Owner: dialogue inaudible, remaining audio distant. Boot log: no audio errors/warnings"*,
  attributed by **[INFERENCE]** to gdb breakpoint traffic disturbing Wwise. It was not investigated
  further and no audio code was touched. Recorded in commit `240cdff`.
- **[V] That inference is contradicted by the session logs.** Every native-mouse evidence session
  logs the main AudioOut port layout. The only sessions where the device reported surround are:

  | Session | Device ch | Game told | Owner audio note |
  |---|---|---|---|
  | 20261215T030759Z-native-prologue | 8 | 8 | none recorded |
  | **20261215T064023Z-native-gdb-look4** | **6** | **6** | **dialogue inaudible, audio distant** |
  | 20261215T065559Z-native-gdb-look5 | 6 | 6 | none recorded |
  | 20261215T071500Z-native-gdb-look6 | 6 | 6 | none recorded |
  | all ~55 other sessions 12-12 → 12-15, including gdb sessions look3, look7 | 2 | 2 (downmixed) | no complaint |

  Gdb sessions on stereo (look3, look7, 002619Z…) drew no complaint. The one complaint sits on a
  surround session. So the historical incident is the same failure as today's, and it was
  misattributed.
- **[V] No earlier code fix for a dialogue loss exists.** History has two audio corrections, and
  both are still in v0.2.78. Neither was reverted, bypassed or dropped:
  - `79db21f` (2026-10-12, F. Prado): the runtime does its own 7.1→stereo fold-down. SDL's matrix
    cut the fronts by 13.5 dB. Centre and surrounds are folded in at −3 dB.
  - `7b35d42` (2026-11-27, #69, v0.2.61): `sceAudioOutGetPortState` reports the host device's
    speaker count (2/6/8). Before this the game always mixed stereo. The duplicate `16167c0` is on a
    side branch and is not in v0.2.78.
- **[V]** `src/runtime_audio.c` and `src/runtime_ajm.c` have **no commits between v0.2.61 and v0.2.78.**
  (`git log v0.2.70..v0.2.78 -- src/runtime_audio.c src/runtime_ajm.c tests/test_audio_downmix.c
  third_party/LibAtrac9` is empty.)

## 2. Previous correction / commits

None existed for dialogue. The relevant commits are `7b35d42` (it introduced the surround path this
investigation implicates) and `79db21f` (the stereo fold-down that keeps the centre channel on 2-ch
devices).

## 3. Affected release authentication [V]

Install: `~/Downloads/Compressed/The Order 1886`. `package-manifest.json`: status `release`,
`source_revision 8ced7cfe4ddb89f532284f4d3e296c2e8a9f1dd7`, `source_dirty false`, built
2026-12-17T01:54:04Z. The sha256 of `bin/order1886-runtime.bin` is `49408e76…6126f`, which matches
the manifest. Tag `v0.2.78` resolves to `8ced7cf`.

## 4. Symptoms [O]

The owner hears music, gunfire, ambience and SFX normally. Dialogue is distant, quiet, reverberant
and echoed, but not absent. Affected chapters: Evidence (Ch. II), "Siempre vigilante" and A Great
Mind. **The English name of "Siempre vigilante" is not in the repo and is unverified here** (likely
"Ever Vigilant"; confirm in-game).

## 5. Linux audio stack [V] (read-only: wpctl, pactl, amixer, WirePlumber state)

- PipeWire 1.6.12, WirePlumber 0.5.21, SDL3 3.4.22, alsa-ucm-conf 1.2.16.1. Runtime backend: SDL3 `pulseaudio` driver (boot log "audio backend pulseaudio") → pipewire-pulse → PipeWire. *(Corrected in CP-001a; first draft said native PipeWire.)*
- Default sink: `alsa_output.usb-Generic_USB_Audio-00.HiFi_7_1__Speaker__sink` ("USB Audio
  Speakers", motherboard USB codec). UCM profile **HiFi 7+1**, 8 ch, positions
  `[FL FR RL RR FC LFE SL SR]`, s16/48 kHz.
- The card offers HiFi 2.0 (priority 9300, its default), 5+1, 7+1 and pro-audio. **7+1 is
  active because the user chose it.** `~/.local/state/wireplumber/default-profile` holds
  `…=HiFi 7+1`, written 2026-12-17 02:21:12, while a game session was running. The configured-sink
  history shows HiFi stereo, then 5.1, then 7.1.
- Jack sensing exposes only one aggregate `Speaker - Output Jack = on`. **Software cannot tell
  whether a centre speaker is connected.**
- Game stream routing (live, `wpctl status`): all 8 SDL outputs are linked one-to-one to the sink,
  including `output_FC → playback_FC`.
- The owner's v0.2.78 boot logs today: 4 sessions logged `device 6 ch, game told 6 speakers` and the
  latest (07:24Z) logged `device 8 ch, game told 8 speakers`. **No v0.2.78 session today ran on stereo.**

### Signal path (source, `src/runtime_audio.c` @ 8ced7cf)

1. The game opens a type-0 port with 8 float channels (format 5, non-STD layout).
2. `audio_state` reports `p->speakers` = `speakers_for(device_channels)`: 8, 6 or 2 (line 120).
   The game mixes for that count (#69 measurement: told 2, it fills only L/R).
3. `output_port` applies volume and remaps PS4 `L R C LFE SL SR BL BR` to SDL
   `FL FR FC LFE BL BR SL SR` (line 202).
4. Device is 2 ch: the runtime folds down, and C reaches L/R at −3 dB (line 84). Device is 6 or 8 ch:
   all 8 channels go to SDL unchanged, and SDL/PipeWire map them by position to the sink.
5. The sink sends FC to the codec's centre output. **If nothing is connected there, the centre
   channel is silent.**

### Passive measurement [V, limited]

20 s capture of the 7.1 sink monitor at 02:25, during the owner's live session (game told 8). Only
per-channel levels were kept; the raw audio was deleted. FL/FR ≈ −33 dBFS, SL/SR ≈ −40 dBFS,
RL/RR and LFE silent, and **FC digital zero in 15 of 19 one-second windows**. In the other windows
FC was −54 dB, together with RL/RR/LFE at about −80 dB, which looks like another stereo client being
upmixed. I could not observe whether dialogue was playing during the window, so this measurement
neither confirms nor rules out "dialogue goes to FC".

## 6–7. Last known-good / first affected

- **[V]** Dialogue did not change between releases: the audio code has been byte-identical since
  v0.2.61. The deciding variable is the **host speaker layout**, not the release.
- **[H]** Any release ≥ v0.2.61 on a 5.1/7.1 sink without a real centre speaker should show the
  symptom. Releases ≤ v0.2.60 always told the game 2 speakers and should not. In that sense v0.2.61
  is the "first affected" release, but this is untested.
- Cross-release A/B (v0.2.76/77/78) is **not recommended** until the layout test in §10 has been run.
  It would only measure the same code.

## 8. Relevant files / commits

`src/runtime_audio.c` (speakers_for L120, audio_open L128–173, remap L202, downmix L84),
`tests/test_audio_downmix.c`, `CHANGES.md` L255 (#69), `docs/releases/v0.2.61.md`.
Commits: `7b35d42`, `79db21f`, `1e2661d` (pacing; unrelated).

## 9. Ranked hypotheses

1. **H1/H6 (combined) — Centre channel not reaching the listener. Strongly supported.** The game is
   told 6/8 speakers because of the user-selected UCM 5.1/7.1 profile, so it puts dialogue on C, and
   C drives an unconnected (or absent) centre output. What remains audible is the reverb/ambience
   share in L/R/SL/SR, which matches "distant, reverberant". Evidence: the historical complaint
   coincides with the only 6-ch sessions; every v0.2.78 session today was surround; the code has
   not changed. **Missing evidence:** the owner's physical speaker wiring, and a dump showing dialogue
   energy on C.
2. **H3 — Channel order mismatch.** Weak. PipeWire links by position names (verified live). The
   PS4→SDL remap matches the documented non-STD layout. Side/back swaps would not remove dialogue.
3. **H2 — SDL 7.1→5.1 matrix.** Weak. It would only matter for 6-ch sinks, and SDL keeps FC there.
4. **H5 spatial, H7 decoder/streaming.** No supporting evidence. Music and SFX share the decoder
   path, and nothing in the logs points to either.
5. **The gdb-perturbation explanation (look4).** Rejected by the table in §1.

## 10. Proposed targeted tests (need owner authorisation)

- **T0 (no launch, owner answer):** what is physically connected to the motherboard rear jacks?
  Stereo pair, 2.1, headphones via front jack, a real 5.1/7.1 set, or HDMI to a receiver?
- **T1 (owner, 2 minutes, discriminating):** same save, Evidence opening Council dialogue. Run (a)
  with the current HiFi 7+1 profile, then (b) with the card switched to HiFi 2.0 in the KDE sound
  settings (the owner's own action; the agent will not touch it) **or** the runtime started with
  `ORDER1886_AUDIO_SPEAKERS=2` (**does not work through the launcher**: `order1886.py:495` strips inherited `ORDER1886_*` not in `DIAGNOSTIC_ENVIRONMENT`; see CP-001a). The log must
  show `game told 2 speakers`. Prediction under H1: dialogue is clear in (b).
- **T2 (agent, isolated save copy and state dir, after authorisation):** Chapter Select → Evidence
  with `ORDER1886_AUDIO_DUMP=<dir>/dump` and `ORDER1886_AUDIO_SPEAKERS` set to 8, 6 and 2. Compute
  per-channel RMS on dialogue lines from the pre-SDL dump (C energy versus L/R). This proves where
  the dialogue sits independently of speakers.
- **T3 (only if T1(b) is still bad):** fall back to the release A/B and the decoder/Wwise hypotheses.

## 11. Remaining uncertainties

The physical speaker setup. Whether the game actually places dialogue on C in 6/8-speaker mode
(not yet measured). Whether the owner also played older releases on surround. The English chapter
name. Whether a correction is warranted at all (a configuration-dependent behaviour, which a PS4 on
a mis-declared receiver would show too) versus a product safeguard, for example a launcher/F1 "Speaker
layout: Auto / Stereo / 5.1 / 7.1" choice defaulting by the device. That is a supervisor decision.

## 12. Git state

Worktree `~/Projects/order1886-audio-hotfix`, branch `hotfix/voice-regression-v0278`, base
`8ced7cf` (v0.2.78). See `CHECKPOINTS.md` for the commit that adds these documents.

## 13–14. Recovery docs / next action

All recovery documents are in this folder. **Recommended next authorised action:** T0 and T1. Both
are owner actions with no code change and no agent-launched gameplay.

## CP-001a — Live positive control (2026-12-17 ~02:37 local) [V]

The owner streamed v0.2.78 from CachyOS to a Windows Moonlight client through Sunshine and reported
**all voices clear and normal** [O]. Read-only inspection, done while the session was running; nothing
was stopped or changed:

- Runtime pid 28831, started 02:36:58. It is the same authenticated binary and install as §3.
- Boot log `20261217T073659.087436Z` (and `…073511…`): `audio backend pulseaudio`,
  `audio port 0 opened (type 0, 8 ch, float, 1024 frames, downmixed to stereo; device 2 ch, game told 2 speakers)`,
  `port state queried: 2 output channels`.
- Default sink: `sink-sunshine-stereo` (`support.null-audio-sink`, 2 ch, `[FL FR]`). Sunshine has
  also created `sink-sunshine-surround51` (6 ch, `[FL FR FC LFE RL RR]`) and `sink-sunshine-surround71`
  (8 ch), but neither is the default.
- Routing: the SDL stream has `output_FL/FR → sink-sunshine-stereo`. The `sunshine` capture stream
  reads that sink's `monitor_FL/FR`.

| | Failing (local, 07:10–07:25Z) | Working (Sunshine, 07:35–07:37Z) |
|---|---|---|
| Build | v0.2.78 8ced7cf | same |
| Sink | USB codec, UCM HiFi 5+1 / 7+1 | Sunshine null sink, stereo |
| Device ch / game told | 6/6, 8/8 | 2/2 |
| Runtime fold-down (C → L/R at −3 dB) | off | **on** |
| Game's FC routed to | codec centre output | folded into L/R |
| Listening device | owner's local speakers | Moonlight client on Windows |

**Assessment.** This **strengthens** H1 a lot, but it is **correlation, not proof of cause.** Two
variables changed together: the reported speaker count / fold-down path, and the physical listening
device. Ruled out by this control: the build, game data, voice assets, decoder, Wwise streaming and
save/chapter content (same binary, voices fine). That covers H7 and most of H5. What remains is
"dialogue sits on a centre channel the local speakers don't reproduce". Two tests would make it
proof, and both keep the local speakers:
- **T1′:** local USB card on **HiFi 2.0**, same chapter. The log must read `game told 2`. The
  prediction is clear voices. Then switch back to 7+1 and confirm the failure returns.
- **T2:** the pre-SDL `ORDER1886_AUDIO_DUMP` at 8 vs 2 speakers, measuring C-channel energy on
  dialogue lines. This needs the variable to reach the runtime: an isolated run through
  `tools/order1886_graphics_probe.py --env`, or a one-line diagnostic allow-list entry.

**Smallest reliable solution (recommendation, not implemented).** Expose the override that already
exists in the runtime (`ORDER1886_AUDIO_SPEAKERS`, `speakers_for()` L120) as a launcher setting.
**No runtime C change is needed.**
1. `order1886.py`: a `speaker_layout` setting with values `auto` (default) | `2` | `6` | `8`,
   validated like `system_language`. Set `ORDER1886_AUDIO_SPEAKERS` only when it isn't `auto`, so
   Auto keeps today's #69 behaviour for real 5.1/7.1 owners.
2. Launcher UI (`launcher-go/frontend`, settings save/load): "Speakers: Auto / Stereo / 5.1 / 7.1",
   with a hint: "Choose Stereo if voices sound distant or echoey on a surround output profile."
3. Tests: env-contract (`tests/test_order1886_environment_contract.py` expects every runtime
   `ORDER1886_*` to be produced by the launcher), launcher env mapping, and frontend settings round-trip.
4. Behaviour check (source-verified): forced Stereo on an 8-ch sink means the game mixes L/R only,
   dialogue ends up in FL/FR, and C/surrounds stay silent. Forced 5.1/7.1 on a stereo sink means the
   existing fold-down keeps C. Neither path needs new mixing code.

Alternatives rejected: changing Auto to always stereo (it silently regresses #69 surround owners);
a runtime-side centre-to-front bleed (that is a mixing change, and it would double dialogue on real
5.1 systems); editing the owner's WirePlumber profile (global config, not a product fix).
Optional and separate: a one-line log/F1 hint when `game told 6|8 speakers`.

Open for the supervisor: whether to also offer the setting in the F1 menu (protected area; the port
is opened at boot, so a live change would need a restart either way), and whether a release-notes FAQ
is enough while the option ships.
