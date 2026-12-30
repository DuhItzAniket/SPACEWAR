// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/UniverseGenerator.h"

using namespace SpacewarCore;

SW_TEST(Determinism, SplitMix64AndPCG32ReferenceVectors)
{
    SW_EXPECT_EQ(SplitMix64(0ULL), 0xe220a8397b1dcdafULL);
    SW_EXPECT_EQ(SplitMix64(1ULL), 0x910a2dec89025cc1ULL);

    PCG32 a(42ULL, 54ULL);
    PCG32 b(42ULL, 54ULL);
    // Official PCG32 pcg32_demo first output for seed (42, 54).
    SW_EXPECT_EQ(a.NextUInt32(), 0xa15c02b7U);
    SW_EXPECT_EQ(b.NextUInt32(), 0xa15c02b7U);
    for (int i = 0; i < 64; ++i)
    {
        SW_EXPECT_EQ(a.NextUInt64(), b.NextUInt64());
        const double d = a.NextDouble01();
        (void)b.NextDouble01();
        SW_EXPECT_TRUE(d >= 0.0 && d < 1.0);
    }
}

SW_TEST(Determinism, DebugSystemDigestRepeatable)
{
    const StarSystemData sysA = StarSystemGenerator::GenerateDebugStarSystem();
    const StarSystemData sysB = StarSystemGenerator::GenerateDebugStarSystem();
    const uint64_t digestA = StarSystemGenerator::ComputeSystemDigest(sysA);
    const uint64_t digestB = StarSystemGenerator::ComputeSystemDigest(sysB);

    SW_EXPECT_EQ(digestA, digestB);
    SW_EXPECT_EQ(sysA.name, sysB.name);
    SW_EXPECT_EQ(sysA.stars.size(), sysB.stars.size());
    SW_EXPECT_EQ(sysA.planets.size(), sysB.planets.size());
    SW_EXPECT_TRUE(sysA.planets.size() >= 3);
}

SW_TEST(Determinism, PlanetGenerationOrderIndependence)
{
    GalaxyConfig cfg;
    cfg.universeSeed = UniverseSeed(kDebugUniverseSeed);
    cfg.galaxyId = GalaxyID(1);
    const SectorSummary sec = SectorGenerator::GenerateSector(cfg, {120, -45, 2});
    SW_EXPECT_TRUE(!sec.systems.empty());
    const StarSystemStub& stub = sec.systems.front();
    const StarSystemData full = StarSystemGenerator::GenerateSystem(cfg, stub);
    SW_EXPECT_TRUE(full.planets.size() >= 3);

    // Generate planet slot #2 completely out of order and compare bit-for-bit.
    const PlanetData solo = StarSystemGenerator::GeneratePlanetBySlot(
        cfg,
        stub,
        full.stars.front(),
        full.habitableZoneInnerAU,
        full.habitableZoneOuterAU,
        full.frostLineAU,
        full.planets[2].orbit.semiMajorAxisAU,
        2);

    SW_EXPECT_EQ(solo.id.value, full.planets[2].id.value);
    SW_EXPECT_EQ(solo.name, full.planets[2].name);
    SW_EXPECT_EQ(solo.archetype, full.planets[2].archetype);
    SW_EXPECT_NEAR(solo.massEarth, full.planets[2].massEarth, 0.0);
    SW_EXPECT_NEAR(solo.radiusKm, full.planets[2].radiusKm, 0.0);
    SW_EXPECT_EQ(solo.moons.size(), full.planets[2].moons.size());
}

SW_TEST(Determinism, IndependentRandomStreamIsolation)
{
    const uint64_t starSeed = DeriveSeed(kDebugUniverseSeed, EntityKind::StarSystem, 77, kCurrentGenerationVersion, StreamCategory::Star);
    const uint64_t planetSeed = DeriveSeed(kDebugUniverseSeed, EntityKind::StarSystem, 77, kCurrentGenerationVersion, StreamCategory::Planet);
    const uint64_t anomalySeed = DeriveSeed(kDebugUniverseSeed, EntityKind::StarSystem, 77, kCurrentGenerationVersion, StreamCategory::Anomaly);

    SW_EXPECT_TRUE(starSeed != planetSeed);
    SW_EXPECT_TRUE(planetSeed != anomalySeed);

    PCG32 anomalyRng(anomalySeed);
    for (int i = 0; i < 1000; ++i)
    {
        (void)anomalyRng.NextUInt64();
    }

    // Re-deriving planet seed remains identical regardless of anomaly stream consumption.
    const uint64_t planetSeedAgain = DeriveSeed(kDebugUniverseSeed, EntityKind::StarSystem, 77, kCurrentGenerationVersion, StreamCategory::Planet);
    SW_EXPECT_EQ(planetSeed, planetSeedAgain);
}
