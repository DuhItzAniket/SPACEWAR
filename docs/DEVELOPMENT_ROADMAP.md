# Development Roadmap

| Phase | Milestone Title | Status | Key Exit Criteria |
| --- | --- | --- | --- |
| **Phase 0** | Project Foundation | **COMPLETE** (UE 5.9.0 Editor + Game + 9/9 DX12 Tests Pass) | Repo, 3-compiler + DXC CI, UE 5.9 Editor/Game builds, 25 docs, Drive storage |
| **Phase 1** | First Procedural Star System | **COMPLETE (Vertical Slice)** (`L_Dorvi293.umap` + 6/6 DX12 SM6 custom-HLSL materials on RTX 4050) | Binary stars, 8 planets, 7 atmospheres, 4 rings, Beacon, 1,010 asteroids, 6-DOF flight, 1P/3P, HUD + System Map |
| **Phase 2** | Walkable Spaceship | **Playable (BasicShapes Placeholder)** (`ASpacewarInteriorActor` + `ASpacewarCrewCharacter`) | 4-compartment *MV Kestrel-7* (procedural BasicShapes + tinted `BasicShapeMaterial`), 3 sliding bulkhead doors with interlocks, F-key pilot-seat handoff preserving flight velocity; sculpted art meshes pending |
| **Phase 3** | Ship Maintenance | **Playable (BasicShapes Consoles)** (`E`/`I`/`R` physical maintenance loop verified in UE 5.9) | Physical diagnose → isolate → repair → re-enable workflow across 12 stations, spare parts, emergency brownout/overheat lighting; diegetic UMG console polish pending |
| **Phase 4** | Flight & Combat | **Core + Actor Complete** (`CombatSystem`, `ASpacewarEnemyShipActor`, HUD target panel) | Railgun/laser/torpedo, directional shields, enemy AI, subsystem damage, incapacitation; UE projectile VFX/audio pending |
| **Phase 5** | Multi-System Universe | **Playable In-Engine** (`USpacewarTransitController` + `FSpacewarGalaxyMapRenderer`) | G-key Vector Glass Galaxy Map, non-blocking 50-ly sector streaming, J-key Lattice Transit jump (`Dorvi-293` → `Aetvi-306`) + async save verified; warp VFX/audio pending |
| **Phase 6** | Exploration & Story | **Playable (HUD Integrated)** (`ExplorationNarrative` + Act I + Discovery/Mission Log panels) | Passive/active sensors, discovery DB persistence, Act I campaign & Galaxy Map log panels; dialogue audio/cinematics pending |
| **Phase 7** | Advanced Visuals & Audio | Custom HLSL Materials DX12-Verified | 6 custom-HLSL materials live on RTX 4050; volumetric nebulae & MetaSounds audio pending |
| **Phase 8** | Expansion | Planned | Additional galaxies, ship classes, planetary surface exploration, advanced NPC traffic |
