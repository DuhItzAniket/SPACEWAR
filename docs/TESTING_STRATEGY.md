# Testing Strategy & Verification Results

**Status:** 11 Suites Passing on Windows MSVC 14.44 (`/W4 /WX /fp:precise`) & CI Matrix (Linux GCC 13.3 + Clang 18.1 + Windows MSVC + DXC SM 6.0)

## Automated Test Suites (`Tests/`)
| Suite | File | Count | Coverage |
| --- | --- | --- | --- |
| `Determinism` | `TestDeterminism.cpp` | 4 | SplitMix64 & PCG32 official vectors, `Dorvi-293` digest, order independence, stream isolation |
| `Coordinates` | `TestCoordinates.cpp` | 3 | Unit conversions, 1.5M ly round-trip, `<1e-6 m` local precision, 27-cell neighborhood |
| `UniverseGeneration` | `TestUniverseGeneration.cpp` | 3 | All 5 morphologies, astrophysical bounds, Keplerian period closure, O(1) sector lookup |
| `Streaming` | `TestStreaming.cpp` | 2 | Hysteresis unloading, LRU promotion, lookahead preloading, stale async task cancellation |
| `FlightAndGravity` | `TestFlightAndGravity.cpp` | 3 | Pure inertia, Flight Assist damping, damage scaling, 1,000-step Velocity-Verlet orbit |
| `ShipSystems` | `TestShipSystems.cpp` | 3 | Priority power shedding, radiator cooling, isolation-enforced repair workflow |
| `Interior` | `TestInterior.cpp` | 3 | Compartment traversal, bulkhead lockouts, depressurized airlock interlock, pilot-seat handoff, compartment-gated repairs |
| `Combat` | `TestCombat.cpp` | 3 | Lead-angle solution, velocity inheritance, directional Fore/Aft shields, MainDrive hit degradation, AI engagement, swept collision |
| `ExplorationNarrative` | `TestExplorationNarrative.cpp` | 2 | Sensor damage range shrinkage, passive/active scanning, Act I campaign progression, save/reload persistence |
| `Persistence` | `TestPersistence.cpp` | 2 | Part 14 9-step save/reload/delta replay + legacy v0 migration |
| `Expansion` | `TestExpansion.cpp` | 5 | 5-galaxy MultiGalaxyCatalog + intergalactic entry generation, 3-class ShipClassRegistry, EnvironmentalHazardSimulator (pulsar/shear/belt), PlanetarySurfaceSurveyor (5 biomes + entry hazard), Act II 4-stage campaign + procedural encounters + SaveArchive persistence |

## Full Vertical-Slice CLI Verification (`--vertical-slice`)
- Command: `.\build-msvc\Release\spacewar_sim_cli.exe --vertical-slice`
- Result: `STATUS=PASS` (`elapsedMs=0.259`, `handoff=ok`, `combat=ok`, `damagedDriveEff=0.597`, `repair=ok`, `restoredDriveEff=1.000`, `scanCredits=250`, `act1Complete=true`, `persistBytes=1209`).

## Cross-Compiler Determinism Findings (ADR-007)
- **`Dorvi-293` `SYSTEM_DIGEST` (3-Way Exact):** `0xf060e6997f7dc62e` (`GCC == Clang == MSVC`).
- **1,000-System Structural Quantized `structuralXor` (3-Way CI Check):** `0x59099a6ca29b7a6b` (with `totalPlanets=5399`, `sectorsLoaded=124`, `15.207 ms` / `15.207 µs/sys` MSVC Release).
- **1,000-System Raw IEEE-754 `rollingXor`:**
  - Linux GCC 13.3 / Clang 18.1 (`glibc`): `0x9a36dffc90492acf` (bit-exact match).
  - Windows MSVC 14.44 (`ucrtbase.dll`): `0xafb9e94f3c005d97` (1-ULP transcendental `libm` divergence documented in ADR-007).

## HLSL Shader Compilation Gate (DXC SM 6.0)
- Harness: `Tests/ShaderCompileHarness.hlsl` exercises all **five** `.usf` libraries (`ProceduralStarfield`, `ProceduralPlanetSurface`, `AtmosphericScattering` including `SW_ComputeTransmittanceLutUV`/`SW_EvaluateAtmosphereRimWithLUT`, `BlackHoleLensing`, `VolumetricNebula`).
- Command: `dxc.exe -T ps_6_0 -E MainPS -I Shaders/Private -WX -Fo ShaderCompileHarness_v090.dxil Tests\ShaderCompileHarness.hlsl`
- Result: Exit code `0`, zero warnings/errors, `21,888 B` DXIL output.

## Unreal Engine 5.9.0 Compilation, Asset Authoring & Runtime Verification (`v0.9.1-alpha`)
- **`SPACEWAREditor Win64 Development` (`CL 61469031`):** `UBT_EDITOR_EXIT=0` (`17.80 s`, 0 warnings) — generated `UnrealEditor-SpacewarCore.dll`, `UnrealEditor-SpacewarRendering.dll`, and `UnrealEditor-Spacewar.dll`.
- **`SPACEWAR Win64 Development`:** `UBT_GAME_EXIT=0` (`30.11 s`, `Binaries/Win64/SPACEWAR.exe`, 0 warnings).
- **UE 5.9.0 Procedural Asset, Input, LUT, MetaSound & Populated Map Generation (`Tools/ue59_generate_assets.py`):** **19** authored assets under `Content/Spacewar/` totaling **`654,687 B`** (~639 KiB << 10 MB limit):
  - **5** Enhanced Input `.uasset` files under `/Game/Spacewar/Input/`: `IMC_Flight.uasset`, `IA_MoveThrottle.uasset`, `IA_LookTorque.uasset`, `IA_ToggleCamera.uasset`, `IA_ToggleAssist.uasset`
  - `T_SpacewarAtmoTransmittanceLUT.uasset` (`20,835 B`, linear 256×64 Bruneton-Neyret transmittance LUT)
  - `MS_Kestrel7_HullHum.uasset` (`73,202 B`, native UE 5.9 MetaSound Source)
  - **11/11** `M_Spacewar*` materials compiled as `custom-hlsl-verified` (0 fallbacks), including two-sided 360° procedural SkyDome + ISM `M_SpacewarStarfield` and ultra-clear optical Fresnel `M_SpacewarInteriorGlass`
  - Populated deep-space `/Game/Spacewar/Maps/L_Dorvi293.umap` containing persistent `ActiveStarSystemActor` (live Editor preview via `OnConstruction`), `HeliosphereRelayWaystation`, `SpacewarPlayerStart` (`Yaw=+145°`), `Dorvi293_PreviewCamera`, and tuned `SpacewarDeepSpacePostProcess`
- **21/21 UE 5.9.0 Automation Tests (`SpacewarAutomationTests.cpp`):**
  - **`-d3d12 -PreferNvidia` (`LogD3D12RHI` `Adapter Id 0` = `NVIDIA GeForce RTX 4050 Laptop GPU`, `D3D12 (SM6)`):** **`21 succeeded, 0 failed, 0 warnings`** (`0.9400 s`, `TESTS_DX12_V091_P2_EXIT=0`). Note: UE's JSON summary field `devices[0].gPU` queries the Windows primary display adapter (`Intel(R) UHD Graphics`), while `LogD3D12RHI` confirms DX12 rendering executed on `NVIDIA GeForce RTX 4050 Laptop GPU`.
  1. `Spacewar.Core.DebugSystemDeterminism` — Success
  2. `Spacewar.Rendering.VirtualShaderMapping` — Success
  3. `Spacewar.Rendering.AuthoredMaterialsAndDorvi293Map` — Success (`L_Dorvi293` + 6 celestial `M_Spacewar*` loaded with `fallback=no`)
  4. `Spacewar.Rendering.VolumetricNebulaAndPBRInterior` — Success (5 Sprint 2 materials `fallback=no`, `ASpacewarInteriorActor` 4/4 PBR + canopy glass + 12 3D displays + `[T]` door toggle + airlock pressure warning, `M_SpacewarNebula` on `NebulaPocket`)
  5. `Spacewar.Rendering.BrunetonLUTAndScalability` — Success (256×64 `T_SpacewarAtmoTransmittanceLUT`, `USpacewarScalabilityManager` Low/Med/High/Ultra CVars with 0 warnings, `USpacewarAudioComponent::EnsureMetaSoundAssetLoaded` + exact `0.0` vacuum silence)
  6. `Spacewar.Flight.SixDofInputAssetsAndOriginShift` — Success (all 5 `/Game/Spacewar/Input/*` `.uasset` loads, 6-DOF translation + 3-axis torque + Flight Assist damping, and `< 2.0 cm` zero-pop error on `Planet0` vs lagged 3P chase camera & hostile `Raider` across a `> 50 km` floating-origin rebase)
  7. `Spacewar.Gameplay.StarSystemActorAssembly` — Success (`2 stars, 8 planets, 7 atmospheres, 4 rings, beacon=yes, 1010 asteroids, authoredMats=yes`)
  8. `Spacewar.Gameplay.ShipPawnFlightCameraAndInterior` — Success
  9. `Spacewar.Gameplay.InteriorWalkAndCrewMaintenance` — Success (`ASpacewarInteriorActor` + `ASpacewarCrewCharacter` diagnose → isolate → repair → re-enable + flight preservation + overheat emergency lighting)
  10. `Spacewar.Gameplay.SculptedHullsAndAirlockCycle` — Success (44-mesh *MV Kestrel-7* & 22-mesh *Vespera Raider-4* procedural PBR hulls, thruster plume scaling/shutdown, 9 ribbed interior arches, 3 live 3D Cockpit MFDs, `[C]` Airlock depressurization interlock + re-pressurization cycle)
  11. `Spacewar.Gameplay.CombatAndExploration` — Success
  12. `Spacewar.Gameplay.EnemyShipAndBinarySystem` — Success (`Vespera Raider-4` incapacitated on sustained hits)
  13. `Spacewar.Gameplay.GalaxyMapAndLatticeTransitJump` — Success (50-ly catalog, Lattice Transit jump `Dorvi-293` → `Aetvi-306`, origin-shifted rebuild, propellant burn, exploration sync)
  14. `Spacewar.Combat.LiveProjectilesAndEnemyAI` — Success (lead point, live 3D railgun/laser/torpedo spawns, swept impact + shield pulse, enemy AI salvo firing, mirrored `ShipSystemsComponent` damage & `AudioComponent` weapon/shield transients)
  15. `Spacewar.Audio.ProceduralSynthAndVacuumGating` — Success (`USpacewarAudioComponent` live DSP RMS > 0 in 1P cabin, exact `0.0` silence in 3P external vacuum, attenuated low-pass hull conduction option)
  16. `Spacewar.UI.MenuWaypointsAndCockpitHUD` — Success (`Esc` Pause/Settings overlay navigation & live callbacks for Save/Scalability/ChaseDistance/1P FOV/FlightAssist, live perf telemetry, 14-target `Dorvi-293` waypoint catalog, ETA formatting, 2.5D map zoom `[0.5..3.0]` & tilt `[25..75]` clamping)
  17. `Spacewar.UI.OrbitalTelemetryAndPhenomenaMap` — Success (bound elliptical & hyperbolic escape `OrbitalTelemetry` in HUD + Cockpit MFD 3, plus unified 14-target `Dorvi-293` waypoint list containing all 8 planets, `Dorvi-293 Belt`, `Dorvi-293 Comet`, `Resonance Shear Dorvi-293`, and `Dorvi-293 Tidal Lattice Beacon`)
  18. `Spacewar.Expansion.MultiGalaxyAndIntergalacticJump` — Success (5-galaxy catalog across all 5 morphologies, same-galaxy no-op guard on Galaxy 1, Galaxy 1 → Galaxy 2 `Meridian Bar` intergalactic jump + propellant burn + `StarSystemActor` rebuild + Act II Stage 4 completion + HUD snapshot)
  19. `Spacewar.Expansion.ShipClassesWaystationAndNpcConvoy` — Success (`[H]` class cycle across 44-mesh Kestrel-7, 34-mesh Bulwark, 22-mesh Dart; 74-mesh `ASpacewarOrbitalStationActor` counter-rotating rings, `[K]` full overhaul repair/cool/refuel/parts & zero-pop origin shift; `Survey Convoy-1` [34 meshes] & `Relay Patrol-2` [22 meshes] orbital patrol, radio hails & zero-pop origin shift)
  20. `Spacewar.Expansion.HazardsBiomesAndActTwo` — Success (live `EnvironmentalHazardSimulator` in `Dorvi-293 B` pulsar cone, `Resonance Shear Dorvi-293` interference/drift & high-speed `Dorvi-293 Belt` debris; `[B]` `Dorvi-293 II` 5-region low-orbit biome survey + atmospheric entry hazard boundary; procedural Distress/Convoy/Salvage encounters; full 4-stage Act II campaign completion + `SaveArchive` reload persistence)
  21. `Spacewar.Visual.RealCameraStartupNotBlack` — Success (`0.1222 s`: verifies `CockpitCamera->bAutoActivate == false`, `ExternalCamera` active on startup & `[V]` toggle reveals `InteriorActor`, `1.0 AU` pre-anchored `OriginFrame` with 0 Tick-1 shifts/lag pop, origin-pinned `SkyBackdropMesh` + `>= 600` catalog stars + `PrimaryStarDirectionalLight`/`SpaceAmbientSkyLight`, persistent `L_Dorvi293` `StarSystemActor` + `OrbitalStationActor`, and `ASpacewarGameMode` 1/1 deduplication)
- **Live `-game -d3d12 -PreferNvidia` Real-Camera Verification on `/Game/Spacewar/Maps/L_Dorvi293` (`CAM_GAME_P2_EXIT=0`):**
  - Reused persistent `ActiveStarSystemActor` & 74-mesh `HeliosphereRelayWaystation` (0 duplicates), spawned 44-mesh *MV Kestrel-7*, 22-mesh *Vespera Raider-4*, 34-mesh `Survey Convoy-1`, 22-mesh `Relay Patrol-2`, and 201-mesh `ASpacewarInteriorActor` (`authoredPbr=4/4`).
  - **1080p Real-Camera RGB Pixel Stats (RTX 4050 DX12 SM6):**
    - Untouched Editor Viewport (`fix_editor_viewport_L_Dorvi293.png`, `Dorvi293_PreviewCamera`): `min=[0,0,0]`, `max=[255,255,255]`, `mean=[18.97, 23.05, 31.90]`, `52.77%` px > 16 (`3,090,912 B`).
    - Live `-game` 3P Startup (`fix_pie_external_3p_cam.png`, `HighResShot` at tick 25, `extActive=True, cockpitActive=False` + live C++ `ASpacewarHUD`): `min=[0,0,0]`, `max=[255,255,255]`, `mean=[18.94, 23.03, 25.12]`, `30.76%` px > 16 (`1,316,879 B`).
    - Live `-game` 1P Cockpit (`fix_pie_cockpit_1p_cam.png`, `HighResShot` after `[V]` toggle at tick 44, `extActive=False, cockpitActive=True, interiorHidden=False` + 3 live 3D MFDs): `min=[0,0,0]`, `max=[255,255,255]`, `mean=[36.19, 50.51, 55.37]`, `70.32%` px > 16 (`1,932,693 B`).
- **Honest Verification Notes:** `ASpacewarStarSystemActor` applies documented visual presentation scaling (`bUseCelestialPresentationScale=true`) so celestial bodies read clearly from orbit without modifying `SpacewarCore` double-precision SI physics. All spacecraft, Waystation, and interior meshes remain procedural Engine BasicShapes PBR assemblies (not external sculpted FBX). `fix_pie_external_3p_cam.png` and `fix_pie_cockpit_1p_cam.png` are genuine live `-game` viewport captures with live C++ `ASpacewarHUD` via `HighResShot`; `phase8_multigalaxy_and_biomes.png` and `dorvi293_navmap_orbital_hud.png` composite Python Vector Glass HUD layers over live DX12 `ASceneCapture2D` renders.
- **RTX 4050 1080p Multi-Preset GPU Profile (`rtx4050_profile.json`):** Measured via `ASceneCapture2D::CaptureScene` + synchronous DX12 `ReadRenderTargetPixel` fence (12 frames/preset): **Low** `11.00 ms` (`90.9 FPS`), **Medium** `13.83 ms` (`72.3 FPS`), **High** `16.40 ms` (`61.0 FPS`), **Ultra** `19.83 ms` (`50.4 FPS`). See [`PERFORMANCE_GUIDELINES.md`](PERFORMANCE_GUIDELINES.md) for full caveat & sample details.
