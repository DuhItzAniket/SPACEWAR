// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/UniverseGenerator.h"

using namespace SpacewarCore;

SW_TEST(UniverseGeneration, AllGalaxyMorphologiesNonUniformDensity)
{
    const GalaxyMorphology morphologies[] = {
        GalaxyMorphology::Spiral,
        GalaxyMorphology::BarredSpiral,
        GalaxyMorphology::Elliptical,
        GalaxyMorphology::Irregular,
        GalaxyMorphology::DenseCluster
    };

    for (GalaxyMorphology m : morphologies)
    {
        GalaxyConfig cfg;
        cfg.morphology = m;
        const double core = EvaluateStellarDensity(cfg, {{1000.0, 500.0, 0.0}});
        const double halo = EvaluateStellarDensity(cfg, {{48000.0, 12000.0, 18000.0}});
        SW_EXPECT_TRUE(core > 0.0);
        SW_EXPECT_TRUE(core > halo);
    }
}

SW_TEST(UniverseGeneration, AstrophysicalBoundsAndOrderedOrbits)
{
    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();
    SW_EXPECT_TRUE(!sys.stars.empty());
    SW_EXPECT_TRUE(sys.planets.size() >= 3);
    SW_EXPECT_TRUE(sys.habitableZoneInnerAU > 0.0);
    SW_EXPECT_TRUE(sys.habitableZoneOuterAU > sys.habitableZoneInnerAU);

    for (const auto& s : sys.stars)
    {
        SW_EXPECT_TRUE(s.massSolar > 0.0);
        SW_EXPECT_TRUE(s.radiusSolar > 0.0);
        SW_EXPECT_TRUE(s.luminositySolar > 0.0);
        SW_EXPECT_TRUE(s.muM3PerS2 > 0.0);
    }

    double prevAU = 0.0;
    for (const auto& p : sys.planets)
    {
        SW_EXPECT_TRUE(p.orbit.semiMajorAxisAU > prevAU);
        SW_EXPECT_TRUE(p.orbit.eccentricity >= 0.0 && p.orbit.eccentricity < 0.2);
        SW_EXPECT_TRUE(p.orbit.orbitalPeriodDays > 0.0);
        SW_EXPECT_TRUE(p.massEarth > 0.0);
        SW_EXPECT_TRUE(p.radiusKm > 0.0);
        SW_EXPECT_TRUE(p.surfaceGravityMps2 > 0.0);
        prevAU = p.orbit.semiMajorAxisAU;
    }

    const SystemCoordMeters p0 = StarSystemGenerator::EvaluatePlanetPositionMeters(sys.planets.front(), 0.0);
    const SystemCoordMeters pPeriod = StarSystemGenerator::EvaluatePlanetPositionMeters(
        sys.planets.front(), sys.planets.front().orbit.orbitalPeriodDays * 86400.0);
    SW_EXPECT_NEAR(p0.value.x, pPeriod.value.x, 100.0);
    SW_EXPECT_NEAR(p0.value.y, pPeriod.value.y, 100.0);
}

SW_TEST(UniverseGeneration, SectorLookupWithoutFullGalaxyEnumeration)
{
    GalaxyConfig cfg;
    const SectorSummary s1 = SectorGenerator::GenerateSector(cfg, {10, -4, 0});
    const SectorSummary s2 = SectorGenerator::GenerateSector(cfg, {10, -4, 0});
    SW_EXPECT_EQ(s1.sectorId.value, s2.sectorId.value);
    SW_EXPECT_EQ(s1.systems.size(), s2.systems.size());
    for (size_t i = 0; i < s1.systems.size(); ++i)
    {
        SW_EXPECT_EQ(s1.systems[i].systemId.value, s2.systems[i].systemId.value);
    }
}
