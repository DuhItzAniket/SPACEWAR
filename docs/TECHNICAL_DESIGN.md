# Technical Design Document

**Status:** `SpacewarCore` Implemented & Verified (GCC 13.3 / Clang 18.1) | UE 5.9 Modules Authored (Awaiting UBT Verification)

## Two-Tier Modular Architecture
| Tier | Modules | Dependencies | Verification Status |
| --- | --- | --- | --- |
| **Tier 1 (Pure C++20)** | `SpacewarCore` | C++20 STL only (zero UE headers) | Built (`-Werror`), 20/20 tests pass on GCC 13.3 & Clang 18.1 |
| **Tier 2 (Unreal Engine 5.9)** | `SpacewarRendering`, `Spacewar`, `Shaders/Private/*.usf` | UE 5.9 (`Core`, `Engine`, `RenderCore`, `RHI`, `EnhancedInput`) | Authored — awaiting Windows UE 5.9 UBT/Editor build |

## Key Engineering Guarantees
1. **Cross-Compiler Determinism:** `SplitMix64` + `PCG32` + explicit Box-Muller + `-ffp-contract=off` (`/fp:precise` on MSVC). Zero use of `std::hash` or `std::*_distribution`.
2. **Independent Random Streams:** `StreamCategory` separates `GalaxyLayout`, `SectorDensity`, `Star`, `OrbitalLayout`, `Planet`, `Moon`, `Asteroid`, `Anomaly`, `Encounter`, `Atmosphere`, `Surface`, and `Name`.
3. **Six-Layer Coordinates:** Compile-time distinct types prevent mixing light-years, meters, and Unreal centimeters.
4. **Hysteresis Async Streaming:** Load/unload radius hysteresis + velocity lookahead + `CancellationToken` discarding stale worker results.
5. **Delta Persistence:** Stores seed + version + ship state + keyed `EntityDelta` records instead of serializing millions of procedural bodies.

## Key Risks & Mitigations
| Risk | Mitigation |
| --- | --- |
| Cross-platform `libm` ULP divergence (Windows MSVC vs Linux glibc) | Keep CI verifying GCC == Clang; add MSVC runner in Phase 0 workstation verification |
| Visual vs simulation scale distortion | Explicit `ScaleModel { distanceCompression, bodyRadiusCompression }` in `Coordinates.h` |
| UE 5.9 API shifts in Experimental plugins | Zero Beta/Experimental plugins required; rely on core production modules only |
| Headless VM lacks GPU & UE 5.9 | Decoupled `SpacewarCore` enables full CI simulation validation before workstation testing |
