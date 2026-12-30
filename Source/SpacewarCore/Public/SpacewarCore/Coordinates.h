// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/CoreTypes.h"

#include <cstdint>
#include <vector>

namespace SpacewarCore
{

// Physical unit conversion constants (double-precision SI & astronomical).
constexpr double kMetersPerKm = 1000.0;
constexpr double kMetersPerAU = 149597870700.0;
constexpr double kMetersPerLightYear = 9460730472580800.0;
constexpr double kUnrealCmPerMeter = 100.0;
constexpr double kDefaultSectorSizeLy = 50.0;
constexpr double kDefaultOriginShiftThresholdMeters = 50000.0;

// 6-layer strongly typed hierarchical coordinate system.
// Mixing astronomical light-years, meters, and Unreal centimeters requires an
// explicit conversion function so precision bugs are caught at compile time.
struct UniverseCoordLy { Vec3d value{}; };
struct GalaxyCoordLy { Vec3d value{}; };
struct SectorCoordLy { Vec3d value{}; };
struct SystemCoordMeters { Vec3d value{}; };
struct LocalSimCoordMeters { Vec3d value{}; };
struct UnrealRenderCoordCm { Vec3d value{}; };

struct SectorGridIndex
{
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;

    constexpr bool operator==(const SectorGridIndex& other) const = default;
    constexpr auto operator<=>(const SectorGridIndex& other) const = default;
};

// Explicit visual-vs-simulation scale compression policy.
// Simulation physics always operate in true SI meters unless explicitly transformed
// for Unreal rendering.
struct ScaleModel
{
    // 1.0 = uncompressed 1:1; 1e-6 = 1,000,000 m simulated compresses to 1 m rendered.
    double distanceCompression = 1.0;
    double bodyRadiusCompression = 1.0;

    static ScaleModel TrueScale() { return {1.0, 1.0}; }
    static ScaleModel OrbitalGameplayPreview() { return {1.0e-5, 1.0e-3}; }
};

SPACEWARCORE_API double KmToMeters(double km);
SPACEWARCORE_API double MetersToKm(double meters);
SPACEWARCORE_API double AUToMeters(double au);
SPACEWARCORE_API double MetersToAU(double meters);
SPACEWARCORE_API double LightYearsToMeters(double ly);
SPACEWARCORE_API double MetersToLightYears(double meters);

SPACEWARCORE_API GalaxyCoordLy UniverseToGalaxy(const UniverseCoordLy& uPos, const UniverseCoordLy& galaxyOrigin);
SPACEWARCORE_API UniverseCoordLy GalaxyToUniverse(const GalaxyCoordLy& gPos, const UniverseCoordLy& galaxyOrigin);

SPACEWARCORE_API SectorGridIndex GalaxyCoordToSectorIndex(const GalaxyCoordLy& gPos, double sectorSizeLy = kDefaultSectorSizeLy);
SPACEWARCORE_API SectorID MakeSectorID(GalaxyID galaxyId, const SectorGridIndex& index);
SPACEWARCORE_API SectorCoordLy GalaxyToSectorLocal(const GalaxyCoordLy& gPos, const SectorGridIndex& index, double sectorSizeLy = kDefaultSectorSizeLy);
SPACEWARCORE_API GalaxyCoordLy SectorLocalToGalaxy(const SectorCoordLy& sPos, const SectorGridIndex& index, double sectorSizeLy = kDefaultSectorSizeLy);
SPACEWARCORE_API std::vector<SectorGridIndex> GetNeighboringSectors(const SectorGridIndex& center, int32_t radiusCells = 1);

SPACEWARCORE_API SystemCoordMeters SectorLocalToSystemMeters(const SectorCoordLy& sPos, const SectorCoordLy& systemOriginLy);
SPACEWARCORE_API SectorCoordLy SystemMetersToSectorLocal(const SystemCoordMeters& sysMeters, const SectorCoordLy& systemOriginLy);

// Floating-origin frame keeping local simulation and Unreal render coordinates
// close to (0,0,0) across full astronomical star-system extents.
class SPACEWARCORE_API OriginShiftFrame
{
public:
    explicit OriginShiftFrame(double shiftThresholdMeters = kDefaultOriginShiftThresholdMeters);

    const SystemCoordMeters& GetOrigin() const { return origin_; }
    uint64_t GetShiftCount() const { return shiftCount_; }
    double GetShiftThresholdMeters() const { return shiftThresholdMeters_; }

    // Shifts origin to newFocus when distance from current origin exceeds threshold.
    // Returns true if a shift occurred and outputs the delta applied (newOrigin - oldOrigin).
    bool UpdateOriginIfNeeded(const SystemCoordMeters& focus, Vec3d& outOriginDeltaMeters);
    void ForceOrigin(const SystemCoordMeters& newOrigin);

    LocalSimCoordMeters SystemToLocal(const SystemCoordMeters& sysPos) const;
    SystemCoordMeters LocalToSystem(const LocalSimCoordMeters& localPos) const;

    UnrealRenderCoordCm LocalToUnrealCm(const LocalSimCoordMeters& localPos, const ScaleModel& scale = ScaleModel::TrueScale()) const;
    LocalSimCoordMeters UnrealCmToLocal(const UnrealRenderCoordCm& renderPos, const ScaleModel& scale = ScaleModel::TrueScale()) const;

    UnrealRenderCoordCm SystemToUnrealCm(const SystemCoordMeters& sysPos, const ScaleModel& scale = ScaleModel::TrueScale()) const;
    SystemCoordMeters UnrealCmToSystem(const UnrealRenderCoordCm& renderPos, const ScaleModel& scale = ScaleModel::TrueScale()) const;

private:
    SystemCoordMeters origin_{};
    double shiftThresholdMeters_ = kDefaultOriginShiftThresholdMeters;
    uint64_t shiftCount_ = 0;
};

} // namespace SpacewarCore
