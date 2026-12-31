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
- **`SPACEWAR Win64 Development` (`CL 61469031`):** `UBT_EXIT=0` (`Binaries/Win64/SPACEWAR.exe`, `367,565,824 B`, 56.33 s incremental UBA).
- **Runtime Shader Path Mount:** Launching `SPACEWAR.exe -NullRHI` verified `LogSpacewarRendering: Mapped virtual shader path /Project/SPACEWAR -> .../Downloads/SPACEWAR/Shaders`.
- **6 Authored UE 5.9 Automation Tests (`Source/Spacewar/Private/SpacewarAutomationTests.cpp`):**
  1. `Spacewar.Core.DebugSystemDeterminism`
  2. `Spacewar.Rendering.VirtualShaderMapping`
  3. `Spacewar.Gameplay.StarSystemActorAssembly`
  4. `Spacewar.Gameplay.ShipPawnFlightCameraAndInterior`
  5. `Spacewar.Gameplay.CombatAndExploration`
  6. `Spacewar.Gameplay.EnemyShipAndBinarySystem`
- **Pending Editor Execution (`NetFxSDK`):** `SPACEWAREditor` requires `.NET Framework SDK >= 4.6.0` (`SwarmInterface.Build.cs`). Run `Tools/build_ue59_editor.ps1` in an Administrator PowerShell to compile `SPACEWAREditor` and execute all 6 UE 5.9 automation tests on DX12 RTX 4050. Uncooked `SPACEWAR.exe` stops at `FlushAsyncLoading(8)` missing cooked `AssetRegistry.bin` (expected UE5 behavior).
