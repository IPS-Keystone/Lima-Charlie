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
