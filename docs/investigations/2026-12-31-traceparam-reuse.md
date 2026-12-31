# Does a reused TraceParam slow down? (2026-12-31)

## Question
An outside write-up said a `TraceParam` kept as a member and reused for every `BaseWorld.TraceMove`
gets slower with use: about +0.03 ms a trace for every 1,000 traces, without limit. It named
`LC_Occlusion.m_Trace` as the same pattern. That object is shared by the game-state writer (client, one
for the session) and AI hearing (server, static). The suggested fix was a new `TraceParam` inside `TraceCover`.

## Answer: yes, LC is affected, and badly
A reused param slows down when it is used with the **same non-empty `ExcludeArray`**, which is exactly
what LC does. LC clears and refills one `m_aExclude` with the listener and speaker for every pair. The
cost grows by about 0.023-0.04 ms a trace per 1,000 uses, in line with the outside write-up. A new
`TraceParam` per call stays flat. The member has been there since v1.0.0, so every release has it.

My first bench (below, run 1) used an **empty** exclude list. It showed no growth, and I wrongly reported
that the claim did not hold. The 10 Nov layers bench also passed an empty exclude list, which is why it
looked flat too.

## Run 2: something like a full server (`bench/2026-12-31-LCB_TraceParamLongBench.c`)
`-lcBenchTraceParamLong`. Setup:
- Diag dedicated server, GM_Arland.
- 30 `Character_US_Rifleman` and 2 M1025 + 2 UAZ spread over 50 m around the densest town found (20
  houses within 80 m).
- 6 characters teleported every 3 s.
- Each frame, 12 random character pairs go through `LC_Occlusion.Compute`, LC's own path with listener
  and speaker excluded. The same pairs go through a subclass whose `TraceCover` makes a new param per
  call. The order swaps each frame.
- 12 minutes. `GetTickCount` steps by 1 ms (measured). Raw output: `bench/2026-12-31-traceparam-long-bench-raw.txt`.

| Minute | Param uses so far | Reused µs/TraceMove | Fresh µs/TraceMove | Server frames/s |
|---|---|---|---|---|
| 1 | 38,614 | 644 | 21.5 | 30.0 |
| 2 | 68,472 | 1,851 | 19.5 | 23.5 |
| 4 | 104,799 | 3,512 | 21.0 | 13.0 |
| 6 | 133,152 | 4,087 | 20.6 | 10.9 |
| 9 | 163,039 | 6,955 | 22.8 | 6.6 |
| 12 | 187,043 | 7,341 | 24.1 | 6.0 |

The frame rate fell because the bench traced a fixed number of pairs each frame, which LC does not do.
Uses per minute fall as the frames slow.

## Run 3: what causes it (`bench/2026-12-31-LCB_TraceParamCauseBench.c`, `-lcBenchTraceParam`; raw `bench/2026-12-31-traceparam-cause-bench-raw.txt`)
- 500 random land pairs, 5-60 m apart.
- Two spawned characters standing elsewhere serve as the exclude entities.
- Six variants take turns in blocks of 5,000 traces.

| Variant | 5k uses | 20k | 40k |
|---|---|---|---|
| LC: one param, same array cleared + refilled with 2, assigned each call | 69.8 µs | 406 | 917 |
| One param, same array of 2 assigned once | 68.4 | 420 | 915 |
| One param, same array assigned each call but empty | 9.0 | 13.6 | 12.6 |
| One param, `Exclude` = one entity | 7.8 | 12.4 | 14.0 |
| New param each call, same array of 2 | 10.4 | 13.6 | 14.4 |
| One param, a new array of 2 each call | 22.2 | 13.4 | 14.8 |

So the build-up belongs to the pair of one param and one array object, used again and again. It is not
the reassignment, and it is not the param alone. (This is inferred from the timings; the engine source
is not available.) Both a new param per call and a new array per call fix it. A new param is the
simpler and cleaner fix.

## Run 1 (superseded): empty exclude
100,500 traces through one reused param with an empty `ExcludeArray` stayed at about 9 µs, the same as
fresh. That matches run 3's "empty" row. Raw output: `bench/2026-12-31-traceparam-bench-raw.txt`. The
copy of its source, `bench/2026-12-31-LCB_TraceParamBench.c`, is the run-1 version.

## What it means in a session (estimate, not measured in game)
- **Client writer.** It traces at most 3 pairs a write, at up to 20 writes a second, and stops a write's
  traces once they have taken 2 ms. Once one trace costs more than 2 ms (after roughly 60-90k uses), each
  write still pays for the one pair the cap lets through, so 1-2 traces of several ms each. That is tens
  to over a hundred ms of frame time a second, growing for as long as the client stays connected.
  Muffle updates also starve, because the cap is reached at once. A reconnect resets it. This fits the
  game-side-only frame drops and the 18 Nov note that a fresh start helps.
- **Server AI hearing.** The static object makes up to 60 checks a second, up to 2 traces each, and
  lives as long as the server runs, so it is likely the worse of the two on long sessions with AI near talkers.

## Diagnostics added (standard / REGULAR level)
The once-a-minute `[LC] summary` line now carries
`trace time N ms over M TraceMove (X us each, param uses U)` (see troubleshooting.md). The cost is one
extra `GetTickCount` per pair plus an int counter. It works as the field oracle for the fix: `us each`
should stay flat as `param uses` climbs.

## Not covered
- Not measured in a real game session yet. The summary line is the way to measure it there.
- Async traces not tested; LC does not use them.

## Fix and check (31 Dec, on `perf/40-player-pass`)
`LC_Occlusion.TraceCover` now makes a `new TraceParam()` for every trace. `CountObstacles` only keeps the
caller's exclude list for it. The bench copies now keep the old reused behaviour in `LCB_ReusedOcclusion`
(long bench) and in `LCB_TraceVariant`'s own member (cause bench). Re-run of the 30-character bench
(6 min) with LC's own `LC_Occlusion` against the old reused one. Raw output:
`bench/2026-12-31-traceparam-fix-bench-raw.txt`. Compile clean (`Module: Game; loaded 5770x files`).

| Minute | Traces so far | Old reused µs | LC now µs | Server frames/s |
|---|---|---|---|---|
| 1 | 38,351 | 684 | 24.0 | 30.0 |
| 3 | 85,728 | 2,727 | 21.1 | 16.7 |
| 6 | 135,402 | 4,119 | 21.9 | 10.9 |

The frame rate still fell, because the old reused copy ran beside LC in the same frames. Still to do:
see the summary line's `us each` stay flat against `session` in a real client log.

## Whole-client soak, fixed code only (31 Dec, Workbench play mode, GM_Arland)
Question (Duke): with the old copy out of the way, does anything else in the mod make frames worse over time?
`bench/2026-12-31-LCB_SoakBench.c`, armed by the file `$profile:LCBench/soak.txt`:
- LC's real client loop (`LC_Client.Tick`: reader, radio links, writer with rooms, traces, JSON and the
  bridge file, HUD) runs with 30 riflemen standing in for players around a listener character, in the
  same Arland town as the benches.
- 6 of them "talk" at a time, changing every 5 s. 6 are moved every 3 s. 4 vehicles are parked among them.
- The plugin is reported as running, so the writer uses its real rates.
- Regular diagnostics are on, so LC's own summary line is in the log.
- Hooks: the writer gets its player list and player entities through two new protected methods
  (`CollectPlayerIds`, `GetPlayerEntity`) that the bench overrides. The mod's own behaviour is unchanged.
- Raw output: `bench/2026-12-31-soak-full-rate-raw.txt`.

| Minute | Frames/s | LC tick ms per s | µs per tick | Writes | Traces (TraceMove), µs each |
|---|---|---|---|---|---|
| 1 | 105.0 | 27.3 | 260 | 949 | 218, 69 |
| 4 | 108.4 | 23.0 | 212 | 844 | 304, 53 |
| 8 | 102.2 | 28.6 | 280 | 982 | 217, 37 |
| 12 | 107.7 | 25.2 | 234 | 919 | 272, 59 |
| 15 | 98.1 | 31.1 | 317 | 1,107 | 268, 60 |

- **No growth over 15 minutes.** LC's tick cost stays at 23-31 ms a second (2.3-3.1% of a second) and the
  frame rate at 98-108, with no trend. The worst LC tick in any minute was 2-29 ms.
- With the fix, a trace costs 32-85 µs, and that does not climb with the session count either.
- What LC costs here is not traces (about 0.25 ms a second): it is the writes. About 17 a second with 23-28
  players nearby, roughly 1.6 ms each (JSON for every nearby player plus the file write, as the
  18 Nov bench measured). It is flat, but it is the biggest LC cost with a crowd.
- An earlier run (`bench/2026-12-31-soak-noplugin-rate-raw.txt`) had no plugin, so the writer stayed at
  its 500 ms no-plugin rate: 14 ms/s, also flat for 15 minutes.

### What the soak cannot show
- **That the fix helps.** The stand-ins move little, so only about 4 traces a second came due, 3,700
  in 15 minutes. At that count the old reused param would only have added about 0.1 ms a trace. Real
  players move all the time and can reach the writer's cap (3 pairs a write, up to about 100 traces a second).
  The benches above are the evidence for the fix.
- One client, Workbench play mode, stand-ins rather than replicated players: no network, no other clients'
  plugin traffic, no server load. AI hearing (server) was not driven: nobody local talked.

## Walking soak, old vs fixed, 6 minutes each (31 Dec)
Same soak as above, except that all 30 stand-ins jog (a 0.6 m step every 250 ms, kept inside the town) and each
run lasts 6 minutes. The first run used the old reused-param occlusion (armed with `soak_old.txt`), the second
LC as fixed. Raw output: `bench/2026-12-31-soak-walking-old-raw.txt`, `bench/2026-12-31-soak-walking-fixed-raw.txt`.

| Minute | Old: µs per trace | Old: trace ms/min | Old: frames/s | Fixed: µs per trace | Fixed: trace ms/min | Fixed: frames/s |
|---|---|---|---|---|---|---|
| 1 | 50 | 18 | 96.9 | 44 | 18 | 97.8 |
| 2 | 61 | 28 | 104.1 | 42 | 19 | 100.3 |
| 3 | 85 | 39 | 103.8 | 55 | 24 | 98.4 |
| 4 | 116 | 46 | 107.5 | 59 | 29 | 105.4 |
| 5 | 108 | 47 | 107.6 | 44 | 20 | 97.1 |
| 6 | 164 | 59 | 104.4 | 61 | 29 | 102.1 |

- Old: the cost per trace more than tripled in 6 minutes and about 2,500 traces (about +0.045 ms per 1,000, as in
  the benches). Fixed: 42-61 µs with no trend.
- **But the frame rate shows no difference yet.** LC's whole tick was about 29 ms a second in both runs. Even
  with everyone moving, LC traced only about 6-8 times a second: walls are only checked for talkers within
  earshot and for players who have moved far enough, and the room model covers the rest. So the old
  slowdown cost at most 1 ms a second by minute 6, which is lost in the noise. Duke expected a visible rise
  by then; at LC's real trace rate it takes much longer.
- Rough extrapolation for the old code at this rate (7 traces a second, +0.045 ms per 1,000):
  - about +10 ms a second (1% of a second) after about 75 minutes, and +30 ms a second after about 2 hours.
  - The slowdown grows with the square of time, because both the number of traces and their cost keep rising.
  - The 2 ms per-write trace cap holds it back once one trace costs more than 2 ms (after about 45k uses).
  - Busier sessions (more talkers, vehicles, more people moving) reach it sooner.
  - The server's AI hearing (up to 60 checks a second for the whole server life) was not part of this test.
- In short: on a client the old bug is a long-op problem (an hour or more), not a first-minutes one. That fits
  "fresh start helps". The fix removes it, and the soak found nothing else in LC's client loop that grows.
