# Development Roadmap

| Phase | Milestone Title | Status | Key Exit Criteria |
| --- | --- | --- | --- |
| **Phase 0** | Project Foundation | **Game Target Built** (UE 5.9.0 `SPACEWAR.exe`; Editor awaiting `NetFxSDK`) | Repo, 3-compiler + DXC CI, UE 5.9 descriptor, 25 docs, Drive storage |
| **Phase 1** | First Procedural Star System | **UE 5.9 Code Complete** (`ASpacewarStarSystemActor` + `ASpacewarHUD`) | `Dorvi-293` binary stars, 8 planets, rings, Beacon, 6-DOF flight, 1P/3P cameras, runtime EnhancedInput, Nav Map |
| **Phase 2** | Walkable Spaceship | **Core Complete** (`InteriorSystem` + `USpacewarInteriorComponent`) | 4-compartment *MV Kestrel-7*, bulkhead interlocks, pilot-seat handoff preserving flight; UE 5.9 meshes pending |
| **Phase 3** | Ship Maintenance | **Core Complete** (compartment-gated repair flow) | Physical diagnose → isolate → repair workflow, spare parts, thermal/oxygen/brownout feedback; UE panels pending |
| **Phase 4** | Flight & Combat | **Core Complete** (`CombatSystem` + `USpacewarCombatComponent`) | Railgun/laser/torpedo, directional shields, enemy AI, subsystem damage, incapacitation; UE VFX/HUD pending |
| **Phase 5** | Multi-System Universe | Planned (Core streaming ready) | Galaxy Map UI, Lattice Transit jumps, async UE background streaming |
| **Phase 6** | Exploration & Story | **Core Complete** (`ExplorationNarrative` + Act I + UE wrapper) | Passive/active sensors, discovery DB persistence, Act I campaign; UE UI pending |
| **Phase 7** | Advanced Visuals & Audio | Foundations DXC-verified | Volumetric nebulae, Bruneton atmospheric LUTs, black-hole lensing pass, MetaSounds |
| **Phase 8** | Expansion | Planned | Additional galaxies, ship classes, planetary surface exploration, advanced NPC traffic |
