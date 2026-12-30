// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/CoreTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SpacewarCore
{

enum class GalaxyMorphology : uint32_t
{
    Spiral = 0,
    BarredSpiral = 1,
    Elliptical = 2,
    Irregular = 3,
    DenseCluster = 4
};

enum class SpectralClass : uint32_t
{
    O = 0,
    B = 1,
    A = 2,
    F = 3,
    G = 4,
    K = 5,
    M = 6,
    NeutronStar = 7,
    Pulsar = 8,
    BlackHole = 9
};

enum class PlanetArchetype : uint32_t
{
    Rocky = 0,
    GasGiant = 1,
    IceGiant = 2,
    Airless = 3,
    Frozen = 4,
    Volcanic = 5,
    Ocean = 6,
    Anomalous = 7
};

enum class PhenomenonType : uint32_t
{
    AsteroidBelt = 0,
    Comet = 1,
    NebulaPocket = 2,
    RadiationBelt = 3,
    GravitationalAnomaly = 4,
    AbandonedInfrastructure = 5,
    SpaceDebris = 6
};

struct GalaxyConfig
{
    UniverseSeed universeSeed{kDebugUniverseSeed};
    GalaxyID galaxyId{1};
    uint32_t generationVersion = kCurrentGenerationVersion;
    GalaxyMorphology morphology = GalaxyMorphology::Spiral;
    double radiusLy = 50000.0;
    double diskThicknessLy = 1200.0;
    double bulgeRadiusLy = 8500.0;
    double sectorSizeLy = kDefaultSectorSizeLy;
    double baseStarDensity = 0.08; // Expected systems factor per sector peak.
    double centralDensityMultiplier = 4.5;
    int32_t spiralArmCount = 4;
    double armPitchDeg = 18.0;
    double armWidthRad = 0.38;
    int32_t maxSystemsPerSector = 24;
};

struct OrbitalElements
{
    double semiMajorAxisAU = 1.0;
    double eccentricity = 0.0;
    double inclinationDeg = 0.0;
    double orbitalPeriodDays = 365.25;
    double initialPhaseRad = 0.0;
    double argumentOfPeriapsisRad = 0.0;
};

struct StarData
{
    EntityUID uid{};
    StarID id{};
    std::string name;
    SpectralClass spectralClass = SpectralClass::G;
    double massSolar = 1.0;
    double radiusSolar = 1.0;
    double temperatureK = 5778.0;
    double luminositySolar = 1.0;
    double ageGyr = 4.6;
    ColorRGB colorRGB{1.0, 0.96, 0.90};
    Vec3d localPositionMeters{};
    double muM3PerS2 = 1.3271244e20;
};

struct AtmosphereData
{
    bool hasAtmosphere = false;
    double surfacePressureAtm = 0.0;
    double scaleHeightKm = 0.0;
    double cloudCoverage = 0.0;
    ColorRGB rayleighRgb{0.3, 0.55, 1.0};
    double mieFactor = 0.0;
};

struct RingData
{
    bool hasRings = false;
    double innerRadiusKm = 0.0;
    double outerRadiusKm = 0.0;
    double opticalDepth = 0.0;
    ColorRGB tintRgb{0.82, 0.78, 0.72};
};

struct MoonData
{
    EntityUID uid{};
    MoonID id{};
    std::string name;
    PlanetArchetype archetype = PlanetArchetype::Airless;
    double massEarth = 0.01;
    double radiusKm = 1500.0;
    double densityGcm3 = 3.3;
    OrbitalElements orbit{};
    bool destroyed = false;
};

struct PlanetData
{
    EntityUID uid{};
    PlanetID id{};
    std::string name;
    PlanetArchetype archetype = PlanetArchetype::Rocky;
    OrbitalElements orbit{};
    double massEarth = 1.0;
    double radiusKm = 6371.0;
    double densityGcm3 = 5.51;
    double surfaceGravityMps2 = 9.81;
    double rotationPeriodHours = 24.0;
    double axialTiltDeg = 23.4;
    double equilibriumTempK = 288.0;
    double resourceRichness = 0.5;
    AtmosphereData atmosphere{};
    RingData rings{};
    ColorRGB surfacePrimaryRgb{0.42, 0.48, 0.55};
    ColorRGB surfaceSecondaryRgb{0.25, 0.30, 0.34};
    std::vector<MoonData> moons;
    bool destroyed = false;
    bool scanned = false;
};

struct PhenomenonData
{
    EntityUID uid{};
    CelestialFeatureID id{};
    PhenomenonType type = PhenomenonType::AsteroidBelt;
    std::string name;
    double innerRadiusAU = 0.0;
    double outerRadiusAU = 0.0;
    double thicknessMeters = 0.0;
    double density = 0.0;
    double hazardRating = 0.0;     // [0..1]
    double sensorSignature = 0.0;  // [0..1]
    double gravityAnomalyFactor = 0.0;
    uint32_t instanceCountHint = 0;
    bool clearedOrDepleted = false;
    bool activated = false;
};

struct StarSystemStub
{
    StarSystemID systemId{};
    SectorID sectorId{};
    SectorGridIndex sectorIndex{};
    GalaxyCoordLy galaxyPosition{};
    SectorCoordLy sectorLocalPosition{};
    SpectralClass primarySpectralHint = SpectralClass::G;
    double localDensity = 0.0;
    bool hasLatticeBeacon = false;
};

struct SectorSummary
{
    GalaxyID galaxyId{};
    SectorID sectorId{};
    SectorGridIndex index{};
    uint32_t generationVersion = kCurrentGenerationVersion;
    double sampledPeakDensity = 0.0;
    std::vector<StarSystemStub> systems;
};

struct StarSystemData
{
    EntityUID uid{};
    UniverseSeed universeSeed{kDebugUniverseSeed};
    GalaxyID galaxyId{1};
    SectorID sectorId{};
    SectorGridIndex sectorIndex{};
    StarSystemID systemId{};
    uint32_t generationVersion = kCurrentGenerationVersion;
    std::string name;
    GalaxyCoordLy galaxyPosition{};
    SectorCoordLy sectorLocalPosition{};
    double habitableZoneInnerAU = 0.95;
    double habitableZoneOuterAU = 1.37;
    double frostLineAU = 2.7;
    bool hasLatticeBeacon = false;
    bool beaconActivated = false;
    std::vector<StarData> stars;
    std::vector<PlanetData> planets;
    std::vector<PhenomenonData> phenomena;
};

} // namespace SpacewarCore
