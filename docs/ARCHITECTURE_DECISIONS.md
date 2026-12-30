# Architecture Decision Records (ADRs)

## ADR-001: Decouple Pure C++20 `SpacewarCore` from Unreal Engine
- **Decision:** Keep all procedural generation, coordinates, streaming, flight physics, ship systems, and persistence in pure standard C++20 with zero Unreal headers in domain headers.
- **Reason:** Enables headless compilation, deterministic unit testing, benchmarking, and cross-compiler CI on Linux/Windows even without Unreal Engine installed.

## ADR-002: Explicit `SplitMix64` + `PCG32` + `-ffp-contract=off` (No `std::hash` / `std::*_distribution`)
- **Decision:** Ban standard-library random distributions and `std::hash` from generation code; evaluate Box-Muller sequentially in local variables.
- **Reason:** Guarantees bit-for-bit identical star systems across libstdc++ (GCC) and libc++ (Clang) — verified at `0xf060e6997f7dc62e` (`Dorvi-293`) and `0x9a36dffc90492acf` across 1,000 systems.

## ADR-003: Six-Layer Strongly Typed Double-Precision Coordinate System
- **Decision:** Wrap `Vec3d` into distinct types (`UniverseCoordLy`, `GalaxyCoordLy`, `SectorCoordLy`, `SystemCoordMeters`, `LocalSimCoordMeters`, `UnrealRenderCoordCm`) paired with `OriginShiftFrame` and explicit `ScaleModel`.
- **Reason:** Eliminates silent unit mixing and single-precision jitter across astronomical scales.

## ADR-004: Velocity-Verlet Symplectic Flight Integrator
- **Decision:** Use Velocity-Verlet rather than explicit Euler for translational integration.
- **Reason:** Preserves orbital energy (`<1e-8` drift over 1,000 steps) while staying lightweight and deterministic.

## ADR-005: Target Unreal Engine 5.9 Without Unvalidated Beta Dependencies
- **Decision:** Target UE 5.9 (`EngineAssociation: "5.9"`, `BuildSettingsVersion.Latest`, `Cpp20`), enabling only production plugins (`EnhancedInput`, `Niagara`, `Metasound`, editor-only `ModelingToolsEditorMode`).
- **Reason:** Avoids coupling core architecture to Experimental features (e.g., PCG GPU, Web target).

## ADR-006: Dual GitHub + Google Drive Storage Split
- **Decision:** Store code, shaders, configs, docs, and hero banner in GitHub; store heavy concept art, procedural JSON snapshots, test reports, future cooked builds, and binary assets in private Google Drive (`SPACEWAR/`).
- **Reason:** Keeps Git clone fast and lightweight while leveraging >19 TB of available Google Drive capacity.
