// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"

#include "SpacewarCore/ExpansionSystems.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCore/UniverseGenerator.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

using namespace SpacewarCore;

SW_TEST(Expansion, MultiGalaxyCatalogDeterminismAndAllFiveMorphologies)
{
    const auto catalogA = MultiGalaxyCatalog::BuildCatalog(UniverseSeed(kDebugUniverseSeed), kCurrentGenerationVersion);
    const auto catalogB = MultiGalaxyCatalog::BuildCatalog(UniverseSeed(kDebugUniverseSeed), kCurrentGenerationVersion);

    SW_EXPECT_EQ(catalogA.size(), static_cast<size_t>(5));
    SW_EXPECT_EQ(MultiGalaxyCatalog::ComputeCatalogDigest(catalogA), MultiGalaxyCatalog::ComputeCatalogDigest(catalogB));

    std::set<GalaxyMorphology> morphologies;
    std::set<uint64_t> galaxyIds;
    double prevDistMly = -1.0;

    for (const GalaxyCatalogEntry& entry : catalogA)
    {
        morphologies.insert(entry.config.morphology);
        galaxyIds.insert(entry.galaxyId.value);
        SW_EXPECT_TRUE(entry.intergalacticDistanceMly > prevDistMly);
        prevDistMly = entry.intergalacticDistanceMly;

        // Every galaxy's relay entry sector must deterministically yield non-empty star systems.
        const SectorSummary entrySector = SectorGenerator::GenerateSector(entry.config, entry.relayEntrySector);
        SW_EXPECT_TRUE(!entrySector.systems.empty());

        const StarSystemData entrySys = MultiGalaxyCatalog::GenerateRelayEntrySystem(entry);
        SW_EXPECT_TRUE(!entrySys.name.empty());
        SW_EXPECT_TRUE(!entrySys.stars.empty());
        SW_EXPECT_TRUE(entrySys.planets.size() >= 3);
    }

    SW_EXPECT_EQ(morphologies.size(), static_cast<size_t>(5));
    SW_EXPECT_EQ(galaxyIds.size(), static_cast<size_t>(5));

    // Confirm Galaxy 1 relay entry preserves canonical Dorvi-293 digest untouched.
    const StarSystemData homeSys = MultiGalaxyCatalog::GenerateRelayEntrySystem(catalogA[0]);
    SW_EXPECT_EQ(homeSys.name, std::string("Dorvi-293"));
    SW_EXPECT_EQ(StarSystemGenerator::ComputeSystemDigest(homeSys), 0xf060e6997f7dc62eULL);
}

SW_TEST(Expansion, SpacecraftClassPresetsDistinctPhysicalAndPowerSpecs)
{
    const ShipClassSpec dart = ShipClassRegistry::GetSpec(ShipClassId::ClassII_DartInterceptor);
    const ShipClassSpec kestrel = ShipClassRegistry::GetSpec(ShipClassId::ClassIV_KestrelSurveyCutter);
    const ShipClassSpec bulwark = ShipClassRegistry::GetSpec(ShipClassId::ClassVI_BulwarkHeavySalvager);

    SW_EXPECT_EQ(ShipClassRegistry::GetAllSpecs().size(), static_cast<size_t>(3));

    // Distinct hull mass, reactor power, spare parts, shield capacity, jump range, and speed envelopes.
    SW_EXPECT_TRUE(dart.hullMassKg < kestrel.hullMassKg);
    SW_EXPECT_TRUE(kestrel.hullMassKg < bulwark.hullMassKg);
    SW_EXPECT_TRUE(dart.baseReactorOutputKw < kestrel.baseReactorOutputKw);
    SW_EXPECT_TRUE(kestrel.baseReactorOutputKw < bulwark.baseReactorOutputKw);
    SW_EXPECT_TRUE(dart.maxSpareParts < kestrel.maxSpareParts);
    SW_EXPECT_TRUE(kestrel.maxSpareParts < bulwark.maxSpareParts);
    SW_EXPECT_TRUE(dart.shieldQuadrantCapacity < kestrel.shieldQuadrantCapacity);
    SW_EXPECT_TRUE(kestrel.shieldQuadrantCapacity < bulwark.shieldQuadrantCapacity);
    SW_EXPECT_TRUE(dart.jumpRangeMultiplier < kestrel.jumpRangeMultiplier);
    SW_EXPECT_TRUE(kestrel.jumpRangeMultiplier < bulwark.jumpRangeMultiplier);
    SW_EXPECT_TRUE(dart.flightConfig.maxAssistedSpeedMps > kestrel.flightConfig.maxAssistedSpeedMps);
    SW_EXPECT_TRUE(kestrel.flightConfig.maxAssistedSpeedMps > bulwark.flightConfig.maxAssistedSpeedMps);

    SW_EXPECT_EQ(ShipClassRegistry::CycleClass(ShipClassId::ClassVI_BulwarkHeavySalvager, 1), ShipClassId::ClassII_DartInterceptor);
    SW_EXPECT_EQ(ShipClassRegistry::CycleClass(ShipClassId::ClassII_DartInterceptor, -1), ShipClassId::ClassVI_BulwarkHeavySalvager);
}

SW_TEST(Expansion, EnvironmentalHazardsPulsarShearAndAsteroidBelt)
{
    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();

    // 1. Pulsar radiation cone near Dorvi-293 B companion pulsar.
    const StarData* pulsar = nullptr;
    for (const StarData& s : sys.stars)
    {
        if (s.spectralClass == SpectralClass::Pulsar || s.spectralClass == SpectralClass::NeutronStar)
        {
            pulsar = &s;
            break;
        }
    }
    SW_EXPECT_TRUE(pulsar != nullptr);
    const SystemCoordMeters nearPulsar{{
        pulsar->localPositionMeters.x + AUToMeters(0.05),
        pulsar->localPositionMeters.y,
        pulsar->localPositionMeters.z
    }};
    const HazardExposure pulsarExp = EnvironmentalHazardSimulator::Evaluate(sys, nearPulsar, {100.0, 0.0, 0.0}, 1.5);
    SW_EXPECT_TRUE(pulsarExp.bInPulsarRadiationCone);
    SW_EXPECT_TRUE(pulsarExp.thermalLoadWatts > 1000.0);
    SW_EXPECT_TRUE(pulsarExp.shieldDrainPerSec > 0.005);

    // 2. Resonance Shear / Gravitational Anomaly sensor interference & tidal perturbation.
    const PhenomenonData* shear = nullptr;
    const PhenomenonData* belt = nullptr;
    for (const PhenomenonData& ph : sys.phenomena)
    {
        if (ph.type == PhenomenonType::GravitationalAnomaly)
        {
            shear = &ph;
        }
        else if (ph.type == PhenomenonType::AsteroidBelt)
        {
            belt = &ph;
        }
    }
    SW_EXPECT_TRUE(shear != nullptr);
    SW_EXPECT_TRUE(belt != nullptr);

    const SystemCoordMeters shearPos{EnvironmentalHazardSimulator::ComputePhenomenonAnchorMeters(*shear)};
    const HazardExposure shearExp = EnvironmentalHazardSimulator::Evaluate(sys, shearPos, {50.0, 0.0, 0.0}, 2.0);
    SW_EXPECT_TRUE(shearExp.bInResonanceShear);
    SW_EXPECT_TRUE(shearExp.sensorInterferenceFactor > 0.20);
    SW_EXPECT_TRUE(shearExp.tidalPerturbationAccelMps2 > 0.5);
    SW_EXPECT_TRUE(EnvironmentalHazardSimulator::ComputeEffectiveSensorMultiplier(1.0, shearExp) < 0.80);

    // 3. Asteroid Belt velocity-scaled debris impact risk & hull abrasion.
    const double beltMidAU = 0.5 * (belt->innerRadiusAU + belt->outerRadiusAU);
    const SystemCoordMeters beltPos{{AUToMeters(beltMidAU), 0.0, 0.0}};
    const HazardExposure beltSlow = EnvironmentalHazardSimulator::Evaluate(sys, beltPos, {15.0, 0.0, 0.0}, 0.0);
    const HazardExposure beltFast = EnvironmentalHazardSimulator::Evaluate(sys, beltPos, {360.0, 0.0, 0.0}, 0.0);
    SW_EXPECT_TRUE(beltSlow.bInAsteroidBelt);
    SW_EXPECT_TRUE(beltFast.bInAsteroidBelt);
    SW_EXPECT_NEAR(beltSlow.hullMicroDamagePerSec, 0.0, 1e-9);
    SW_EXPECT_TRUE(beltFast.debrisImpactRisk > beltSlow.debrisImpactRisk * 4.0);
    SW_EXPECT_TRUE(beltFast.hullMicroDamagePerSec > 0.0);
}

SW_TEST(Expansion, PlanetaryBiomeSurveyDeterminismAndEntryBoundaries)
{
    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();
    SW_EXPECT_TRUE(!sys.planets.empty());

    // Verify determinism & invariants across all planets of Dorvi-293.
    for (const PlanetData& p : sys.planets)
    {
        const PlanetaryBiomeSurvey s1 = PlanetarySurfaceSurveyor::GenerateSurvey(p);
        const PlanetaryBiomeSurvey s2 = PlanetarySurfaceSurveyor::GenerateSurvey(p);

        SW_EXPECT_EQ(s1.surveyDigest, s2.surveyDigest);
        SW_EXPECT_TRUE(s1.regions.size() >= 4 && s1.regions.size() <= 6);
        SW_EXPECT_NEAR(s1.regions.front().latitudeMinDeg, -90.0, 1e-6);
        SW_EXPECT_NEAR(s1.regions.back().latitudeMaxDeg, 90.0, 1e-6);
        SW_EXPECT_TRUE(s1.entryHazardAltitudeKm > 0.0);
        SW_EXPECT_TRUE(s1.lowOrbitAltitudeKm > s1.entryHazardAltitudeKm);
        SW_EXPECT_TRUE(s1.totalScienceYield > 0.0);
        SW_EXPECT_TRUE(PlanetarySurfaceSurveyor::IsInSafeLowOrbitWindow(s1, s1.lowOrbitAltitudeKm));
        SW_EXPECT_FALSE(PlanetarySurfaceSurveyor::IsInSafeLowOrbitWindow(s1, s1.entryHazardAltitudeKm * 0.5));
        SW_EXPECT_NEAR(PlanetarySurfaceSurveyor::ComputeEntryThermalLoadWatts(s1, s1.lowOrbitAltitudeKm, 3500.0), 0.0, 1e-9);
        SW_EXPECT_TRUE(PlanetarySurfaceSurveyor::ComputeEntryThermalLoadWatts(s1, s1.entryHazardAltitudeKm * 0.4, 3500.0) > 0.0);
    }

    // Explicit archetype coverage: Rocky, Ocean, Volcanic, Frozen.
    const std::array<PlanetArchetype, 4> archetypes = {
        PlanetArchetype::Rocky,
        PlanetArchetype::Ocean,
        PlanetArchetype::Volcanic,
        PlanetArchetype::Frozen
    };
    for (size_t i = 0; i < archetypes.size(); ++i)
    {
        PlanetData probe = sys.planets[0];
        probe.uid.localEntityId = 9001ULL + static_cast<uint64_t>(i);
        probe.archetype = archetypes[i];
        probe.atmosphere.hasAtmosphere = (archetypes[i] != PlanetArchetype::Frozen);
        probe.atmosphere.scaleHeightKm = 10.0;
        probe.atmosphere.surfacePressureAtm = 1.2;
        const PlanetaryBiomeSurvey survey = PlanetarySurfaceSurveyor::GenerateSurvey(probe);
        SW_EXPECT_TRUE(survey.bLandableSurface);
        SW_EXPECT_TRUE(survey.regions.size() >= 4 && survey.regions.size() <= 6);
        SW_EXPECT_TRUE(survey.lowOrbitAltitudeKm > survey.entryHazardAltitudeKm);
    }

    // GasGiant must report non-landable surface while retaining valid atmospheric entry envelope.
    PlanetData giant = sys.planets[0];
    giant.uid.localEntityId = 9099ULL;
    giant.archetype = PlanetArchetype::GasGiant;
    giant.radiusKm = 62000.0;
    giant.atmosphere.hasAtmosphere = true;
    giant.atmosphere.scaleHeightKm = 28.0;
    giant.atmosphere.surfacePressureAtm = 12.0;
    const PlanetaryBiomeSurvey giantSurvey = PlanetarySurfaceSurveyor::GenerateSurvey(giant);
    SW_EXPECT_FALSE(giantSurvey.bLandableSurface);
    SW_EXPECT_TRUE(giantSurvey.lowOrbitAltitudeKm > giantSurvey.entryHazardAltitudeKm);
}

SW_TEST(Expansion, ActTwoCampaignProgressionEncountersAndPersistence)
{
    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();
    FlightState flight;
    ShipSystemsManager ship;
    SaveArchive archive = PersistenceManager::CaptureState(sys, flight, ship, 48);

    ActTwoCampaignEngine act2;
    SW_EXPECT_EQ(act2.GetCampaign().stages.size(), static_cast<size_t>(4));
    SW_EXPECT_FALSE(act2.GetCampaign().bCompleted);
    SW_EXPECT_EQ(act2.GetCurrentStage()->id, std::string(ActTwoCampaignEngine::kStageDockWaystation));

    act2.RecordWaystationDocked(archive);
    SW_EXPECT_TRUE(act2.IsStageCompleted(ActTwoCampaignEngine::kStageDockWaystation));
    SW_EXPECT_EQ(act2.GetCurrentStage()->id, std::string(ActTwoCampaignEngine::kStageSurveyBiomes));

    act2.RecordBiomeSurveyCompleted("Dorvi-293 II", archive);
    SW_EXPECT_TRUE(act2.IsStageCompleted(ActTwoCampaignEngine::kStageSurveyBiomes));
    SW_EXPECT_EQ(act2.GetCurrentStage()->id, std::string(ActTwoCampaignEngine::kStageEscortConvoy));

    act2.RecordConvoyEscorted(archive);
    SW_EXPECT_TRUE(act2.IsStageCompleted(ActTwoCampaignEngine::kStageEscortConvoy));
    SW_EXPECT_EQ(act2.GetCurrentStage()->id, std::string(ActTwoCampaignEngine::kStageIntergalacticRelay));

    act2.RecordIntergalacticRelayJump(GalaxyID(2), archive);
    SW_EXPECT_TRUE(act2.IsStageCompleted(ActTwoCampaignEngine::kStageIntergalacticRelay));
    SW_EXPECT_TRUE(act2.GetCampaign().bCompleted);
    SW_EXPECT_EQ(act2.GetCompletedStageCount(), 4);

    // Verify full SaveArchive persistence round-trip.
    const std::string blob = PersistenceManager::SerializeToString(archive);
    SaveArchive reloaded;
    std::string err;
    SW_EXPECT_TRUE(PersistenceManager::DeserializeFromString(blob, reloaded, err));

    ActTwoCampaignEngine act2Reloaded;
    act2Reloaded.EvaluateProgress(reloaded);
    SW_EXPECT_TRUE(act2Reloaded.GetCampaign().bCompleted);
    SW_EXPECT_EQ(act2Reloaded.GetCompletedStageCount(), 4);
    SW_EXPECT_EQ(reloaded.playerGalaxyId, static_cast<uint64_t>(2));

    // Verify deterministic procedural encounters.
    const auto encA = ActTwoCampaignEngine::GenerateSystemEncounters(sys, kDebugUniverseSeed);
    const auto encB = ActTwoCampaignEngine::GenerateSystemEncounters(sys, kDebugUniverseSeed);
    SW_EXPECT_TRUE(encA.size() >= 2 && encA.size() <= 4);
    SW_EXPECT_EQ(encA.size(), encB.size());
    SW_EXPECT_EQ(encA[0].encounterId, encB[0].encounterId);
    SW_EXPECT_EQ(encA[0].title, encB[0].title);
}
