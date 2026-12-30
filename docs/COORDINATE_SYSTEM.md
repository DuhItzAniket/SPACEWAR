# Large-Scale Coordinate System

**Status:** Implemented & Verified (`SpacewarCore/Coordinates.h/.cpp`, `Tests/TestCoordinates.cpp`)

## Six Strongly Typed Layers
To make mixing incompatible astronomical units a compile-time error, `Coordinates.h` wraps `Vec3d` (IEEE-754 double precision) in distinct structs:

| Layer | Type | Units | Typical Extent |
| --- | --- | --- | --- |
| 1 | `UniverseCoordLy` | Light-years | `±10⁷ ly` |
| 2 | `GalaxyCoordLy` | Light-years (galaxy-relative) | `±50,000 ly` |
| 3 | `SectorCoordLy` + `SectorGridIndex` | Light-years inside `50 ly` cube | `[0, 50) ly` |
| 4 | `SystemCoordMeters` | SI meters (double) | `±10¹³ m` |
| 5 | `LocalSimCoordMeters` | SI meters relative to active origin | `±50,000 m` |
| 6 | `UnrealRenderCoordCm` | Unreal centimeters (LWC double/float) | Compressed via `ScaleModel` |

## Conversion Constants
- `kMetersPerKm = 1,000.0`
- `kMetersPerAU = 149,597,870,700.0`
- `kMetersPerLightYear = 9,460,730,472,580,800.0`
- `kUnrealCmPerMeter = 100.0`

## Floating-Origin Shifting & Scale Compression
`OriginShiftFrame` monitors the player's `SystemCoordMeters` offset from the current local origin. When displacement reaches `shiftThresholdMeters` (default `50,000 m`), the origin re-centers to the player focus and increments `shiftCount`. Tests confirm sub-millimeter (`< 1e-6 m`) round-trip precision at `1 AU` from the primary star.

Gameplay scale compression is always explicit:
- `ScaleModel::TrueScale()` = `{ distance: 1.0, bodyRadius: 1.0 }`
- `ScaleModel::OrbitalGameplayPreview()` = `{ distance: 1e-5, bodyRadius: 1e-3 }`
