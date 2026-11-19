# Radio terrain trace cost — 2026-11-19

Question (Duke): how often is the radio path sampled and rechecked, and is it optimised?
Branch `perf/40-player-pass`. Bench `bench/2026-11-19-LCB_TerrainBench.c` (in local `addons\LC Bench`, armed
by `-lcBenchTerrain`: `tools/run_bench.ps1 -Flag lcBenchTerrain [-World ...]`), our own Diag dedicated server.
Raw lines: `bench/2026-11-19-terrain-bench-raw.txt` (4 runs: Arland, Everon, Everon old rule, Everon new rule).
`GetTickCount` totals, so short blocks are good to about a millisecond.

## How it works (source)
- `LC_Terrain.Hills`: one `GetSurfaceY` every 25 m, at most 128 (spacing widens past 3.2 km: 78 m at 10 km).
- `LC_RadioLinks.Update` (client, every frame, gated to 50 ms): only links the plugin asks for (live TX, tuned,
  in range); a cached link is retraced after 1 s or when either end moves the threshold; dropped 1 s after the
  plugin stops asking. `game_state.json` changes only when a hill moves ≥ 1 m.

## Results (Everon unless noted; Arland agrees)
| Call | Cost |
|---|---|
| `GetSurfaceY` | 0.15-0.2 µs |
| `Hills`, 500 m / 2 km / 3.2 km / 6 km / 10 km | 7 / 31-35 / 43 / 38-40 / 40 µs (flat past 3.2 km: 128 samples) |
| Blocked links, hills per blocked link | 72% at 500 m (1.2) … 99% at 10 km (2.8) |
| `Update`, 5 links, listener still (1 s refresh only) | 10-12.5 µs a call |
| `Update`, 5 x 3 km, flying 70 m/s, old 10 m rule → new | 52.5 → 32.5 µs a call (≈1.0 → 0.65 ms/s) |
| `Update`, 5 x 8 km, flying 70 m/s, old → new | 52.5 → 20 µs a call (≈1.0 → 0.4 ms/s) |
| `BuildJson`, 5 links | 7.5-15 µs |

## Reading it
- Terrain is cheap next to the bridge (13-18 ms/s for a busy 40-player client, 2026-11-18 pass): worst realistic
  case under 1 ms/s, in pieces under 0.2 ms.
- Change made: retrace threshold 10 m → 0.5% of link length, clamped 10-50 m (`LC_RadioLinks`). My earlier
  "20 retraces a second" for aircraft was wrong: 10 m at 3.5 m per tick is 7 a second.
- Not done (not worth it at these costs): per-frame budget, longer stationary refresh (the 1 s retrace of a still
  pair costs ~40 µs/s per link), finer sampling on long links.
- **Not measured**: how much the heard result changes within a 50 m move on a long link (accuracy oracle = an
  in-game listen from a moving aircraft, or a bench comparing hills at both ends of the move).
