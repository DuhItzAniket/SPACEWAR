# Development Roadmap

| Phase | Milestone Title | Status | Key Exit Criteria |
| --- | --- | --- | --- |
| **Phase 0** | Project Foundation | **COMPLETE** (UE 5.9.0 Editor + Game + 12/12 DX12 Tests Pass) | Repo, 3-compiler + DXC CI, UE 5.9 Editor/Game builds, 25 docs, Drive storage |
| **Phase 1** | First Procedural Star System | **COMPLETE (Vertical Slice)** (`L_Dorvi293.umap` + 11/11 DX12 SM6 custom-HLSL materials on RTX 4050) | Binary stars, 8 planets, 7 atmospheres, 4 rings, Beacon, 1,010 asteroids, 6-DOF flight, 1P/3P, Tactical HUD + 2.5D Inclined Map |
| **Phase 2** | Walkable Spaceship | **Playable (Uncheckered PBR BasicShapes)** (`ASpacewarInteriorActor` + `ASpacewarCrewCharacter`) | 4-compartment *MV Kestrel-7* clad in 4 authored PBR materials + canopy glass, 3 animated sliding doors, `[E]/[I]/[R]/[T]/[F]` controls preserving flight; sculpted FBX mesh pass pending |
| **Phase 3** | Ship Maintenance | **COMPLETE (In-Engine)** (12 live 3D `UTextRenderComponent` maintenance displays verified) | Physical diagnose → isolate → repair → re-enable across 12 stations, spare parts, emergency brownout/overheat/airlock-pressure lighting & procedural cockpit alarms |
| **Phase 4** | Flight & Combat | **COMPLETE (Vertical Slice)** (live 3D `ASpacewarProjectileActor` salvos & `Vespera Raider-4` AI firing) | Railgun/pulse laser/homing torpedo, 3D lead-angle reticle, 4-quadrant shields + emissive pulse, subsystem damage mirroring & audio transients; sculpted hull meshes pending |
| **Phase 5** | Multi-System Universe | **COMPLETE (In-Engine)** (`USpacewarTransitController` + `FSpacewarGalaxyMapRenderer`) | G-key Vector Glass Galaxy Map, non-blocking 50-ly sector streaming, J-key Lattice Transit jump (`Dorvi-293` → `Aetvi-306`) + async save verified |
| **Phase 6** | Exploration & Story | **COMPLETE (Vertical Slice)** (`ExplorationNarrative` + `FSpacewarTacticalHudRenderer`) | Passive contacts list, progressive `Tab` active scan bar, discovery toast, `[Y]/[N]` Act I Lattice Beacon branching decision + persistent `SaveArchive` flags |
| **Phase 7** | Advanced Visuals & Audio | Volumetric Nebula + Procedural `USynthComponent` Audio DX12-Verified | `VolumetricNebula.usf`/`M_SpacewarNebula` + `USpacewarAudioComponent` verified; Bruneton LUTs, MetaSounds `.uasset` graphs & GPU profiling pending |
| **Phase 8** | Expansion | Planned | Additional galaxies, ship classes, planetary surface exploration, advanced NPC traffic |
