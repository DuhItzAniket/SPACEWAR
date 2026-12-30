# Performance Guidelines & Measured Baselines

**Status:** Pure C++20 Baselines Measured (Headless CPU) | GPU Frame-Time Baseline Pending UE 5.9 Workstation

## Measured `SpacewarCore` CPU Baseline (Ubuntu 24.04, 4-core Xeon @ 2.30 GHz)
| Metric | GCC 13.3 (`Release`) | Clang 18.1 (`Release`) |
| --- | --- | --- |
| 1,000 star systems (5,399 planets) | **10.086 ms** (`10.086 µs/system`) | **10.928 ms** (`10.928 µs/system`) |
| 124 loaded sector summaries (RAM estimate) | **112,144 bytes** (~109.5 KiB) | **112,144 bytes** (~109.5 KiB) |
| Full CTest suite (20 tests / 7 suites) | **0.04 s** | **0.04 s** |
| Serialized delta save (CLI test) | **511 bytes** | **511 bytes** |

## Engineering Rules
- Never spawn one `AActor` per distant star or asteroid — use `UInstancedStaticMeshComponent` batches (`USpacewarStarfieldComponent`, `AsteroidBeltISM`).
- Keep `ASpacewarStarSystemActor` and `USpacewarStarfieldComponent` non-ticking (`bCanEverTick = false`).
- Keep worker-thread generation pure C++ (`SpacewarCore`); never mutate `UObject` off the game thread.
- Use `AsyncSaveGameToSlot` for disk writes to eliminate frame hitches.
- No FPS target is claimed until profiled on documented Windows DX12/SM6 hardware.

## Planned Scalability Tiers
View distance, starfield density, volumetric nebula quality, shadow quality, planet shader detail, particle density, and post-processing.
