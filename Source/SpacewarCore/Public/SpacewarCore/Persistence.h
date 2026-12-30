// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarCore/ShipSystems.h"
#include "SpacewarCore/UniverseTypes.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace SpacewarCore
{

constexpr uint32_t kCurrentSaveFormatVersion = 1;

enum class DiscoveryState : uint32_t
{
    Undiscovered = 0,
    Discovered = 1,
    Scanned = 2,
    StoryRelevant = 3,
    PlayerModified = 4
};

enum class EntityDeltaKind : uint32_t
{
    Destroyed = 0,
    Repaired = 1,
    ResourceDepleted = 2,
    BeaconActivated = 3,
    Scanned = 4,
    CustomProperty = 5
};

struct EntityDelta
{
    EntityUID entityUid{};
    EntityDeltaKind kind = EntityDeltaKind::Destroyed;
    uint64_t timestampSec = 0;
    double numericValue = 0.0;
    std::string payload;
};

struct SavedComponentState
{
    uint64_t componentId = 0;
    double health = 1.0;
    int32_t priority = 3;
    bool bIsolated = false;
    bool bDiagnosed = false;
};

// Delta-based persistence archive: never serializes the entire procedural universe.
// Stores seed + generation version + player/ship state + entity modification deltas.
struct SaveArchive
{
    uint32_t formatVersion = kCurrentSaveFormatVersion;
    uint64_t universeSeed = kDebugUniverseSeed;
    uint32_t generationVersion = kCurrentGenerationVersion;
    uint64_t playerGalaxyId = 1;
    SectorGridIndex playerSector{};
    uint64_t playerSystemId = 0;
    FlightState flightState{};
    int32_t sparePartsInventory = 48;
    double hullTemperatureK = 295.0;
    double oxygenLevel = 1.0;
    double shieldCharge = 1.0;
    std::vector<SavedComponentState> shipComponents;
    std::map<std::string, DiscoveryState> discoveries;
    std::vector<EntityDelta> entityDeltas;
    std::map<std::string, std::string> missionFlags;
};

class SPACEWARCORE_API PersistenceManager
{
public:
    static SaveArchive CaptureState(
        const StarSystemData& activeSystem,
        const FlightState& flightState,
        const ShipSystemsManager& shipSystems,
        int32_t spareParts);

    static void RestoreShipState(
        const SaveArchive& archive,
        FlightState& outFlightState,
        ShipSystemsManager& outShipSystems,
        int32_t& outSpareParts);

    static void ApplyDeltasToSystem(StarSystemData& system, const SaveArchive& archive);

    static std::string SerializeToString(const SaveArchive& archive);
    static bool DeserializeFromString(const std::string& data, SaveArchive& outArchive, std::string& outError);
    static bool MigrateArchiveIfNeeded(SaveArchive& archive);
};

} // namespace SpacewarCore
