// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/CoreTypes.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCore/ShipSystems.h"
#include "SpacewarCore/UniverseTypes.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace SpacewarCore
{

struct SignalSignature
{
    EntityUID uid{};
    std::string name;
    EntityKind kind = EntityKind::Anomaly;
    SystemCoordMeters position{};
    double signalStrength = 1.0;  // Base detectability multiplier [0..2]
    double scanProgress = 0.0;    // [0..1]
    DiscoveryState state = DiscoveryState::Undiscovered;
    bool bStoryRelevant = false;
    int32_t explorationDataValue = 25;
};

struct MissionStage
{
    std::string id;
    std::string title;
    std::string objectiveText;
    bool bCompleted = false;
};

struct MissionState
{
    std::string campaignId;
    std::string title;
    std::vector<MissionStage> stages;
    size_t activeStageIndex = 0;
    bool bCompleted = false;
};

// Exploration scanner and discovery database (Phase 6).
// Detection & scan rate scale directly with ShipSystemsManager::GetSensorRangeMultiplier().
class SPACEWARCORE_API ExplorationManager
{
public:
    static constexpr double kBaseSensorRangeMeters = 2.5e11; // ~1.67 AU nominal passive sweep

    void PopulateFromStarSystem(const StarSystemData& system, uint64_t universeSeed);

    int32_t UpdatePassiveSensors(const SystemCoordMeters& shipPos, double sensorRangeMultiplier);
    bool StepActiveScan(
        const EntityUID& targetUid,
        const SystemCoordMeters& shipPos,
        double sensorRangeMultiplier,
        double dtSeconds);

    const std::vector<SignalSignature>& GetSignals() const { return signals_; }
    SignalSignature* FindSignal(const EntityUID& uid);
    const SignalSignature* FindSignal(const EntityUID& uid) const;
    const SignalSignature* FindSignalByNameContains(const std::string& substr) const;
    int32_t GetExplorationDataCredits() const { return explorationDataCredits_; }
    int32_t GetDiscoveredCount() const;
    int32_t GetScannedCount() const;

    void SyncToArchive(SaveArchive& archive) const;
    void RestoreFromArchive(const SaveArchive& archive);

private:
    std::vector<SignalSignature> signals_;
    int32_t explorationDataCredits_ = 0;
};

// Original Space War Act I narrative progression engine (Phase 6).
// Authored story state integrates with ExplorationManager discoveries, ShipSystems condition,
// and SaveArchive missionFlags for persistent branching decisions.
class SPACEWARCORE_API NarrativeEngine
{
public:
    NarrativeEngine();

    void InitializeActOneCampaign();

    const MissionState& GetActiveCampaign() const { return campaign_; }
    const MissionStage* GetCurrentStage() const;
    bool IsStageCompleted(const std::string& stageId) const;

    // Evaluates stage completion predicates and advances the campaign cleanly.
    void EvaluateProgress(
        const ExplorationManager& exploration,
        const ShipSystemsManager& shipSystems,
        SaveArchive& archive);

    void RecordBranchDecision(
        const std::string& flagKey,
        const std::string& flagValue,
        SaveArchive& archive);

    std::string GetDecision(const std::string& flagKey, const SaveArchive& archive) const;

private:
    void MarkStageComplete(const std::string& stageId);

    MissionState campaign_{};
};

} // namespace SpacewarCore
