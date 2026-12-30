# Streaming & Spatial Management Architecture

**Status:** Implemented & Verified (`SpacewarCore/StreamingSystem.h/.cpp`, `Tests/TestStreaming.cpp`)

## Five Representation Levels & Four Simulation Classes
| Level | Scope | Distance Rule | Simulation Class |
| --- | --- | --- | --- |
| Level 1 | Galaxy Map | `>= 5e13 m` | `ClassD_Unobserved` (metadata only) |
| Level 2 | Star System Celestial | `5e7 – 5e13 m` | `ClassC_Distant` |
| Level 3 | Local Navigation | `2.5e4 – 5e7 m` | `ClassB_Nearby` |
| Level 4 | Detailed Interaction | `< 2.5e4 m` | `ClassA_Active` |
| Level 5 | Ship Interior | Inside ship hull | `ClassA_Active` |

## Sector Streaming Rules
`SpatialStreamingManager` partitions galaxies into deterministic `50 ly` cubic cells:
- **Load/Unload Hysteresis:** Defaults to `loadRadiusCells = 1` (27 cells) and `unloadRadiusCells = 2` (125 cells) so moving across a sector boundary never triggers thrashing.
- **Velocity-Biased Lookahead:** Predicts `position + velocity * lookaheadTimeSec` to queue sectors along the player's travel vector before arrival.
- **Cancellable Async Tasks:** Each queued task carries an atomic `CancellationToken`. If the player reverses direction before a worker thread completes, the token is cancelled and `CommitAsyncResult(...)` discards the stale payload while incrementing `cancelledStaleTasks`.
- **Bounded LRU Cache:** Unloaded sectors move into a bounded cache (`maxCachedSectors = 64`), avoiding redundant regeneration.
- **Thread Safety:** `SectorGenerator::GenerateSector` operates purely on immutable config + plain C++ structs, keeping all Unreal `UObject` work strictly on the game thread.

## Telemetry Counters
`StreamingTelemetry` tracks `loadedCells`, `cachedCells`, `activeCelestialObjects`, `lastGenTimeUs`, `cacheHits`, `cacheMisses`, `pendingAsyncTasks`, `cancelledStaleTasks`, and `estimatedMemoryBytes` (measured `112,144` bytes for 124 loaded sectors).
