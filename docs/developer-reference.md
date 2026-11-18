# Developer reference

## Layout

```
ArmaReforgerWorkbench/addons/Lima Charlie/   the published mod, nothing else
  Configs/  Missions/  Scripts/  UI/  worlds/  addon.gproj

~/Lima Charlie/
  plugin/      TeamSpeak plugin: src, test, third_party, sounds, build.bat, package.py
  reference/   unpacked mods, ACRE2/TFAR PBOs, vanilla dumps, RESEARCH_NOTES.md
  docs/        this documentation
```

**Nothing but addon content may live in the addon folder.** Workbench packs `.c` files from anywhere inside
it, so the plugin's C sources will end up in `data.pak` on every publish if they are in the addon folder.

## Building the plugin

```bash
"~/Lima Charlie/plugin/build.bat"
```

Needs Visual Studio 2022 Build Tools with the C++ workload; the script finds it through `vswhere` if `cl`
is not already on the path. It compiles the DLL, compiles and **runs** the offline tests, and packages
`build/LimaCharlie_<version>.ts3_plugin`. A failing test stops the build.

`build.bat` does `pushd "%~dp0"`, so it is path-independent and can be moved anywhere.

Version and protocol live in `src/lc_version.h`; see **Versioning and releases** below for what to bump.

`package.py` builds the `.ts3_plugin` zip with directory entries and DOS file attributes, mimicking TFAR's
package — TeamSpeak's installer extracted 0-byte files from the plain zip .NET produced.

**`sounds/vanilla` is excluded from the package.** It is the game's own roger beep, built from Bohemia's
samples by `tools/make_vanilla_beeps.py`, and unlike the TFAR and ACRE sets alongside it those samples carry
no licence covering redistribution — so nothing we hand to a player contains them. The set stays selectable
in game: anyone who runs the script against their own install gets the folder and the beeps work. Build with
`LC_PACKAGE_VANILLA=1` to keep it in a package that is not going anywhere.

## Versioning and releases

Version numbers matter for the **plugin**, not the addon: the Reforger Workshop keeps every published
version of a mod, so the addon's history is recoverable from there. The plugin has no such store, and it
has to be matched to the mod it is bridged to, so it carries the scheme.

`MAJOR.STABLE.DEV`, in `plugin/src/lc_version.h`:

| Position | Bumped for | Example |
| --- | --- | --- |
| **Major** | The first public release, and each major feature afterwards | 2.0.0 → 3.0.0 for electronic warfare |
| **Stable** | Bug fixes and small feature changes | 1.0.0 → 1.1.0 |
| **Dev** | Testing new features or changes | 1.1.0 → 1.1.1 |

The first public release is **1.0.0**.

New features are developed on their own GitHub branch, never straight onto `main`. The branch merges to
`main` as part of the major release that introduces the feature — so `main` only ever moves from one
released state to the next, and a half-finished feature never sits in it.

`LC_PROTOCOL_VERSION` is independent of all three and only moves when the bridge format changes
incompatibly; it must be bumped together with `LC_GameStateWriter.PROTOCOL_VERSION` on the game side. A
plugin rejects a game state whose protocol it does not recognise outright, so the two halves must ship
together whenever it changes.

## The bridge

Both files live in `$profile/LimaCharlie/`.

### `game_state.json` — game to plugin

Written at 20 Hz while someone nearby is talking (or you are), 10 Hz otherwise, at once when someone nearby
starts talking, and immediately on any change to transmit state,
voice range, terrain links or the sound queue. Radio state is rebuilt on the write itself rather than
compared every frame, so a radio setting reaches the plugin at the next scheduled write — at most 100 ms,
and in practice sooner, since the settings that change it all queue a sound, which forces a write.
Protocol 9.

```json
{
  "v": 9, "seq": 42, "inGame": true,
  "session": { "token": "...", "playerId": 1, "playerName": "Name",
               "tsChannel": "LimaCharlie", "tsChannelPassword": "",
               "modVersion": "1.0.0" },
  "self": { "alive": true, "pos": [x,y,z], "dir": [x,y,z], "tx": 2,
            "txFrequency": 45000, "txRadio": "123:1", "voiceRange": 20,
            "cleanFraction": 0.35, "beepFraction": 0.9, "unlimitedRx": false,
            "diagnostics": 1, "roomVolume": 96, "beepVolume": 1,
            "hearing": { "direct": { "gainDb": 4, "highPassHz": 200, "lowPassHz": 6000, "drive": 0.04 },
                         "radio":  { "gainDb": 0, "highPassHz": 0, "lowPassHz": 0, "drive": 0 } },
            "radios": [ { "id": "123:1", "freq": 45000, "range": 1500, "key": "US",
                          "rx": true, "ear": 1, "volume": 0.8, "beep": "tfar_sw",
                          "halfDuplex": 0 } ],
            "sounds": [ { "seq": 3, "set": "ui", "name": "deny", "ear": 0, "volume": 1 } ] },
  "players": [ { "id": 2, "alive": true, "pos": [x,y,z], "muffle": 0.6, "room": 0.35 } ],
  "links":   [ { "id": 2, "clearance": 35, "hills": [35, 12] } ]
}
```

- `self.pos`/`dir` are the **listener** (camera). `players[].pos` is the speaker's head.
- `self.diagnostics` (optional, after 2.0.8) is the server's diagnostic level: 0 off, 1 regular, 2 comprehensive.
  The plugin's once-a-second radio level lines only run at 2. Missing reads as 0.
- `self.alive` means "can hear anything", not literally alive — it is true for an unconscious player and
  for a bodiless Game Master. `players[].alive` is the other question, "can be heard", which an unconscious
  player cannot be. `LC_Life` owns both.
- Nothing touches `CLIENT_INPUT_DEACTIVATED`. TeamSpeak decides when a client is talking, by whatever the
  player has it set to, and the game only decides where that voice goes.
- `tx` mirrors `EVONTransmitType`: 0 none, 1 direct, 2 channel, 3 long range.
- `radios[].id` is `<radio RplId>:<transceiver number>`, unique among the player's own radios.
- `radios[].range` is the announced range, which is 1000000 for a Game Master with the editor open.
- `players[]` holds only players within 60 m; `muffle` is 0 clear to 1 fully obstructed. `room` is how
  much of the listener's room that voice fills, which scales the reverb send only: 1 in the same room,
  0.35 elsewhere in the building, 0.1 from outdoors. New in protocol 8.
- `links[]` answers the plugin's `radioRx` requests with the terrain to that transmitter: `hills` is every
  hill above the line of sight, as its height in metres, highest first (up to 8), and `clearance` the
  highest. Both are already scaled by the server's terrain setting. `hills` is new in 2.0.5 without a
  protocol bump: a plugin that finds no `hills` treats `clearance` as one hill, and a 2.0.4 plugin reads only
  `clearance` with its old TFAR formula, so mismatched halves still work but disagree on how much a hill
  costs.
- `sounds[]` is a queue with increasing `seq`; the plugin plays each once.
- `roomVolume` is the volume in m³ of the room the listener is standing in, 0 outdoors. It sizes the
  plugin's room reverb. New in protocol 8.
- `beepVolume` is the player's one beep volume for every channel, 0..1, clamped on the way in. The plugin
  multiplies it into `radios[].volume` wherever it plays a beep and nowhere else, so it never touches a
  voice. New in protocol 9.
- `hearing` is optional and present only while another mod reports the local player's hearing through
  `LC_Hearing` (see [Hearing hook for other mods](#hearing-hook-for-other-mods)). It is already combined
  across mods and range-checked. 0 means unchanged in every field. New in 2.0.5 without a protocol bump:
  an older plugin ignores it and plays voices as before, a newer plugin reads its absence as unchanged.
- `players[].alive` follows the server's `unconsciousCanSpeak` setting: with it on, an unconscious player
  is still audible. Radios are refused while unconscious either way, by vanilla's own activation.

### `plugin_state.json` — plugin to game

Written atomically at 4 Hz or faster.

```json
{ "v": 9, "seq": 971, "gameSeq": 445, "pluginVersion": "2.0.0", "inGame": false,
  "tsConnected": true, "tsClientId": 3, "inGameChannel": false, "peers": 0,
  "selfTalking": true, "micMuted": false, "talking": "", "ranges": "", "radioRx": "", "radioHeard": "" }
```

- `micMuted` — TeamSpeak is holding the microphone shut, by its local mute, its mute toggle, or a muted
  speaker. Nothing here sets it; it is reported so the status notice can say why nobody can hear you.
- `talking` — comma-delimited player ids currently speaking.
- `ranges` — `playerId:metres,` for every peer: how far their voice carries, rounded up. The game treats a
  talker further off than that plus 5 m as silent. Absent from older plugins, which means "always in earshot".
- `radioRx` — `playerId,x,y,z;` requests for terrain clearance the game should answer.
- `radioHeard` — `playerId,radioId,frequency,quality;` for every transmission actually being heard.

### `server.json` — server overrides

Holds every server setting under a plain name: `teamspeakChannel`, `teamspeakChannelPassword`,
`cleanRangePercent`, `beepRangePercent`, `terrainEffectPercent`, `gameMasterUnlimitedRange`, `aiHearing`,
`diagnostics` (`OFF`/`REGULAR`/`COMPREHENSIVE`; legacy `diagnosticLog: true` = `COMPREHENSIVE`),
`roomDiagnosticLog`, `channelNaming`, `channelLabels`. On the session RPC these travel in the flags int:
bit 0 comprehensive, bit 1 room log, bit 2 unconscious speech, bit 3 regular (set for comprehensive too),
bit 4 `hideRadioRoles`, bit 5 `hideDirectSpeechDisplay`. Also `hideRadioRoles`, `hideDirectSpeechDisplay` in server.json.

Read last, after the defaults, `Settings.conf` and the mission header, and it wins over all of them because
it is the only layer an operator can change without republishing. Applied key by key through
`DoesKeyExist`, so a file with one key overrides one setting. Written out in full by `WriteTemplate()` the
first session it is missing. See [server-settings.md](server-settings.md) for the key formats.

## Hearing hook for other mods

Lets another mod (an ear protection headset, earplugs) change how the local player hears Lima Charlie
voices, without either mod depending on the other: a separate compat addon that depends on both calls it.
Lima Charlie knows nothing about the other mod's modes; the compat turns each mode into effects.

```c
LC_HearingProfile profile = new LC_HearingProfile();   // every field 0 = unchanged
profile.m_fDirectGainDb = 4;          // nearby voices, dB, -40 .. +12
profile.m_fDirectHighPassHz = 200;    // 0 = no filter, else 20 .. 20000
profile.m_fDirectLowPassHz = 6000;    // 0 = no filter, else 20 .. 20000
profile.m_fDirectDrive = 0.04;        // soft clipper, 0 none .. 1 heavy
// m_fRadioGainDb, m_fRadioHighPassHz, m_fRadioLowPassHz, m_fRadioDrive: the same for radio voices
LC_Hearing.SetLocalProfile("MyMod_EarPro", profile);   // null clears this source only
```

- **Contract.** Classes and field names are frozen once released: fields may be added (defaulting to 0 =
  unchanged), never renamed or removed. `SetLocalProfile` copies the values.
- **Sources.** Each mod reports under its own stable key; clearing one never clears another.
- **Expiry.** A source not refreshed within 1 s (`LC_Hearing.EXPIRY_MS`, measured on
  `System.GetTickCount()`, the clock the bridge writer uses) is dropped, so refresh at least once a
  second and clear explicitly on Off, no headset or teardown. The expiry is the fallback, not the plan.
  A late `null` from a previous world clears the source until its next refresh.
- **Ranges.** Each value is clamped on the way in and again by the plugin. 0 stays 0 before any clamp, so an
  unset cut-off never turns into a 20 Hz filter. Anything not a finite number reads as 0.
- **Combining sources.** Gains add (then clamp to -40 .. +12); filters stack in series, so the highest
  high-pass and the lowest low-pass win; the strongest drive wins.
- **Where it acts.** Nearby voices: after distance, panning and occlusion muffling, before the room reverb
  send, so a room's tail is heard through the headset too. Radio voices: after the radio effect (band,
  garble), before the ear the radio is set to. Radio beeps and UI sounds are never touched. Filters are
  12 dB/octave (one biquad each, Q 0.707). Drive is a `tanh` soft clipper level matched at speech level,
  multiplier `1 + 9 x drive`. Gain changes ramp across one audio buffer; cut-off changes keep the
  filter's history; a filter coming in starts from silence.
- **What it cannot do.** It is an approximation of a headset, not a copy of a game audio chain: no EQ bands,
  resonance or compressor, and nothing a gunshot in the game could drive, since TeamSpeak never hears the
  game.
- **Seeing it work.** The game logs `[LC] Hearing {...}` whenever the combined profile changes and
  `[LC] Hearing unchanged` when it ends; the plugin logs `Hearing: direct ...; radio ...` on each change
  to the TeamSpeak log. With the server's troubleshooting setting on, it is in every logged `game_state`.
- **Versions.** The classes exist from mod 2.0.5; the plugin acts on them from 2.0.5. An older plugin
  silently leaves voices unchanged; the game logs the plugin's version as `[LC] Plugin <version>: ...`.

## Plugin commands

Between plugins, over the TeamSpeak channel.

```
LC1|HELLO|<token>|<playerId>|<voiceRange>|<pluginVersion>|<modVersion>
LC1|RTX|<token>|<playerId>|<on>|<frequency>|<range>|<x>|<y>|<z>|<encryptionKey>
```

`HELLO` re-broadcasts every 10 seconds and whenever a newcomer needs to learn us; peers expire after 35
seconds. `RTX` refreshes every second while transmitting, on a move over 25 m, and once with `on=0` on
release.

Every field after the player id is optional, parsed left to right and skipped if absent, so a build that
sends a shorter `HELLO` is still understood — it just leaves those fields empty. The two versions exist for
the info panel below; `modVersion` is whatever the game put in `session.modVersion`, which comes from the
`LC_Version.VERSION` constant in the scripts.

## TeamSpeak info panel

Click a client in TeamSpeak and the info frame shows, under the heading `Lima Charlie`:

```
Connected to game: Yes
Plugin version: 2.0.8
Addon version: 2.0.8
```

TeamSpeak only draws this if the plugin exports all three of `ts3plugin_infoTitle` (the heading),
`ts3plugin_infoData` (the lines) and `ts3plugin_freeMemory`. Leave one out and nothing appears, with no
error anywhere.

For yourself the lines come from `lc_core_status`, the live game state. For anyone else they come from that
client's TeamSpeak meta data (`CLIENT_META_DATA`), which the server gives to everyone who can see the
client. That is what makes it work across channels and for people who are not in a game, neither of which a
`HELLO` reaches. Each plugin keeps one section in its own meta data (`lc_presence.c`):

```
<lc>connected|plugin version|addon version</lc>      e.g. <lc>1|2.0.8|2.0.8</lc>, <lc>0|2.0.8|</lc>
```

`connected` is 1 while the game is running with the addon; the addon version is only known then, and shows
as `unknown` otherwise. The meta data string is shared: TFAR and ACRE2 each keep their own tagged section in
it, so we only ever replace ours and pass the rest through. The worker compares the section with what it
should say every 2 s, because another plugin can rewrite the whole string, and writes at most once in 5 s,
because each write counts against the server's flood limit. The section is removed when the plugin unloads.

Versions read from someone else's meta data are cut to 31 version characters before they are shown, since
the info frame renders BBCode. A client running a build that predates the section is still shown while it
is sending us `HELLO`s (same channel, in game). A client with no plugin shows nothing.

## How beeps reach your ears

Beeps are WAVs in the plugin's `sounds/<set>/` folders, handed to TeamSpeak's own player with
`ts3Functions.playWaveFile`. That API takes a path and nothing else, so the ear and the volume are baked into
a rendered copy: `sounds/beepcache/<set>_<name>_e<ear>_v<step>.wav`, 48 kHz 16-bit stereo, written the first
time that combination is asked for and reused after. Volume is quantised to twenty steps to keep the number
of files down, and the cache is emptied on every load so a plugin update cannot leave an old rendering of a
changed beep behind.

Before 1.0.13 they were written into the mixed playback buffer instead, in
`ts3plugin_onEditMixedPlaybackVoiceDataEvent`. That buffer is shared with every plugin the client has loaded,
handed to each in load order, and a plugin that overwrites rather than adds to it destroys whatever is
already there. Coalition VON did that on a tester's machine and the beeps tore; nothing about our own mixing
could have prevented it, because we load first. TeamSpeak's player is out of reach of all of them.

That code is still there as a fallback, used when the cache directory cannot be made or written — a
read-only install, or a locked-down profile. The log says which happened.

Voices are unaffected and still go through `ts3plugin_onEditPostProcessVoiceDataEvent` per speaker.

## Timings

| Constant | Value | Where |
| --- | --- | --- |
| Plugin worker poll | 5 ms in game, 50 ms idle | `lc_core.c` |
| Game state stale | 3000 ms | `lc_core.c` |
| Game state grace | 300000 ms | `lc_core.c` |
| Transmit stop debounce | 300 ms | `lc_core.c` |
| Terrain link wait | 300 ms | `lc_core.c` |
| Transmission max age | 3500 ms | `lc_core.c` |
| Occlusion refresh | talkers 50 ms on a body move of max(0.5 m, 5% of the distance) / 1 s; silent 2 s / 10 s while nobody nearby talks; 3 traces or 2 ms a write; 60 m; both outdoors > 30 m untraced; talkers beyond their voice range + 5 m count as silent; a still-blocked path keeps its obstacle count 1 s before the reverse trace runs again | `LC_GameStateWriter.c` |
| Player upkeep | talking nearby: every write; silent nearby: 250 ms, last entry rewritten in between; out of range: (distance - 60 m) / 60 m/s, max 2 s; not streamed in: 500 ms; all at once on a 10 m listener jump | `LC_GameStateWriter.c` |
| AI hearing cover checks | none inside the two-wall range; 60 a second server-wide, then one wall assumed | `LC_AIHearing.c` |
| Terrain link refresh | 1000 ms, or 10 m of movement | `LC_RadioLinks.c` |
| AI hearing report | 1000 ms | `LC_Client.c` |
| Sound event retention | 1000 ms | `LC_SoundQueue.c` |

Those two windows answer different questions. **Stale** (3 s) means the game is not ticking — alt-tabbed,
minimised, hitching or gone — and only ends the radio transmission, so a frozen game cannot hold a transmit
key open on the net. **Grace** (5 min) is how long a game that has stopped writing still counts as being
played, for the TeamSpeak channel, the peer list and the voices. A normal exit writes `inGame:false`, which
is immediate, so the grace only decides how long a crashed game keeps you in the game channel — and that is
much cheaper than moving everyone out of the channel and back in whenever they alt-tab, since every move is
a notification for everyone else in it.

The worker only raises the Windows timer resolution to 1 ms while a game is running; the setting is
process-wide and costs power system-wide, and TeamSpeak is usually open far longer than Reforger is.

## Script map

| Area | Files |
| --- | --- |
| Client loop | `LC_Client.c` |
| Bridge | `LC_GameStateWriter.c`, `LC_PluginStateReader.c`, `LC_Json.c`, `LC_SoundQueue.c` |
| Session and settings | `LC_Session.c`, `LC_Settings.c`, `LC_ServerSettings.c`, `LC_MissionHeader.c`, `LC_PlayerController.c`, `LC_BaseGameMode.c` |
| Radios | `LC_Radio.c`, `LC_RadioSettings.c`, `LC_RadioMode.c`, `LC_RadioLinks.c`, `LC_Terrain.c`, `LC_VONEntryRadio.c`, `LC_FrequencyInput.c` |
| Channel names | `LC_ChannelLabel.c`, `LC_ChannelLabels.c` |
| Voice | `LC_VONController.c`, `LC_VoiceLevel.c`, `LC_Occlusion.c`, `LC_Rooms.c`, `LC_Hearing.c` (hook for other mods) |
| AI | `LC_AIHearing.c`, `LC_AIConfigComponent.c`, `LC_VoiceDangerEvent.c` |
| UI | `LC_Hud.c`, `LC_VonDisplay.c`, `LC_VonDisplayFeed.c`, `LC_VONMenu.c`, `LC_VONEntryComponent.c` |

## Enfusion notes

- A `modded` class that carries container attributes **must repeat `[BaseContainerProps()]`**, or prefabs
  fail to load that member. It is not inherited.
- `SCR_MissionHeader` declares no `[BaseContainerProps()]`, matching vanilla.
- `.conf` files at the same path in different addons **layer and merge by object GUID**.
- Menu-visible keybinds need `FilterPreset "click"` on the `InputSourceValue` plus a matching `Filter`
  block, and a row in `keyBindingMenu.conf` with `m_sPreset`. Without them a binding works but shows as
  unbound.
- Vanilla RPCs take at most 8 arguments. The settings RPC is at 8.
- `set` and `event` are reserved in Enforce Script.
- There is no compile-time detection of other addons, so soft compatibility needs a separate compat addon.
