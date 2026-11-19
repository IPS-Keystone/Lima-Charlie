# Radio terrain and signal: vanilla vs 506 IRRU vs TFAR vs ACRE2 vs LC — 2026-11-18

Sources read this session: vanilla 1.9.0.37 scripts + `Sounds/VON/von.acp`, vanilla `Sounds/VON/Von.sig`;
506 IRRU Enhanced Radio 1.0.38 (`References/ARMods/506IRRU-EnhancedRadio-1.0.38`); TFAR `d76d8b3`; LC
`perf/40-player-pass` (`LC_Terrain.c`, `LC_RadioLinks.c`, docs/how-it-works.md). ACRE2 from the 2026-10-28
survey (`2026-10-28-terrain-autoconnect-vehicle-comms.md`). Nothing tested in game this session.

## Vanilla
- **Who hears**: engine-native. Same frequency + matching encryption key + within the *transmitter's*
  `BaseTransceiver.GetRange()` (m). No script hook decides reception.
- **No terrain or obstacle term anywhere in script or sound data.** No vanilla script reads terrain for radio;
  `von.acp`/`Von.sig` have no terrain/occlusion input on the radio path (the occlusion signal is direct speech).
- **Quality**: the engine passes `quality` 0..1 to `VoNComponent.OnReceive`. How it is computed is native and
  undocumented (I: distance vs range; it has no terrain input visible to script). Script only stores it
  (`SCR_VonDisplay` `m_fQuality`, never read for anything).
- **What quality does to audio** (`Von.sig`, input `TransmissionQuality`): three outputs —
  `Quality_W` 0.85 → 0.2 as quality 0 → 1 (filter/crush wet amount), `Noise_V` brownian noise from full
  (−14 dB generator) down to −60 dB as quality rises to 0.8, `Radio_V` voice level across a −12 dB span
  (I: quieter at bad quality; the file's min/max order is ambiguous). So vanilla does garble with quality,
  but quality knows nothing about hills.
- **Relays**: `RelayTransceiver` (Conflict command trucks, 2000 m) — engine plumbing, no script terrain logic.

## 506 IRRU Enhanced Radio 1.0.38 — does it change it?
**Only the sound, never who hears.** Reception is still vanilla (freq + key + range); 506 cannot block or
extend a link. It hooks `SCR_VoNComponent.OnReceive` and, for radio packets, writes its own `SignalQuality`
and `JamStrength` into global `.acp` variables that its replacement `506th_VON.acp` reads. Vanilla's
`quality` is passed through to `super` untouched.

- **Off by default**: `IRRU_RFPropagationSettings` "Enable RF propagation simulation" `defvalue 0`. With it
  off, `SignalQuality` = 1 always (only jammers act). Servers must switch it on.
- **Model** (`506th_RFPropagationModel.c`): free-space path loss `20log d + 20log f(MHz) − 27.55` + up to 3
  knife-edge diffraction losses (ITU ν formula, each capped 40 dB) + 1–3 dB Fresnel-zone intrusion, 4/3-earth
  bulge. Total dB → quality: ≤75 = 1, 85 = 0.5, 92 = 0.2, ≥100 = 0. Frequency-dependent: at 60 MHz flat
  ground gives 1.0 to 2.2 km, 0.5 at 7.1 km, 0.2 at 15.8 km, 0 at 40 km; at 30 MHz double those. Ignores the
  radio's range entirely, so a 1.3 km PRC-68 and a 20 km manpack degrade identically (the engine still cuts
  each at its own range).
- **Quirks found in source** (not tested):
  1. **Altitude ignored**: both antennas are placed at `GetSurfaceY(x,z) + 1.5 m`; the sender's real height is
     never used. A helicopter at 500 m is treated as a man on the ground below it.
  2. **Path sampling stops at 10 km**: 50 m steps, `MAX_SAMPLES` 200, step not widened — on a longer link the
     far part of the path is never checked.
  3. **One ridge counts up to 3 times**: "peaks" are the 3 highest *samples*, not 3 separate hills, so three
     adjacent 50 m samples of one crest each add a full knife-edge loss.
  4. Recomputed every 500 ms per sender, client side, from the sender's controlled entity (needs it streamed).
  5. Same engine limit LC hit: `.acp` variables are global slots read at sound-event start, so simultaneous
     transmissions race; 506 writes only on stream start/resume to limit it.
- `506th_SignalQuality.sig` not unpacked here, so the exact audio curve per quality is unread.

## TFAR (Arma 3)
- Game side (`fnc_calcTerrainInterception.sqf`): if eye-to-eye is blocked, binary-search how high the path
  midpoint must rise (10–250 m) to clear both halves → `h`.
- Plugin (`clientData.cpp`): effective distance `d + 7h + 7h·d/2000`, quality from effective/range.
- Real eye heights, so aircraft clear terrain. Plus vehicle isolation, object interception (low-pass per
  object), underwater rules. Flaw (fixed in LC 2.0.5): obstacles near either end are multiplied, and the
  `d/2000` term grows the penalty with distance.

## ACRE2 (Arma 3)
- Full dB link budget per radio: transmit power, antenna gain/height, frequency, receiver sensitivity.
- Models: Arcade, LOS Simple (free-space + ITU knife-edge per peak), **LOS Multipath (default**, adds
  reflections off nearby terrain so signal leaks round hills), Longley-Rice ITM (experimental).
- Most physical; needs power/frequency per radio, not a "range"; heaviest to compute.

## Lima Charlie (current, 2.0.5+)
- Reception decided by the plugins (TFAR trust model), not the engine: freq + key + range, then terrain.
- Game: eye-to-eye line (real altitude), ground every 25 m (≤128 samples, spacing widens past 3.2 km so the
  whole path is covered), first/last 10 m ignored; each contiguous rise above the line = one hill, height =
  its peak (≤250 m); top 8 sent.
- Plugin: each hill takes `0.8·(1−e^(−h/95))` of the range, combined multiplicatively, total ≤ 90%; terrain
  **shrinks range** (`ratio = d / (range·(1−loss))`); clean below 0.35, linear to 0.05 at the edge, silent past.
- Server terrain % scales hill heights. Known fragility: 300 ms terrain-answer timeout → silently "no terrain".

## Side by side
| | Vanilla | 506 IRRU | TFAR | ACRE2 | LC |
|---|---|---|---|---|---|
| Terrain affects reception | no | no (audio only) | yes | yes | yes |
| Terrain affects sound | no | yes, if enabled | yes | yes | yes |
| Default on | — | **off** | on | on | on (server %) |
| Hills counted | — | 3 highest samples (one ridge can fill all 3) | one midpoint lift | every peak (LOS Simple) / + reflections | each separate hill, top 8 |
| Uses real altitude | — | **no** (ground + 1.5 m) | yes | yes | yes |
| Whole path checked | — | first 10 km only | yes (engine intersect) | yes | yes |
| Per-radio range respected | yes (hard cut) | ignored by model | yes | via power budget | yes, terrain scales it |
| Frequency matters | no | yes | no | yes | no |
| Simultaneous TX safe | yes | races (global slots) | yes | yes | yes (per-stream DSP in TS) |
| Jamming | no | yes | no | no | no (EW planned) |

## Takeaways for LC
- Nothing in 506 is worth porting for terrain; its physics is no gentler than LC's gameplay model (as the
  10-28 survey found) and it has the three geometry bugs above. LC already avoids all three.
- Ideas that are worth keeping: 506's jammer (relevant to the planned EW major); ACRE's multipath "leak round
  hills" as a possible softening if Duke finds deep valleys too dead; frequency dependence only if EW needs it.
- Vanilla's engine `quality` is unusable for terrain; LC is right to ignore it.
