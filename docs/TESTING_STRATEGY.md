# Testing Strategy & Verification Results

**Status:** 7 Suites / 20 Unit & Integration Tests Passing on GCC 13.3 & Clang 18.1

## Automated Test Suites (`Tests/`)
| Suite | File | Count | Coverage |
| --- | --- | --- | --- |
| `Determinism` | `TestDeterminism.cpp` | 4 | SplitMix64 & PCG32 official vectors, `Dorvi-293` digest, order independence, stream isolation |
| `Coordinates` | `TestCoordinates.cpp` | 3 | Unit conversions, 1.5M ly round-trip, `<1e-6 m` local precision, 27-cell neighborhood |
| `UniverseGeneration` | `TestUniverseGeneration.cpp` | 3 | All 5 morphologies, astrophysical bounds, Keplerian period closure, O(1) sector lookup |
| `Streaming` | `TestStreaming.cpp` | 2 | Hysteresis unloading, LRU promotion, lookahead preloading, stale async task cancellation |
| `FlightAndGravity` | `TestFlightAndGravity.cpp` | 3 | Pure inertia, Flight Assist damping, damage scaling, 1,000-step Velocity-Verlet orbit |
| `ShipSystems` | `TestShipSystems.cpp` | 3 | Priority power shedding, radiator cooling, isolation-enforced repair workflow |
| `Persistence` | `TestPersistence.cpp` | 2 | Part 14 9-step save/reload/delta replay + legacy v0 migration |

## Cross-Compiler Determinism Proof
- **GCC 13.3** `SYSTEM_DIGEST`: `0xf060e6997f7dc62e` | 1,000-system `rollingXor`: `0x9a36dffc90492acf`
- **Clang 18.1** `SYSTEM_DIGEST`: `0xf060e6997f7dc62e` | 1,000-system `rollingXor`: `0x9a36dffc90492acf`
- **Match:** Exact bit-for-bit equality (`EXACT_MATCH=TRUE`).

GitHub Actions workflow `.github/workflows/core-ci.yml` executes both compilers and asserts digest equality on every push and PR.

## Pending Workstation Tests
UE 5.9 UBT compilation, Editor startup, PIE flight/camera visual verification, HLSL shader compilation (DX12 SM6), and GPU profiling.
