# Troubleshooting

## First checks

**Read the status notice.** It appears once, a couple of seconds after first spawning in, and names whichever part of the chain is
missing. Most reports of "the mod does not work" are the plugin not running or TeamSpeak not being
connected, and the notice says which. It is repeated in `console.log` as `[LC] Status: ...`, so it is
there even for a player who has hints and notifications turned off.

### The bridge files

Both live in `$profile/LimaCharlie/`, which for the published game is
`Documents/My Games/ArmaReforger/profile/LimaCharlie/`.

```bash
cat "$USERPROFILE/Documents/My Games/ArmaReforger/profile/LimaCharlie/plugin_state.json"
```

| Field | Should be | If not |
| --- | --- | --- |
| `pluginVersion` | matches the mod's protocol | Install the matching plugin |
| `tsConnected` | `true` | TeamSpeak is not connected to a server |
| `inGameChannel` | `true` in game | The configured channel does not exist, or the move failed |
| `peers` | number of other Lima Charlie players in the channel | 0 means nobody is pairing with you |
| `gameSeq` | rising | The game is not writing; the mod is not running |

The game log also prints a status line whenever any of it changes:

```
[LC] Plugin 2.0.0: TeamSpeak connected=1, client id=3, in game channel=1, peers=1
```

Game logs are in `Documents/My Games/ArmaReforger/logs/logs_<timestamp>/console.log`.

## Left in the game channel after a crash

Quitting normally tells the plugin, and you are moved back to the channel you came from at once. A crash
cannot, so the plugin waits five minutes before deciding the game is gone. Move yourself back if you do not
want to wait; nothing is broken. The TeamSpeak log shows `Game state paused; holding the channel` when the
game stops writing, and `Left game` when it eventually gives up.

The same two lines appear when you alt-tab, which is deliberate: you keep the channel, and everyone else is
spared a join and leave notification every time you look at something else.

## No beeps at all

Beeps play through TeamSpeak's own sound player, from rendered copies under
`%APPDATA%/TS3Client/plugins/limacharlie/sounds/beepcache/`. If that folder cannot be created or written,
the TeamSpeak log says so and beeps fall back to being mixed directly into playback, which works but can be
overwritten by another plugin that does its own mixing.

Worth checking, in this order:

1. **TeamSpeak's sound pack is not switched off.** Options → Notifications: with *Sounds deactivated*
   selected, the player we hand beeps to makes no sound at all. This is the common one.
2. **Sound pack volume is up**, in the same place. It is the ceiling our beep volume scales down from.
3. The beep set on that channel is not `No beeps`.
4. The beep volume is not wound down to silent — it shows beside the beep set on the radio entry.

Voices never go through the sound pack, so "I can hear people but no beeps" points squarely at the first
two.

## A transmission sounds too quiet

While anyone is coming in on a radio, and the server's `diagnostics` is `COMPREHENSIVE` (from the build after
2.0.8; earlier plugins log it whatever the setting), the TeamSpeak log gets a line a second for them:

```
Radio rx player 3: in -24.1 dB, direct gain 0.03/0.02 out -55.0 dB, radio gain 0.80/0.00 quality 1.00 out -21.7 dB
```

- **`in`** is their voice as TeamSpeak delivered it, before Lima Charlie touched it. If this is low, the
  problem is upstream: their microphone level, or something else in TeamSpeak changing the stream.
- **`radio gain`** is left/right, the channel volume times a fixed 0.8, and it never varies with distance.
  0 in one ear means that channel is routed to the other.
- **`quality`** is 1.00 within the clean share of the radio's range and falls towards 0 at its edge; below 1
  the voice is garbled and partly masked by static.
- **`out`** for each path is what it produced. The radio's `out` should track its `in` for a given gain and
  quality, wherever the speaker is standing.

Comparing two lines, one from a speaker you can also hear in person and one from someone out of earshot,
shows which of those three moved.

## Diagnostic logging

`diagnostics` in `server.json` (or `m_eDiagnostics` in `Configs/LC/Settings.conf`) is `OFF`, `REGULAR` or
`COMPREHENSIVE`. The client's settings line says which: `diagnostics regular`.

**REGULAR** (the default) logs only when something happens, plus a summary a minute. Ask for the player's
console log first; it usually already holds the answer:

```
[LC] tx start CHANNEL radio 1234:0 45000 kHz on transmit key 1
[LC] tx end CHANNEL after 2140 ms
[LC] rx start player 7 on radio 1234:0 45000 kHz, quality 0.82
[LC] rx end player 7 on radio 1234:0 after 3310 ms, worst quality 0.64
[LC] tx refused: transmit key spam lockout
[LC] radios [...]                      (the radio list, when it changes; checked every 3 s)
[LC] rooms listener Barn_01 room 2, 96 m3 | layout 4 areas, 5 portals, ... done
[LC] Plugin stopped answering: no new plugin_state for 3000 ms
[LC] summary 60 s: writes 620, plugin states 240, nearby avg 3.2 max 6, muffle by rooms 1500 by trace 480, traces 310, far outdoors 0, room probes 0, trace time 4 ms over 410 TraceMove (9.8 us each, session 52310), tx 4 (8200 ms), rx 6, peers 11 | listener outdoors | layout none
```

- **tx / rx** — every transmission sent and heard. A transmission someone says they made that never shows as
  `rx start` here never reached this client's plugin.
- **summary** — `writes` and `plugin states` are the two halves of the bridge (a stalled plugin shows states
  near 0); `room probes` above 0 means a building type was being mapped that minute. `trace time` is
  what the voice occlusion traces cost this client that minute. `us each` should stay around 10-30 and
  not climb with `session`, the running count of traces since this client joined. A climb would mean
  the reused-`TraceParam` slowdown fixed in this version is back
  (docs/investigations/2026-12-31-traceparam-reuse.md). The time is summed from
  whole-millisecond readings, so it is only meaningful over a few hundred traces.
- The `Plugin ...` state line (always on) now includes `mic muted`.

**COMPREHENSIVE** adds both sides of the bridge once a second, as the old `diagnosticLog` did. That
includes a Game Master in the editor. Several kilobytes a second on a full server: for deliberate tests.
An old `"diagnosticLog": true` in `server.json` still means COMPREHENSIVE; `false` is ignored.

## Room diagnostics

`roomDiagnosticLog` in `server.json`, or `m_bRoomDiagnosticLog 1` in the mod's config, logs one line a second per client about the engine's room model, which is what
decides muffling for anyone in a building:

```
[LC] rooms listener Barn_01 room 2, 96 m3 | layout 4 areas, 5 portals, 5 usable, 0 unfound, 3712 cells, done | portals 0:0 1:100 2:0B 3:0 | rooms 3 traced 1 | 4 Barn_01 room 2, 96 m3 R 0.00, 7 outdoors T 0.60
```

- **listener** — the room you are in, and its volume.
- **layout** — how much of that building type has been mapped. `unfound` portals are doorways the engine
  reports but probing never located; the layout still works without them. `saved` means it was read from
  `$profile/LimaCharlie/rooms/` this session rather than mapped from nothing.
- **portals** — how open each doorway is, as a percentage, with `B` for one that blocks sound (an intact
  window), `S` for one that passes sound anyway (broken glass), `X` for disabled. **Open a door and watch
  the number change** — that confirms the engine keeps this up to date.
- **rooms N traced M** — how many nearby players the room model answered for, and how many still needed
  traces.
- Then per player: their room, `R` if the room model decided their muffle or `T` if a trace did, the muffle
  itself, and in brackets what the last trace for them hit.

That bracket is how to chase down something muffling when it should not:

```
7 outdoors T 0.60 [Lamppost_01 0.3m skip2]
7 outdoors T 0.60 [Wall_Concrete_01 4.0m]
7 outdoors T 0.60 [world]
```

- A **name and a width** is the thing that blocked. Under 0.8 m across should have been ignored, so seeing
  one there means the filter did not reject it.
- **`sN`** after the width is how much of that thing's bounding box its colliders fill: `s0.95` is a solid
  wall, `s0.10` something you could see straight through. Diagnostic only for now — if it separates the
  two cleanly across enough props, it can replace both the name list and the width test with one
  measurement.
- **`skipN`** counts props the trace ignored on the way. A narrow thing named as cover *without* a `skip`
  count means the engine never consulted our filter at all, which is a different problem from the
  threshold being wrong.
- **`world`** is terrain or other geometry with no entity behind it, which always counts as cover.
- **`clear`** means that trace found nothing, so the muffle came from the other direction or from the rooms.

If `traced` stays high while everyone is indoors together, the building has no room model and traces are
doing the work, which is the intended fallback.

**Sending half** — the whole game state as written:

```
[LC] game_state {"v":7,"seq":362,...,"tx":2,"txRadio":"-2147482979:1",...}
```

**Receiving half** — what the plugin reports back:

```
[LC] plugin_state peers=1, selfTalking=0, talking='', radioRx='', radioHeard='4,123:1,38000,0.95;'
```

`radioHeard` is the decisive field. It lists every radio transmission that client is actually hearing, as
`playerId,radioId,frequency,quality`.

Take the setting back out afterwards — a line a second per client is noisy in a real session.

## "Nobody hears my radio"

Read `tx` and `txRadio` in your own `game_state` line while holding the key:

- **`tx` stays 0** — the transmission never resolved. Check the key is bound, the radio is switched on and
  not muted, and you are not inside the anti-spam lockout.
- **`tx` is 2 or 3 with a `txRadio` that matches an `id` in `radios[]`** — your side is correct and the
  problem is downstream. Check the listener's `radioHeard`.
- **`txRadio` names a radio you did not mean** — the wrong entry is assigned to that key.

Then on the listener: if your transmission appears in their `radioHeard`, the announcement arrived and the
problem is in the audio path. If it never appears, it never reached them — check that both are in the same
TeamSpeak channel and reporting the same session token.

**Solo testing cannot prove transmission works.** The announcement goes to your current TeamSpeak channel;
with nobody in it, the call succeeds and reaches no one. TeamSpeak showing you as talking only proves the
microphone opened.

## "I can hear them but they can't hear me", or the reverse

Reception and transmission take different paths, so an asymmetry is expected to have different causes:

- **Transmission** depends on your client resolving a transmit entry, the plugin finding that radio in
  `radios[]`, and the announcement reaching the channel.
- **Reception** depends only on the plugin reading announcements and your own radios matching frequency and
  encryption key.

Reception working proves the protocol versions match, since a version mismatch rejects the whole file.

## "My microphone never opens"

Nothing in Lima Charlie touches your microphone any more, so this is TeamSpeak's own setup: check its
capture device and mode as you would for any other channel. If TeamSpeak shows you as talking and nobody
hears you, the problem is elsewhere — read the status notice and `peers`.

**Builds before 1.0.7 gated the microphone on the game's transmit keys**, by holding TeamSpeak's own local
mute shut whenever no key was held. On those, voice activation could not open the microphone at all, and a
session that ended while it was shut could leave TeamSpeak muted afterwards. If a player is stuck muted
after running one, unmute the microphone in TeamSpeak once; from 1.0.7 nothing touches it again.

From 1.0.8 the status notice says so outright: **"Microphone: muted in TeamSpeak"**, whenever the local
mute, the mute toggle or a muted speaker is holding it shut.

## Keybinds show as unbound but work

The action is missing `FilterPreset` on its `InputSourceValue`, or a row in `keyBindingMenu.conf`. Both are
needed for the menu to display a binding it can also write to.

## Installing the plugin does nothing

TeamSpeak holds `limacharlie_win64.dll` open while running. Close it completely before installing. To confirm what
is actually loaded, check the TeamSpeak log in `%APPDATA%/TS3Client/logs/` for the
`Lima Charlie <version> started` line, or read `pluginVersion` from `plugin_state.json`.

## `World doesn't contain RadioManagerEntity`

A vanilla warning, not ours. A `TransmitterTower_01_small` streamed into a world that has no game mode
setup config, so no radio manager exists. Harmless in a test world; it means the world lacks a proper game
mode, not that Lima Charlie is broken.

## Everything went quiet after a mod update

Protocol mismatch. `lc_game_state_parse` rejects any file whose version it does not recognise, so the
plugin stops reading the game entirely — no direct speech, no radio, in both directions. Update the plugin
to match the mod.

## Known fragilities

- **Terrain answers can be missed.** The plugin waits 300 ms for a clearance answer and then assumes line
  of sight. A dropped answer silently removes the terrain effect for that transmission rather than
  reporting anything.
