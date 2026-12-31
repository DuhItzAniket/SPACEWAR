// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarCore/DeterministicRng.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>

namespace SpacewarCore
{
namespace
{

constexpr double kSolarMassKg = 1.98847e30;
constexpr double kSolarRadiusKm = 695700.0;
constexpr double kEarthMassKg = 5.9722e24;
constexpr double kEarthRadiusKm = 6371.0;
constexpr double kGravitationalConst = 6.67430e-11;

constexpr std::array<const char*, 16> kSyllablesA = {
    "Aet", "Ber", "Cal", "Dor", "Eri", "Fen", "Gal", "Hel",
    "Ion", "Jor", "Kel", "Lyr", "Mer", "Nor", "Oph", "Pel"
};

constexpr std::array<const char*, 16> kSyllablesB = {
    "an", "ar", "el", "en", "is", "on", "or", "um",
    "va", "vi", "ra", "ri", "th", "sa", "si", "da"
};

std::string MakeSystemName(uint64_t seed)
{
    PCG32 rng(seed);
    const uint32_t iA = static_cast<uint32_t>(rng.NextRangeInt(0, 15));
    const uint32_t iB = static_cast<uint32_t>(rng.NextRangeInt(0, 15));
    const int32_t num = rng.NextRangeInt(10, 998);
    std::ostringstream oss;
    oss << kSyllablesA[iA] << kSyllablesB[iB] << '-' << num;
    return oss.str();
}

std::string RomanNumeral(uint32_t n)
{
    static constexpr std::array<const char*, 13> kNumerals = {
        "0", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII"
    };
    if (n < kNumerals.size())
    {
        return kNumerals[n];
    }
    return std::to_string(n);
}

double Clamp(double v, double lo, double hi)
{
    return std::max(lo, std::min(hi, v));
}

SpectralClass PickSpectralClass(PCG32& rng)
{
    const double u = rng.NextDouble01();
    // IMF-informed stellar population with compact remnants kept rare and memorable.
    if (u < 0.004) return SpectralClass::O;
    if (u < 0.018) return SpectralClass::B;
    if (u < 0.055) return SpectralClass::A;
    if (u < 0.135) return SpectralClass::F;
    if (u < 0.270) return SpectralClass::G;
    if (u < 0.490) return SpectralClass::K;
    if (u < 0.960) return SpectralClass::M;
    if (u < 0.978) return SpectralClass::NeutronStar;
    if (u < 0.990) return SpectralClass::Pulsar;
    return SpectralClass::BlackHole;
}

void PopulateStarPhysicals(StarData& star, PCG32& rng)
{
    switch (star.spectralClass)
    {
    case SpectralClass::O:
        star.massSolar = rng.NextRangeDouble(16.0, 42.0);
        star.temperatureK = rng.NextRangeDouble(30000.0, 44000.0);
        star.radiusSolar = rng.NextRangeDouble(6.6, 15.0);
        star.ageGyr = rng.NextRangeDouble(0.002, 0.01);
        break;
    case SpectralClass::B:
        star.massSolar = rng.NextRangeDouble(2.5, 15.0);
        star.temperatureK = rng.NextRangeDouble(10500.0, 29000.0);
        star.radiusSolar = rng.NextRangeDouble(1.8, 6.5);
        star.ageGyr = rng.NextRangeDouble(0.01, 0.4);
        break;
    case SpectralClass::A:
        star.massSolar = rng.NextRangeDouble(1.4, 2.4);
        star.temperatureK = rng.NextRangeDouble(7500.0, 10000.0);
        star.radiusSolar = rng.NextRangeDouble(1.4, 1.8);
        star.ageGyr = rng.NextRangeDouble(0.1, 1.2);
        break;
    case SpectralClass::F:
        star.massSolar = rng.NextRangeDouble(1.04, 1.4);
        star.temperatureK = rng.NextRangeDouble(6000.0, 7400.0);
        star.radiusSolar = rng.NextRangeDouble(1.15, 1.4);
        star.ageGyr = rng.NextRangeDouble(0.5, 3.2);
        break;
    case SpectralClass::G:
        star.massSolar = rng.NextRangeDouble(0.80, 1.04);
        star.temperatureK = rng.NextRangeDouble(5200.0, 6000.0);
        star.radiusSolar = rng.NextRangeDouble(0.92, 1.15);
        star.ageGyr = rng.NextRangeDouble(1.0, 9.5);
        break;
    case SpectralClass::K:
        star.massSolar = rng.NextRangeDouble(0.45, 0.80);
        star.temperatureK = rng.NextRangeDouble(3700.0, 5200.0);
        star.radiusSolar = rng.NextRangeDouble(0.68, 0.92);
        star.ageGyr = rng.NextRangeDouble(1.5, 11.5);
        break;
    case SpectralClass::M:
        star.massSolar = rng.NextRangeDouble(0.08, 0.45);
        star.temperatureK = rng.NextRangeDouble(2400.0, 3700.0);
        star.radiusSolar = rng.NextRangeDouble(0.12, 0.68);
        star.ageGyr = rng.NextRangeDouble(1.0, 12.8);
        break;
    case SpectralClass::NeutronStar:
        star.massSolar = rng.NextRangeDouble(1.25, 2.1);
        star.temperatureK = rng.NextRangeDouble(180000.0, 420000.0);
        star.radiusSolar = 0.000018;
        star.ageGyr = rng.NextRangeDouble(0.1, 8.0);
        break;
    case SpectralClass::Pulsar:
        star.massSolar = rng.NextRangeDouble(1.35, 2.15);
        star.temperatureK = rng.NextRangeDouble(250000.0, 500000.0);
        star.radiusSolar = 0.00002;
        star.ageGyr = rng.NextRangeDouble(0.01, 4.0);
        break;
    case SpectralClass::BlackHole:
        star.massSolar = rng.NextRangeDouble(4.5, 38.0);
        star.temperatureK = 0.0;
        // Schwarzschild radius in solar-radius units (~2.95 km per solar mass).
        star.radiusSolar = (2.95325 * star.massSolar) / kSolarRadiusKm;
        star.ageGyr = rng.NextRangeDouble(0.5, 11.0);
        break;
    }

    if (star.spectralClass == SpectralClass::BlackHole)
    {
        star.luminositySolar = 0.002 * star.massSolar; // Accretion disk nominal glow.
        star.colorRGB = {0.06, 0.05, 0.08};
    }
    else if (star.spectralClass == SpectralClass::NeutronStar || star.spectralClass == SpectralClass::Pulsar)
    {
        star.luminositySolar = rng.NextRangeDouble(0.08, 0.6);
        star.colorRGB = {0.65, 0.85, 1.0};
    }
    else
    {
        // Stefan-Boltzmann scaling relative to Sun: L = R^2 * (T / 5778)^4
        const double tRatio = star.temperatureK / 5778.0;
        star.luminositySolar = star.radiusSolar * star.radiusSolar * tRatio * tRatio * tRatio * tRatio;
        star.colorRGB = KelvinToLinearRGB(star.temperatureK);
    }

    star.muM3PerS2 = kGravitationalConst * (star.massSolar * kSolarMassKg);
}

void UpdateDigestOrbital(Fnv1a64& digest, const OrbitalElements& o)
{
    digest.UpdateDouble(o.semiMajorAxisAU);
    digest.UpdateDouble(o.eccentricity);
    digest.UpdateDouble(o.inclinationDeg);
    digest.UpdateDouble(o.orbitalPeriodDays);
    digest.UpdateDouble(o.initialPhaseRad);
    digest.UpdateDouble(o.argumentOfPeriapsisRad);
}

void UpdateDigestColor(Fnv1a64& digest, const ColorRGB& c)
{
    digest.UpdateDouble(c.r);
    digest.UpdateDouble(c.g);
    digest.UpdateDouble(c.b);
}

} // namespace

ColorRGB KelvinToLinearRGB(double temperatureK)
{
    const double t = Clamp(temperatureK, 1000.0, 40000.0) / 100.0;
    double r = 1.0;
    double g = 1.0;
    double b = 1.0;

    if (t <= 66.0)
    {
        r = 255.0;
        g = 99.4708025861 * std::log(t) - 161.1195681661;
        b = (t <= 19.0) ? 0.0 : (138.5177312231 * std::log(t - 10.0) - 305.0447927307);
    }
    else
    {
        r = 329.698727446 * std::pow(t - 60.0, -0.1332047592);
        g = 288.1221695283 * std::pow(t - 60.0, -0.0755148492);
        b = 255.0;
    }

    auto toLinear = [](double c) {
        const double s = Clamp(c / 255.0, 0.0, 1.0);
        return std::pow(s, 2.2);
    };

    return {toLinear(r), toLinear(g), toLinear(b)};
}

double EvaluateStellarDensity(const GalaxyConfig& config, const GalaxyCoordLy& pos)
{
    const double x = pos.value.x;
    const double y = pos.value.y;
    const double z = pos.value.z;
    const double rXY = std::sqrt(x * x + y * y);
    const double r3D = std::sqrt(x * x + y * y + z * z);

    if (config.radiusLy <= 1.0 || r3D > config.radiusLy * 1.15)
    {
        return 0.0;
    }

    const double bulgeScale = std::max(1.0, config.bulgeRadiusLy);
    const double diskScale = std::max(1.0, config.radiusLy * 0.42);
    const double vertScale = std::max(1.0, config.diskThicknessLy);
    const double verticalFalloff = std::exp(-std::abs(z) / vertScale);
    const double radialFalloff = std::exp(-rXY / diskScale);
    const double bulge = config.centralDensityMultiplier * std::exp(-(r3D * r3D) / (2.0 * bulgeScale * bulgeScale));

    switch (config.morphology)
    {
    case GalaxyMorphology::Spiral:
    case GalaxyMorphology::BarredSpiral:
    {
        const double theta = std::atan2(y, x);
        const double pitchRad = Clamp(config.armPitchDeg, 5.0, 60.0) * (kPi / 180.0);
        const double k = 1.0 / std::tan(pitchRad);
        const int32_t arms = std::max(2, config.spiralArmCount);
        const double armSpacing = kTwoPi / static_cast<double>(arms);

        double maxArm = 0.0;
        const double logR = std::log(std::max(rXY, bulgeScale * 0.25) / (bulgeScale * 0.25));
        for (int32_t a = 0; a < arms; ++a)
        {
            const double armAngle = k * logR + static_cast<double>(a) * armSpacing;
            double dTheta = std::fmod(theta - armAngle + kPi, kTwoPi);
            if (dTheta < 0.0) dTheta += kTwoPi;
            dTheta -= kPi;
            const double w = std::max(0.08, config.armWidthRad);
            const double contribution = std::exp(-(dTheta * dTheta) / (2.0 * w * w));
            if (contribution > maxArm) maxArm = contribution;
        }

        double barBoost = 0.0;
        if (config.morphology == GalaxyMorphology::BarredSpiral && rXY < bulgeScale * 1.8)
        {
            const double barWidth = std::max(1.0, bulgeScale * 0.35);
            barBoost = 1.8 * std::exp(-(y * y) / (2.0 * barWidth * barWidth))
                           * std::exp(-(x * x) / (2.0 * bulgeScale * bulgeScale * 1.5));
        }

        const double disk = (0.18 + 0.82 * maxArm) * radialFalloff * verticalFalloff;
        return Clamp(config.baseStarDensity * (bulge + barBoost + disk * 2.4), 0.0, 1.0);
    }

    case GalaxyMorphology::Elliptical:
    {
        // Triaxial Hernquist-inspired smooth falloff.
        const double qY = 0.72;
        const double qZ = 0.56;
        const double rEll = std::sqrt(x * x + (y / qY) * (y / qY) + (z / qZ) * (z / qZ));
        const double a = config.radiusLy * 0.22;
        const double profile = config.centralDensityMultiplier * (a / std::max(a * 0.15, rEll))
                             / std::pow(1.0 + rEll / a, 2.0);
        return Clamp(config.baseStarDensity * profile * 0.65, 0.0, 1.0);
    }

    case GalaxyMorphology::Irregular:
    {
        const double lump1 = std::exp(-((x - config.radiusLy * 0.22) * (x - config.radiusLy * 0.22)
                                      + (y + config.radiusLy * 0.12) * (y + config.radiusLy * 0.12)
                                      + z * z) / (2.0 * bulgeScale * bulgeScale * 1.6));
        const double lump2 = std::exp(-((x + config.radiusLy * 0.28) * (x + config.radiusLy * 0.28)
                                      + (y - config.radiusLy * 0.18) * (y - config.radiusLy * 0.18)
                                      + z * z) / (2.0 * bulgeScale * bulgeScale * 1.2));
        const double envelope = std::exp(-r3D / (config.radiusLy * 0.55));
        return Clamp(config.baseStarDensity * (0.25 * envelope + 2.1 * (lump1 + 0.8 * lump2)), 0.0, 1.0);
    }

    case GalaxyMorphology::DenseCluster:
    {
        const double coreR = config.radiusLy * 0.18;
        const double king = config.centralDensityMultiplier * 1.6 / std::pow(1.0 + (r3D * r3D) / (coreR * coreR), 1.5);
        return Clamp(config.baseStarDensity * king, 0.0, 1.0);
    }
    }

    return 0.0;
}

StarSystemID SectorGenerator::MakeStarSystemID(GalaxyID galaxyId, SectorID sectorId, uint32_t slotIndex)
{
    uint64_t h = SplitMix64(galaxyId.value);
    h = SplitMix64(h ^ sectorId.value);
    h = SplitMix64(h ^ (static_cast<uint64_t>(slotIndex) * 0x9e3779b97f4a7c15ULL));
    return StarSystemID(h == 0 ? 1ULL : h);
}

SectorSummary SectorGenerator::GenerateSector(const GalaxyConfig& config, const SectorGridIndex& index)
{
    SectorSummary summary;
    summary.galaxyId = config.galaxyId;
    summary.sectorId = MakeSectorID(config.galaxyId, index);
    summary.index = index;
    summary.generationVersion = config.generationVersion;

    const double sSize = config.sectorSizeLy;
    const GalaxyCoordLy sectorCenter{{
        (static_cast<double>(index.x) + 0.5) * sSize,
        (static_cast<double>(index.y) + 0.5) * sSize,
        (static_cast<double>(index.z) + 0.5) * sSize
    }};

    const double density = EvaluateStellarDensity(config, sectorCenter);
    summary.sampledPeakDensity = density;

    const uint64_t sectorSeed = DeriveSeed(
        config.universeSeed.value,
        EntityKind::Sector,
        summary.sectorId.value,
        config.generationVersion,
        StreamCategory::SectorDensity);

    PCG32 rng(sectorSeed);
    const int32_t expectedMax = std::max(0, config.maxSystemsPerSector);
    const int32_t baseCount = static_cast<int32_t>(std::llround(density * static_cast<double>(expectedMax)));
    const int32_t jitter = rng.NextRangeInt(-1, 2);
    const int32_t systemCount = std::clamp(baseCount + (density > 0.005 ? jitter : 0), 0, expectedMax);

    summary.systems.reserve(static_cast<size_t>(systemCount));
    for (int32_t i = 0; i < systemCount; ++i)
    {
        const uint64_t slotSeed = DeriveSeed(
            sectorSeed,
            EntityKind::StarSystem,
            static_cast<uint64_t>(i + 1),
            config.generationVersion,
            StreamCategory::GalaxyLayout);
        PCG32 sRng(slotSeed);

        StarSystemStub stub;
        stub.sectorId = summary.sectorId;
        stub.sectorIndex = index;
        stub.systemId = MakeStarSystemID(config.galaxyId, summary.sectorId, static_cast<uint32_t>(i));
        stub.sectorLocalPosition = {{
            sRng.NextRangeDouble(0.05, 0.95) * sSize,
            sRng.NextRangeDouble(0.05, 0.95) * sSize,
            sRng.NextRangeDouble(0.05, 0.95) * sSize
        }};
        stub.galaxyPosition = SectorLocalToGalaxy(stub.sectorLocalPosition, index, sSize);
        stub.localDensity = EvaluateStellarDensity(config, stub.galaxyPosition);
        stub.primarySpectralHint = PickSpectralClass(sRng);
        stub.hasLatticeBeacon = sRng.NextBool(0.18 + 0.25 * stub.localDensity);
        summary.systems.push_back(stub);
    }

    return summary;
}

PlanetData StarSystemGenerator::GeneratePlanetBySlot(
    const GalaxyConfig& config,
    const StarSystemStub& stub,
    const StarData& primaryStar,
    double habitableInnerAU,
    double habitableOuterAU,
    double frostLineAU,
    double semiMajorAxisAU,
    uint32_t slotIndex)
{
    const uint64_t systemSeed = DeriveSeed(
        config.universeSeed.value,
        EntityKind::StarSystem,
        stub.systemId.value,
        config.generationVersion,
        StreamCategory::OrbitalLayout);

    const uint64_t planetSeed = DeriveSeed(
        systemSeed,
        EntityKind::Planet,
        static_cast<uint64_t>(slotIndex + 1),
        config.generationVersion,
        StreamCategory::Planet);

    PCG32 pRng(planetSeed);

    PlanetData planet;
    planet.id = PlanetID(DeriveSeed(stub.systemId.value, EntityKind::Planet, slotIndex + 1, config.generationVersion, StreamCategory::Planet));
    planet.uid = {
        config.universeSeed.value,
        config.generationVersion,
        EntityKind::Planet,
        config.galaxyId.value,
        stub.sectorId.value,
        stub.systemId.value,
        planet.id.value
    };
    const uint64_t nameSeed = DeriveSeed(
        config.universeSeed.value,
        EntityKind::StarSystem,
        stub.systemId.value,
        config.generationVersion,
        StreamCategory::Name);
    planet.name = MakeSystemName(nameSeed) + " " + RomanNumeral(slotIndex + 1);

    planet.orbit.semiMajorAxisAU = semiMajorAxisAU;
    planet.orbit.eccentricity = pRng.NextRangeDouble(0.002, 0.085);
    planet.orbit.inclinationDeg = pRng.NextRangeDouble(-3.5, 3.5);
    // Kepler's 3rd Law in AU/solar-mass/years: P_years = sqrt(a^3 / M_star)
    const double periodYears = std::sqrt((semiMajorAxisAU * semiMajorAxisAU * semiMajorAxisAU) / std::max(0.05, primaryStar.massSolar));
    planet.orbit.orbitalPeriodDays = periodYears * 365.25;
    planet.orbit.initialPhaseRad = pRng.NextRangeDouble(0.0, kTwoPi);
    planet.orbit.argumentOfPeriapsisRad = pRng.NextRangeDouble(0.0, kTwoPi);

    // Effective black-body equilibrium temperature (assuming moderate albedo ~0.28).
    const double effLum = std::max(0.0005, primaryStar.luminositySolar);
    planet.equilibriumTempK = 278.5 * std::pow(effLum, 0.25) / std::sqrt(std::max(0.05, semiMajorAxisAU));

    const bool insideHZ = (semiMajorAxisAU >= habitableInnerAU && semiMajorAxisAU <= habitableOuterAU);
    const bool beyondFrost = (semiMajorAxisAU >= frostLineAU);
    const double typeRoll = pRng.NextDouble01();

    if (beyondFrost)
    {
        if (typeRoll < 0.45) planet.archetype = PlanetArchetype::GasGiant;
        else if (typeRoll < 0.78) planet.archetype = PlanetArchetype::IceGiant;
        else if (typeRoll < 0.96) planet.archetype = PlanetArchetype::Frozen;
        else planet.archetype = PlanetArchetype::Anomalous;
    }
    else if (insideHZ)
    {
        if (typeRoll < 0.42) planet.archetype = PlanetArchetype::Rocky;
        else if (typeRoll < 0.78) planet.archetype = PlanetArchetype::Ocean;
        else if (typeRoll < 0.95) planet.archetype = PlanetArchetype::Airless;
        else planet.archetype = PlanetArchetype::Anomalous;
    }
    else if (semiMajorAxisAU < habitableInnerAU * 0.55)
    {
        if (typeRoll < 0.58) planet.archetype = PlanetArchetype::Volcanic;
        else if (typeRoll < 0.94) planet.archetype = PlanetArchetype::Airless;
        else planet.archetype = PlanetArchetype::Anomalous;
    }
    else
    {
        if (typeRoll < 0.55) planet.archetype = PlanetArchetype::Rocky;
        else if (typeRoll < 0.85) planet.archetype = PlanetArchetype::Airless;
        else if (typeRoll < 0.95) planet.archetype = PlanetArchetype::Frozen;
        else planet.archetype = PlanetArchetype::Anomalous;
    }

    switch (planet.archetype)
    {
    case PlanetArchetype::GasGiant:
        planet.massEarth = pRng.NextRangeDouble(55.0, 420.0);
        planet.radiusKm = pRng.NextRangeDouble(48000.0, 78000.0);
        planet.surfacePrimaryRgb = {0.74, 0.62, 0.46};
        planet.surfaceSecondaryRgb = {0.48, 0.34, 0.25};
        planet.resourceRichness = pRng.NextRangeDouble(0.25, 0.65);
        break;
    case PlanetArchetype::IceGiant:
        planet.massEarth = pRng.NextRangeDouble(10.0, 38.0);
        planet.radiusKm = pRng.NextRangeDouble(21000.0, 32000.0);
        planet.surfacePrimaryRgb = {0.36, 0.60, 0.78};
        planet.surfaceSecondaryRgb = {0.20, 0.38, 0.58};
        planet.resourceRichness = pRng.NextRangeDouble(0.35, 0.72);
        break;
    case PlanetArchetype::Ocean:
        planet.massEarth = pRng.NextRangeDouble(0.7, 3.2);
        planet.radiusKm = pRng.NextRangeDouble(5600.0, 9200.0);
        planet.surfacePrimaryRgb = {0.09, 0.26, 0.46};
        planet.surfaceSecondaryRgb = {0.31, 0.46, 0.33};
        planet.resourceRichness = pRng.NextRangeDouble(0.45, 0.82);
        break;
    case PlanetArchetype::Volcanic:
        planet.massEarth = pRng.NextRangeDouble(0.35, 1.8);
        planet.radiusKm = pRng.NextRangeDouble(4200.0, 7600.0);
        planet.surfacePrimaryRgb = {0.20, 0.17, 0.16};
        planet.surfaceSecondaryRgb = {0.92, 0.32, 0.08};
        planet.resourceRichness = pRng.NextRangeDouble(0.65, 0.98);
        break;
    case PlanetArchetype::Frozen:
        planet.massEarth = pRng.NextRangeDouble(0.15, 2.5);
        planet.radiusKm = pRng.NextRangeDouble(3200.0, 8400.0);
        planet.surfacePrimaryRgb = {0.72, 0.79, 0.85};
        planet.surfaceSecondaryRgb = {0.38, 0.47, 0.58};
        planet.resourceRichness = pRng.NextRangeDouble(0.30, 0.70);
        break;
    case PlanetArchetype::Airless:
        planet.massEarth = pRng.NextRangeDouble(0.06, 0.95);
        planet.radiusKm = pRng.NextRangeDouble(2100.0, 5600.0);
        planet.surfacePrimaryRgb = {0.42, 0.40, 0.38};
        planet.surfaceSecondaryRgb = {0.26, 0.25, 0.24};
        planet.resourceRichness = pRng.NextRangeDouble(0.50, 0.90);
        break;
    case PlanetArchetype::Anomalous:
        planet.massEarth = pRng.NextRangeDouble(0.5, 5.5);
        planet.radiusKm = pRng.NextRangeDouble(4500.0, 9800.0);
        planet.surfacePrimaryRgb = {0.16, 0.34, 0.36};
        planet.surfaceSecondaryRgb = {0.82, 0.56, 0.20};
        planet.resourceRichness = pRng.NextRangeDouble(0.80, 1.0);
        break;
    case PlanetArchetype::Rocky:
    default:
        planet.massEarth = pRng.NextRangeDouble(0.4, 2.8);
        planet.radiusKm = pRng.NextRangeDouble(4600.0, 8600.0);
        planet.surfacePrimaryRgb = {0.46, 0.39, 0.31};
        planet.surfaceSecondaryRgb = {0.26, 0.31, 0.24};
        planet.resourceRichness = pRng.NextRangeDouble(0.45, 0.85);
        break;
    }

    const double massKg = planet.massEarth * kEarthMassKg;
    const double radiusM = planet.radiusKm * 1000.0;
    const double volM3 = (4.0 / 3.0) * kPi * radiusM * radiusM * radiusM;
    planet.densityGcm3 = (massKg / std::max(1.0, volM3)) / 1000.0;
    planet.surfaceGravityMps2 = (kGravitationalConst * massKg) / std::max(1.0, radiusM * radiusM);
    planet.rotationPeriodHours = pRng.NextRangeDouble(7.5, 96.0);
    planet.axialTiltDeg = pRng.NextRangeDouble(0.5, 38.0);

    // Isolated Atmosphere stream so atmospheric tuning never alters orbits or moons.
    const uint64_t atmoSeed = DeriveSeed(systemSeed, EntityKind::Planet, slotIndex + 1, config.generationVersion, StreamCategory::Atmosphere);
    PCG32 aRng(atmoSeed);
    const bool canHoldAtmo = (planet.archetype != PlanetArchetype::Airless) && (planet.massEarth >= 0.22);
    if (canHoldAtmo && (planet.archetype == PlanetArchetype::GasGiant ||
                        planet.archetype == PlanetArchetype::IceGiant ||
                        planet.archetype == PlanetArchetype::Ocean ||
                        aRng.NextBool(0.68)))
    {
        planet.atmosphere.hasAtmosphere = true;
        planet.atmosphere.surfacePressureAtm = (planet.archetype == PlanetArchetype::GasGiant || planet.archetype == PlanetArchetype::IceGiant)
                                             ? aRng.NextRangeDouble(10.0, 120.0)
                                             : aRng.NextRangeDouble(0.15, 3.8);
        planet.atmosphere.scaleHeightKm = aRng.NextRangeDouble(4.5, 22.0);
        planet.atmosphere.cloudCoverage = aRng.NextRangeDouble(0.10, 0.85);
        planet.atmosphere.mieFactor = aRng.NextRangeDouble(0.05, 0.45);
        if (planet.archetype == PlanetArchetype::Volcanic)
        {
            planet.atmosphere.rayleighRgb = {0.88, 0.48, 0.22};
        }
        else if (planet.archetype == PlanetArchetype::Anomalous)
        {
            planet.atmosphere.rayleighRgb = {0.22, 0.84, 0.72};
        }
        else
        {
            planet.atmosphere.rayleighRgb = {
                aRng.NextRangeDouble(0.22, 0.48),
                aRng.NextRangeDouble(0.45, 0.72),
                aRng.NextRangeDouble(0.75, 1.0)
            };
        }
    }

    // Isolated Rings parameter using planet stream tail (part of planet visual morphology).
    const double ringChance = (planet.archetype == PlanetArchetype::GasGiant) ? 0.65
                            : (planet.archetype == PlanetArchetype::IceGiant) ? 0.42
                            : (planet.archetype == PlanetArchetype::Anomalous) ? 0.50
                            : 0.14;
    if (pRng.NextBool(ringChance))
    {
        planet.rings.hasRings = true;
        planet.rings.innerRadiusKm = planet.radiusKm * pRng.NextRangeDouble(1.35, 1.75);
        planet.rings.outerRadiusKm = planet.rings.innerRadiusKm * pRng.NextRangeDouble(1.45, 2.25);
        planet.rings.opticalDepth = pRng.NextRangeDouble(0.25, 0.85);
        planet.rings.tintRgb = {
            pRng.NextRangeDouble(0.62, 0.90),
            pRng.NextRangeDouble(0.58, 0.84),
            pRng.NextRangeDouble(0.50, 0.78)
        };
    }

    // Isolated Moon stream.
    const uint64_t moonSeed = DeriveSeed(systemSeed, EntityKind::Moon, slotIndex + 1, config.generationVersion, StreamCategory::Moon);
    PCG32 mRng(moonSeed);
    const int32_t maxMoons = (planet.archetype == PlanetArchetype::GasGiant) ? 4
                           : (planet.archetype == PlanetArchetype::IceGiant) ? 3
                           : 2;
    const int32_t moonCount = mRng.NextRangeInt(0, maxMoons);
    planet.moons.reserve(static_cast<size_t>(moonCount));
    for (int32_t m = 0; m < moonCount; ++m)
    {
        MoonData moon;
        const uint64_t singleMoonId = DeriveSeed(moonSeed, EntityKind::Moon, static_cast<uint64_t>(m + 1), config.generationVersion, StreamCategory::Moon);
        moon.id = MoonID(singleMoonId);
        moon.uid = {
            config.universeSeed.value,
            config.generationVersion,
            EntityKind::Moon,
            config.galaxyId.value,
            stub.sectorId.value,
            stub.systemId.value,
            moon.id.value
        };
        moon.name = planet.name + static_cast<char>('a' + m);
        moon.archetype = mRng.NextBool(0.55) ? PlanetArchetype::Airless : PlanetArchetype::Frozen;
        moon.radiusKm = mRng.NextRangeDouble(320.0, std::min(2650.0, planet.radiusKm * 0.28));
        moon.massEarth = std::pow(moon.radiusKm / kEarthRadiusKm, 3.0) * mRng.NextRangeDouble(0.45, 0.82);
        moon.densityGcm3 = mRng.NextRangeDouble(1.8, 4.1);
        const double orbitKm = planet.radiusKm * (3.5 + static_cast<double>(m) * 2.8 + mRng.NextRangeDouble(0.4, 1.9));
        moon.orbit.semiMajorAxisAU = KmToMeters(orbitKm) / kMetersPerAU;
        moon.orbit.eccentricity = mRng.NextRangeDouble(0.001, 0.05);
        moon.orbit.inclinationDeg = mRng.NextRangeDouble(-6.0, 6.0);
        moon.orbit.orbitalPeriodDays = mRng.NextRangeDouble(1.8, 42.0);
        moon.orbit.initialPhaseRad = mRng.NextRangeDouble(0.0, kTwoPi);
        moon.orbit.argumentOfPeriapsisRad = mRng.NextRangeDouble(0.0, kTwoPi);
        planet.moons.push_back(moon);
    }

    return planet;
}

StarSystemData StarSystemGenerator::GenerateSystem(const GalaxyConfig& config, const StarSystemStub& stub)
{
    StarSystemData sys;
    sys.universeSeed = config.universeSeed;
    sys.galaxyId = config.galaxyId;
    sys.sectorId = stub.sectorId;
    sys.sectorIndex = stub.sectorIndex;
    sys.systemId = stub.systemId;
    sys.generationVersion = config.generationVersion;
    sys.galaxyPosition = stub.galaxyPosition;
    sys.sectorLocalPosition = stub.sectorLocalPosition;
    sys.hasLatticeBeacon = stub.hasLatticeBeacon;
    sys.uid = {
        config.universeSeed.value,
        config.generationVersion,
        EntityKind::StarSystem,
        config.galaxyId.value,
        stub.sectorId.value,
        stub.systemId.value,
        stub.systemId.value
    };

    const uint64_t nameSeed = DeriveSeed(config.universeSeed.value, EntityKind::StarSystem, stub.systemId.value, config.generationVersion, StreamCategory::Name);
    sys.name = MakeSystemName(nameSeed);

    // 1. Stars (isolated Star stream).
    const uint64_t starSeed = DeriveSeed(config.universeSeed.value, EntityKind::StarSystem, stub.systemId.value, config.generationVersion, StreamCategory::Star);
    PCG32 starRng(starSeed);
    const double multRoll = starRng.NextDouble01();
    const int32_t starCount = (multRoll < 0.68) ? 1 : (multRoll < 0.92 ? 2 : 3);
    sys.stars.reserve(static_cast<size_t>(starCount));

    for (int32_t i = 0; i < starCount; ++i)
    {
        StarData star;
        const uint64_t sId = DeriveSeed(starSeed, EntityKind::Star, static_cast<uint64_t>(i + 1), config.generationVersion, StreamCategory::Star);
        star.id = StarID(sId);
        star.uid = {
            config.universeSeed.value,
            config.generationVersion,
            EntityKind::Star,
            config.galaxyId.value,
            stub.sectorId.value,
            stub.systemId.value,
            sId
        };
        star.name = sys.name + (starCount > 1 ? (std::string(" ") + static_cast<char>('A' + i)) : "");
        star.spectralClass = (i == 0) ? stub.primarySpectralHint : PickSpectralClass(starRng);
        PopulateStarPhysicals(star, starRng);
        if (i == 0)
        {
            star.localPositionMeters = {0.0, 0.0, 0.0};
        }
        else
        {
            const double sepAU = starRng.NextRangeDouble(0.08, 0.55) * static_cast<double>(i);
            const double angle = starRng.NextRangeDouble(0.0, kTwoPi);
            star.localPositionMeters = {
                std::cos(angle) * AUToMeters(sepAU),
                std::sin(angle) * AUToMeters(sepAU),
                starRng.NextRangeDouble(-0.02, 0.02) * AUToMeters(sepAU)
            };
        }
        sys.stars.push_back(star);
    }

    const StarData& primary = sys.stars.front();
    const double totalLum = std::max(0.001, primary.luminositySolar);
    sys.habitableZoneInnerAU = std::max(0.08, 0.95 * std::sqrt(totalLum));
    sys.habitableZoneOuterAU = std::max(sys.habitableZoneInnerAU * 1.4, 1.37 * std::sqrt(totalLum));
    sys.frostLineAU = std::max(0.45, 2.7 * std::sqrt(totalLum));

    // 2. Orbital Layout & Planets (isolated OrbitalLayout stream).
    const uint64_t orbitSeed = DeriveSeed(config.universeSeed.value, EntityKind::StarSystem, stub.systemId.value, config.generationVersion, StreamCategory::OrbitalLayout);
    PCG32 orbitRng(orbitSeed);
    const int32_t planetCount = orbitRng.NextRangeInt(3, 8);
    sys.planets.reserve(static_cast<size_t>(planetCount));

    double cursorAU = (starCount > 1 ? 0.85 : 0.35) * std::max(0.4, std::sqrt(totalLum));
    for (int32_t slot = 0; slot < planetCount; ++slot)
    {
        if (slot > 0)
        {
            // Titius-Bode-inspired geometric spacing with controlled eccentricity clearance.
            cursorAU *= orbitRng.NextRangeDouble(1.48, 1.92);
        }
        sys.planets.push_back(GeneratePlanetBySlot(
            config,
            stub,
            primary,
            sys.habitableZoneInnerAU,
            sys.habitableZoneOuterAU,
            sys.frostLineAU,
            cursorAU,
            static_cast<uint32_t>(slot)));
    }

    // 3. Asteroid belt (isolated Asteroid stream).
    const uint64_t asteroidSeed = DeriveSeed(config.universeSeed.value, EntityKind::StarSystem, stub.systemId.value, config.generationVersion, StreamCategory::Asteroid);
    PCG32 astRng(asteroidSeed);
    if (astRng.NextBool(0.88))
    {
        PhenomenonData belt;
        const uint64_t id = DeriveSeed(asteroidSeed, EntityKind::AsteroidBelt, 1, config.generationVersion, StreamCategory::Asteroid);
        belt.id = CelestialFeatureID(id);
        belt.uid = {config.universeSeed.value, config.generationVersion, EntityKind::AsteroidBelt, config.galaxyId.value, stub.sectorId.value, stub.systemId.value, id};
        belt.type = PhenomenonType::AsteroidBelt;
        belt.name = sys.name + " Belt";
        belt.innerRadiusAU = sys.frostLineAU * astRng.NextRangeDouble(0.78, 0.96);
        belt.outerRadiusAU = belt.innerRadiusAU * astRng.NextRangeDouble(1.18, 1.42);
        belt.thicknessMeters = AUToMeters(astRng.NextRangeDouble(0.02, 0.08));
        belt.density = astRng.NextRangeDouble(0.30, 0.85);
        belt.hazardRating = belt.density * 0.55;
        belt.sensorSignature = 0.65;
        belt.instanceCountHint = static_cast<uint32_t>(astRng.NextRangeInt(300, 1400));
        sys.phenomena.push_back(belt);
    }

    // 4. Anomalies & environmental phenomena (isolated Anomaly stream).
    const uint64_t anomalySeed = DeriveSeed(config.universeSeed.value, EntityKind::StarSystem, stub.systemId.value, config.generationVersion, StreamCategory::Anomaly);
    PCG32 anRng(anomalySeed);
    if (anRng.NextBool(0.55))
    {
        PhenomenonData comet;
        const uint64_t id = DeriveSeed(anomalySeed, EntityKind::Comet, 1, config.generationVersion, StreamCategory::Anomaly);
        comet.id = CelestialFeatureID(id);
        comet.uid = {config.universeSeed.value, config.generationVersion, EntityKind::Comet, config.galaxyId.value, stub.sectorId.value, stub.systemId.value, id};
        comet.type = PhenomenonType::Comet;
        comet.name = sys.name + " Comet";
        comet.innerRadiusAU = anRng.NextRangeDouble(0.35, 1.1);
        comet.outerRadiusAU = anRng.NextRangeDouble(8.0, 24.0);
        comet.density = 0.2;
        comet.hazardRating = 0.15;
        comet.sensorSignature = 0.72;
        sys.phenomena.push_back(comet);
    }
    if (anRng.NextBool(0.38))
    {
        PhenomenonData anomaly;
        const uint64_t id = DeriveSeed(anomalySeed, EntityKind::Anomaly, 2, config.generationVersion, StreamCategory::Anomaly);
        anomaly.id = CelestialFeatureID(id);
        anomaly.uid = {config.universeSeed.value, config.generationVersion, EntityKind::Anomaly, config.galaxyId.value, stub.sectorId.value, stub.systemId.value, id};
        anomaly.type = PhenomenonType::GravitationalAnomaly;
        anomaly.name = "Resonance Shear " + sys.name;
        anomaly.innerRadiusAU = cursorAU * 0.65;
        anomaly.outerRadiusAU = cursorAU * 0.72;
        anomaly.density = anRng.NextRangeDouble(0.4, 0.9);
        anomaly.hazardRating = anRng.NextRangeDouble(0.45, 0.92);
        anomaly.sensorSignature = anRng.NextRangeDouble(0.75, 1.0);
        anomaly.gravityAnomalyFactor = anRng.NextRangeDouble(1.4, 3.8);
        sys.phenomena.push_back(anomaly);
    }
    if (anRng.NextBool(0.42))
    {
        PhenomenonData nebula;
        const uint64_t id = DeriveSeed(anomalySeed, EntityKind::Anomaly, 3, config.generationVersion, StreamCategory::Anomaly);
        nebula.id = CelestialFeatureID(id);
        nebula.uid = {config.universeSeed.value, config.generationVersion, EntityKind::Anomaly, config.galaxyId.value, stub.sectorId.value, stub.systemId.value, id};
        nebula.type = PhenomenonType::NebulaPocket;
        nebula.name = sys.name + " Veil";
        nebula.innerRadiusAU = 0.2;
        nebula.outerRadiusAU = cursorAU * 1.4;
        nebula.density = anRng.NextRangeDouble(0.18, 0.55);
        nebula.hazardRating = 0.12;
        nebula.sensorSignature = 0.88;
        sys.phenomena.push_back(nebula);
    }

    // 5. Encounter / abandoned infrastructure (isolated Encounter stream).
    const uint64_t encSeed = DeriveSeed(config.universeSeed.value, EntityKind::StarSystem, stub.systemId.value, config.generationVersion, StreamCategory::Encounter);
    PCG32 encRng(encSeed);
    if (encRng.NextBool(0.40))
    {
        PhenomenonData derelict;
        const uint64_t id = DeriveSeed(encSeed, EntityKind::Station, 1, config.generationVersion, StreamCategory::Encounter);
        derelict.id = CelestialFeatureID(id);
        derelict.uid = {config.universeSeed.value, config.generationVersion, EntityKind::Station, config.galaxyId.value, stub.sectorId.value, stub.systemId.value, id};
        derelict.type = encRng.NextBool(0.55) ? PhenomenonType::AbandonedInfrastructure : PhenomenonType::SpaceDebris;
        derelict.name = sys.name + (derelict.type == PhenomenonType::AbandonedInfrastructure ? " Relay Wreck" : " Debris Field");
        derelict.innerRadiusAU = sys.habitableZoneInnerAU * 1.1;
        derelict.outerRadiusAU = sys.habitableZoneOuterAU * 1.25;
        derelict.hazardRating = 0.22;
        derelict.sensorSignature = 0.82;
        derelict.instanceCountHint = static_cast<uint32_t>(encRng.NextRangeInt(12, 64));
        sys.phenomena.push_back(derelict);
    }

    return sys;
}

StarSystemData StarSystemGenerator::GenerateDebugStarSystem()
{
    GalaxyConfig cfg;
    cfg.universeSeed = UniverseSeed(kDebugUniverseSeed);
    cfg.galaxyId = GalaxyID(1);
    cfg.generationVersion = kCurrentGenerationVersion;
    cfg.morphology = GalaxyMorphology::Spiral;

    const SectorGridIndex idx{120, -45, 2};
    const SectorID secId = MakeSectorID(cfg.galaxyId, idx);
    StarSystemStub stub;
    stub.sectorId = secId;
    stub.sectorIndex = idx;
    stub.systemId = SectorGenerator::MakeStarSystemID(cfg.galaxyId, secId, 0);
    stub.sectorLocalPosition = {{24.5, 18.2, 31.0}};
    stub.galaxyPosition = SectorLocalToGalaxy(stub.sectorLocalPosition, idx, cfg.sectorSizeLy);
    stub.localDensity = EvaluateStellarDensity(cfg, stub.galaxyPosition);
    stub.primarySpectralHint = SpectralClass::G;
    stub.hasLatticeBeacon = true;

    return GenerateSystem(cfg, stub);
}

uint64_t StarSystemGenerator::ComputeSystemDigest(const StarSystemData& sys)
{
    Fnv1a64 d;
    d.UpdateUInt64(sys.universeSeed.value);
    d.UpdateUInt64(sys.galaxyId.value);
    d.UpdateUInt64(sys.sectorId.value);
    d.UpdateUInt64(sys.systemId.value);
    d.UpdateUInt32(sys.generationVersion);
    d.UpdateString(sys.name);
    d.UpdateDouble(sys.galaxyPosition.value.x);
    d.UpdateDouble(sys.galaxyPosition.value.y);
    d.UpdateDouble(sys.galaxyPosition.value.z);
    d.UpdateDouble(sys.habitableZoneInnerAU);
    d.UpdateDouble(sys.habitableZoneOuterAU);
    d.UpdateDouble(sys.frostLineAU);
    d.UpdateBool(sys.hasLatticeBeacon);
    d.UpdateBool(sys.beaconActivated);

    d.UpdateUInt64(static_cast<uint64_t>(sys.stars.size()));
    for (const auto& s : sys.stars)
    {
        d.UpdateUInt64(s.id.value);
        d.UpdateString(s.name);
        d.UpdateUInt32(static_cast<uint32_t>(s.spectralClass));
        d.UpdateDouble(s.massSolar);
        d.UpdateDouble(s.radiusSolar);
        d.UpdateDouble(s.temperatureK);
        d.UpdateDouble(s.luminositySolar);
        d.UpdateDouble(s.ageGyr);
        UpdateDigestColor(d, s.colorRGB);
        d.UpdateDouble(s.localPositionMeters.x);
        d.UpdateDouble(s.localPositionMeters.y);
        d.UpdateDouble(s.localPositionMeters.z);
        d.UpdateDouble(s.muM3PerS2);
    }

    d.UpdateUInt64(static_cast<uint64_t>(sys.planets.size()));
    for (const auto& p : sys.planets)
    {
        d.UpdateUInt64(p.id.value);
        d.UpdateString(p.name);
        d.UpdateUInt32(static_cast<uint32_t>(p.archetype));
        UpdateDigestOrbital(d, p.orbit);
        d.UpdateDouble(p.massEarth);
        d.UpdateDouble(p.radiusKm);
        d.UpdateDouble(p.surfaceGravityMps2);
        d.UpdateDouble(p.equilibriumTempK);
        d.UpdateBool(p.atmosphere.hasAtmosphere);
        d.UpdateDouble(p.atmosphere.surfacePressureAtm);
        d.UpdateBool(p.rings.hasRings);
        d.UpdateDouble(p.rings.outerRadiusKm);
        d.UpdateBool(p.destroyed);
        d.UpdateBool(p.scanned);
        d.UpdateUInt64(static_cast<uint64_t>(p.moons.size()));
        for (const auto& m : p.moons)
        {
            d.UpdateUInt64(m.id.value);
            d.UpdateString(m.name);
            d.UpdateDouble(m.radiusKm);
            UpdateDigestOrbital(d, m.orbit);
            d.UpdateBool(m.destroyed);
        }
    }

    d.UpdateUInt64(static_cast<uint64_t>(sys.phenomena.size()));
    for (const auto& ph : sys.phenomena)
    {
        d.UpdateUInt64(ph.id.value);
        d.UpdateUInt32(static_cast<uint32_t>(ph.type));
        d.UpdateString(ph.name);
        d.UpdateDouble(ph.innerRadiusAU);
        d.UpdateDouble(ph.outerRadiusAU);
        d.UpdateDouble(ph.hazardRating);
        d.UpdateUInt32(ph.instanceCountHint);
        d.UpdateBool(ph.clearedOrDepleted);
        d.UpdateBool(ph.activated);
    }

    return d.Digest();
}

namespace
{

void UpdateQuantizedDouble(Fnv1a64& d, double v)
{
    if (!std::isfinite(v))
    {
        d.UpdateUInt64(0xFFFFFFFFFFFFFFFFULL);
        return;
    }
    if (std::fabs(v) < 1e-12)
    {
        d.UpdateInt32(0);
        d.UpdateUInt64(0);
        return;
    }
    if (std::fabs(v) <= 1.0e9)
    {
        const double scaled = Clamp(v * 1.0e6, -9.0e15, 9.0e15);
        d.UpdateInt32(1);
        d.UpdateUInt64(static_cast<uint64_t>(std::llround(scaled)));
        return;
    }
    int exp2 = 0;
    const double mant = std::frexp(v, &exp2);
    d.UpdateInt32(static_cast<int32_t>(exp2));
    d.UpdateUInt64(static_cast<uint64_t>(std::llround(mant * 1.0e6)));
}

void UpdateQuantizedOrbital(Fnv1a64& d, const OrbitalElements& o)
{
    UpdateQuantizedDouble(d, o.semiMajorAxisAU);
    UpdateQuantizedDouble(d, o.eccentricity);
    UpdateQuantizedDouble(d, o.inclinationDeg);
    UpdateQuantizedDouble(d, o.orbitalPeriodDays);
    UpdateQuantizedDouble(d, o.initialPhaseRad);
    UpdateQuantizedDouble(d, o.argumentOfPeriapsisRad);
}

void UpdateQuantizedColor(Fnv1a64& d, const ColorRGB& c)
{
    UpdateQuantizedDouble(d, c.r);
    UpdateQuantizedDouble(d, c.g);
    UpdateQuantizedDouble(d, c.b);
}

} // namespace

uint64_t StarSystemGenerator::ComputeCanonicalStructuralDigest(const StarSystemData& sys)
{
    Fnv1a64 d;
    d.UpdateUInt64(sys.universeSeed.value);
    d.UpdateUInt64(sys.galaxyId.value);
    d.UpdateUInt64(sys.sectorId.value);
    d.UpdateUInt64(sys.systemId.value);
    d.UpdateUInt32(sys.generationVersion);
    d.UpdateString(sys.name);
    UpdateQuantizedDouble(d, sys.galaxyPosition.value.x);
    UpdateQuantizedDouble(d, sys.galaxyPosition.value.y);
    UpdateQuantizedDouble(d, sys.galaxyPosition.value.z);
    UpdateQuantizedDouble(d, sys.habitableZoneInnerAU);
    UpdateQuantizedDouble(d, sys.habitableZoneOuterAU);
    UpdateQuantizedDouble(d, sys.frostLineAU);
    d.UpdateBool(sys.hasLatticeBeacon);
    d.UpdateBool(sys.beaconActivated);

    d.UpdateUInt64(static_cast<uint64_t>(sys.stars.size()));
    for (const auto& s : sys.stars)
    {
        d.UpdateUInt64(s.id.value);
        d.UpdateString(s.name);
        d.UpdateUInt32(static_cast<uint32_t>(s.spectralClass));
        UpdateQuantizedDouble(d, s.massSolar);
        UpdateQuantizedDouble(d, s.radiusSolar);
        UpdateQuantizedDouble(d, s.temperatureK);
        UpdateQuantizedDouble(d, s.luminositySolar);
        UpdateQuantizedDouble(d, s.ageGyr);
        UpdateQuantizedColor(d, s.colorRGB);
        UpdateQuantizedDouble(d, s.localPositionMeters.x);
        UpdateQuantizedDouble(d, s.localPositionMeters.y);
        UpdateQuantizedDouble(d, s.localPositionMeters.z);
        UpdateQuantizedDouble(d, s.muM3PerS2);
    }

    d.UpdateUInt64(static_cast<uint64_t>(sys.planets.size()));
    for (const auto& p : sys.planets)
    {
        d.UpdateUInt64(p.id.value);
        d.UpdateString(p.name);
        d.UpdateUInt32(static_cast<uint32_t>(p.archetype));
        UpdateQuantizedOrbital(d, p.orbit);
        UpdateQuantizedDouble(d, p.massEarth);
        UpdateQuantizedDouble(d, p.radiusKm);
        UpdateQuantizedDouble(d, p.surfaceGravityMps2);
        UpdateQuantizedDouble(d, p.equilibriumTempK);
        d.UpdateBool(p.atmosphere.hasAtmosphere);
        UpdateQuantizedDouble(d, p.atmosphere.surfacePressureAtm);
        d.UpdateBool(p.rings.hasRings);
        UpdateQuantizedDouble(d, p.rings.outerRadiusKm);
        d.UpdateBool(p.destroyed);
        d.UpdateBool(p.scanned);
        d.UpdateUInt64(static_cast<uint64_t>(p.moons.size()));
        for (const auto& m : p.moons)
        {
            d.UpdateUInt64(m.id.value);
            d.UpdateString(m.name);
            UpdateQuantizedDouble(d, m.radiusKm);
            UpdateQuantizedOrbital(d, m.orbit);
            d.UpdateBool(m.destroyed);
        }
    }

    d.UpdateUInt64(static_cast<uint64_t>(sys.phenomena.size()));
    for (const auto& ph : sys.phenomena)
    {
        d.UpdateUInt64(ph.id.value);
        d.UpdateUInt32(static_cast<uint32_t>(ph.type));
        d.UpdateString(ph.name);
        UpdateQuantizedDouble(d, ph.innerRadiusAU);
        UpdateQuantizedDouble(d, ph.outerRadiusAU);
        UpdateQuantizedDouble(d, ph.hazardRating);
        d.UpdateUInt32(ph.instanceCountHint);
        d.UpdateBool(ph.clearedOrDepleted);
        d.UpdateBool(ph.activated);
    }

    return d.Digest();
}

SystemCoordMeters StarSystemGenerator::EvaluatePlanetPositionMeters(const PlanetData& planet, double timeSec)
{
    const double periodSec = std::max(1.0, planet.orbit.orbitalPeriodDays * 86400.0);
    const double meanAnomaly = std::fmod(planet.orbit.initialPhaseRad + kTwoPi * (timeSec / periodSec), kTwoPi);

    // 4-iteration Newton-Raphson solver for Kepler's equation M = E - e*sin(E).
    const double e = Clamp(planet.orbit.eccentricity, 0.0, 0.95);
    double E = meanAnomaly;
    for (int i = 0; i < 4; ++i)
    {
        E -= (E - e * std::sin(E) - meanAnomaly) / (1.0 - e * std::cos(E));
    }

    const double aMeters = AUToMeters(planet.orbit.semiMajorAxisAU);
    const double xOrb = aMeters * (std::cos(E) - e);
    const double yOrb = aMeters * std::sqrt(1.0 - e * e) * std::sin(E);

    const double cosW = std::cos(planet.orbit.argumentOfPeriapsisRad);
    const double sinW = std::sin(planet.orbit.argumentOfPeriapsisRad);
    const double xRot = xOrb * cosW - yOrb * sinW;
    const double yRot = xOrb * sinW + yOrb * cosW;

    const double incRad = planet.orbit.inclinationDeg * (kPi / 180.0);
    return {{xRot, yRot * std::cos(incRad), yRot * std::sin(incRad)}};
}

} // namespace SpacewarCore
