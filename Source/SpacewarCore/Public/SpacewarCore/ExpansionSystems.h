// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/CoreTypes.h"
#include "SpacewarCore/ExplorationNarrative.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCore/UniverseTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SpacewarCore
{

// ============================================================================
// 1. Multi-Galaxy Universe Catalog (Issue #13)
// ============================================================================

struct GalaxyCatalogEntry
{
    int32_t catalogIndex = 0;
    GalaxyID galaxyId{1};
    std::string name;
    std::string morphologyLabel;
    std::string description;
    GalaxyConfig config{};
    UniverseCoordLy universeOriginLy{};
    double intergalacticDistanceMly = 0.0;
    SectorGridIndex relayEntrySector{};
    double relayFuelMultiplier = 1.0;
};

class SPACEWARCORE_API MultiGalaxyCatalog
{
public:
    static constexpr int32_t kDefaultGalaxyCount = 5;

    static std::vector<GalaxyCatalogEntry> BuildCatalog(
        UniverseSeed universeSeed = UniverseSeed(kDebugUniverseSeed),
        uint32_t generationVersion = kCurrentGenerationVersion);

    static const GalaxyCatalogEntry* FindByGalaxyId(
        const std::vector<GalaxyCatalogEntry>& catalog,
        GalaxyID id);

    static std::string MorphologyToLabel(GalaxyMorphology morphology);

    // Deterministically generates the canonical arrival star system for a galaxy's
    // intergalactic relay entry sector (returns Dorvi-293 for default seed Galaxy 1).
    static StarSystemData GenerateRelayEntrySystem(const GalaxyCatalogEntry& entry);

    static uint64_t ComputeCatalogDigest(const std::vector<GalaxyCatalogEntry>& catalog);
};

// ============================================================================
// 2. Spacecraft Class Registry (Issue #14)
// ============================================================================

enum class ShipClassId : uint32_t
{
    ClassII_DartInterceptor = 0,
    ClassIV_KestrelSurveyCutter = 1,
    ClassVI_BulwarkHeavySalvager = 2
};

struct ShipClassSpec
{
    ShipClassId id = ShipClassId::ClassIV_KestrelSurveyCutter;
    std::string classCode;
    std::string displayName;
    std::string roleSummary;
    FlightConfig flightConfig{};
    double baseReactorOutputKw = 120.0;
    int32_t maxSpareParts = 48;
    double maxPropellantKg = 6500.0;
    double shieldQuadrantCapacity = 100.0;
    double jumpRangeMultiplier = 1.0;
    double hullMassKg = 42000.0;
};

class SPACEWARCORE_API ShipClassRegistry
{
public:
    static constexpr int32_t kShipClassCount = 3;

    static ShipClassSpec GetSpec(ShipClassId id);
    static std::vector<ShipClassSpec> GetAllSpecs();
    static ShipClassId CycleClass(ShipClassId current, int32_t delta = 1);
};

// ============================================================================
// 3. Environmental Hazard Simulator (Issue #15)
// ============================================================================

struct HazardExposure
{
    bool bInPulsarRadiationCone = false;
    bool bInResonanceShear = false;
    bool bInAsteroidBelt = false;
    bool bInRadiationOrDebrisHazard = false;

    double thermalLoadWatts = 0.0;
    double shieldDrainPerSec = 0.0;
    double sensorInterferenceFactor = 0.0;   // [0..0.85] fractional sensor range reduction
    double tidalPerturbationAccelMps2 = 0.0;
    Vec3d tidalPerturbationVecMps2{};
    double debrisImpactRisk = 0.0;           // [0..1]
    double hullMicroDamagePerSec = 0.0;      // [0..1] normalized hull integrity loss/sec
    double overallSeverity = 0.0;            // [0..1]
    std::string primaryHazardName;
    std::string warningSummary;
};

class SPACEWARCORE_API EnvironmentalHazardSimulator
{
public:
    static Vec3d ComputePhenomenonAnchorMeters(const PhenomenonData& phenomenon);

    static HazardExposure Evaluate(
        const StarSystemData& system,
        const SystemCoordMeters& shipPos,
        const Vec3d& shipVelMps,
        double simTimeSec = 0.0);

    static double ComputeEffectiveSensorMultiplier(
        double baseSensorMultiplier,
        const HazardExposure& exposure);
};

// ============================================================================
// 4. Planetary Surface Biome & Low-Orbit Survey (Issue #16)
// ============================================================================

enum class BiomeType : uint32_t
{
    BasaltHighlands = 0,
    SilicateRegolith = 1,
    CryoGlacier = 2,
    PelagicOcean = 3,
    TidalArchipelago = 4,
    MagmaRift = 5,
    SulfurCaldera = 6,
    AmmoniaCloudDeck = 7,
    SupercriticalCoreBand = 8,
    CrystallineAnomalyShelf = 9,
    PolarIceCap = 10
};

struct SurfaceRegionData
{
    int32_t regionIndex = 0;
    std::string regionName;
    BiomeType biome = BiomeType::SilicateRegolith;
    std::string biomeLabel;
    double latitudeMinDeg = -90.0;
    double latitudeMaxDeg = 90.0;
    double surfaceTempK = 288.0;
    double mineralYieldIndex = 0.5;
    double scienceValue = 100.0;
    double hazardLevel = 0.1;
};

struct PlanetaryBiomeSurvey
{
    EntityUID planetUid{};
    std::string planetName;
    PlanetArchetype archetype = PlanetArchetype::Rocky;
    double planetRadiusKm = 6371.0;
    double lowOrbitAltitudeKm = 250.0;
    double entryHazardAltitudeKm = 100.0;
    bool bHasAtmosphere = false;
    bool bLandableSurface = true;
    double totalScienceYield = 0.0;
    double averageMineralYield = 0.0;
    std::vector<SurfaceRegionData> regions;
    uint64_t surveyDigest = 0;
};

class SPACEWARCORE_API PlanetarySurfaceSurveyor
{
public:
    static PlanetaryBiomeSurvey GenerateSurvey(const PlanetData& planet);
    static std::string BiomeToLabel(BiomeType biome);
    static bool IsInSafeLowOrbitWindow(const PlanetaryBiomeSurvey& survey, double altitudeKm);
    static double ComputeEntryThermalLoadWatts(
        const PlanetaryBiomeSurvey& survey,
        double altitudeKm,
        double speedMps);
};

// ============================================================================
// 5. Act II Narrative ("The Meridian Rift") & Procedural Encounters (Issue #15)
// ============================================================================

enum class ProceduralEncounterType : uint32_t
{
    DistressBeacon = 0,
    FriendlySurveyConvoy = 1,
    DerelictSalvage = 2,
    ShearAnomaly = 3
};

struct ProceduralEncounterRecord
{
    uint64_t encounterId = 0;
    ProceduralEncounterType type = ProceduralEncounterType::DistressBeacon;
    std::string title;
    std::string radioHailText;
    SystemCoordMeters positionMeters{};
    int32_t rewardCredits = 100;
    bool bResolved = false;
};

class SPACEWARCORE_API ActTwoCampaignEngine
{
public:
    static constexpr const char* kStageDockWaystation = "ACT2_DOCK_WAYSTATION";
    static constexpr const char* kStageSurveyBiomes = "ACT2_SURVEY_PLANET_BIOMES";
    static constexpr const char* kStageEscortConvoy = "ACT2_ESCORT_CONVOY";
    static constexpr const char* kStageIntergalacticRelay = "ACT2_INTERGALACTIC_RELAY";

    static constexpr const char* kFlagDockedWaystation = "act2_docked_waystation";
    static constexpr const char* kFlagBiomeSurveyComplete = "act2_biome_survey_complete";
    static constexpr const char* kFlagConvoyEscorted = "act2_convoy_escorted";
    static constexpr const char* kFlagIntergalacticJump = "act2_intergalactic_jump";

    ActTwoCampaignEngine();

    void InitializeActTwoCampaign();

    const MissionState& GetCampaign() const { return campaign_; }
    const MissionStage* GetCurrentStage() const;
    bool IsStageCompleted(const std::string& stageId) const;
    int32_t GetCompletedStageCount() const;

    void RecordWaystationDocked(SaveArchive& archive);
    void RecordBiomeSurveyCompleted(const std::string& planetName, SaveArchive& archive);
    void RecordConvoyEscorted(SaveArchive& archive);
    void RecordIntergalacticRelayJump(GalaxyID destinationGalaxyId, SaveArchive& archive);

    void EvaluateProgress(SaveArchive& archive);

    static std::vector<ProceduralEncounterRecord> GenerateSystemEncounters(
        const StarSystemData& system,
        uint64_t universeSeed);

private:
    void MarkStageComplete(const std::string& stageId);

    MissionState campaign_{};
};

} // namespace SpacewarCore
