# Persistence & Save System Specification

**Status:** Implemented & Verified (`SpacewarCore/Persistence.h/.cpp`, `Tests/TestPersistence.cpp`) | Async UE Wrapper Authored (`USpacewarSaveGame`)

## Delta-Based Strategy
We never serialize millions of procedural stars or asteroids. Instead, `SaveArchive` stores:
- `formatVersion` (`kCurrentSaveFormatVersion = 1`)
- `universeSeed` + `generationVersion`
- Player galaxy/sector/system IDs
- Full double-precision `FlightState` (position, velocity, quaternion orientation, angular velocity, propellant, heat)
- Ship condition (`SavedComponentState` for all 10 components, hull Kelvin, oxygen, shield charge, spare parts)
- `discoveries` map (`EntityUID::ToKeyString() -> DiscoveryState`)
- `entityDeltas` list (`Destroyed`, `Repaired`, `ResourceDepleted`, `BeaconActivated`, `Scanned`, `CustomProperty`)
- `missionFlags` key/value map

## Format & Migration
`PersistenceManager::SerializeToString` writes an escaped, canonical, human-inspectable pipe-delimited format with full IEEE-754 round-trip precision (`max_digits10`). `MigrateArchiveIfNeeded` currently upgrades legacy `v0` archives seamlessly to `v1`.

## Verified 9-Step Round-Trip Test (`Tests/TestPersistence.cpp`)
Generates `Dorvi-293` -> damages `MainDrive` to 0.60 -> scans planet -> activates Lattice Beacon -> depletes phenomenon -> serializes (511 bytes in CLI test) -> discards state -> deserializes -> regenerates `Dorvi-293` -> applies deltas -> verifies exact match.
