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
- **Decision:** Store code, shaders, configs, docs, and hero banner in GitHub; store heavy concept art, procedural JSON snapshots, test reports, compiled DXIL artifacts, future cooked builds, and binary assets in private Google Drive (`SPACEWAR/`).
- **Reason:** Keeps Git clone fast and lightweight while leveraging >19 TB of available Google Drive capacity.

## ADR-007: Dual-Tier Cross-OS Determinism Verification (`ComputeSystemDigest` + `ComputeCanonicalStructuralDigest`)
- **Decision:** Retain raw IEEE-754 bit-level `ComputeSystemDigest` unchanged (verified exact 3-way on `Dorvi-293` = `0xf060e6997f7dc62e` and exact 2-way on glibc `GCC == Clang` across 1,000 systems = `0x9a36dffc90492acf`). Add `ComputeCanonicalStructuralDigest` using integer fields + safely quantized doubles (`1e-6` fixed-point for `|v| <= 1e9`, `std::frexp` mantissa quantization at `1e-6` for astronomical magnitudes) and enforce it 3-way (`GCC == Clang == MSVC`) across 1,000 systems in CI.
- **Reason:** Real-world Windows MSVC 14.44 (`ucrtbase.dll`) testing revealed 1-ULP transcendental differences vs. Linux `glibc` (`std::pow`, `std::log`, `std::sin`, `std::cos`) causing raw-bit avalanche divergence (`0xafb9e94f3c005d97` vs. `0x9a36dffc90492acf`) across 1,000 systems (5,399 planets) despite identical structural counts and `Dorvi-293` digest. Separate quantized verification catches any real cross-platform drift without mutating canonical IEEE-754 hashes or replacing `libm`.

## ADR-008: Standalone DXC SM 6.0 Shader Compile Gate Without Requiring Unreal Engine
- **Decision:** Maintain `Tests/ShaderCompileHarness.hlsl` referencing all four `Shaders/Private/*.usf` libraries and compile it in Windows CI with `dxc.exe -T ps_6_0 -E MainPS -I Shaders/Private -WX`.
- **Reason:** Validates HLSL syntax, types, intrinsics, and SM 6.0 compatibility on every commit even on workstations without UE 5.9 installed.
