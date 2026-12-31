# Work log — Lima Charlie

The running journal (`_Rules/PROJECT-DEFAULTS.md` → Working loop). Read the top at the start of a
session; update after each meaningful step and before ending one. Never rewrite or delete old entries.

## Done
- 2.0.4 released (mod + plugin), protocol 9 (was mis-noted as 6); radio keys open the TeamSpeak mic, transmit-key picker (CHANGELOG.md).
- Direct speech with voice levels, occlusion (room model + traces), room reverb, radios with garble and
  terrain, AI hearing, Game Master support (docs/how-it-works.md).
- Verified in multiplayer earlier: attenuation, muffling, range switching (2-player test, 2026-09-14).

## To do
- `perf/40-player-pass` merged to `main` and pushed (2026-12-31, Duke's request), version **not** bumped:
  `plugin/build/LimaCharlie_2.0.8.ts3_plugin` and the mod still say 2.0.8 but differ from the 2.0.8 handed
  out. Bump `lc_version.h` + `LC_Version.VERSION` before giving anyone a build. Still open: a real-server
  crowd session (summary line `trace time` should stay flat); port the TraceParam fix to the 3.0 DEV addon.
- Branch `hearing-hook` (2.0.5, testing): `LC_Hearing` hook for ear-pro mods (OTAC Ear Pro compat first).
  Built + offline tests pass; Workbench Game module compiles. Not yet run in game: needs a compat (or a
  test caller) and a 2-client TeamSpeak listening test. Release number (2.0.5 vs 2.1.0) is Duke's call.
- Next planned major: electronic warfare (own branch, merged with the major release).
- Not yet tested: retail game client with BattlEye.
- Decide whether `WorkshopCoverPicture.*` and the new `PROJECT.md` / `docs/research/` / this file get committed.

## Touch-ups
- Terrain answers can be missed: plugin assumes line of sight after 300 ms without reporting it (docs/troubleshooting.md, Known fragilities).
- Wishlist not started: simplex/duplex, vehicle intercom component, babble languages, relays/satcom, EMP.

---

## 2026-10-19
- Migrated into `AReforgerWorkspace/Projects/Lima Charlie Non-Enfusion` (repo root, `addon` junction);
  `git status` clean against HEAD ee92f7b. Research notes moved to `docs/research/`. Worklog seeded from
  PROJECT.md, CHANGELOG.md and docs/ — no new development this session.

## 2026-10-28
- OTAC Ear Pro compat survey (2026-10-27): coexists with LC as is, no shared files/classes; its audio
  shapes the game mixer only. Agreed route: generic LC hook + a separate compat addon on the OTAC side.
- Checked local vs GitHub: local `main` = origin/main 71b7e2b (2.0.4 + docs), 9 commits past tag v2.0.1;
  GitHub's latest release is still v2.0.1 (2.0.2-2.0.4 never got GitHub releases). Nothing uncommitted.
- Built the hook on `hearing-hook`, answering OTAC's review (zero = bypass before clamps, per-source
  clearing, combination rules, 1 s expiry on `System.GetTickCount()`, room reverb heard through the
  headset, radio separate, no protocol bump). Contract in docs/developer-reference.md.
  Evidence: `plugin\build.bat` clean at /W4, "All checks passed" incl. new parse + headset DSP tests;
  `reforger_check_enforce` clean; Workbench log 07:45 Game module OK (5697 files) with LC loaded.
- Open: in-game test with a caller; tune with the OTAC side (High voice gain, drive amount).
- Branch `radio-tuning` (on top of `hearing-hook`): radio gain 0.8 -> 1.85 with a soft limiter (a04a4ea).
  Measured through lc_audio: full-volume radio was 5-6 dB under a talker beside you; now +2.1 dB at speech
  level, +1.5 raised, level at a shout, no clipping. Tests pass. Not yet heard in game.
- Survey written: docs/research/2026-10-28-terrain-autoconnect-vehicle-comms.md (terrain options A-D, CVON
  3.0.1 auto-connect, vehicle radios/intercoms in CVON/TFAR/ACRE2). Waiting on Duke: terrain option, go for
  auto-connect, vehicle comms scope.
- Radio gain 1.85 -> 1.72 (+18% over a voice beside you at speaking level), channels default to 80% (11405a3).
- Terrain A+B built, **uncommitted** on `radio-tuning`, awaiting Duke's OK on the numbers: game clearance is
  now the worst ground's height above the line of sight (no near-end blow-up, no 10 m minimum); plugin takes
  share = 0.5 * (1 - e^(-h/60)) of the range (no d/2000 term). Tests pass, Workbench compile OK 09:34.
  Docs (how-it-works Terrain, LC_Settings terrain description "100 is the TFAR model") still to update.
- Terrain revised (still **uncommitted**): game sends every hill above line of sight (`links[].hills`, top 8,
  `clearance` = highest kept for old plugins); plugin combines them as shares of what is left, per hill
  0.8 * (1 - e^(-h/95)), total cap 90%. Small hills as before, big ones stronger (250 m: 49% -> 74%).
  Build + tests pass, Workbench compile OK 09:44. Awaiting Duke's OK on the numbers; docs still to do.
- Terrain approved by Duke and committed with docs (how-it-works Terrain table, developer-reference links[],
  player guide, server settings/setup, in-game terrain setting description, CHANGELOG).

## 2026-10-29
- Duke is about to publish 2.0.5 (hearing hook + radio-tuning). Hook files unchanged since bb57f84; radio
  path now ends in the radio soft limiter after channel volume.
- OTAC handover revision 2 written for the OTAC side (outside the repo, Documents/Claude/
  LC-OTAC-EarPro-Handover.md): final contract, answers to OTAC's 28 Oct review, example rewritten for
  their static WriteSignals/UpdateLocalHearing (signatures to verify against their source), joint tests.

## 2026-10-29
- Release notes since 2.0.1: docs/release-notes-2.0.5.md; CHANGELOG 2.0.3 now lists the server.json log line.
- Clean plugin build from radio-tuning 46a874e: plugin/build/LimaCharlie_2.0.5.ts3_plugin (package.ini 2.0.5,
  DLL carries 2.0.5, vanilla beeps excluded), all checks passed. Not yet tested in game.
- New on GitHub, not ours this session: feature/3.0-comms and claude/gallant-knuth-zna9uk (3.0 plan docs only).

## 2026-11-03 (bugfix-2.0.6)
- Unit session logs (2.0.5, 4 clients) triaged before reading the external handover:
  docs/investigations/2026-11-03-session-logs.md. Confirmed: GM channel scramble = positional TX-key default
  over vanilla `m_aEntries`, reordered by vanilla `RemoveEntry`'s unordered `RemoveItem` (Tim's log, editor close);
  radio stutter contributor = OTAC `OT_VonDisplay` `m_wRole` VM exceptions on the "+N" VON slot, re-raised by our
  20 Hz feed (748 in the logs). Code hot spots (rooms Bellman-Ford per write, 117-area apartments; traces) not
  measured. Reverb fade in big spaces is by design. Terrain not captured. Nothing committed in the project.
- External FPS handover read and compared (investigation doc, "Comparison" section). Verified their room-scanner
  no-Finish bug, per-trace collider volume under room diagnostics, outdoor use of indoor graphs, LC reset at the
  20:47 reload; Linstone's plugin is 2.0.1; Parko's clock is UTC+10:30. Did their open diagnostic-flag audit: flags off
  = no optional work. Revised: mapped layouts add area-wide solver work over a session (fits "runway fixes it").
- Layout change (Duke): `addon\` (Workbench "Lima Charlie") now holds the **2.0.x line**; branch `bugfix-2.0.6` from
  `main` (= v2.0.5 + release docs). The 3.0 work lives in Workbench "Lima Charlie DEV", junctioned as `addon-dev\`
  (local only, in `.git/info/exclude`). DEV matched feature/3.0-comms 17bf712 at the switch (only two .edds.meta
  trailing newlines differ). feature/3.0-comms is 9 commits ahead of origin (unpushed).
- **2.0.6 fixes** on `bugfix-2.0.6` (both halves `2.0.6`, protocol 9):
  - scramble: modded `SCR_VONController.RemoveEntry` puts back the entry vanilla's `RemoveItem` swapped in;
    `LC_GetRadioEntries` lists GM editor entries last.
  - VON overflow: `LC_VonDisplay.LC_IsStuckOverflow` (additional and never active); the feed skips those speakers.
  - rooms: `Build` finishes on grid exhaustion, cap inside the loop; per-area adjacency at `Finish`; `LC_RoomPaths`
    cache (8 slots, keyed subscene + layout + source area, LRU), portals re-read every 250 ms, search
    (queue-based) only on a cost change.
  - diag: collider volume only when the room line is due.
  - plugin: per-player muffle and room glide (`lc_direct_voice_ease`, tau 200 ms) in `publish_voice`.
  - Evidence: plugin build /W4 clean, "All checks passed", `LimaCharlie_2.0.6.ts3_plugin`; enforce_check 37 files
    clean; Workbench (ClaudeDevTools → Lima Charlie) logs_2026-11-03_22-54-22 `22:54:28.683 Module: Game; loaded
    5697x files; 11155x classes`, 0 `SCRIPT (E)`.
  - NOT tested in play or MP: editor close and radio drop order, overflow with OTAC, apartment frame times, muffle
    glide by ear.

## 2026-11-04 (bugfix-2.0.6)
- Room occlusion / building paths performance pass: docs/investigations/2026-11-03-room-occlusion-performance.md
  (code read first, 2.0.6 investigation compared after). 2.0.6 already removes the big recurring cost (per-write
  solve, ~50x fewer script calls in the apartment). Still open, unmeasured: 8 path slots thrash at 9+ live
  buildings; `Locate` sphere query every write for any moving player (0.5 m OR 500 ms) and per-child callbacks;
  `GetPrefabName` per speaker per write in `GetLayout`; trace filter does casts + prefab name before the width
  test; portal costs read per slot not per building; unguarded portal index on a variant building. No code changed.
- Rooms fixes 1-5 + 7 committed (f9480cc): 32 path slots, per-building shared portal costs with global revision,
  Locate 150 ms minimum + per-query visited list, layout cached on LC_RoomLocation, layout ignored (and never
  mapped) when the instance's area/portal counts differ from the prefab's map, FilterCover width first. Evidence:
  enforce_check clean; Workbench logs_2026-11-03_22-54-22 `00:08:53 Module: Game; loaded 5697x files; 11158x
  classes`, no LC errors. Not run in MP.
- Whole-mod performance pass with Workbench timings: docs/investigations/2026-11-04-whole-mod-performance.md
  (bench sources + raw output in docs/investigations/bench/). Top items: mapping 3.6 ms/write x 313 writes in
  the apartment and never completes (cap 40,000 < ~71,000 cells, 87 portals unfound); game_state.json write
  ~0.4 ms/write (proxy); writer JSON 190-485 us/write (one append per player saves 13-30%); plugin_state poll
  108 us/50 ms; GetId rebuilt ~4x per radio per write. Steady state ~0.8-1 ms/write. No code changed by the pass.
- Waiting on Duke: mapping budget by portal count and/or layouts saved to $profile; writer JSON one-append;
  GetId cached on the entry.
- Duke: "Start on the fixes" (mapping budget + saved layouts, writer JSON, radio id cache). Done on bugfix-2.0.6:
  - mapping batch `clamp(12000/portals, 8, 128)`, cap 120,000; layouts saved/resumed in
    `$profile:LimaCharlie/rooms/<GUID>.txt` (every 4,000 cells, on finish, on walking out; strict validation).
  - writer: one append per player. Radio id + duplex cached on modded `SCR_VONEntryRadio` (keyed on transceiver).
  - Evidence: enforce_check clean; WB logs_2026-11-04_07-56-21 Game module 5697 files / 11158 classes, no LC
    errors; LCBench_Map in play mode: apartment 1.13 ms/write (was 3.6), 1,433 writes, all 310 portals found
    (270 usable, was 185), save/load/resume identical; house unchanged 0.45 ms. Radio ids correct in play-mode
    game_state.json. Docs: how-it-works, troubleshooting, CHANGELOG, whole-mod investigation follow-up.
  - Pushed to origin/bugfix-2.0.6 (cd86857) on Duke's go. NOT tested in MP. Bench left out of ClaudeDevTools (EMCP_WB_Ping.c restored). Bench room files remain in the
    Workbench profile (`profile/LimaCharlie/rooms/`), written by the mod itself.


## 2026-11-04 (bugfix-2.0.6, afternoon)
- Duke's list: picker reopens radio menu; status notice lifetime + mic line; diagnostics rework.
  - Picker: `LC_KeyAssignMenu` sets a flag on Choose/Back; `OnMenuClose` calls (100 ms later) modded
    `SCR_VONMenu.LC_Reopen` → `m_RadialController.OnInputOpen()` (the VON menu is a toggle,
    `m_bCloseOnReleaseOpen 0`; any ChimeraMenu open closes the radial via `SCR_RadialMenu.OnMenuOpened`).
    Not reopened when something else closed the picker.
  - Notice: root cause of "keeps displaying" = `SCR_HintEditorComponent` sets hint duration override -1
    (endless) while the GM editor is active. Notice now: once per connection, 1.5 s after first spawn (or
    editor open), hidden by us after 12 s (`HideHint(info)` only hides our own hint); no re-show on change;
    "Microphone: on/muted" line.
  - Diagnostics: `LC_EDiagnostics` OFF / REGULAR (default) / COMPREHENSIVE (= old diagnosticLog). Flags bit 3
    = regular. server.json key `diagnostics`; legacy `diagnosticLog: true` → COMPREHENSIVE, `false` ignored
    (every generated file has it). Regular = tx start/end, lockouts, rx start/end with worst quality, plugin
    stale/back, radios on change (3 s check), listener building/room on change, 60 s summary of counters.
    Room log: per-player part built only on the printing write.
  - Evidence: enforce_check 37 files clean; Workbench (ClaudeDevTools → Lima Charlie) logs_2026-11-04_11-49-04
    `11:49:11 OK 5697 files / 11159 classes`, no LC errors. NOT run in play: picker reopen, notice timing in
    GM editor, regular log lines/volume all unverified in game. Workbench left running (launched by me).
- Play-mode check (testWorld, Workbench via ClaudeDevTools, no TeamSpeak running):
  - logs_2026-11-04_11-49-04: settings line `diagnostics regular` with the old server.json
    (`diagnosticLog: false` ignored as intended); notice 1.6 s after `Client started`; `[LC] radios` line;
    `Plugin stopped answering` warning; `[LC] summary 60 s: writes 138, plugin states 1, ...` (2.3 Hz = the
    no-plugin rate). Found: the leftover plugin_state.json (2.0.1, connected) read once counted as a running
    plugin, so the notice said "connected".
  - Fix: `LC_PluginStateReader.IsPluginRunning` needs two different seqs read. Workbench restarted (my
    instance ignored a polite close; force-closed, no edits in it). logs_2026-11-04_11-59-29: Game module OK
    5697 / 11159, notice at 12:04:31.85 = 6 s grace after `Client started` and says "plugin: not running";
    no LC script errors.
  - Still NOT verified: picker reopen (needs real input), the hint actually disappearing after 12 s in the GM
    editor, tx/rx/building lines (need TeamSpeak + another player / a building).
- Duke: picker keys 1-4 / Esc = None; fold OTAC Core's VON display tweaks into LC (approved by OTAC; Duke picked
  background-coloured labels for all, two server settings on by default, no built-in nets).
  - Picker: new `LC_KeyAssignContext` (priority 50, actions LC_KeyAssign1-4 on KC_1-4, click filter) activated
    each frame in `OnMenuUpdate`; MenuBack now = Choose(-1). Not in the keybind menu (fixed keys).
  - VON display: label background = label colour, text white on RED/BLUE/PURPLE else black; unnamed labels
    reset to layout colours (white bg, black text). `hideRadioRoles` / `hideDirectSpeechDisplay` (flags bits
    4/5, server.json keys), applied in modded `SCR_VonDisplay` (OnReceive + UpdateTransmission set
    `m_bIsVONDirectDisabled`; role/SL hidden on receive, null-checked for the overflow line).
  - Evidence: enforce_check clean; WB restart logs_2026-11-04_12-48-53 Game module OK 5697/11159; play mode
    settings line `hide radio roles true, hide direct speech display true`, no input/script errors.
    NOT verified: keys 1-4/Esc in the picker, label look, role/direct hiding (needs input + a second player).
  - OTAC side still has its own `SCR_VonDisplay.UpdateTransmission` override; it should drop it (both would
    colour the label, last loaded wins) — Duke to pass on.
- Custom label colours (Duke: "Make the change"): `LC_EChannelColour.CUSTOM` (appended, numbers unchanged) +
  `ref Color m_CustomColour` (UIWidgets.ColorPicker); packed colour field = palette number or `#RRGGBB`
  (picker colour LinearToSRGB'd to hex on the server; hex parsed by hand with `ToAscii` on both sides); labels
  carry resolved sRGB; text white below Rec.601 brightness 150 (same split as before for the palette).
  - Evidence: enforce_check clean; WB logs_2026-11-04_12-58-41 Game OK 5697/11159; NET API test
    `LCTest_Colours` (bench/LCTest_Colours.c, run from ClaudeDevTools then removed) 8/8 ok: hex either case,
    bad hex -> white, names/numbers, UnpackToText round trip, palette split 01000011, picker
    FromSRGBA(73,179,255) -> "#49B3FF".
  - Assumed, not seen: a picker value in a real .conf is linear like FromSRGBA (vanilla feeds picker colours
    straight to widgets). The example `m_CustomColour 0.0666 0.4508 1 1` in server-settings.md is computed
    from that assumption. Label look in game not seen.
- Research: radio background bleed (battle sound heard behind a radio transmission):
  docs/research/2026-11-04-radio-background-bleed.md. No Arma 3 TFAR/ACRE add-on found (TFAR #1440: devs
  say real capture is impossible, one TS voice stream); Reforger precedent SH Battle Radio is gone (404, no
  archive). Recommended: sender's game collects shots/explosions/vehicle state while transmitting, plugins
  carry them by sendPluginCommand, receiver's plugin mixes samples into that speaker's radio path before
  `radio_tick`. Vanilla has script-readable mixer loudness (`Submix_L4`/`L3`, untested live). No code changed.
  Waiting on Duke: name of the Arma 3 mod; go/no-go and where it sits (after 3.0 suggested).
- Radio background bleed **shelved** by Duke: not a focus, no good way to source the samples. Write-up kept.
- Release notes written: docs/release-notes-2.0.6.md (bug fixes / performance / changes). Plugin
  build/LimaCharlie_2.0.6.ts3_plugin (2026-11-03 22:54) is current with plugin/src. release_check 2.0.6:
  0 errors, 3 warnings (VoiceLevel source PNGs without .meta, already in 2.0.5), enforce clean.
- Duke: commit 2.0.6 and merge bugfix-2.0.6 into main on GitHub. Cover pictures left uncommitted.

## 2026-11-08 (main = 2.0.6)
- Duke: "frame drops with many people inside buildings". Investigation: docs/investigations/2026-11-08-indoor-crowd-frame-drops.md.
  Logs: 7 Nov ops (Duke outdoors, ≤4 nearby) and 8 Nov OTAC (outdoors, 28 nearby, live) show no LC errors and no
  frame times. Correction: Duke was indoors on 7 Nov (5 types mapped 20:02-20:43, ≤4 nearby). 8 Nov (Ruha):
  Duke was in a building near the start but LC never placed him indoors (no room line, no room file), so only
  traces ran there: Ruha building missing room areas or not STATIC to the query, unverified. **Ops server.json has `roomDiagnosticLog: true`**: every
  client then measures collider volume (`GetVolumeFromColliders`) of each traced blocker, usually the whole building,
  for up to 12 traces on the write that prints, once a second. Unmeasured; the best fit for the report. Others
  (mapping ~1 ms/write once per type per client, trace budget, file write) measured small. No code changed.
- Waiting on Duke: turn `roomDiagnosticLog` off on the ops server (A/B), and/or a WB bench of
  `GetVolumeFromColliders` on the apartment, and/or a fix (solidity only for printed players, or drop it).
- Live test with Duke (8 Nov 18:13–18:17, OTAC on Ruha, building ≈ 7449,3547, ~20 nearby): single-digit FPS when
  turning/moving, fine standing still. LC saw him as outdoors (roomVolume 0), so no room work ran; ~9.5 writes/s
  (FPS-limited), 34 trace pairs/s. Plugin unticked in TS → LC game side to 2 writes/s: "better, but not by much,
  still very bad". LC is a minor share; main cause is elsewhere (rendering/other mods suspected). Details in the
  investigation doc. No code changed.
- Recorded 18:23–19:18 (until Duke left): hitch seconds (write gap >150 ms) 4.3% overall; they follow the place
  (FOB building ≈7449,3542 with ~3 players 8.6%; x6100–6200 z4300 13–16%; x6400 z4100 with ~8.5 players 0.4%),
  not the crowd or the radio. LC placed Duke indoors for 0 s. LC is at most a minor share. Open: what the FOB
  building is and why LC misses it; ops-server roomDiagnosticLog still untested. Mod can't be updated right now
  (Duke).
- **Duke: lag gone in the same building, similar players, without LC → LC issue** (overrides "minor share"; the
  plugin-off A/B never stopped traces: 12-pair budget per write at 2 writes/s). Recording: hitches scale with nearby
  players *within* bad places (FOB 1–2: 0.2%, 3–5: 3.7%; x6100–6300 10+: 3.9%; clean x6400–6600 10+: 1.0%).
  Prime suspect: per-pair occlusion traces through furnished interiors (many FilterCover rejections), then speaker
  Locate sphere queries. Place = OTAC Operation Borderless OP_Bord7 HQ (props from HQ.layer around 7449,3542).
  Next: WB bench on OP_Bord7.ent timing CountObstacles/Locate there. Mod can't be updated right now.
- Duke: hitches extensive **outdoors** too; building-path caching is a separate problem. Logs agree that paths and
  mapping never ran (0 s indoors, 0 probes, 0 room muffles). By players × occluded: ≤9 nearby, hitches follow the
  occluded count (0.3% → ~3% → 5.7%); 10+ nearby, 16–26% regardless. Prime suspect: per-pair occlusion traces on
  Ruha's dense vegetation/fences/props (a FilterCover callback per entity met); second: Locate sphere queries.
  Bench proposed as its own session (time CountObstacles/Locate at bad vs clean vs open spots on OP_Bord7/Ruha).
- Occlusion rework design (doc section "Rework"): vanilla VON occludes with no traces (per-end Interior/RoomSize + listener globals, `CalculateInterirorAt` async). LC traces silent players, retraces all pairs when the listener's eye moves 0.15 m (camera turn), budget lands in one frame. Options 1–3 (talking-only, body-based move test, per-frame spread) keep results; 4–5 (classify ends, layer mask) need an ear test. Not implemented.
- Implemented on `perf/occlusion-traces` (compiles in Workbench 21:52, 5759 files, no LC warnings; not run in game): talkers-only tracing + start-of-speech prime, body move test 0.5 m, 3 traces/2 ms per write with rotation, both-outdoors >30 m untraced when LC rooms + engine interior agree. Indoor/outdoor stays traced (Duke: doorways). Layer mask not done: Tree and BuildingView presets share mask 0xa08002. To do: ear test, FOB recording.
- Same branch: room lookups budgeted (`LC_Rooms.Locate`): 3 building searches a write (the in-building `FindArea` fast path is free), silent players rechecked 1 s moving / 3 s still, at once when they start talking. Static check only; needs a Workbench recompile. Gear check: ~2,500 blocked traces in the 7 Nov logs, none on worn gear; camo nets do block (bug, later).

## 2026-11-10 (perf/occlusion-traces) — crowd pass
- Duke: performance and bugfix pass for many players (raycasts vs props and worn gear, budgeting silent players,
  how vanilla / Arma 3 / other mods do it). Write-up: docs/investigations/2026-11-10-crowd-performance-pass.md.
- Code (all client side unless said):
  - Writer tiers players. Out of range: not looked up again until they could be back in range (60 m/s closing,
    2 s cap; not streamed in 500 ms; everyone at once if the listener jumps 10 m). Nearby and silent: worked out
    4 times a second (staggered by player id), their last entry written again in between. Nearby and talking:
    every write, as before.
  - Fast rate (20 Hz) only while someone **nearby** talks or we do; any talker anywhere used to hold it for the
    whole mission. A nearby player starting to talk forces a write at once (reader talking revision).
  - Silent upkeep traces now yield to nearby talkers only; with the old "anyone talking" test they never ran on a
    busy server.
  - Trace filter: anything parented to a character (worn or carried) is never cover, as vanilla's own filters do;
    camo nets (`CamoNet_`) are see-through (the bug parked on 8 Nov).
  - Forgetting players who left: once a second, not every write. VON controller lookup cached. Reader skips the
    talking-list split when the list is unchanged.
  - Server: AI hearing skips the trace when the AI is within the two-wall range anyway, and is capped at 60 cover
    checks a second across the server (past it: one wall assumed).
- Evidence: `reforger_check_enforce` 37 files clean; Workbench (ClaudeDevTools -> Lima Charlie)
  logs_2026-11-10_13-31-50 `13:31:56.136 Module: Game; loaded 5759x files; 11251x classes`, no SCRIPT (E). That
  compile also covers e5aa652 (room lookup budget), which had only been static-checked.
- NOT run in play or MP. Nothing measured: the gains are by construction (fewer calls), not timed. Needs Duke's
  ear test (start of speech from a silent player who is moving; voice behind a camo net; someone approaching fast
  in a vehicle) and a recorded crowd session. No protocol change, plugin untouched.
- Not done, noted in the write-up: `AsyncTraceMove` (no filter callback), per-prefab filter cache (no vanilla
  precedent for the map key), a plugin-stale reset of the talking list.
- Duke: can traces exclude worn/carried items so they are never checked? Layer presets read from the game's
  `ArmaReforger.gproj` (Wiki/game/world-editor-traces.md, "Physics layers"). An exclude list cannot do it (no
  child exclusion). A layer filter can: gear, weapons and characters only share the FireGeometry bit with walls,
  so `TargetLayers` = Static|Dynamic|VehicleSimple|VehicleComplex|Terrain would skip them before any script call.
  Catch: that is collision geometry, not fire geometry, and multi-bit `TargetLayers` has no vanilla precedent.
  Not implemented. Next: Workbench bench comparing both masks over a few hundred pairs in a town and through a
  geared character (same answers? filter calls per trace? time), then Duke's ear test.
- External handover (`LC_Performance_Handoff_2026-11-10.zip`) read and compared: investigation doc, "External handover
  compared". 0001 is superseded by this branch except its distance-scaled move threshold (worth taking); 0002 (plugin
  biquad denormal guard) applies cleanly and is worth taking, not rebuilt here; `log_radio_levels` runs with
  diagnostics off (true, open). Their report says the slowdown **builds up over 5-20 minutes** with 36-40 players:
  not explained by anything found so far. Nothing applied. Waiting on Duke: take 0002 + the threshold?
- Duke: "Yes, take both". From the handover: plugin biquad denormal guard (their patch 0002, applied as given to
  `lc_audio.c` `biquad_tick`) and a distance-scaled move threshold in `TraceMuffle` (our own code, their idea):
  a pair is due again once either body moves max(0.5 m, 5% of their distance).
  Evidence: `pluginuild.bat` clean, "All checks passed"; enforce_check 37 files clean; Workbench
  logs_2026-11-10_14-29-30 `14:29:35.577 Module: Game; loaded 5759x files; 11251x classes`, no SCRIPT (E).
  Their timing for the guard was not re-measured here. Not run in game.
  **`plugin/build/LimaCharlie_2.0.6.ts3_plugin` was rebuilt and now differs from the released 2.0.6 package under
  the same name**: bump `lc_version.h` before anything from this branch is handed out.
- Duke: "Implement 1 and 2, and run the bench to see if 4 is feasible. Don't bother with 3."
  - 1 (earshot): plugin writes `ranges` in plugin_state (`lc_core.c`), reader parses it, writer treats talkers
    beyond their voice range + 5 m as silent. Additive, protocol still 9.
  - 2 (reverse trace): a path still blocked keeps its obstacle count for 1 s (`LC_Occlusion.Compute` `known`).
  - 4 (TargetLayers): benched on GM_Arland in play mode, **dropped**. Trees are 58-75% of filter calls and no
    layer set removes them; a geared rifleman is a single call already; collision layers change 1.5-2% of
    answers. Numbers in the investigation doc, raw in `docs/investigations/bench/2026-11-10-layers-bench-raw.txt`.
  Evidence: enforce_check 37 files clean; `plugin\build.bat` "All checks passed"; Workbench
  logs_2026-11-10_18-18-44 `18:18:48.863 Module: Game; loaded 5759x files; 11251x classes`, no SCRIPT (E) (the
  two earlier launches failed on the bench file only: `out` as a variable name, `%` in a float expression).
  Not run with TeamSpeak or other players: the earshot cut and the 1 s count lag are unheard and untimed.

## 2026-11-14 (feature/ts-info-panel, from bugfix-2.0.6 e646ef8)
- Duke asked for LC status on TeamSpeak profiles like TFAR/ACRE: Connected / Plugin version / Addon version.
- Found: `ts3plugin_infoData` has been in since f4db09d but TeamSpeak never drew it, because
  `ts3plugin_infoTitle` was not exported (SDK sample plugin.c: all three of infoTitle, infoData, freeMemory
  are needed). And it could only ever show peers in game in the same channel (HELLO-fed).
- Built: `ts3plugin_infoTitle`; own status published in `CLIENT_META_DATA` as `<lc>c|plugin|addon</lc>`
  (new `lc_presence.c/h`), merged around other plugins' sections, checked every 2 s, written at most every
  5 s, removed on unload; panel reads other clients' meta data, HELLO as fallback for older builds. Three
  lines for everyone ("Playing" dropped). developer-reference + CHANGELOG (Unreleased) updated.
- Evidence: `plugin\build.bat` clean at /W4, "All checks passed" incl. new `test_presence`; dumpbin shows
  `ts3plugin_infoTitle` + `ts3plugin_infoData` exported. **Not run in TeamSpeak**: panel rendering, other
  clients seeing it, and coexistence with TFAR/ACRE meta data all need Duke's 2-client check.
- Done in a git worktree (`plugin\build\wt-ts-info-panel`) so the main checkout stayed on
  perf/occlusion-traces. Plugin version left at 2.0.6: the number for this is Duke's call.
- Duke: plugin renamed to 2.0.8 (`lc_version.h`), mod left at 2.0.6 (`LC_Version.c` untouched). No 2.0.7
  exists: no tag, GitHub release, branch or changelog entry (latest release v2.0.6, 2026-11-04). Release
  notes docs/release-notes-2.0.8.md cover 2.0.6 -> 2.0.8; CHANGELOG heading now 2.0.8. Rebuilt:
  plugin\build\LimaCharlie_2.0.8.ts3_plugin, "All checks passed". Still not run in TeamSpeak.
  Not in this build: the plugin changes on perf/occlusion-traces (biquad denormal guard, earshot tracing).
- Duke: merge to main and push. Main had moved (a318c7b, perf/occlusion-traces merged), so main was merged
  into this branch first: conflicts only in CHANGELOG (now one 2.0.8 entry: info panel + the performance
  work) and this file. Plugin 2.0.8 therefore now also carries the perf plugin changes (`ranges` in
  plugin_state.json, biquad denormal guard). Release notes 2.0.8 rewritten to match. Mod version string
  still 2.0.6: Duke's call before publishing.
- Merged to main and pushed (0c4189b). Branch survey: every non-3.0 branch is fully contained in main.
- Duke: mod bumped to 2.0.8 (`LC_Version.VERSION`), so mod and plugin match again. Plugin rebuilt from main:
  plugin\build\LimaCharlie_2.0.8.ts3_plugin, "All checks passed"; enforce_check clean. Workbench compile of
  the bumped mod not run. Committed on main locally, not pushed. Still untested in TeamSpeak / in game.
- Mod bump pushed (25fef22). Changelog audit against v2.0.6..main: the 2.0.8 entry was missing db35359
  (talkers-only tracing, body move test, 3 traces/2 ms, both-outdoors >30 m) and e5aa652 (room lookup
  budget), the panel's dropped "Playing" line and meta data entry, and the diagnostic line changes. Entry
  rewritten (New / Bug fixes / Performance / Changes / Known issues), numbers checked against the constants
  in LC_GameStateWriter.c and LC_Rooms.c; release notes 2.0.8 brought in line.

## 2026-11-18 (perf/40-player-pass, from main b8ea345)
- Duke: full bugfix + performance pass of the whole mod for 40+ players; pass 1 blind (no worklog or
  investigations), pass 2 after reading them. Write-up: docs/investigations/2026-11-18-40-player-pass.md.
  3.0 line not reviewed (stale, predates 2.0.8).
- Pass 1: trace/room-search starvation among talkers bunched in the player list (rotation by one is not
  enough; up to ~1.7 s without a trace) -> resume cursor by player id (`LC_GameStateWriter`, `LC_Rooms.TakeSearchDenied`).
  Plugin: plugin_state body built 200/s, written <=50/s -> early return under 20 ms. Suspected JSON control
  character bug **disproven** (cJSON accepts raw ones; test added, escape change reverted).
- Pass 2: `LC_Rooms` cost tables (16) thrashed under LRU with >16 occupied buildings near an outdoor listener
  (every portal re-read every write) -> `MAX_COSTS`/`MAX_PATHS` 64; a plausible share of the 10 Nov
  "worse over a session in built-up areas" report, not all of it. Plugin `log_radio_levels` gated on new
  additive `self.diagnostics` (2 = comprehensive).
- Evidence: `reforger_check_enforce` 37 files clean; `plugin\build.bat` /W4 clean, "All checks passed"
  (new checks: diagnostics present/absent, raw and escaped control characters). **Not compiled in the
  engine**: the dedicated-server bench (`tools/run_bench.ps1` + local addon `addons\LC Bench`, never
  published) was blocked by RAM (1.3-1.5 GB free while Duke was in another game). Nothing timed, nothing run
  in game or TeamSpeak.
- Docs: CHANGELOG "Unreleased", developer-reference (`self.diagnostics`), troubleshooting (level line).
- Bench run (Duke's game closed, 4.6 GB free): dedicated Diag server, 3 runs 11:31-11:34, `Module: Game; loaded
  5760x files`, no LC/bench `SCRIPT (E)`, exit 0. Timings in the write-up's Bench table: traces 20-32 µs a pair,
  room search 7.5-8 µs, 39-player JSON 140 µs, game_state write 0.31-0.43 ms whatever its size, plugin_state read
  0.15-0.19 ms (parse 3 µs of it). The file bridge (~10-12 ms/s at 20 Hz) is the biggest LC cost and does not
  grow with players. Headless server has no room models (0 of 123 houses), so #4 is untimed: needs WB play mode.
  Wiki: File IO costs (lifecycle-timing-io), server trace/search costs + no room models on a dedicated server
  (world-editor-traces).
- Duke: frame/lag problems are exclusively inside Reforger; TeamSpeak does not lag (plugin changes are tidy-ups).
- Room-model bench in Workbench play mode (GM_Arland, ClaudeDevTools -> LC Bench -> Lima Charlie; launched from
  the game folder with `-addonsDir`: the first launch from the Workbench folder could not find vanilla). Compile
  `Module: Game; loaded 5761x files`, no SCRIPT (E). Outdoor listener, speakers in N buildings: 8 -> 30 vs 35 µs a
  write, 16 -> 62.5 vs 67.5, 21 -> 105 vs 182.5 (new 64 caches vs old 16/32). Thrash confirmed past 16; small on
  Arland's buildings (<=28 portals), extrapolated large for the 310-portal apartment (not measured). Raw in
  docs/investigations/bench/2026-11-18-rooms-bench-raw.txt.
- Our Workbench (PID 6240) stuck in play mode (MCP reported edit mode, refused `wb_stop`, polite taskkill ignored);
  closed with `taskkill /F` at Duke's go (nothing unsaved).

## 2026-11-18 (radio terrain survey)
- Researched vanilla vs 506 IRRU vs TFAR vs ACRE2 vs LC radio terrain: docs/research/2026-11-18-radio-terrain-vanilla-506-tfar-acre.md
  (source reading only, nothing run). Vanilla has no terrain term; 506 changes audio only (off by default) with
  altitude/10 km/triple-ridge flaws; nothing to port for terrain, jammer worth a look for EW.

## 2026-11-19 (radio terrain bench)
- Benched the terrain trace (docs/investigations/2026-11-19-radio-terrain-bench.md): ~40 us a link at 128
  samples, under 1 ms/s worst case. Retrace threshold 10 m -> 0.5% of link length (10-50 m) in LC_RadioLinks:
  70 m/s, 5 x 8 km links 52.5 -> 20 us a call. Engine compile OK on our Diag server (Everon, 22:29). Not run in
  game; accuracy within a 50 m move not measured. `tools/run_bench.ps1` gained `-Flag`.

## 2026-12-31
- Outside claim checked: "a reused TraceParam slows TraceMove, LC_Occlusion.m_Trace affected". Not true for LC:
  100,500 traces through one member param stay ~9 us/trace, same as a fresh param (Diag server, GM_Arland).
  No code change. Write-up docs/investigations/2026-12-31-traceparam-reuse.md; bench `LCB_TraceParamBench.c`
  added to `addons\LC Bench` (`-lcBenchTraceParam`), copy + raw output in docs/investigations/bench/. Uncommitted.
- **Correction, same day:** the claim holds. The first bench used an empty exclude list; with LC's real one (2
  characters, same array refilled) a reused param grows ~0.023-0.04 ms/trace per 1,000 uses without limit
  (0.9 ms at 40k; 7 ms at 187k in a 30-character town run, server 30 -> 6 fps). Fresh param, new array per
  call, empty array or single `Exclude` stay flat. Present since v1.0.0 in `LC_Occlusion.m_Trace` (client
  writer + server AI hearing). Likely contributor to the game-side frame drops. Fix not applied yet (Duke: branch).
- Added (uncommitted, `perf/40-player-pass`): REGULAR summary line `trace time N ms over M TraceMove (X us each,
  param uses U)`, `LC_Occlusion.GetTraceCalls()`; troubleshooting.md documents it. Compiled on Diag server
  17:14 (`Module: Game; loaded 5770x files`), no script errors. Not yet seen in a real client log.
- Benches in `addons\LC Bench`: `-lcBenchTraceParamLong` (30 characters, 12 min), `-lcBenchTraceParam` (cause).
- Fix applied on `perf/40-player-pass` (Duke's pick): `LC_Occlusion.TraceCover` makes a new TraceParam per trace.
  Oracle: 30-character bench rerun 17:35, LC now flat 21-24 us over 135k traces vs old reused 684 -> 4119 us;
  compile clean. Summary field renamed `session` (running trace count). CHANGELOG updated. Still open: the
  summary line in a real client log; port to the 3.0 DEV addon (same member param there).
- Whole-client soak (Duke asked: anything else degrading?), WB play mode GM_Arland, 30 stand-in players via
  new protected writer hooks `CollectPlayerIds`/`GetPlayerEntity` (bench-only overrides; no behaviour change):
  15 min at full write rate, LC tick 23-31 ms/s and 98-108 fps with no trend; trace cost flat. Writes (~1.6 ms
  each with ~27 nearby) are LC's main crowd cost, not traces. Trace volume too low there to show the fix's gain
  (benches show that). Write-up section added; raw in docs/investigations/bench/.
- Walking soak (all 30 jogging), 6 min old vs 6 min fixed: old per-trace 50 -> 164 us, fixed 42-61 us flat;
  frame rate / LC tick (~29 ms/s) identical, since LC only traces ~7/s here. Old bug ~ +10 ms/s after ~75 min at
  this rate (estimate), worse with busier sessions; server AI hearing untested. Write-up section added.
- Cleanup before merge (Duke's request): removed the shipped `WorkbenchTestWorld` scenario (worlds/testWorld*,
  Missions/testWorld.conf; Duke chose removal), moved the voice-level source PNGs to `art/voice-level/`, removed
  unused `LC_PluginStateReader.IsAnyPlayerTalking`, ignored `build/`. Kept `LC_Hearing.SetLocalProfile` (public hook).
  `git rm` through the `addon` junction deleted the junction (recreated with mklink /J; addon intact; GOTCHAS).
  Evidence: release check 0 warnings; Diag server compile 18:58 `Module: Game; loaded 5771x files`, no script
  errors; plugin build.bat "All checks passed". CHANGELOG "Unreleased" section finished.
