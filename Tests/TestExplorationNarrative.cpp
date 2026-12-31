// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/ExplorationNarrative.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCore/UniverseGenerator.h"

using namespace SpacewarCore;

SW_TEST(ExplorationNarrative, SensorDamageShrinksDetectionRange)
{
    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();
    ExplorationManager exp;
    exp.PopulateFromStarSystem(sys, kDebugUniverseSeed);

    const SignalSignature* beacon = exp.FindSignalByNameContains("Tidal Lattice Beacon");
    SW_EXPECT_TRUE(beacon != nullptr);

    // Place ship at 0.85x base sensor range * beacon signal strength.
    const double testDist = ExplorationManager::kBaseSensorRangeMeters * beacon->signalStrength * 0.85;
    const SystemCoordMeters nearPos{{beacon->position.value.x + testDist, beacon->position.value.y, beacon->position.value.z}};

    // With damaged/isolated sensors (0.15x multiplier), beacon is out of range.
    ShipSystemsManager ship;
    ShipComponent* sensors = ship.FindByType(ShipComponentType::Sensors);
    SW_EXPECT_TRUE(sensors != nullptr);
    SW_EXPECT_TRUE(ship.ApplyDamage(sensors->id, 1.0));
    SW_EXPECT_NEAR(ship.GetSensorRangeMultiplier(), 0.15, 1e-6);

    exp.UpdatePassiveSensors(nearPos, ship.GetSensorRangeMultiplier());
    SW_EXPECT_EQ(exp.FindSignal(beacon->uid)->state, DiscoveryState::Undiscovered);

    // Repair sensors -> beacon immediately detected.
    int32_t parts = 40;
    SW_EXPECT_TRUE(ship.RepairComponent(sensors->id, parts, 1.0));
    exp.UpdatePassiveSensors(nearPos, ship.GetSensorRangeMultiplier());
    SW_EXPECT_EQ(exp.FindSignal(beacon->uid)->state, DiscoveryState::StoryRelevant);
}

SW_TEST(ExplorationNarrative, ActiveScanNarrativeProgressionAndPersistence)
{
    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();
    ExplorationManager exp;
    exp.PopulateFromStarSystem(sys, kDebugUniverseSeed);
    ShipSystemsManager ship;
    NarrativeEngine narrative;
    FlightState flight;
    SaveArchive archive = PersistenceManager::CaptureState(sys, flight, ship, 40);

    const SignalSignature* beacon = exp.FindSignalByNameContains("Tidal Lattice Beacon");
    SW_EXPECT_TRUE(beacon != nullptr);
    const EntityUID beaconUid = beacon->uid;

    // Move right beside the beacon and complete active scan over 5 seconds.
    const SystemCoordMeters shipPos = beacon->position;
    exp.UpdatePassiveSensors(shipPos, ship.GetSensorRangeMultiplier());
    narrative.EvaluateProgress(exp, ship, archive);
    SW_EXPECT_TRUE(narrative.IsStageCompleted("ACT1_DETECT_BEACON"));

    bool done = false;
    for (int i = 0; i < 10; ++i)
    {
        done = exp.StepActiveScan(beaconUid, shipPos, ship.GetSensorRangeMultiplier(), 0.5);
    }
    SW_EXPECT_TRUE(done);
    SW_EXPECT_TRUE(exp.GetExplorationDataCredits() >= 250);

    narrative.EvaluateProgress(exp, ship, archive);
    SW_EXPECT_TRUE(narrative.IsStageCompleted("ACT1_SCAN_LATTICE_BEACON"));

    // Simulate intercept resolved + drive healthy + branch decision logged.
    narrative.RecordBranchDecision("act1_intercept_resolved", "true", archive);
    narrative.RecordBranchDecision("act1_beacon_choice", "broadcast_phase_log", archive);
    narrative.EvaluateProgress(exp, ship, archive);
    SW_EXPECT_TRUE(narrative.GetActiveCampaign().bCompleted);

    // Sync to SaveArchive, serialize, reload, and confirm discovery + flags persist.
    exp.SyncToArchive(archive);
    const std::string blob = PersistenceManager::SerializeToString(archive);
    SaveArchive reloaded;
    std::string err;
    SW_EXPECT_TRUE(PersistenceManager::DeserializeFromString(blob, reloaded, err));

    ExplorationManager expReloaded;
    expReloaded.PopulateFromStarSystem(sys, kDebugUniverseSeed);
    expReloaded.RestoreFromArchive(reloaded);
    SW_EXPECT_EQ(expReloaded.FindSignal(beaconUid)->state, DiscoveryState::Scanned);
    SW_EXPECT_EQ(expReloaded.GetExplorationDataCredits(), exp.GetExplorationDataCredits());

    NarrativeEngine narrativeReloaded;
    narrativeReloaded.EvaluateProgress(expReloaded, ship, reloaded);
    SW_EXPECT_TRUE(narrativeReloaded.GetActiveCampaign().bCompleted);
    SW_EXPECT_EQ(narrativeReloaded.GetDecision("act1_beacon_choice", reloaded), std::string("broadcast_phase_log"));
}
