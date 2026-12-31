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
- Command: `.\build-msvc\spacewar_sim_cli.exe --vertical-slice --export-report build-msvc\vertical_slice_report.json`
- Result: `STATUS=PASS` (`elapsedMs=0.178`, `handoff=ok`, `combat=ok`, `damagedDriveEff=0.597`, `repair=ok`, `restoredDriveEff=1.000`, `scanCredits=250`, `act1Complete=true`, `persistBytes=1209`).

## Cross-Compiler Determinism Findings (ADR-007)
- **`Dorvi-293` `SYSTEM_DIGEST` (3-Way Exact):** `0xf060e6997f7dc62e` (`GCC == Clang == MSVC`).
- **1,000-System Structural Quantized `structuralXor` (3-Way CI Check):** `0x59099a6ca29b7a6b` (with `totalPlanets=5399`, `sectorsLoaded=124`).
- **1,000-System Raw IEEE-754 `rollingXor`:**
  - Linux GCC 13.3 / Clang 18.1 (`glibc`): `0x9a36dffc90492acf` (bit-exact match).
  - Windows MSVC 14.44 (`ucrtbase.dll`): `0xafb9e94f3c005d97` (1-ULP transcendental `libm` divergence documented in ADR-007).

## HLSL Shader Compilation Gate (DXC SM 6.0)
- Harness: `Tests/ShaderCompileHarness.hlsl` exercises all four `.usf` libraries (`ProceduralStarfield`, `ProceduralPlanetSurface`, `AtmosphericScattering`, `BlackHoleLensing`).
- Command: `dxc.exe -T ps_6_0 -E MainPS -I Shaders/Private -WX -Fo build-msvc\ShaderCompileHarness.dxil Tests\ShaderCompileHarness.hlsl`
- Result: Exit code `0`, zero warnings/errors, `8,532 B` DXIL output.

## Unreal Engine 5.9.0 Compilation & Runtime Verification
- **`SPACEWAREditor Win64 Development` (`CL 61469031`):** `UBT_EDITOR_EXIT=0` (`144.65 s`, 44 actions) — generated `UnrealEditor-SpacewarCore.dll`, `UnrealEditor-SpacewarRendering.dll`, `UnrealEditor-Spacewar.dll`, and `SPACEWAR.sln`.
- **`SPACEWAR Win64 Development`:** `UBT_EXIT=0` (`Binaries/Win64/SPACEWAR.exe`, `367,565,824 B`).
- **6/6 UE 5.9.0 Automation Tests (`SpacewarAutomationTests.cpp`):**
  - **`-NullRHI`:** `6 succeeded, 0 failed, 0 warnings` (`0.153 s`, `NULLRHI_EXIT=0`).
  - **`-d3d12 -PreferNvidia` (`NVIDIA GeForce RTX 4050 Laptop GPU`, `Adapter Id 0`, `D3D12 (SM6)`):** `6 succeeded, 0 failed, 0 warnings` (`0.192 s`, `DX12_EXIT=0`).
  1. `Spacewar.Core.DebugSystemDeterminism` — Success
  2. `Spacewar.Rendering.VirtualShaderMapping` — Success
  3. `Spacewar.Gameplay.StarSystemActorAssembly` — Success (`2 stars, 8 planets, 4 rings, beacon=yes, 1010 asteroids`)
  4. `Spacewar.Gameplay.ShipPawnFlightCameraAndInterior` — Success
  5. `Spacewar.Gameplay.CombatAndExploration` — Success
  6. `Spacewar.Gameplay.EnemyShipAndBinarySystem` — Success (`Vespera Raider-4` incapacitated on sustained hits)
- **Live `-game -d3d12` GameInstance Smoke Launch (`GAMEMODE_EXIT=0`):**
  - `LogSpacewarRendering: Mapped virtual shader path /Project/SPACEWAR -> ../../../../../Downloads/SPACEWAR/Shaders`
  - `LogSpacewar: Generated debug system 'Dorvi-293' (8 planets, digest=0xf060e6997f7dc62e)`
  - `LogSpacewar: Built StarSystemActor 'Dorvi-293' (2 stars, 8 planets, 4 rings, beacon=yes, 1010 asteroids)`
  - `LogSpacewar: SpacewarGameMode spawned ASpacewarStarSystemActor and ASpacewarEnemyShipActor.`
