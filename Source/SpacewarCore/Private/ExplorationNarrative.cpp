// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/ExplorationNarrative.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/UniverseGenerator.h"

#include <algorithm>
#include <cmath>

namespace SpacewarCore
{

void ExplorationManager::PopulateFromStarSystem(const StarSystemData& system, uint64_t universeSeed)
{
    signals_.clear();
    explorationDataCredits_ = 0;

    // 1. Register primary & companion stars.
    for (const auto& s : system.stars)
    {
        SignalSignature sig;
        sig.uid = s.uid;
        sig.name = s.name;
        sig.kind = EntityKind::Star;
        sig.position = {{s.localPositionMeters.x, s.localPositionMeters.y, s.localPositionMeters.z}};
        sig.signalStrength = 2.0;
        sig.state = DiscoveryState::Undiscovered;
        sig.bStoryRelevant = false;
        sig.explorationDataValue = 40;
        signals_.push_back(sig);
    }

    // 2. Register planets.
    for (const auto& p : system.planets)
    {
        SignalSignature sig;
        sig.uid = p.uid;
        sig.name = p.name;
        sig.kind = EntityKind::Planet;
        sig.position = StarSystemGenerator::EvaluatePlanetPositionMeters(p, 0.0);
        sig.signalStrength = (p.archetype == PlanetArchetype::Anomalous) ? 1.5 : 1.0;
        sig.state = p.scanned ? DiscoveryState::Scanned : DiscoveryState::Undiscovered;
        sig.scanProgress = p.scanned ? 1.0 : 0.0;
        sig.bStoryRelevant = (p.archetype == PlanetArchetype::Anomalous);
        sig.explorationDataValue = (p.archetype == PlanetArchetype::Anomalous) ? 120 : 60;
        signals_.push_back(sig);
    }

    // 3. Register phenomena.
    for (const auto& ph : system.phenomena)
    {
        SignalSignature sig;
        sig.uid = ph.uid;
        sig.name = ph.name;
        sig.kind = (ph.type == PhenomenonType::AsteroidBelt) ? EntityKind::AsteroidBelt
                 : (ph.type == PhenomenonType::Comet) ? EntityKind::Comet
                 : (ph.type == PhenomenonType::AbandonedInfrastructure) ? EntityKind::Station
                 : EntityKind::Anomaly;
        const double midDistM = AUToMeters(0.5 * (ph.innerRadiusAU + ph.outerRadiusAU));
        sig.position = {{midDistM, 0.0, 0.0}};
        sig.signalStrength = std::max(0.4, ph.sensorSignature);
        sig.state = DiscoveryState::Undiscovered;
        sig.bStoryRelevant = (ph.type == PhenomenonType::GravitationalAnomaly);
        sig.explorationDataValue = 85;
        signals_.push_back(sig);
    }

    // 4. Register lore-consistent Tidal Lattice Beacon if present in this system.
    if (system.hasLatticeBeacon)
    {
        const uint64_t encSeed = DeriveSeed(universeSeed, EntityKind::Station, system.systemId.value, system.generationVersion, StreamCategory::Encounter);
        PCG32 rng(encSeed);
        const double angle = rng.NextRangeDouble(0.0, kTwoPi);
        const double distM = AUToMeters(std::max(0.8, system.habitableZoneOuterAU * 1.15));

        SignalSignature beacon;
        beacon.uid = {
            universeSeed,
            system.generationVersion,
            EntityKind::Station,
            system.galaxyId.value,
            system.sectorId.value,
            system.systemId.value,
            DeriveSeed(encSeed, EntityKind::Station, 9001, system.generationVersion, StreamCategory::Encounter)
        };
        beacon.name = system.name + " Tidal Lattice Beacon";
        beacon.kind = EntityKind::Station;
        beacon.position = {{std::cos(angle) * distM, std::sin(angle) * distM, 0.0}};
        beacon.signalStrength = 1.65;
        beacon.state = system.beaconActivated ? DiscoveryState::PlayerModified : DiscoveryState::Undiscovered;
        beacon.scanProgress = system.beaconActivated ? 1.0 : 0.0;
        beacon.bStoryRelevant = true;
        beacon.explorationDataValue = 250;
        signals_.push_back(beacon);
    }
}

SignalSignature* ExplorationManager::FindSignal(const EntityUID& uid)
{
    for (auto& s : signals_)
    {
        if (s.uid == uid) return &s;
    }
    return nullptr;
}

const SignalSignature* ExplorationManager::FindSignal(const EntityUID& uid) const
{
    for (const auto& s : signals_)
    {
        if (s.uid == uid) return &s;
    }
    return nullptr;
}

const SignalSignature* ExplorationManager::FindSignalByNameContains(const std::string& substr) const
{
    for (const auto& s : signals_)
    {
        if (s.name.find(substr) != std::string::npos) return &s;
    }
    return nullptr;
}

int32_t ExplorationManager::UpdatePassiveSensors(const SystemCoordMeters& shipPos, double sensorRangeMultiplier)
{
    int32_t newlyDiscovered = 0;
    const double mult = std::clamp(sensorRangeMultiplier, 0.15, 2.0);
    for (auto& s : signals_)
    {
        if (s.state != DiscoveryState::Undiscovered) continue;
        const double dist = (s.position.value - shipPos.value).Length();
        const double detectRange = kBaseSensorRangeMeters * mult * s.signalStrength;
        if (dist <= detectRange)
        {
            s.state = s.bStoryRelevant ? DiscoveryState::StoryRelevant : DiscoveryState::Discovered;
            ++newlyDiscovered;
        }
    }
    return newlyDiscovered;
}

bool ExplorationManager::StepActiveScan(
    const EntityUID& targetUid,
    const SystemCoordMeters& shipPos,
    double sensorRangeMultiplier,
    double dtSeconds)
{
    if (dtSeconds <= 0.0) return false;
    SignalSignature* s = FindSignal(targetUid);
    if (!s) return false;

    const double mult = std::clamp(sensorRangeMultiplier, 0.15, 2.0);
    const double dist = (s->position.value - shipPos.value).Length();
    const double maxScanRange = kBaseSensorRangeMeters * mult * s->signalStrength;
    if (dist > maxScanRange)
    {
        return false;
    }

    if (s->state == DiscoveryState::Undiscovered)
    {
        s->state = s->bStoryRelevant ? DiscoveryState::StoryRelevant : DiscoveryState::Discovered;
    }
    if (s->state == DiscoveryState::Scanned || s->state == DiscoveryState::PlayerModified)
    {
        return true;
    }

    // Complete nominal scan in ~4 seconds at full sensor efficiency.
    const double scanRate = 0.25 * mult;
    s->scanProgress = std::min(1.0, s->scanProgress + scanRate * dtSeconds);
    if (s->scanProgress >= 1.0)
    {
        s->state = DiscoveryState::Scanned;
        explorationDataCredits_ += s->explorationDataValue;
        return true;
    }
    return false;
}

int32_t ExplorationManager::GetDiscoveredCount() const
{
    int32_t count = 0;
    for (const auto& s : signals_)
    {
        if (s.state != DiscoveryState::Undiscovered) ++count;
    }
    return count;
}

int32_t ExplorationManager::GetScannedCount() const
{
    int32_t count = 0;
    for (const auto& s : signals_)
    {
        if (s.state == DiscoveryState::Scanned || s.state == DiscoveryState::PlayerModified) ++count;
    }
    return count;
}

void ExplorationManager::SyncToArchive(SaveArchive& archive) const
{
    for (const auto& s : signals_)
    {
        if (s.state != DiscoveryState::Undiscovered)
        {
            archive.discoveries[s.uid.ToKeyString()] = s.state;
        }
    }
    archive.missionFlags["exploration_data_credits"] = std::to_string(explorationDataCredits_);
}

void ExplorationManager::RestoreFromArchive(const SaveArchive& archive)
{
    for (auto& s : signals_)
    {
        const auto it = archive.discoveries.find(s.uid.ToKeyString());
        if (it != archive.discoveries.end())
        {
            s.state = it->second;
            if (s.state == DiscoveryState::Scanned || s.state == DiscoveryState::PlayerModified)
            {
                s.scanProgress = 1.0;
            }
        }
    }
    const auto crIt = archive.missionFlags.find("exploration_data_credits");
    if (crIt != archive.missionFlags.end())
    {
        explorationDataCredits_ = std::stoi(crIt->second);
    }
}

NarrativeEngine::NarrativeEngine()
{
    InitializeActOneCampaign();
}

void NarrativeEngine::InitializeActOneCampaign()
{
    campaign_ = MissionState{};
    campaign_.campaignId = "SPACEWAR_ACT1";
    campaign_.title = "Act I: Phase Drift at Dorvi-293";
    campaign_.stages = {
        {"ACT1_DETECT_BEACON",      "Detect the Beacon",       "Bring the MV Kestrel-7 sensors in range of the Dorvi-293 Tidal Lattice Beacon.", false},
        {"ACT1_SCAN_LATTICE_BEACON","Scan Phase Telemetry",    "Perform an active lidar scan on the Tidal Lattice Beacon to recover phase logs.", false},
        {"ACT1_SURVIVE_INTERCEPT",  "Survive the Intercept",   "Repel or incapacitate the unknown raider intercepting the survey sector.", false},
        {"ACT1_REPAIR_DRIVE",       "Restore Main Drive",      "Walk to Engineering, isolate the Helion Main Drive, and restore integrity above 85%.", false},
        {"ACT1_CALIBRATE_TRANSIT",  "Calibrate Transit Vector","Log your telemetry decision and prepare for interstellar Lattice Transit.", false}
    };
    campaign_.activeStageIndex = 0;
    campaign_.bCompleted = false;
}

const MissionStage* NarrativeEngine::GetCurrentStage() const
{
    if (campaign_.bCompleted || campaign_.activeStageIndex >= campaign_.stages.size())
    {
        return nullptr;
    }
    return &campaign_.stages[campaign_.activeStageIndex];
}

bool NarrativeEngine::IsStageCompleted(const std::string& stageId) const
{
    for (const auto& st : campaign_.stages)
    {
        if (st.id == stageId) return st.bCompleted;
    }
    return false;
}

void NarrativeEngine::MarkStageComplete(const std::string& stageId)
{
    for (auto& st : campaign_.stages)
    {
        if (st.id == stageId)
        {
            st.bCompleted = true;
            break;
        }
    }
    while (campaign_.activeStageIndex < campaign_.stages.size() &&
           campaign_.stages[campaign_.activeStageIndex].bCompleted)
    {
        ++campaign_.activeStageIndex;
    }
    if (campaign_.activeStageIndex >= campaign_.stages.size())
    {
        campaign_.bCompleted = true;
    }
}

void NarrativeEngine::EvaluateProgress(
    const ExplorationManager& exploration,
    const ShipSystemsManager& shipSystems,
    SaveArchive& archive)
{
    const SignalSignature* beacon = exploration.FindSignalByNameContains("Tidal Lattice Beacon");
    if (beacon && beacon->state != DiscoveryState::Undiscovered)
    {
        MarkStageComplete("ACT1_DETECT_BEACON");
        archive.missionFlags["act1_detect_beacon"] = "complete";
    }
    if (beacon && (beacon->state == DiscoveryState::Scanned || beacon->state == DiscoveryState::PlayerModified))
    {
        MarkStageComplete("ACT1_SCAN_LATTICE_BEACON");
        archive.missionFlags["act1_scan_beacon"] = "complete";
    }
    if (GetDecision("act1_intercept_resolved", archive) == "true")
    {
        MarkStageComplete("ACT1_SURVIVE_INTERCEPT");
    }
    if (const ShipComponent* drive = shipSystems.FindByType(ShipComponentType::MainDrive))
    {
        if (IsStageCompleted("ACT1_SURVIVE_INTERCEPT") && drive->health >= 0.85 && !drive->bIsolated)
        {
            MarkStageComplete("ACT1_REPAIR_DRIVE");
            archive.missionFlags["act1_drive_restored"] = "true";
        }
    }
    if (IsStageCompleted("ACT1_REPAIR_DRIVE") && !GetDecision("act1_beacon_choice", archive).empty())
    {
        MarkStageComplete("ACT1_CALIBRATE_TRANSIT");
        archive.missionFlags["act1_complete"] = "true";
    }
}

void NarrativeEngine::RecordBranchDecision(
    const std::string& flagKey,
    const std::string& flagValue,
    SaveArchive& archive)
{
    archive.missionFlags[flagKey] = flagValue;
}

std::string NarrativeEngine::GetDecision(const std::string& flagKey, const SaveArchive& archive) const
{
    const auto it = archive.missionFlags.find(flagKey);
    return (it != archive.missionFlags.end()) ? it->second : std::string{};
}

} // namespace SpacewarCore
