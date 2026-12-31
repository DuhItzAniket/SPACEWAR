# Testing Strategy & Verification Results

**Status:** 10 Suites Passing on Windows MSVC 14.44 (`/W4 /WX /fp:precise`) & CI Matrix (Linux GCC 13.3 + Clang 18.1 + Windows MSVC + DXC SM 6.0)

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

## Full Vertical-Slice CLI Verification (`--vertical-slice`)
- Command: `.\build-msvc\Release\spacewar_sim_cli.exe --vertical-slice`
- Result: `STATUS=PASS` (`elapsedMs=0.288`, `handoff=ok`, `combat=ok`, `damagedDriveEff=0.597`, `repair=ok`, `restoredDriveEff=1.000`, `scanCredits=250`, `act1Complete=true`, `persistBytes=1209`).

## Cross-Compiler Determinism Findings (ADR-007)
- **`Dorvi-293` `SYSTEM_DIGEST` (3-Way Exact):** `0xf060e6997f7dc62e` (`GCC == Clang == MSVC`).
- **1,000-System Structural Quantized `structuralXor` (3-Way CI Check):** `0x59099a6ca29b7a6b` (with `totalPlanets=5399`, `sectorsLoaded=124`, `18.218 ms` / `18.218 µs/sys` MSVC Release).
- **1,000-System Raw IEEE-754 `rollingXor`:**
  - Linux GCC 13.3 / Clang 18.1 (`glibc`): `0x9a36dffc90492acf` (bit-exact match).
  - Windows MSVC 14.44 (`ucrtbase.dll`): `0xafb9e94f3c005d97` (1-ULP transcendental `libm` divergence documented in ADR-007).

## HLSL Shader Compilation Gate (DXC SM 6.0)
- Harness: `Tests/ShaderCompileHarness.hlsl` exercises all **five** `.usf` libraries (`ProceduralStarfield`, `ProceduralPlanetSurface`, `AtmosphericScattering` including `SW_ComputeTransmittanceLutUV`/`SW_EvaluateAtmosphereRimWithLUT`, `BlackHoleLensing`, `VolumetricNebula`).
- Command: `dxc.exe -T ps_6_0 -E MainPS -I Shaders/Private -WX -Fo ShaderCompileHarness_v080.dxil Tests\ShaderCompileHarness.hlsl`
- Result: Exit code `0`, zero warnings/errors, `21,888 B` DXIL output.

## Unreal Engine 5.9.0 Compilation, Asset Authoring & Runtime Verification (`v0.8.0-alpha`)
- **`SPACEWAREditor Win64 Development` (`CL 61469031`):** `UBT_EDITOR_EXIT=0` (`11.05 s`) — generated `UnrealEditor-SpacewarCore.dll`, `UnrealEditor-SpacewarRendering.dll`, and `UnrealEditor-Spacewar.dll`.
- **`SPACEWAR Win64 Development`:** `UBT_GAME_EXIT=0` (`21.34 s`, `Binaries/Win64/SPACEWAR.exe`).
- **UE 5.9.0 Procedural Asset, Input, LUT, MetaSound & Map Generation (`Tools/ue59_generate_assets.py`):** `ASSET_GEN_EXIT=0` on DX12 SM6 (`Adapter Id 0`, `NVIDIA GeForce RTX 4050 Laptop GPU`). Authored **19** assets under `Content/Spacewar/` totaling **`324,620 B`** (~317 KB):
  - **5** Enhanced Input `.uasset` files under `/Game/Spacewar/Input/`: `IMC_Flight.uasset` (`10,778 B`, 16 key bindings + 18 persisted `UInputModifier` subobjects), `IA_MoveThrottle.uasset` (`1,604 B`, `Axis3D`), `IA_LookTorque.uasset` (`1,594 B`, `Axis3D`), `IA_ToggleCamera.uasset` (`1,216 B`, `Boolean`), `IA_ToggleAssist.uasset` (`1,216 B`, `Boolean`)
  - `T_SpacewarAtmoTransmittanceLUT.uasset` (`20,835 B`, linear 256×64 Bruneton-Neyret transmittance LUT)
  - `MS_Kestrel7_HullHum.uasset` (`73,202 B`, native UE 5.9 MetaSound Source)
  - **11/11** `M_Spacewar*` materials compiled as `custom-hlsl-verified` (0 fallbacks), including LUT-wired `M_SpacewarAtmosphere`
  - Dark deep-space `/Game/Spacewar/Maps/L_Dorvi293.umap` (`21,782 B`)
- **17/17 UE 5.9.0 Automation Tests (`SpacewarAutomationTests.cpp`):**
  - **`-d3d12 -PreferNvidia` (`LogD3D12RHI` `Adapter Id 0` = `NVIDIA GeForce RTX 4050 Laptop GPU`, `D3D12 (SM6)`):** **`17 succeeded, 0 failed, 0 warnings`** (`1.011 s`, `UE59_TESTS_EXIT=0`). Note: UE's JSON summary field `devices[0].gPU` queries the Windows primary display adapter (`Intel(R) UHD Graphics`), while `LogD3D12RHI` confirms DX12 rendering executed on `NVIDIA GeForce RTX 4050 Laptop GPU`.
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
- **Live `-game -d3d12 -PreferNvidia` Boot on `/Game/Spacewar/Maps/L_Dorvi293` (`GAMEMODE_EXIT=0`):**
  - `LogSpacewar: USpacewarHullAssembler built MV Kestrel-7 exterior (44 meshes, authoredPbr=yes, authoredGlass=yes)`
  - `LogSpacewar: Built StarSystemActor 'Dorvi-293' (2 stars, 8 planets, 7 atmospheres, 4 rings, 0 nebulae, beacon=yes, 1010 asteroids, authoredMats=yes)`
  - `LogSpacewar: USpacewarHullAssembler built Vespera Raider-4 exterior (22 meshes, authoredPbr=yes)`
  - `LogSpacewar: Built ASpacewarInteriorActor MV Kestrel-7 (4 compartments, 9 ribbed arches, 3 doors, 12 stations, 12 3D panels, 3 cockpit MFDs, 201 meshes, authoredPbr=4/4)` (procedural BasicShapes clad in authored PBR materials)
- **Honest Verification Notes:** 6-DOF mouse/arrow input mappings & zero-pop floating-origin rebasing were verified via automated UE 5.9 Test #16 + live `-game` boot (not manual interactive mouse PIE playtest). `dorvi293_navmap_orbital_hud.png` captures the live DX12 RTX 4050 `Dorvi-293` backdrop via `ASceneCapture2D` and composites the Vector Glass chart in Python (since headless `ASceneCapture2D` does not invoke `AHUD::DrawHUD`; live C++ `FSpacewarTacticalHudRenderer` is verified by Tests #15 & #17).
- **RTX 4050 1080p Multi-Preset GPU Profile (`rtx4050_profile.json`):** Measured via `ASceneCapture2D::CaptureScene` + synchronous DX12 `ReadRenderTargetPixel` fence (12 frames/preset): **Low** `11.00 ms` (`90.9 FPS`), **Medium** `13.83 ms` (`72.3 FPS`), **High** `16.40 ms` (`61.0 FPS`), **Ultra** `19.83 ms` (`50.4 FPS`). See [`PERFORMANCE_GUIDELINES.md`](PERFORMANCE_GUIDELINES.md) for full caveat & sample details.
