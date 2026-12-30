// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/DeterministicRng.h"

#include <cmath>

namespace SpacewarCore
{

double KmToMeters(double km) { return km * kMetersPerKm; }
double MetersToKm(double meters) { return meters / kMetersPerKm; }
double AUToMeters(double au) { return au * kMetersPerAU; }
double MetersToAU(double meters) { return meters / kMetersPerAU; }
double LightYearsToMeters(double ly) { return ly * kMetersPerLightYear; }
double MetersToLightYears(double meters) { return meters / kMetersPerLightYear; }

GalaxyCoordLy UniverseToGalaxy(const UniverseCoordLy& uPos, const UniverseCoordLy& galaxyOrigin)
{
    return {uPos.value - galaxyOrigin.value};
}

UniverseCoordLy GalaxyToUniverse(const GalaxyCoordLy& gPos, const UniverseCoordLy& galaxyOrigin)
{
    return {gPos.value + galaxyOrigin.value};
}

SectorGridIndex GalaxyCoordToSectorIndex(const GalaxyCoordLy& gPos, double sectorSizeLy)
{
    const double safeSize = (sectorSizeLy > 1e-6) ? sectorSizeLy : kDefaultSectorSizeLy;
    return {
        static_cast<int32_t>(std::floor(gPos.value.x / safeSize)),
        static_cast<int32_t>(std::floor(gPos.value.y / safeSize)),
        static_cast<int32_t>(std::floor(gPos.value.z / safeSize))
    };
}

SectorID MakeSectorID(GalaxyID galaxyId, const SectorGridIndex& index)
{
    // Pack signed 21-bit-ish coordinates into distinct SplitMix64 lanes for collision-free stable IDs.
    uint64_t h = SplitMix64(galaxyId.value ^ 0x51e42a9d3b7c10f3ULL);
    h = SplitMix64(h ^ static_cast<uint64_t>(static_cast<int64_t>(index.x) * 73856093LL));
    h = SplitMix64(h ^ static_cast<uint64_t>(static_cast<int64_t>(index.y) * 19349663LL));
    h = SplitMix64(h ^ static_cast<uint64_t>(static_cast<int64_t>(index.z) * 83492791LL));
    return SectorID(h == 0 ? 1ULL : h);
}

SectorCoordLy GalaxyToSectorLocal(const GalaxyCoordLy& gPos, const SectorGridIndex& index, double sectorSizeLy)
{
    const double safeSize = (sectorSizeLy > 1e-6) ? sectorSizeLy : kDefaultSectorSizeLy;
    const Vec3d sectorMin{
        static_cast<double>(index.x) * safeSize,
        static_cast<double>(index.y) * safeSize,
        static_cast<double>(index.z) * safeSize
    };
    return {gPos.value - sectorMin};
}

GalaxyCoordLy SectorLocalToGalaxy(const SectorCoordLy& sPos, const SectorGridIndex& index, double sectorSizeLy)
{
    const double safeSize = (sectorSizeLy > 1e-6) ? sectorSizeLy : kDefaultSectorSizeLy;
    const Vec3d sectorMin{
        static_cast<double>(index.x) * safeSize,
        static_cast<double>(index.y) * safeSize,
        static_cast<double>(index.z) * safeSize
    };
    return {sPos.value + sectorMin};
}

std::vector<SectorGridIndex> GetNeighboringSectors(const SectorGridIndex& center, int32_t radiusCells)
{
    std::vector<SectorGridIndex> out;
    if (radiusCells < 0)
    {
        return out;
    }
    const int32_t side = 2 * radiusCells + 1;
    out.reserve(static_cast<size_t>(side * side * side));
    for (int32_t dz = -radiusCells; dz <= radiusCells; ++dz)
    {
        for (int32_t dy = -radiusCells; dy <= radiusCells; ++dy)
        {
            for (int32_t dx = -radiusCells; dx <= radiusCells; ++dx)
            {
                out.push_back({center.x + dx, center.y + dy, center.z + dz});
            }
        }
    }
    return out;
}

SystemCoordMeters SectorLocalToSystemMeters(const SectorCoordLy& sPos, const SectorCoordLy& systemOriginLy)
{
    return {(sPos.value - systemOriginLy.value) * kMetersPerLightYear};
}

SectorCoordLy SystemMetersToSectorLocal(const SystemCoordMeters& sysMeters, const SectorCoordLy& systemOriginLy)
{
    return {systemOriginLy.value + (sysMeters.value / kMetersPerLightYear)};
}

OriginShiftFrame::OriginShiftFrame(double shiftThresholdMeters)
    : shiftThresholdMeters_(shiftThresholdMeters > 1.0 ? shiftThresholdMeters : kDefaultOriginShiftThresholdMeters)
{
}

bool OriginShiftFrame::UpdateOriginIfNeeded(const SystemCoordMeters& focus, Vec3d& outOriginDeltaMeters)
{
    const Vec3d delta = focus.value - origin_.value;
    if (delta.Length() >= shiftThresholdMeters_)
    {
        origin_ = focus;
        outOriginDeltaMeters = delta;
        ++shiftCount_;
        return true;
    }
    outOriginDeltaMeters = {0.0, 0.0, 0.0};
    return false;
}

void OriginShiftFrame::ForceOrigin(const SystemCoordMeters& newOrigin)
{
    origin_ = newOrigin;
    ++shiftCount_;
}

LocalSimCoordMeters OriginShiftFrame::SystemToLocal(const SystemCoordMeters& sysPos) const
{
    return {sysPos.value - origin_.value};
}

SystemCoordMeters OriginShiftFrame::LocalToSystem(const LocalSimCoordMeters& localPos) const
{
    return {origin_.value + localPos.value};
}

UnrealRenderCoordCm OriginShiftFrame::LocalToUnrealCm(const LocalSimCoordMeters& localPos, const ScaleModel& scale) const
{
    return {localPos.value * (scale.distanceCompression * kUnrealCmPerMeter)};
}

LocalSimCoordMeters OriginShiftFrame::UnrealCmToLocal(const UnrealRenderCoordCm& renderPos, const ScaleModel& scale) const
{
    const double factor = scale.distanceCompression * kUnrealCmPerMeter;
    if (factor <= 1e-18)
    {
        return {{0.0, 0.0, 0.0}};
    }
    return {renderPos.value / factor};
}

UnrealRenderCoordCm OriginShiftFrame::SystemToUnrealCm(const SystemCoordMeters& sysPos, const ScaleModel& scale) const
{
    return LocalToUnrealCm(SystemToLocal(sysPos), scale);
}

SystemCoordMeters OriginShiftFrame::UnrealCmToSystem(const UnrealRenderCoordCm& renderPos, const ScaleModel& scale) const
{
    return LocalToSystem(UnrealCmToLocal(renderPos, scale));
}

} // namespace SpacewarCore
