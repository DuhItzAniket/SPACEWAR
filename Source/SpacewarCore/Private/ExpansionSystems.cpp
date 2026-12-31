// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/ExpansionSystems.h"

#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/UniverseGenerator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <utility>

namespace SpacewarCore
{
namespace
{

double ClampDouble(double v, double lo, double hi)
{
    return std::max(lo, std::min(hi, v));
}

bool HasTrueFlag(const SaveArchive& archive, const std::string& key)
{
    const auto it = archive.missionFlags.find(key);
    return it != archive.missionFlags.end() && it->second == "true";
}

constexpr std::array<const char*, 8> kRegionPrefix = {
    "Austral", "Meridian", "Helios", "Cinder", "Vesper", "Boreal", "Kestrel", "Tidal"
};

constexpr std::array<const char*, 8> kRegionSuffix = {
    "Basin", "Shelf", "Ridge", "Trench", "Plateau", "Expanse", "Terrace", "Reach"
};

BiomeType PickBiomeForBand(
    PlanetArchetype archetype,
    double absLatMidDeg,
    double bandTempK,
    PCG32& rng)
{
    const bool bPolar = (absLatMidDeg >= 58.0);
    const bool bEquatorial = (absLatMidDeg <= 28.0);
    const double roll = rng.NextDouble01();

    switch (archetype)
    {
    case PlanetArchetype::Rocky:
        if (bPolar && bandTempK < 275.0)
        {
            return (roll < 0.65) ? BiomeType::PolarIceCap : BiomeType::CryoGlacier;
        }
        if (bandTempK > 620.0)
        {
            return (roll < 0.55) ? BiomeType::MagmaRift : BiomeType::BasaltHighlands;
        }
        return (roll < 0.52) ? BiomeType::BasaltHighlands : BiomeType::SilicateRegolith;

    case PlanetArchetype::Ocean:
        if (bPolar && bandTempK < 278.0)
        {
            return BiomeType::PolarIceCap;
        }
        if (bEquatorial)
        {
            return (roll < 0.55) ? BiomeType::TidalArchipelago : BiomeType::PelagicOcean;
        }
        return (roll < 0.72) ? BiomeType::PelagicOcean : BiomeType::TidalArchipelago;

    case PlanetArchetype::Volcanic:
        if (bEquatorial)
        {
            return (roll < 0.65) ? BiomeType::MagmaRift : BiomeType::SulfurCaldera;
        }
        return (roll < 0.50) ? BiomeType::SulfurCaldera : BiomeType::BasaltHighlands;

    case PlanetArchetype::Frozen:
        if (bPolar)
        {
            return BiomeType::PolarIceCap;
        }
        return (roll < 0.72) ? BiomeType::CryoGlacier : BiomeType::SilicateRegolith;

    case PlanetArchetype::Airless:
        if (bPolar && bandTempK < 180.0 && roll < 0.40)
        {
            return BiomeType::CryoGlacier;
        }
        return (roll < 0.58) ? BiomeType::SilicateRegolith : BiomeType::BasaltHighlands;

    case PlanetArchetype::GasGiant:
    case PlanetArchetype::IceGiant:
        return bEquatorial
            ? ((roll < 0.60) ? BiomeType::AmmoniaCloudDeck : BiomeType::SupercriticalCoreBand)
            : BiomeType::AmmoniaCloudDeck;

    case PlanetArchetype::Anomalous:
        if (bPolar && bandTempK < 260.0)
        {
            return BiomeType::PolarIceCap;
        }
        if (roll < 0.55)
        {
            return BiomeType::CrystallineAnomalyShelf;
        }
        return bEquatorial ? BiomeType::TidalArchipelago : BiomeType::BasaltHighlands;
    }

    return BiomeType::SilicateRegolith;
}

double BiomeScienceMultiplier(BiomeType biome)
{
    switch (biome)
    {
    case BiomeType::CrystallineAnomalyShelf: return 2.25;
    case BiomeType::TidalArchipelago:        return 1.65;
    case BiomeType::PelagicOcean:            return 1.50;
    case BiomeType::MagmaRift:               return 1.40;
    case BiomeType::SupercriticalCoreBand:   return 1.55;
    case BiomeType::SulfurCaldera:           return 1.30;
    case BiomeType::CryoGlacier:             return 1.20;
    case BiomeType::AmmoniaCloudDeck:        return 1.15;
    case BiomeType::PolarIceCap:             return 1.10;
    case BiomeType::BasaltHighlands:         return 1.05;
    case BiomeType::SilicateRegolith:        return 1.00;
    }
    return 1.00;
}

double BiomeHazardBase(BiomeType biome)
{
    switch (biome)
    {
    case BiomeType::SupercriticalCoreBand:   return 0.92;
    case BiomeType::MagmaRift:               return 0.84;
    case BiomeType::SulfurCaldera:           return 0.68;
    case BiomeType::AmmoniaCloudDeck:        return 0.62;
    case BiomeType::CrystallineAnomalyShelf: return 0.54;
    case BiomeType::CryoGlacier:             return 0.36;
    case BiomeType::PolarIceCap:             return 0.32;
    case BiomeType::PelagicOcean:            return 0.24;
    case BiomeType::BasaltHighlands:         return 0.20;
    case BiomeType::SilicateRegolith:        return 0.18;
    case BiomeType::TidalArchipelago:        return 0.15;
    }
    return 0.20;
}

} // namespace

// ============================================================================
// 1. Multi-Galaxy Universe Catalog
// ============================================================================

std::string MultiGalaxyCatalog::MorphologyToLabel(GalaxyMorphology morphology)
{
    switch (morphology)
    {
    case GalaxyMorphology::Spiral:       return "SPIRAL";
    case GalaxyMorphology::BarredSpiral: return "BARRED SPIRAL";
    case GalaxyMorphology::Elliptical:   return "ELLIPTICAL";
    case GalaxyMorphology::Irregular:    return "IRREGULAR";
    case GalaxyMorphology::DenseCluster: return "DENSE CLUSTER";
    }
    return "SPIRAL";
}

std::vector<GalaxyCatalogEntry> MultiGalaxyCatalog::BuildCatalog(
    UniverseSeed universeSeed,
    uint32_t generationVersion)
{
    std::vector<GalaxyCatalogEntry> catalog;
    catalog.reserve(static_cast<size_t>(kDefaultGalaxyCount));

    auto makeBaseConfig = [&](uint64_t id, GalaxyMorphology morph) {
        GalaxyConfig cfg;
        cfg.universeSeed = universeSeed;
        cfg.galaxyId = GalaxyID(id);
        cfg.generationVersion = generationVersion;
        cfg.morphology = morph;
        cfg.sectorSizeLy = kDefaultSectorSizeLy;
        return cfg;
    };

    // Galaxy 1: Heliospheric Arm (Spiral) — canonical home galaxy containing Dorvi-293.
    {
        GalaxyCatalogEntry e;
        e.catalogIndex = 0;
        e.galaxyId = GalaxyID(1);
        e.name = "Heliospheric Arm";
        e.morphologyLabel = MorphologyToLabel(GalaxyMorphology::Spiral);
        e.description = "Four-arm grand-design spiral anchored by the Heliosphere Compact and the Dorvi-293 Meridian Node.";
        e.config = makeBaseConfig(1, GalaxyMorphology::Spiral);
        e.config.radiusLy = 50000.0;
        e.config.diskThicknessLy = 1200.0;
        e.config.bulgeRadiusLy = 8500.0;
        e.config.baseStarDensity = 0.08;
        e.config.centralDensityMultiplier = 4.5;
        e.config.spiralArmCount = 4;
        e.config.armPitchDeg = 18.0;
        e.config.armWidthRad = 0.38;
        e.config.maxSystemsPerSector = 24;
        e.universeOriginLy = {{0.0, 0.0, 0.0}};
        e.intergalacticDistanceMly = 0.0;
        e.relayEntrySector = {120, -45, 2};
        e.relayFuelMultiplier = 1.0;
        catalog.push_back(e);
    }

    // Galaxy 2: Meridian Bar (BarredSpiral)
    {
        GalaxyCatalogEntry e;
        e.catalogIndex = 1;
        e.galaxyId = GalaxyID(2);
        e.name = "Meridian Bar";
        e.morphologyLabel = MorphologyToLabel(GalaxyMorphology::BarredSpiral);
        e.description = "Luminous two-arm barred spiral linked across the Meridian Rift; dense central bar rich in binary beacons.";
        e.config = makeBaseConfig(2, GalaxyMorphology::BarredSpiral);
        e.config.radiusLy = 46000.0;
        e.config.diskThicknessLy = 1100.0;
        e.config.bulgeRadiusLy = 9200.0;
        e.config.baseStarDensity = 0.11;
        e.config.centralDensityMultiplier = 4.8;
        e.config.spiralArmCount = 2;
        e.config.armPitchDeg = 22.0;
        e.config.armWidthRad = 0.42;
        e.config.maxSystemsPerSector = 24;
        e.universeOriginLy = {{2.12e6, 1.38e6, -0.22e6}};
        e.intergalacticDistanceMly = 2.54;
        e.relayEntrySector = {40, 4, 0};
        e.relayFuelMultiplier = 1.15;
        catalog.push_back(e);
    }

    // Galaxy 3: Aethel Core (Elliptical)
    {
        GalaxyCatalogEntry e;
        e.catalogIndex = 2;
        e.galaxyId = GalaxyID(3);
        e.name = "Aethel Core";
        e.morphologyLabel = MorphologyToLabel(GalaxyMorphology::Elliptical);
        e.description = "Ancient triaxial giant elliptical populated by metal-rich K/M giants, pulsars, and relic relay vaults.";
        e.config = makeBaseConfig(3, GalaxyMorphology::Elliptical);
        e.config.radiusLy = 38000.0;
        e.config.diskThicknessLy = 2400.0;
        e.config.bulgeRadiusLy = 11000.0;
        e.config.baseStarDensity = 0.14;
        e.config.centralDensityMultiplier = 5.2;
        e.config.maxSystemsPerSector = 24;
        e.universeOriginLy = {{-3.40e6, 2.42e6, 0.35e6}};
        e.intergalacticDistanceMly = 4.18;
        e.relayEntrySector = {25, 12, 8};
        e.relayFuelMultiplier = 1.25;
        catalog.push_back(e);
    }

    // Galaxy 4: Vespera Drift (Irregular)
    {
        GalaxyCatalogEntry e;
        e.catalogIndex = 3;
        e.galaxyId = GalaxyID(4);
        e.name = "Vespera Drift";
        e.morphologyLabel = MorphologyToLabel(GalaxyMorphology::Irregular);
        e.description = "Tidally disrupted irregular starburst dwarf teeming with volatile nebulae and anomalous survey worlds.";
        e.config = makeBaseConfig(4, GalaxyMorphology::Irregular);
        e.config.radiusLy = 32000.0;
        e.config.diskThicknessLy = 1800.0;
        e.config.bulgeRadiusLy = 7500.0;
        e.config.baseStarDensity = 0.16;
        e.config.centralDensityMultiplier = 3.8;
        e.config.maxSystemsPerSector = 22;
        e.universeOriginLy = {{5.20e6, -4.40e6, 0.72e6}};
        e.intergalacticDistanceMly = 6.85;
        e.relayEntrySector = {140, -76, 0};
        e.relayFuelMultiplier = 1.35;
        catalog.push_back(e);
    }

    // Galaxy 5: Cygnus Reach (DenseCluster)
    {
        GalaxyCatalogEntry e;
        e.catalogIndex = 4;
        e.galaxyId = GalaxyID(5);
        e.name = "Cygnus Reach";
        e.morphologyLabel = MorphologyToLabel(GalaxyMorphology::DenseCluster);
        e.description = "Hyper-dense globular-core cluster where compact remnants, shear pockets, and short-hop meridians converge.";
        e.config = makeBaseConfig(5, GalaxyMorphology::DenseCluster);
        e.config.radiusLy = 26000.0;
        e.config.diskThicknessLy = 2800.0;
        e.config.bulgeRadiusLy = 6400.0;
        e.config.baseStarDensity = 0.15;
        e.config.centralDensityMultiplier = 5.5;
        e.config.maxSystemsPerSector = 24;
        e.universeOriginLy = {{-8.15e6, -7.85e6, 1.38e6}};
        e.intergalacticDistanceMly = 11.40;
        e.relayEntrySector = {18, -14, 10};
        e.relayFuelMultiplier = 1.50;
        catalog.push_back(e);
    }

    return catalog;
}

const GalaxyCatalogEntry* MultiGalaxyCatalog::FindByGalaxyId(
    const std::vector<GalaxyCatalogEntry>& catalog,
    GalaxyID id)
{
    for (const GalaxyCatalogEntry& entry : catalog)
    {
        if (entry.galaxyId == id)
        {
            return &entry;
        }
    }
    return nullptr;
}

StarSystemData MultiGalaxyCatalog::GenerateRelayEntrySystem(const GalaxyCatalogEntry& entry)
{
    // Preserve exact canonical Dorvi-293 debug system for Galaxy 1 under the default debug seed.
    if (entry.galaxyId == GalaxyID(1) &&
        entry.config.universeSeed.value == kDebugUniverseSeed &&
        entry.config.generationVersion == kCurrentGenerationVersion)
    {
        return StarSystemGenerator::GenerateDebugStarSystem();
    }

    SectorSummary sector = SectorGenerator::GenerateSector(entry.config, entry.relayEntrySector);
    if (sector.systems.empty())
    {
        // Deterministic fallback spiral over neighboring sectors if a custom seed yielded 0 systems.
        const std::vector<SectorGridIndex> neighbors = GetNeighboringSectors(entry.relayEntrySector, 2);
        for (const SectorGridIndex& idx : neighbors)
        {
            SectorSummary candidate = SectorGenerator::GenerateSector(entry.config, idx);
            if (!candidate.systems.empty())
            {
                sector = std::move(candidate);
                break;
            }
        }
    }

    StarSystemStub chosenStub{};
    if (!sector.systems.empty())
    {
        chosenStub = sector.systems.front();
        for (const StarSystemStub& stub : sector.systems)
        {
            if (stub.hasLatticeBeacon)
            {
                chosenStub = stub;
                break;
            }
        }
    }
    else
    {
        // Guaranteed deterministic fallback relay stub anchored at the entry sector center.
        chosenStub.sectorId = MakeSectorID(entry.galaxyId, entry.relayEntrySector);
        chosenStub.sectorIndex = entry.relayEntrySector;
        chosenStub.systemId = SectorGenerator::MakeStarSystemID(entry.galaxyId, chosenStub.sectorId, 0);
        chosenStub.sectorLocalPosition = {{
            entry.config.sectorSizeLy * 0.5,
            entry.config.sectorSizeLy * 0.5,
            entry.config.sectorSizeLy * 0.5
        }};
        chosenStub.galaxyPosition = SectorLocalToGalaxy(
            chosenStub.sectorLocalPosition, entry.relayEntrySector, entry.config.sectorSizeLy);
        chosenStub.localDensity = EvaluateStellarDensity(entry.config, chosenStub.galaxyPosition);
        chosenStub.primarySpectralHint = SpectralClass::G;
        chosenStub.hasLatticeBeacon = true;
    }

    return StarSystemGenerator::GenerateSystem(entry.config, chosenStub);
}

uint64_t MultiGalaxyCatalog::ComputeCatalogDigest(const std::vector<GalaxyCatalogEntry>& catalog)
{
    Fnv1a64 digest;
    digest.UpdateUInt32(static_cast<uint32_t>(catalog.size()));
    for (const GalaxyCatalogEntry& e : catalog)
    {
        digest.UpdateInt32(e.catalogIndex);
        digest.UpdateUInt64(e.galaxyId.value);
        digest.UpdateString(e.name);
        digest.UpdateString(e.morphologyLabel);
        digest.UpdateUInt64(e.config.universeSeed.value);
        digest.UpdateUInt32(e.config.generationVersion);
        digest.UpdateUInt32(static_cast<uint32_t>(e.config.morphology));
        digest.UpdateDouble(e.config.radiusLy);
        digest.UpdateDouble(e.config.baseStarDensity);
        digest.UpdateDouble(e.intergalacticDistanceMly);
        digest.UpdateInt32(e.relayEntrySector.x);
        digest.UpdateInt32(e.relayEntrySector.y);
        digest.UpdateInt32(e.relayEntrySector.z);
    }
    return digest.Digest();
}

// ============================================================================
// 2. Spacecraft Class Registry
// ============================================================================

ShipClassSpec ShipClassRegistry::GetSpec(ShipClassId id)
{
    ShipClassSpec spec;
    spec.id = id;

    switch (id)
    {
    case ShipClassId::ClassII_DartInterceptor:
        spec.classCode = "CLASS-II";
        spec.displayName = "Dart Interceptor";
        spec.roleSummary = "High-thrust reconnaissance & escort interceptor with agile RCS authority.";
        spec.hullMassKg = 19500.0;
        spec.flightConfig.dryMassKg = 19500.0;
        spec.flightConfig.inertiaDiagonalKgM2 = {1.8e5, 3.6e5, 4.1e5};
        spec.flightConfig.mainThrustNewtons = 1250000.0;
        spec.flightConfig.reverseThrustNewtons = 620000.0;
        spec.flightConfig.lateralThrustNewtons = 460000.0;
        spec.flightConfig.verticalThrustNewtons = 460000.0;
        spec.flightConfig.pitchTorqueNm = 3.4e5;
        spec.flightConfig.yawTorqueNm = 3.4e5;
        spec.flightConfig.rollTorqueNm = 4.5e5;
        spec.flightConfig.propellantBurnKgPerMNsec = 21.0;
        spec.flightConfig.heatJoulesPerNewtonSec = 0.48;
        spec.flightConfig.maxAssistedSpeedMps = 680.0;
        spec.flightConfig.maxAngularSpeedRadPs = 3.6;
        spec.baseReactorOutputKw = 95.0;
        spec.maxSpareParts = 24;
        spec.maxPropellantKg = 4200.0;
        spec.shieldQuadrantCapacity = 75.0;
        spec.jumpRangeMultiplier = 0.85;
        return spec;

    case ShipClassId::ClassIV_KestrelSurveyCutter:
        spec.classCode = "CLASS-IV";
        spec.displayName = "MV Kestrel-7 Survey Cutter";
        spec.roleSummary = "Balanced multi-role Meridian survey cutter with full walkable 4-room interior.";
        spec.hullMassKg = 42000.0;
        spec.flightConfig = FlightConfig{};
        spec.baseReactorOutputKw = 120.0;
        spec.maxSpareParts = 48;
        spec.maxPropellantKg = 6500.0;
        spec.shieldQuadrantCapacity = 100.0;
        spec.jumpRangeMultiplier = 1.00;
        return spec;

    case ShipClassId::ClassVI_BulwarkHeavySalvager:
        spec.classCode = "CLASS-VI";
        spec.displayName = "Bulwark Heavy Salvager";
        spec.roleSummary = "Twin-pontoon deep-space industrial freighter with long-range Meridian drive & heavy shields.";
        spec.hullMassKg = 118000.0;
        spec.flightConfig.dryMassKg = 118000.0;
        spec.flightConfig.inertiaDiagonalKgM2 = {1.4e6, 2.8e6, 3.2e6};
        spec.flightConfig.mainThrustNewtons = 1650000.0;
        spec.flightConfig.reverseThrustNewtons = 780000.0;
        spec.flightConfig.lateralThrustNewtons = 420000.0;
        spec.flightConfig.verticalThrustNewtons = 420000.0;
        spec.flightConfig.pitchTorqueNm = 1.8e5;
        spec.flightConfig.yawTorqueNm = 1.8e5;
        spec.flightConfig.rollTorqueNm = 2.1e5;
        spec.flightConfig.propellantBurnKgPerMNsec = 15.5;
        spec.flightConfig.heatJoulesPerNewtonSec = 0.36;
        spec.flightConfig.maxAssistedSpeedMps = 310.0;
        spec.flightConfig.maxAngularSpeedRadPs = 1.5;
        spec.baseReactorOutputKw = 185.0;
        spec.maxSpareParts = 96;
        spec.maxPropellantKg = 12500.0;
        spec.shieldQuadrantCapacity = 185.0;
        spec.jumpRangeMultiplier = 1.35;
        return spec;
    }

    return GetSpec(ShipClassId::ClassIV_KestrelSurveyCutter);
}

std::vector<ShipClassSpec> ShipClassRegistry::GetAllSpecs()
{
    return {
        GetSpec(ShipClassId::ClassII_DartInterceptor),
        GetSpec(ShipClassId::ClassIV_KestrelSurveyCutter),
        GetSpec(ShipClassId::ClassVI_BulwarkHeavySalvager)
    };
}

ShipClassId ShipClassRegistry::CycleClass(ShipClassId current, int32_t delta)
{
    const int32_t idx = static_cast<int32_t>(current);
    const int32_t wrapped = ((idx + delta) % kShipClassCount + kShipClassCount) % kShipClassCount;
    return static_cast<ShipClassId>(wrapped);
}

// ============================================================================
// 3. Environmental Hazard Simulator
// ============================================================================

Vec3d EnvironmentalHazardSimulator::ComputePhenomenonAnchorMeters(const PhenomenonData& phenomenon)
{
    switch (phenomenon.type)
    {
    case PhenomenonType::AsteroidBelt:
    {
        PCG32 rng(phenomenon.id.value);
        const double angle = rng.NextRangeDouble(0.0, kTwoPi);
        const double midAU = std::max(0.3, 0.5 * (phenomenon.innerRadiusAU + phenomenon.outerRadiusAU));
        return {std::cos(angle) * AUToMeters(midAU), std::sin(angle) * AUToMeters(midAU), 0.0};
    }
    case PhenomenonType::NebulaPocket:
    {
        PCG32 nebRng(phenomenon.id.value ^ 0x4E4542554C41ULL);
        const double angle = nebRng.NextRangeDouble(0.0, kTwoPi);
        const double midAU = std::max(0.6, 0.5 * (phenomenon.innerRadiusAU + phenomenon.outerRadiusAU));
        const double zM = nebRng.NextRangeDouble(-phenomenon.thicknessMeters * 0.25, phenomenon.thicknessMeters * 0.25);
        return {std::cos(angle) * AUToMeters(midAU), std::sin(angle) * AUToMeters(midAU), zM};
    }
    case PhenomenonType::Comet:
    {
        PCG32 rng(phenomenon.id.value ^ 0x434F4D4554ULL);
        const double argPeri = rng.NextRangeDouble(0.0, kTwoPi);
        const double ascNode = rng.NextRangeDouble(0.0, kTwoPi);
        const double inc = rng.NextRangeDouble(14.0, 34.0) * (kPi / 180.0);
        const double rp = std::max(0.25, phenomenon.innerRadiusAU);
        const double ra = std::max(rp + 0.5, phenomenon.outerRadiusAU);
        const double a = 0.5 * (rp + ra);
        const double e = ClampDouble((ra - rp) / (ra + rp), 0.05, 0.96);
        const double nu = 42.0 * (kPi / 180.0);
        const double rAU = (a * (1.0 - e * e)) / std::max(0.04, 1.0 + e * std::cos(nu));
        const double u = argPeri + nu;
        const double xAU = rAU * (std::cos(ascNode) * std::cos(u) - std::sin(ascNode) * std::sin(u) * std::cos(inc));
        const double yAU = rAU * (std::sin(ascNode) * std::cos(u) + std::cos(ascNode) * std::sin(u) * std::cos(inc));
        const double zAU = rAU * (std::sin(u) * std::sin(inc));
        return {AUToMeters(xAU), AUToMeters(yAU), AUToMeters(zAU)};
    }
    case PhenomenonType::GravitationalAnomaly:
    case PhenomenonType::RadiationBelt:
    case PhenomenonType::AbandonedInfrastructure:
    case PhenomenonType::SpaceDebris:
    {
        PCG32 rng(phenomenon.id.value ^ 0x5048454EULL);
        const double angle = rng.NextRangeDouble(0.0, kTwoPi);
        const double midAU = std::max(0.4, 0.5 * (phenomenon.innerRadiusAU + phenomenon.outerRadiusAU));
        const double zAU = rng.NextRangeDouble(-0.08, 0.08) * midAU;
        return {std::cos(angle) * AUToMeters(midAU), std::sin(angle) * AUToMeters(midAU), AUToMeters(zAU)};
    }
    }

    return {0.0, 0.0, 0.0};
}

HazardExposure EnvironmentalHazardSimulator::Evaluate(
    const StarSystemData& system,
    const SystemCoordMeters& shipPos,
    const Vec3d& shipVelMps,
    double simTimeSec)
{
    HazardExposure out;
    double highestSeverity = 0.0;

    auto recordPrimary = [&](double sev, const std::string& name, const std::string& summary) {
        if (sev > highestSeverity)
        {
            highestSeverity = sev;
            out.primaryHazardName = name;
            out.warningSummary = summary;
        }
    };

    // 1. Pulsar / Neutron Star radiation cone & magnetosphere exposure
    const double pulsarConeRadiusM = AUToMeters(0.35);
    for (const StarData& star : system.stars)
    {
        if (star.spectralClass != SpectralClass::Pulsar &&
            star.spectralClass != SpectralClass::NeutronStar)
        {
            continue;
        }

        const Vec3d rel = shipPos.value - star.localPositionMeters;
        const double distM = rel.Length();
        if (distM >= pulsarConeRadiusM)
        {
            continue;
        }

        const double prox = ClampDouble(1.0 - distM / pulsarConeRadiusM, 0.0, 1.0);
        const Vec3d dir = (distM > 1.0) ? (rel / distM) : Vec3d{1.0, 0.0, 0.0};

        // Precessing dipole jet axis (pulsars sweep faster than quiescent neutron stars)
        const double sweepRateRad = (star.spectralClass == SpectralClass::Pulsar) ? 1.85 : 0.35;
        const double beamAngle = simTimeSec * sweepRateRad;
        const Vec3d beamAxis = Vec3d{std::cos(beamAngle) * 0.72, std::sin(beamAngle) * 0.72, 0.694}.Normalized();
        const double coneAlignment = std::abs(dir.Dot(beamAxis));
        const double classBoost = (star.spectralClass == SpectralClass::Pulsar) ? 1.25 : 0.90;
        const double intensity = ClampDouble(prox * prox * (0.55 + 0.95 * coneAlignment) * classBoost, 0.0, 1.0);

        if (intensity > 1.0e-4)
        {
            out.bInPulsarRadiationCone = true;
            out.thermalLoadWatts += intensity * 48000.0;
            out.shieldDrainPerSec += intensity * 0.045;
            recordPrimary(
                intensity,
                star.name,
                "PULSAR RADIATION CONE: THERMAL & SHIELD SURGE");
        }
    }

    // 2. Phenomena: Resonance Shear, Asteroid Belt, Radiation Belt, Space Debris
    const double helioRadiusAU = MetersToAU(shipPos.value.Length());
    const double speedMps = shipVelMps.Length();

    for (const PhenomenonData& ph : system.phenomena)
    {
        if (ph.clearedOrDepleted)
        {
            continue;
        }

        if (ph.type == PhenomenonType::GravitationalAnomaly)
        {
            const Vec3d anchorM = ComputePhenomenonAnchorMeters(ph);
            const Vec3d toShip = shipPos.value - anchorM;
            const double distAnchorM = toShip.Length();
            const double spanM = AUToMeters(std::max(0.05, ph.outerRadiusAU - ph.innerRadiusAU));
            const double pocketRadiusM = std::max(AUToMeters(0.35), spanM * 0.85);

            double intensity = 0.0;
            if (distAnchorM < pocketRadiusM)
            {
                const double norm = 1.0 - (distAnchorM / pocketRadiusM);
                intensity = std::max(intensity, ClampDouble(0.35 + 0.65 * norm, 0.0, 1.0));
            }
            if (helioRadiusAU >= ph.innerRadiusAU && helioRadiusAU <= ph.outerRadiusAU)
            {
                const double midAU = 0.5 * (ph.innerRadiusAU + ph.outerRadiusAU);
                const double halfSpan = std::max(0.01, 0.5 * (ph.outerRadiusAU - ph.innerRadiusAU));
                const double shellProx = ClampDouble(1.0 - std::abs(helioRadiusAU - midAU) / halfSpan, 0.0, 1.0);
                intensity = std::max(intensity, 0.30 + 0.55 * shellProx);
            }

            if (intensity > 1.0e-4)
            {
                out.bInResonanceShear = true;
                const double shearFactor = std::max(1.2, ph.gravityAnomalyFactor);
                const double interference = ClampDouble(intensity * (0.35 + 0.50 * ph.hazardRating), 0.0, 0.85);
                const double accelMag = intensity * shearFactor * (1.2 + 3.8 * ph.hazardRating);
                const Vec3d radialDir = (distAnchorM > 1.0) ? (toShip / distAnchorM) : Vec3d{0.0, 1.0, 0.0};
                const Vec3d tangentDir = Vec3d{-radialDir.y, radialDir.x, 0.25 * std::sin(simTimeSec * 0.7)}.Normalized();

                out.sensorInterferenceFactor = std::max(out.sensorInterferenceFactor, interference);
                out.tidalPerturbationAccelMps2 += accelMag;
                out.tidalPerturbationVecMps2 += tangentDir * accelMag;
                recordPrimary(
                    ClampDouble(intensity * (0.5 + 0.5 * ph.hazardRating), 0.0, 1.0),
                    ph.name,
                    "RESONANCE SHEAR: SENSOR INTERFERENCE & TIDAL DRIFT");
            }
        }
        else if (ph.type == PhenomenonType::AsteroidBelt)
        {
            const double halfThickM = std::max(ph.thicknessMeters * 0.65, AUToMeters(0.05));
            if (helioRadiusAU >= ph.innerRadiusAU &&
                helioRadiusAU <= ph.outerRadiusAU &&
                std::abs(shipPos.value.z) <= halfThickM)
            {
                out.bInAsteroidBelt = true;
                const double density = ClampDouble(ph.density, 0.15, 1.0);
                const double speedExcess = ClampDouble((speedMps - 40.0) / 360.0, 0.0, 1.0);
                const double impactRisk = ClampDouble(density * (0.04 + 0.96 * speedExcess * speedExcess), 0.0, 1.0);
                const double hullDamageRate = (speedMps > 40.0)
                    ? (impactRisk * (0.002 + 0.018 * ClampDouble(ph.hazardRating, 0.1, 1.0)))
                    : 0.0;

                out.debrisImpactRisk = std::max(out.debrisImpactRisk, impactRisk);
                out.hullMicroDamagePerSec += hullDamageRate;
                recordPrimary(
                    impactRisk,
                    ph.name,
                    (speedMps > 40.0)
                        ? "ASTEROID BELT: HIGH-VELOCITY DEBRIS IMPACT RISK"
                        : "ASTEROID BELT: LOW-SPEED NAVIGATION SAFE");
            }
        }
        else if (ph.type == PhenomenonType::RadiationBelt || ph.type == PhenomenonType::SpaceDebris)
        {
            if (helioRadiusAU >= ph.innerRadiusAU && helioRadiusAU <= ph.outerRadiusAU)
            {
                out.bInRadiationOrDebrisHazard = true;
                const double sev = ClampDouble(ph.hazardRating * 0.65, 0.1, 0.8);
                if (ph.type == PhenomenonType::RadiationBelt)
                {
                    out.thermalLoadWatts += sev * 18000.0;
                    out.shieldDrainPerSec += sev * 0.02;
                }
                else
                {
                    const double speedNorm = ClampDouble(speedMps / 400.0, 0.0, 1.0);
                    out.debrisImpactRisk = std::max(out.debrisImpactRisk, sev * speedNorm);
                    out.hullMicroDamagePerSec += sev * speedNorm * 0.008;
                }
                recordPrimary(sev, ph.name, "ENVIRONMENTAL HAZARD ZONE");
            }
        }
    }

    out.overallSeverity = ClampDouble(highestSeverity, 0.0, 1.0);
    return out;
}

double EnvironmentalHazardSimulator::ComputeEffectiveSensorMultiplier(
    double baseSensorMultiplier,
    const HazardExposure& exposure)
{
    const double cleanBase = std::max(0.05, baseSensorMultiplier);
    const double factor = ClampDouble(1.0 - exposure.sensorInterferenceFactor, 0.15, 1.0);
    return std::max(0.10, cleanBase * factor);
}

// ============================================================================
// 4. Planetary Surface Biome & Low-Orbit Survey
// ============================================================================

std::string PlanetarySurfaceSurveyor::BiomeToLabel(BiomeType biome)
{
    switch (biome)
    {
    case BiomeType::BasaltHighlands:         return "BASALT HIGHLANDS";
    case BiomeType::SilicateRegolith:        return "SILICATE REGOLITH";
    case BiomeType::CryoGlacier:             return "CRYO GLACIER";
    case BiomeType::PelagicOcean:            return "PELAGIC OCEAN";
    case BiomeType::TidalArchipelago:        return "TIDAL ARCHIPELAGO";
    case BiomeType::MagmaRift:               return "MAGMA RIFT";
    case BiomeType::SulfurCaldera:           return "SULFUR CALDERA";
    case BiomeType::AmmoniaCloudDeck:        return "AMMONIA CLOUD DECK";
    case BiomeType::SupercriticalCoreBand:   return "SUPERCRITICAL CORE BAND";
    case BiomeType::CrystallineAnomalyShelf: return "CRYSTALLINE ANOMALY SHELF";
    case BiomeType::PolarIceCap:             return "POLAR ICE CAP";
    }
    return "SILICATE REGOLITH";
}

PlanetaryBiomeSurvey PlanetarySurfaceSurveyor::GenerateSurvey(const PlanetData& planet)
{
    PlanetaryBiomeSurvey survey;
    survey.planetUid = planet.uid;
    survey.planetName = planet.name;
    survey.archetype = planet.archetype;
    survey.planetRadiusKm = std::max(500.0, planet.radiusKm);
    survey.bHasAtmosphere = planet.atmosphere.hasAtmosphere;
    survey.bLandableSurface =
        (planet.archetype != PlanetArchetype::GasGiant && planet.archetype != PlanetArchetype::IceGiant);

    // Isolated Surface stream seed anchored strictly to planet.uid (never touches generator streams).
    const uint64_t rootSeed = DeriveSeed(
        planet.uid.localEntityId,
        EntityKind::Planet,
        0,
        planet.uid.generationVersion,
        StreamCategory::Surface);
    PCG32 rootRng(rootSeed);

    if (planet.atmosphere.hasAtmosphere)
    {
        const double scaleH = std::max(4.5, planet.atmosphere.scaleHeightKm);
        const double pressureBoost = ClampDouble(std::log1p(std::max(0.01, planet.atmosphere.surfacePressureAtm)) * 18.0, 0.0, 120.0);
        survey.entryHazardAltitudeKm = ClampDouble(scaleH * 8.5 + pressureBoost, 45.0, 480.0);
        survey.lowOrbitAltitudeKm = survey.entryHazardAltitudeKm * 1.85 + ClampDouble(survey.planetRadiusKm * 0.015, 45.0, 320.0);
    }
    else
    {
        survey.entryHazardAltitudeKm = ClampDouble(survey.planetRadiusKm * 0.008, 15.0, 75.0);
        survey.lowOrbitAltitudeKm = survey.entryHazardAltitudeKm * 2.40 + 35.0;
    }

    const int32_t regionCount = rootRng.NextRangeInt(4, 6);
    survey.regions.reserve(static_cast<size_t>(regionCount));

    const double latStep = 180.0 / static_cast<double>(regionCount);
    double sumMineral = 0.0;
    double sumScience = 0.0;

    for (int32_t slot = 0; slot < regionCount; ++slot)
    {
        const uint64_t slotSeed = DeriveSeed(
            planet.uid.localEntityId,
            EntityKind::Planet,
            static_cast<uint64_t>(slot + 1),
            planet.uid.generationVersion,
            StreamCategory::Surface);
        PCG32 sRng(slotSeed);

        SurfaceRegionData region;
        region.regionIndex = slot;
        region.latitudeMinDeg = -90.0 + static_cast<double>(slot) * latStep;
        region.latitudeMaxDeg = (slot + 1 == regionCount)
            ? 90.0
            : (-90.0 + static_cast<double>(slot + 1) * latStep);

        const double latMidDeg = 0.5 * (region.latitudeMinDeg + region.latitudeMaxDeg);
        const double absLatMid = std::abs(latMidDeg);
        const double cosLat = std::cos(absLatMid * (kPi / 180.0));
        const double atmoModeration = planet.atmosphere.hasAtmosphere ? 0.24 : 0.45;
        const double tempFactor = (1.0 - atmoModeration) + atmoModeration * (0.45 + 0.85 * cosLat);
        region.surfaceTempK = std::max(25.0, planet.equilibriumTempK * tempFactor + sRng.NextRangeDouble(-14.0, 14.0));

        region.biome = PickBiomeForBand(planet.archetype, absLatMid, region.surfaceTempK, sRng);
        region.biomeLabel = BiomeToLabel(region.biome);

        const uint32_t idxP = static_cast<uint32_t>(sRng.NextRangeInt(0, static_cast<int32_t>(kRegionPrefix.size()) - 1));
        const uint32_t idxS = static_cast<uint32_t>(sRng.NextRangeInt(0, static_cast<int32_t>(kRegionSuffix.size()) - 1));
        std::ostringstream oss;
        oss << kRegionPrefix[idxP] << ' ' << kRegionSuffix[idxS] << ' ' << (slot + 1);
        region.regionName = oss.str();

        region.mineralYieldIndex = ClampDouble(
            planet.resourceRichness * sRng.NextRangeDouble(0.70, 1.30),
            0.05,
            1.0);
        region.scienceValue = std::round(
            (85.0 + 90.0 * planet.resourceRichness) * BiomeScienceMultiplier(region.biome) * sRng.NextRangeDouble(0.90, 1.15));
        region.hazardLevel = ClampDouble(
            BiomeHazardBase(region.biome) + (region.surfaceTempK > 550.0 ? 0.20 : 0.0),
            0.05,
            1.0);

        sumMineral += region.mineralYieldIndex;
        sumScience += region.scienceValue;
        survey.regions.push_back(std::move(region));
    }

    survey.totalScienceYield = sumScience;
    survey.averageMineralYield = (regionCount > 0) ? (sumMineral / static_cast<double>(regionCount)) : 0.0;

    Fnv1a64 digest;
    digest.UpdateUInt64(survey.planetUid.localEntityId);
    digest.UpdateString(survey.planetName);
    digest.UpdateUInt32(static_cast<uint32_t>(survey.archetype));
    digest.UpdateDouble(survey.lowOrbitAltitudeKm);
    digest.UpdateDouble(survey.entryHazardAltitudeKm);
    digest.UpdateUInt32(static_cast<uint32_t>(survey.regions.size()));
    for (const SurfaceRegionData& r : survey.regions)
    {
        digest.UpdateInt32(r.regionIndex);
        digest.UpdateString(r.regionName);
        digest.UpdateUInt32(static_cast<uint32_t>(r.biome));
        digest.UpdateDouble(r.latitudeMinDeg);
        digest.UpdateDouble(r.latitudeMaxDeg);
        digest.UpdateDouble(r.surfaceTempK);
        digest.UpdateDouble(r.mineralYieldIndex);
        digest.UpdateDouble(r.scienceValue);
    }
    survey.surveyDigest = digest.Digest();

    return survey;
}

bool PlanetarySurfaceSurveyor::IsInSafeLowOrbitWindow(const PlanetaryBiomeSurvey& survey, double altitudeKm)
{
    const double upperSurveyKm = survey.lowOrbitAltitudeKm * 3.0;
    return (altitudeKm > survey.entryHazardAltitudeKm) && (altitudeKm <= upperSurveyKm);
}

double PlanetarySurfaceSurveyor::ComputeEntryThermalLoadWatts(
    const PlanetaryBiomeSurvey& survey,
    double altitudeKm,
    double speedMps)
{
    if (altitudeKm >= survey.entryHazardAltitudeKm || survey.entryHazardAltitudeKm <= 1.0)
    {
        return 0.0;
    }

    const double depth = ClampDouble(1.0 - (std::max(0.0, altitudeKm) / survey.entryHazardAltitudeKm), 0.0, 1.0);
    const double speedScale = ClampDouble(std::max(0.0, speedMps) / 1000.0, 0.1, 12.0);
    const double mediumFactor = survey.bHasAtmosphere ? 1.0 : 0.25;
    return depth * depth * speedScale * speedScale * mediumFactor * 12000.0;
}

// ============================================================================
// 5. Act II Narrative ("The Meridian Rift") & Procedural Encounters
// ============================================================================

ActTwoCampaignEngine::ActTwoCampaignEngine()
{
    InitializeActTwoCampaign();
}

void ActTwoCampaignEngine::InitializeActTwoCampaign()
{
    campaign_ = MissionState{};
    campaign_.campaignId = "act2_meridian_rift";
    campaign_.title = "Act II: The Meridian Rift";
    campaign_.activeStageIndex = 0;
    campaign_.bCompleted = false;

    campaign_.stages = {
        {
            kStageDockWaystation,
            "Heliosphere Waystation Docking",
            "Dock at the Heliosphere Relay Waystation [K] to resupply MV Kestrel-7 and download Meridian Rift charts.",
            false
        },
        {
            kStageSurveyBiomes,
            "Low-Orbit Biome Cartography",
            "Run a low-orbit planetary biome survey [B] on a Dorvi-293 planet to map surface biomes and safe entry altitudes.",
            false
        },
        {
            kStageEscortConvoy,
            "Survey Convoy Escort",
            "Rendezvous with Survey Convoy-1 near the Heliosphere Waystation and verify clear passage past the Resonance Shear.",
            false
        },
        {
            kStageIntergalacticRelay,
            "Cross the Meridian Rift",
            "Select a neighboring galaxy [PgUp/PgDn] in the Multi-Galaxy Catalog and execute an Intergalactic Relay jump.",
            false
        }
    };
}

const MissionStage* ActTwoCampaignEngine::GetCurrentStage() const
{
    if (campaign_.bCompleted || campaign_.activeStageIndex >= campaign_.stages.size())
    {
        return nullptr;
    }
    return &campaign_.stages[campaign_.activeStageIndex];
}

bool ActTwoCampaignEngine::IsStageCompleted(const std::string& stageId) const
{
    for (const MissionStage& stage : campaign_.stages)
    {
        if (stage.id == stageId)
        {
            return stage.bCompleted;
        }
    }
    return false;
}

int32_t ActTwoCampaignEngine::GetCompletedStageCount() const
{
    int32_t count = 0;
    for (const MissionStage& stage : campaign_.stages)
    {
        if (stage.bCompleted)
        {
            ++count;
        }
    }
    return count;
}

void ActTwoCampaignEngine::MarkStageComplete(const std::string& stageId)
{
    for (MissionStage& stage : campaign_.stages)
    {
        if (stage.id == stageId)
        {
            stage.bCompleted = true;
            break;
        }
    }
}

void ActTwoCampaignEngine::RecordWaystationDocked(SaveArchive& archive)
{
    archive.missionFlags[kFlagDockedWaystation] = "true";
    EvaluateProgress(archive);
}

void ActTwoCampaignEngine::RecordBiomeSurveyCompleted(const std::string& planetName, SaveArchive& archive)
{
    archive.missionFlags[kFlagBiomeSurveyComplete] = "true";
    if (!planetName.empty())
    {
        archive.missionFlags["act2_last_surveyed_planet"] = planetName;
    }
    EvaluateProgress(archive);
}

void ActTwoCampaignEngine::RecordConvoyEscorted(SaveArchive& archive)
{
    archive.missionFlags[kFlagConvoyEscorted] = "true";
    EvaluateProgress(archive);
}

void ActTwoCampaignEngine::RecordIntergalacticRelayJump(GalaxyID destinationGalaxyId, SaveArchive& archive)
{
    archive.playerGalaxyId = destinationGalaxyId.value;
    archive.missionFlags[kFlagIntergalacticJump] = "true";
    archive.missionFlags["act2_destination_galaxy_id"] = std::to_string(destinationGalaxyId.value);
    EvaluateProgress(archive);
}

void ActTwoCampaignEngine::EvaluateProgress(SaveArchive& archive)
{
    if (HasTrueFlag(archive, kFlagDockedWaystation))
    {
        MarkStageComplete(kStageDockWaystation);
    }
    if (HasTrueFlag(archive, kFlagBiomeSurveyComplete))
    {
        MarkStageComplete(kStageSurveyBiomes);
    }
    if (HasTrueFlag(archive, kFlagConvoyEscorted))
    {
        MarkStageComplete(kStageEscortConvoy);
    }
    if (HasTrueFlag(archive, kFlagIntergalacticJump) || archive.playerGalaxyId > 1)
    {
        MarkStageComplete(kStageIntergalacticRelay);
    }

    size_t nextIncomplete = campaign_.stages.size();
    for (size_t i = 0; i < campaign_.stages.size(); ++i)
    {
        if (!campaign_.stages[i].bCompleted)
        {
            nextIncomplete = i;
            break;
        }
    }

    campaign_.activeStageIndex = nextIncomplete;
    campaign_.bCompleted = (nextIncomplete >= campaign_.stages.size());

    archive.missionFlags["act2_completed"] = campaign_.bCompleted ? "true" : "false";
    archive.missionFlags["act2_active_stage"] = campaign_.bCompleted
        ? "COMPLETED"
        : campaign_.stages[campaign_.activeStageIndex].id;
}

std::vector<ProceduralEncounterRecord> ActTwoCampaignEngine::GenerateSystemEncounters(
    const StarSystemData& system,
    uint64_t universeSeed)
{
    const uint64_t baseSeed = DeriveSeed(
        universeSeed ^ 0x41435432ULL,
        EntityKind::StarSystem,
        system.systemId.value,
        system.generationVersion,
        StreamCategory::Encounter);
    PCG32 rng(baseSeed);

    const int32_t count = rng.NextRangeInt(2, 4);
    std::vector<ProceduralEncounterRecord> encounters;
    encounters.reserve(static_cast<size_t>(count));

    for (int32_t i = 0; i < count; ++i)
    {
        const uint64_t encId = DeriveSeed(
            baseSeed,
            EntityKind::Station,
            static_cast<uint64_t>(i + 101),
            system.generationVersion,
            StreamCategory::Encounter);
        PCG32 eRng(encId);

        ProceduralEncounterRecord rec;
        rec.encounterId = encId;
        rec.type = static_cast<ProceduralEncounterType>(static_cast<uint32_t>(i) % 4U);

        const double angle = eRng.NextRangeDouble(0.0, kTwoPi);
        const double distAU = std::max(0.65, system.habitableZoneInnerAU * eRng.NextRangeDouble(0.85, 2.6));
        const double zAU = eRng.NextRangeDouble(-0.04, 0.04) * distAU;
        rec.positionMeters = {{
            std::cos(angle) * AUToMeters(distAU),
            std::sin(angle) * AUToMeters(distAU),
            AUToMeters(zAU)
        }};

        switch (rec.type)
        {
        case ProceduralEncounterType::DistressBeacon:
            rec.title = system.name + " Automated Distress Buoy";
            rec.radioHailText = "MAYDAY // Heliosphere survey buoy requesting diagnostic relay ping.";
            rec.rewardCredits = 160;
            break;
        case ProceduralEncounterType::FriendlySurveyConvoy:
            rec.title = "Survey Convoy " + system.name + "-1";
            rec.radioHailText = "MV Kestrel-7, this is Survey Convoy-1. Transmitting Meridian telemetry—fly safe.";
            rec.rewardCredits = 220;
            break;
        case ProceduralEncounterType::DerelictSalvage:
            rec.title = system.name + " Adrift Salvage Hulk";
            rec.radioHailText = "Unpowered Class-VI freighter transponder detected. Spare parts recoverable.";
            rec.rewardCredits = 280;
            break;
        case ProceduralEncounterType::ShearAnomaly:
            rec.title = system.name + " Harmonic Shear Echo";
            rec.radioHailText = "WARNING // Sub-space resonance packet radiating from local shear pocket.";
            rec.rewardCredits = 340;
            break;
        }

        encounters.push_back(std::move(rec));
    }

    return encounters;
}

} // namespace SpacewarCore
