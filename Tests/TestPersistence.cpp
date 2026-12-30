// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCore/UniverseGenerator.h"

using namespace SpacewarCore;

SW_TEST(Persistence, FullNineStepSaveReloadDeltaRoundTrip)
{
    // 1-2. Start new universe & generate debug star system.
    StarSystemData originalSys = StarSystemGenerator::GenerateDebugStarSystem();
    FlightState flight;
    flight.position = {{AUToMeters(1.0), 2500.0, -400.0}};
    flight.velocityMps = {120.5, -35.25, 4.0};
    flight.propellantKg = 5120.75;

    ShipSystemsManager ship;
    const ComponentID driveId = ship.FindByType(ShipComponentType::MainDrive)->id;
    ship.ApplyDamage(driveId, 0.4);
    int32_t parts = 22;

    // 3. Modify world entities (destroy a planet moon/belt & activate beacon).
    SaveArchive save = PersistenceManager::CaptureState(originalSys, flight, ship, parts);
    save.entityDeltas.push_back({originalSys.planets[0].uid, EntityDeltaKind::Scanned, 1200, 1.0, "Spectrometer pass"});
    save.entityDeltas.push_back({originalSys.uid, EntityDeltaKind::BeaconActivated, 1400, 1.0, "Kestrel-7 Sync"});
    if (!originalSys.phenomena.empty())
    {
        save.entityDeltas.push_back({originalSys.phenomena[0].uid, EntityDeltaKind::ResourceDepleted, 1500, 0.0, "Mined"});
    }
    save.discoveries[originalSys.planets[0].uid.ToKeyString()] = DiscoveryState::Scanned;
    save.missionFlags["act1_beacon"] = "synced";

    // 4-5. Serialize to string (simulating disk save + exit).
    const std::string blob = PersistenceManager::SerializeToString(save);

    // 6-8. Deserialize fresh archive, regenerate star system deterministically, apply deltas.
    SaveArchive loaded;
    std::string err;
    SW_EXPECT_TRUE(PersistenceManager::DeserializeFromString(blob, loaded, err));
    StarSystemData regenSys = StarSystemGenerator::GenerateDebugStarSystem();
    PersistenceManager::ApplyDeltasToSystem(regenSys, loaded);

    FlightState restoredFlight;
    ShipSystemsManager restoredShip;
    int32_t restoredParts = 0;
    PersistenceManager::RestoreShipState(loaded, restoredFlight, restoredShip, restoredParts);

    // 9. Verify restored state matches exactly.
    SW_EXPECT_TRUE(regenSys.beaconActivated);
    SW_EXPECT_TRUE(regenSys.planets[0].scanned);
    if (!regenSys.phenomena.empty())
    {
        SW_EXPECT_TRUE(regenSys.phenomena[0].clearedOrDepleted);
    }
    SW_EXPECT_NEAR(restoredFlight.position.value.x, flight.position.value.x, 1e-6);
    SW_EXPECT_NEAR(restoredFlight.velocityMps.x, flight.velocityMps.x, 1e-9);
    SW_EXPECT_EQ(restoredParts, 22);
    SW_EXPECT_NEAR(restoredShip.FindByType(ShipComponentType::MainDrive)->health, 0.6, 1e-9);
    SW_EXPECT_EQ(loaded.missionFlags.at("act1_beacon"), "synced");
}

SW_TEST(Persistence, LegacyV0MigrationHook)
{
    const std::string legacyBlob =
        "SPACEWAR_SAVE|0\n"
        "UNIVERSE|5999402551754522962|0|1|0|0|0|1\n"
        "SHIP|15|0|0|0.5\n";
    SaveArchive archive;
    std::string err;
    SW_EXPECT_TRUE(PersistenceManager::DeserializeFromString(legacyBlob, archive, err));
    SW_EXPECT_EQ(archive.formatVersion, kCurrentSaveFormatVersion);
    SW_EXPECT_EQ(archive.generationVersion, kCurrentGenerationVersion);
    SW_EXPECT_NEAR(archive.hullTemperatureK, 295.0, 1e-6);
    SW_EXPECT_NEAR(archive.oxygenLevel, 1.0, 1e-6);
}
