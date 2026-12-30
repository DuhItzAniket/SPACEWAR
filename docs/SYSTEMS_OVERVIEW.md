# Systems Overview

| Subsystem | Source Files | Status | Responsibility |
| --- | --- | --- | --- |
| Core Types & IDs | `Source/SpacewarCore/Public/SpacewarCore/CoreTypes.h` | Verified (C++20) | Strong typed IDs, `EntityUID`, `StreamCategory`, `Vec3d`, `Quatd` |
| Deterministic RNG | `DeterministicRng.h/.cpp` | Verified (C++20) | `SplitMix64`, `DeriveSeed`, `Fnv1a64`, `PCG32`, sequential Box-Muller |
| Coordinates | `Coordinates.h/.cpp` | Verified (C++20) | 6-layer unit structs, `ScaleModel`, `OriginShiftFrame`, O(1) sector lookup |
| Universe Generator | `UniverseTypes.h`, `UniverseGenerator.h/.cpp` | Verified (C++20) | 5 galaxy morphologies, `SectorGenerator`, `StarSystemGenerator`, Keplerian eval |
| World Streaming | `StreamingSystem.h/.cpp` | Verified (C++20) | Hysteresis, lookahead, `CancellationToken`, LRU cache, telemetry |
| Flight & Gravity | `FlightSimulation.h/.cpp` | Verified (C++20) | 6-DOF symplectic Velocity-Verlet, Flight Assist, orbital telemetry |
| Ship Systems | `ShipSystems.h/.cpp` | Verified (C++20) | 10 components, priority power shedding, radiator thermal model, repairs |
| Delta Persistence | `Persistence.h/.cpp` | Verified (C++20) | Versioned `SaveArchive`, v0->v1 migration, `EntityDelta` replay |
| UE Rendering | `Source/SpacewarRendering/`, `Shaders/Private/*.usf` | Authored (UE 5.9) | Virtual shader mapping, instanced starfield, 4 HLSL libraries |
| UE Gameplay Bridge | `Source/Spacewar/` | Authored (UE 5.9) | Subsystem, DataAsset, StarSystemActor, Flight/Ship comps, ShipPawn, SaveGame |
| Ship Interior | Planned Phase 2 | Planned | Walkable 4-compartment MV *Kestrel-7*, doors, pilot-seat handoff |
| Combat & AI | Planned Phase 4 | Planned | Weapons, shields, directional damage, enemy vessel AI |
| Exploration & Narrative | Planned Phase 6 | Planned | Scanning, discovery database, authored campaign + procedural events |
