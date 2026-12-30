// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/Coordinates.h"

using namespace SpacewarCore;

SW_TEST(Coordinates, ExplicitUnitConversions)
{
    SW_EXPECT_NEAR(KmToMeters(42.5), 42500.0, 1e-9);
    SW_EXPECT_NEAR(MetersToKm(42500.0), 42.5, 1e-9);
    SW_EXPECT_NEAR(MetersToAU(AUToMeters(3.25)), 3.25, 1e-12);
    SW_EXPECT_NEAR(MetersToLightYears(LightYearsToMeters(1250.75)), 1250.75, 1e-12);
}

SW_TEST(Coordinates, GalacticRoundTripAndSubMillimeterLocalPrecision)
{
    const UniverseCoordLy galOrigin{{1.5e6, -2.4e6, 3.1e5}};
    const UniverseCoordLy worldPoint{{1.55e6, -2.38e6, 3.105e5}};
    const GalaxyCoordLy gPos = UniverseToGalaxy(worldPoint, galOrigin);
    const UniverseCoordLy roundTrip = GalaxyToUniverse(gPos, galOrigin);
    SW_EXPECT_NEAR(roundTrip.value.x, worldPoint.value.x, 1e-9);
    SW_EXPECT_NEAR(roundTrip.value.y, worldPoint.value.y, 1e-9);
    SW_EXPECT_NEAR(roundTrip.value.z, worldPoint.value.z, 1e-9);

    // Sub-millimeter precision at 1 AU offset from star via OriginShiftFrame.
    OriginShiftFrame frame(50000.0);
    const SystemCoordMeters farPoint{{AUToMeters(1.0) + 12.345678, -AUToMeters(0.5) + 0.0004, 1500.25}};
    Vec3d delta{};
    SW_EXPECT_TRUE(frame.UpdateOriginIfNeeded(farPoint, delta));
    SW_EXPECT_EQ(frame.GetShiftCount(), 1ULL);

    const SystemCoordMeters nearbyPoint{{farPoint.value.x + 1.234567, farPoint.value.y - 2.345678, farPoint.value.z + 0.5}};
    const LocalSimCoordMeters local = frame.SystemToLocal(nearbyPoint);
    const UnrealRenderCoordCm renderCm = frame.LocalToUnrealCm(local, ScaleModel::TrueScale());
    const SystemCoordMeters recovered = frame.UnrealCmToSystem(renderCm, ScaleModel::TrueScale());

    SW_EXPECT_NEAR(recovered.value.x - nearbyPoint.value.x, 0.0, 1e-6);
    SW_EXPECT_NEAR(recovered.value.y - nearbyPoint.value.y, 0.0, 1e-6);
    SW_EXPECT_NEAR(recovered.value.z - nearbyPoint.value.z, 0.0, 1e-6);
}

SW_TEST(Coordinates, SectorLookupAndNeighboringCells)
{
    const GalaxyCoordLy pos{{125.0, -75.0, 49.9}};
    const SectorGridIndex idx = GalaxyCoordToSectorIndex(pos, 50.0);
    SW_EXPECT_EQ(idx.x, 2);
    SW_EXPECT_EQ(idx.y, -2);
    SW_EXPECT_EQ(idx.z, 0);

    const SectorCoordLy local = GalaxyToSectorLocal(pos, idx, 50.0);
    const GalaxyCoordLy back = SectorLocalToGalaxy(local, idx, 50.0);
    SW_EXPECT_NEAR(back.value.x, pos.value.x, 1e-12);
    SW_EXPECT_NEAR(back.value.y, pos.value.y, 1e-12);
    SW_EXPECT_NEAR(back.value.z, pos.value.z, 1e-12);

    const auto neighbors = GetNeighboringSectors(idx, 1);
    SW_EXPECT_EQ(neighbors.size(), 27ULL);
}
