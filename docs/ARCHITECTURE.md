# System Architecture

**Status:** Implemented (`SpacewarCore` Phases 0–8, 11/11 CTest), DXC SM 6.0 Verified (5 `.usf` libraries in `Shaders/Private/*.usf`), Built & Verified on UE 5.9.0 (`SPACEWAREditor` + `SPACEWAR`, 20/20 DX12 RTX 4050 Automation Tests PASS)

## Module Dependency & Data Flow

```mermaid
flowchart TB
    subgraph Core["Tier 1: SpacewarCore (Pure C++20 — GCC / Clang / MSVC Verified)"]
        Types["CoreTypes.h\nStrong IDs, EntityUID, Vec3d, Quatd"]
        RNG["DeterministicRng\nSplitMix64, PCG32, Fnv1a64"]
        Coords["Coordinates\n6-Layer Units + OriginShiftFrame"]
        Gen["UniverseGenerator\n5 Morphologies + StructuralDigest"]
        Stream["SpatialStreamingManager\nHysteresis, Lookahead, LRU, Cancel Tokens"]
        Flight["FlightSimulator\nSymplectic 6-DOF + Orbital Mechanics"]
        Ship["ShipSystemsManager\nPower Bus, Thermal, Oxygen, Repairs"]
        Interior["InteriorSimulation\n4 Compartments, Bulkheads, Seat Handoff"]
        Combat["CombatSimulator\nWeapons, Shields, AI, Subsystem Damage"]
        ExpNar["ExplorationManager & NarrativeEngine\nSensors, Active Scan, Act I Campaign"]
        Expand["ExpansionSystems\n5-Galaxy Catalog, 3 Ship Classes, Hazards, Biomes, Act II"]
        Save["PersistenceManager\nVersioned Delta SaveArchive"]
    end

    subgraph UE59["Tier 2: Unreal Engine 5.9.0 Modules (Editor & Game Built — 20/20 DX12 Pass)"]
        Sub["USpacewarUniverseSubsystem\nActive System + SetActiveGalaxyConfig"]
        StarActor["ASpacewarStarSystemActor\nBinary Stars, Planets, Atmospheres, Rings, Nebulae, Beacon"]
        MatLib["USpacewarMaterialLibrary\n11 Authored M_Spacewar* + 256x64 Bruneton LUT"]
        Starfield["USpacewarStarfieldComponent"]
        HullAsm["USpacewarHullAssembler\n44-Mesh Kestrel-7, 22-Mesh Dart/Raider, 34-Mesh Bulwark"]
        Station["ASpacewarOrbitalStationActor & ASpacewarNpcShipActor\n74-Mesh Rotating Waystation + Friendly Convoy & Patrol"]
        ScaleMgr["USpacewarScalabilityManager\nLow / Medium / High / Ultra Presets"]
        FlightComp["USpacewarFlightComponent\n6-DOF, Live Hazards & Origin-Shift Propagation"]
        ShipComp["USpacewarShipSystemsComponent"]
        IntComp["USpacewarInteriorComponent"]
        IntActor["ASpacewarInteriorActor & ASpacewarCrewCharacter\n201-Mesh PBR Interior, 9 Arches, 3 MFDs, Airlock Cycle"]
        CbtComp["USpacewarCombatComponent & ASpacewarProjectileActor"]
        AudioComp["USpacewarAudioComponent\nUSynthComponent DSP + MS_Kestrel7_HullHum MetaSound"]
        ExpComp["USpacewarExplorationComponent"]
        Transit["USpacewarTransitController & FSpacewarGalaxyMapRenderer\n5-Galaxy Selector [1-5/PgUp/PgDn] + Lattice Transit"]
        Enemy["ASpacewarEnemyShipActor\nAI Raider (Vespera Raider-4)"]
        HUD["ASpacewarHUD\n1P Instruments, 2.5D Map, Phase 8 Telemetry, Esc Menu"]
        Pawn["ASpacewarShipPawn\n3 Ship Classes [H], Dock [K], Biome Survey [B], EnhancedInput"]
        SaveUE["USpacewarSaveGame\nAsyncSaveGameToSlot"]
    end

    subgraph GPU["Custom HLSL Shaders & UE Materials (DXC SM 6.0 + RTX 4050 Verified)"]
        S1["ProceduralStarfield.usf -> M_SpacewarStar / M_SpacewarStarfield"]
        S2["ProceduralPlanetSurface.usf -> M_SpacewarPlanet / M_SpacewarRing"]
        S3["AtmosphericScattering.usf + T_SpacewarAtmoTransmittanceLUT -> M_SpacewarAtmosphere"]
        S4["BlackHoleLensing.usf -> M_SpacewarBlackHole"]
        S5["VolumetricNebula.usf -> M_SpacewarNebula"]
    end

    Types --> RNG --> Coords --> Gen
    Gen --> Stream
    Coords --> Flight
    Flight --> Interior
    Ship --> Interior
    Flight --> Combat
    Ship --> Combat
    Gen --> ExpNar
    Ship --> ExpNar
    Gen --> Expand
    Flight --> Expand
    ExpNar --> Save
    Expand --> Save
    Gen --> Save
    Flight --> Save
    Ship --> Save

    Gen --> Sub
    Stream --> Sub
    Save --> Sub
    Coords --> Sub
    Sub --> StarActor --> MatLib
    StarActor --> Starfield --> S1
    MatLib --> S2
    MatLib --> S3
    MatLib --> S4
    MatLib --> S5
    HullAsm --> Pawn
    HullAsm --> Enemy
    HullAsm --> Station
    ScaleMgr --> HUD
    AudioComp --> Pawn
    Flight --> FlightComp --> Pawn
    Expand --> FlightComp
    Expand --> Transit
    Expand --> Pawn
    Ship --> ShipComp --> Pawn
    Interior --> IntComp --> IntActor --> Pawn
    Combat --> CbtComp --> Pawn
    ExpNar --> ExpComp --> Pawn
    Stream --> Transit --> HUD
    Transit --> Pawn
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
