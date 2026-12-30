# System Architecture

**Status:** Implemented (`SpacewarCore`) & Authored (`SpacewarRendering` / `Spacewar` UE 5.9 wrappers)

## Module Dependency & Data Flow

```mermaid
flowchart TB
    subgraph Core["Tier 1: SpacewarCore (Pure C++20 — GCC/Clang Verified)"]
        Types["CoreTypes.h\nStrong IDs, EntityUID, Vec3d, Quatd"]
        RNG["DeterministicRng\nSplitMix64, PCG32, Fnv1a64"]
        Coords["Coordinates\n6-Layer Units + OriginShiftFrame"]
        Gen["UniverseGenerator\n5 Morphologies, Sector & System Gen"]
        Stream["SpatialStreamingManager\nHysteresis, Lookahead, LRU, Cancel Tokens"]
        Flight["FlightSimulator\nSymplectic 6-DOF + Orbital Mechanics"]
        Ship["ShipSystemsManager\nPower Bus, Thermal, Oxygen, Repairs"]
        Save["PersistenceManager\nVersioned Delta SaveArchive"]
    end

    subgraph UE59["Tier 2: Unreal Engine 5.9 Modules (Awaiting UBT Build)"]
        Sub["USpacewarUniverseSubsystem"]
        StarActor["ASpacewarStarSystemActor"]
        Starfield["USpacewarStarfieldComponent"]
        FlightComp["USpacewarFlightComponent"]
        ShipComp["USpacewarShipSystemsComponent"]
        Pawn["ASpacewarShipPawn\n1P Cockpit <-> 3P Chase"]
        SaveUE["USpacewarSaveGame\nAsyncSaveGameToSlot"]
    end

    subgraph GPU["Custom HLSL Shaders (/Project/SPACEWAR)"]
        S1["ProceduralStarfield.usf"]
        S2["ProceduralPlanetSurface.usf"]
        S3["AtmosphericScattering.usf"]
        S4["BlackHoleLensing.usf"]
    end

    Types --> RNG --> Coords --> Gen
    Gen --> Stream
    Coords --> Flight
    Gen --> Save
    Flight --> Save
    Ship --> Save

    Gen --> Sub
    Stream --> Sub
    Save --> Sub
    Coords --> Sub
    Sub --> StarActor --> Starfield --> S1
    StarActor --> S2
    StarActor --> S3
    StarActor --> S4
    Flight --> FlightComp --> Pawn
    Ship --> ShipComp --> Pawn
    ShipComp --> FlightComp
    Save --> SaveUE
```

## Procedural Entity Hierarchy

```mermaid
flowchart LR
    U["UniverseSeed\n0x5350414345574152"] --> G["GalaxyID\n5 Morphologies"]
    G --> S["SectorID\n50 ly Cubes (O(1) lookup)"]
    S --> SS["StarSystemID\nHabitable Zone & Frost Line"]
    SS --> ST["StarID\nO/B/A/F/G/K/M, NS, Pulsar, BH"]
    SS --> P["PlanetID\n8 Archetypes + Atmosphere + Rings"]
    P --> M["MoonID\n0–4 Satellites"]
    SS --> PH["CelestialFeatureID\nBelts, Comets, Nebulae, Anomalies"]
```
