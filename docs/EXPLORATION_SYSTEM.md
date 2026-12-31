# Exploration & Discovery System Specification

**Status:** Core Simulation Implemented (`ExplorationNarrative.h/.cpp` + `USpacewarExplorationComponent`) | UE 5.9 UI Planned (Phase 6)

## Discovery Lifecycle
Every astronomical entity carries a stable `EntityUID` mapped to one of five states in `SaveArchive::discoveries`:
1. `Undiscovered` — Deterministically generated, absent from player database.
2. `Discovered` — Detected on star-system sensors / passive lidar sweep.
3. `Scanned` — Active spectrometer/gravimetric scan completed (scaled by `GetSensorRangeMultiplier()`).
4. `StoryRelevant` — Tied to authored *Space War* campaign beats or Tidal Lattice Beacons.
5. `PlayerModified` — Entity carries one or more persistent `EntityDelta` mutations (salvaged, repaired, depleted, activated).

## Meaningful Rarity Over Clutter
Systems are populated selectively (not every system gets every phenomenon): asteroid belts (~88%), comets (~55%), nebula pockets (~42%), derelict wrecks/debris (~40%), gravitational anomalies (~38%), Lattice Beacons (density-weighted `18%–43%`).
