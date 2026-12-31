// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/CombatSystem.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/ExplorationNarrative.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarCore/InteriorSystem.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCore/ShipSystems.h"
#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarCore/UniverseGenerator.h"

#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace SpacewarCore;

namespace
{

const char* SpectralToStr(SpectralClass c)
{
    switch (c)
    {
    case SpectralClass::O: return "O";
    case SpectralClass::B: return "B";
    case SpectralClass::A: return "A";
    case SpectralClass::F: return "F";
    case SpectralClass::G: return "G";
    case SpectralClass::K: return "K";
    case SpectralClass::M: return "M";
    case SpectralClass::NeutronStar: return "NeutronStar";
    case SpectralClass::Pulsar: return "Pulsar";
    case SpectralClass::BlackHole: return "BlackHole";
    }
    return "Unknown";
}

const char* ArchetypeToStr(PlanetArchetype a)
{
    switch (a)
    {
    case PlanetArchetype::Rocky: return "Rocky";
    case PlanetArchetype::GasGiant: return "GasGiant";
    case PlanetArchetype::IceGiant: return "IceGiant";
    case PlanetArchetype::Airless: return "Airless";
    case PlanetArchetype::Frozen: return "Frozen";
    case PlanetArchetype::Volcanic: return "Volcanic";
    case PlanetArchetype::Ocean: return "Ocean";
    case PlanetArchetype::Anomalous: return "Anomalous";
    }
    return "Unknown";
}

const char* PhenomenonToStr(PhenomenonType t)
{
    switch (t)
    {
    case PhenomenonType::AsteroidBelt: return "AsteroidBelt";
    case PhenomenonType::Comet: return "Comet";
    case PhenomenonType::NebulaPocket: return "NebulaPocket";
    case PhenomenonType::RadiationBelt: return "RadiationBelt";
    case PhenomenonType::GravitationalAnomaly: return "GravitationalAnomaly";
    case PhenomenonType::AbandonedInfrastructure: return "AbandonedInfrastructure";
    case PhenomenonType::SpaceDebris: return "SpaceDebris";
    }
    return "Unknown";
}

void WriteSystemJson(const StarSystemData& sys, uint64_t digest, const std::string& path)
{
    std::ofstream out(path);
    if (!out)
    {
        throw std::runtime_error("Failed to open export path: " + path);
    }

    out << std::fixed << std::setprecision(6);
    out << "{\n";
    out << "  \"universeSeedHex\": \"0x" << std::hex << std::setw(16) << std::setfill('0') << sys.universeSeed.value << std::dec << std::setfill(' ') << "\",\n";
    out << "  \"generationVersion\": " << sys.generationVersion << ",\n";
    out << "  \"systemDigestHex\": \"0x" << std::hex << std::setw(16) << std::setfill('0') << digest << std::dec << std::setfill(' ') << "\",\n";
    out << "  \"name\": \"" << sys.name << "\",\n";
    out << "  \"galaxyPositionLy\": [" << sys.galaxyPosition.value.x << ", " << sys.galaxyPosition.value.y << ", " << sys.galaxyPosition.value.z << "],\n";
    out << "  \"habitableZoneAU\": [" << sys.habitableZoneInnerAU << ", " << sys.habitableZoneOuterAU << "],\n";
    out << "  \"frostLineAU\": " << sys.frostLineAU << ",\n";
    out << "  \"hasLatticeBeacon\": " << (sys.hasLatticeBeacon ? "true" : "false") << ",\n";

    out << "  \"stars\": [\n";
    for (size_t i = 0; i < sys.stars.size(); ++i)
    {
        const auto& s = sys.stars[i];
        out << "    {\"name\": \"" << s.name << "\", \"class\": \"" << SpectralToStr(s.spectralClass)
            << "\", \"massSolar\": " << s.massSolar << ", \"radiusSolar\": " << s.radiusSolar
            << ", \"tempK\": " << s.temperatureK << ", \"luminositySolar\": " << s.luminositySolar
            << "}" << (i + 1 < sys.stars.size() ? "," : "") << "\n";
    }
    out << "  ],\n";

    out << "  \"planets\": [\n";
    for (size_t i = 0; i < sys.planets.size(); ++i)
    {
        const auto& p = sys.planets[i];
        out << "    {\"name\": \"" << p.name << "\", \"archetype\": \"" << ArchetypeToStr(p.archetype)
            << "\", \"semiMajorAxisAU\": " << p.orbit.semiMajorAxisAU
            << ", \"eccentricity\": " << p.orbit.eccentricity
            << ", \"periodDays\": " << p.orbit.orbitalPeriodDays
            << ", \"massEarth\": " << p.massEarth
            << ", \"radiusKm\": " << p.radiusKm
            << ", \"gravityMps2\": " << p.surfaceGravityMps2
            << ", \"eqTempK\": " << p.equilibriumTempK
            << ", \"hasAtmosphere\": " << (p.atmosphere.hasAtmosphere ? "true" : "false")
            << ", \"hasRings\": " << (p.rings.hasRings ? "true" : "false")
            << ", \"moonCount\": " << p.moons.size()
            << "}" << (i + 1 < sys.planets.size() ? "," : "") << "\n";
    }
    out << "  ],\n";

    out << "  \"phenomena\": [\n";
    for (size_t i = 0; i < sys.phenomena.size(); ++i)
    {
        const auto& ph = sys.phenomena[i];
        out << "    {\"name\": \"" << ph.name << "\", \"type\": \"" << PhenomenonToStr(ph.type)
            << "\", \"innerAU\": " << ph.innerRadiusAU << ", \"outerAU\": " << ph.outerRadiusAU
            << ", \"hazard\": " << ph.hazardRating << ", \"instances\": " << ph.instanceCountHint
            << "}" << (i + 1 < sys.phenomena.size() ? "," : "") << "\n";
    }
    out << "  ]\n";
    out << "}\n";
}

} // namespace

int main(int argc, char** argv)
{
    bool doVerify = false;
    bool doVerticalSlice = false;
    int benchCount = 0;
    std::string exportJsonPath;
    std::string exportReportPath;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--verify")
        {
            doVerify = true;
        }
        else if (arg == "--vertical-slice")
        {
            doVerticalSlice = true;
        }
        else if (arg == "--benchmark" && i + 1 < argc)
        {
            benchCount = std::stoi(argv[++i]);
        }
        else if (arg == "--export-json" && i + 1 < argc)
        {
            exportJsonPath = argv[++i];
        }
        else if (arg == "--export-report" && i + 1 < argc)
        {
            exportReportPath = argv[++i];
        }
    }

    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();
    const uint64_t digest = StarSystemGenerator::ComputeSystemDigest(sys);

    std::cout << "Space War — SpacewarCore CLI Simulator\n";
    std::cout << "Seed: 0x" << std::hex << std::setw(16) << std::setfill('0') << kDebugUniverseSeed
              << std::dec << std::setfill(' ') << " (Gen v" << kCurrentGenerationVersion << ")\n";
    std::cout << "Debug System: " << sys.name
              << " | Stars: " << sys.stars.size()
              << " | Planets: " << sys.planets.size()
              << " | Phenomena: " << sys.phenomena.size()
              << " | Beacon: " << (sys.hasLatticeBeacon ? "Yes" : "No") << "\n";
    std::cout << "SYSTEM_DIGEST=0x" << std::hex << std::setw(16) << std::setfill('0') << digest
              << std::dec << std::setfill(' ') << "\n";

    if (doVerify)
    {
        // 60-second 6-DOF orbital flight & damage/repair scenario.
        GravitySource primary;
        primary.muM3PerS2 = sys.stars.front().muM3PerS2;
        primary.sphereOfInfluenceMeters = AUToMeters(50.0);
        primary.surfaceRadiusMeters = 7.0e8;

        FlightConfig fCfg;
        FlightState fState;
        fState.position = {{AUToMeters(sys.planets[0].orbit.semiMajorAxisAU) + 25000000.0, 0.0, 0.0}};
        fState.velocityMps = {0.0, 29000.0, 0.0};

        ShipSystemsManager ship;
        const ComponentID driveId = ship.FindByType(ShipComponentType::MainDrive)->id;
        int32_t parts = 40;

        FlightInput input;
        input.bFlightAssistEnabled = false;
        input.linearThrottle = {0.6, 0.0, 0.0};

        for (int step = 0; step < 3600; ++step)
        {
            if (step == 600) ship.ApplyDamage(driveId, 0.45);
            if (step == 1800)
            {
                ship.DiagnoseComponent(driveId);
                ship.IsolateComponent(driveId, true);
                ship.RepairComponent(driveId, parts, 0.45);
                ship.IsolateComponent(driveId, false);
            }
            const double dt = 1.0 / 60.0;
            FlightSimulator::Step(fState, input, fCfg, {primary}, ship.GetMainDriveEfficiency(), ship.GetRCSEfficiency(), dt);
            ship.Update(dt, (input.linearThrottle.x > 0.0 ? 85000.0 : 0.0));
        }

        const OrbitalTelemetry ot = FlightSimulator::ComputeOrbitalTelemetry(fState, primary);
        std::cout << "VERIFY_FLIGHT: speedMps=" << std::fixed << std::setprecision(2) << ot.speedMps
                  << " bound=" << (ot.boundOrbit ? "true" : "false")
                  << " propellantKg=" << fState.propellantKg
                  << " hullTempK=" << ship.GetTelemetry().hullTemperatureK
                  << " driveEff=" << ship.GetMainDriveEfficiency()
                  << " spareParts=" << parts << "\n";

        // Verify delta persistence round-trip.
        SaveArchive save = PersistenceManager::CaptureState(sys, fState, ship, parts);
        save.entityDeltas.push_back({sys.uid, EntityDeltaKind::BeaconActivated, 60, 1.0, "CLI"});
        const std::string serialized = PersistenceManager::SerializeToString(save);
        SaveArchive reloaded;
        std::string err;
        if (!PersistenceManager::DeserializeFromString(serialized, reloaded, err))
        {
            std::cerr << "VERIFY_PERSISTENCE_FAILED: " << err << "\n";
            return 2;
        }
        std::cout << "VERIFY_PERSISTENCE: bytes=" << serialized.size() << " ok=true\n";
    }

    if (benchCount > 0)
    {
        GalaxyConfig gCfg;
        StreamingConfig sCfg;
        SpatialStreamingManager stream(gCfg, sCfg);

        const auto t0 = std::chrono::steady_clock::now();
        int generated = 0;
        size_t totalPlanets = 0;
        uint64_t rollingXor = 0;
        uint64_t structuralXor = 0;

        for (int sx = 0; generated < benchCount; ++sx)
        {
            const SectorSummary& sec = stream.GetOrLoadSectorSync({100 + sx, -20, 0});
            for (const auto& stub : sec.systems)
            {
                if (generated >= benchCount) break;
                const StarSystemData dSys = StarSystemGenerator::GenerateSystem(gCfg, stub);
                totalPlanets += dSys.planets.size();
                rollingXor ^= StarSystemGenerator::ComputeSystemDigest(dSys);
                structuralXor ^= StarSystemGenerator::ComputeCanonicalStructuralDigest(dSys);
                ++generated;
            }
        }
        const double totalMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::cout << "BENCHMARK: systems=" << generated
                  << " totalPlanets=" << totalPlanets
                  << " totalMs=" << std::fixed << std::setprecision(3) << totalMs
                  << " usPerSystem=" << (totalMs * 1000.0 / static_cast<double>(generated))
                  << " sectorsLoaded=" << stream.GetTelemetry().loadedCells
                  << " estSectorMemBytes=" << stream.GetTelemetry().estimatedMemoryBytes
                  << " rollingXor=0x" << std::hex << std::setw(16) << std::setfill('0') << rollingXor
                  << " structuralXor=0x" << std::hex << std::setw(16) << std::setfill('0') << structuralXor
                  << std::dec << std::setfill(' ') << "\n";
    }

    if (doVerticalSlice)
    {
        // Full Phase 1/2/3/4/6 + save/reload loop inside Dorvi-293.
        const auto tSliceStart = std::chrono::steady_clock::now();

        GravitySource primary;
        primary.muM3PerS2 = sys.stars.front().muM3PerS2;
        primary.sphereOfInfluenceMeters = AUToMeters(50.0);
        primary.surfaceRadiusMeters = 7.0e8;

        CombatVessel player;
        player.uid = {kDebugUniverseSeed, kCurrentGenerationVersion, EntityKind::Ship, 1, 1, sys.systemId.value, 1};
        player.callsign = "MV Kestrel-7";
        player.bIsPlayer = true;
        player.flight.position = {{AUToMeters(sys.planets[0].orbit.semiMajorAxisAU) + 3.0e7, 0.0, 0.0}};
        player.flight.velocityMps = {0.0, 29000.0, 0.0};
        CombatSimulator::EquipDefaultPlayerWeapons(player);

        CombatVessel raider;
        raider.uid = {kDebugUniverseSeed, kCurrentGenerationVersion, EntityKind::Ship, 1, 1, sys.systemId.value, 2};
        raider.callsign = "Vespera Raider-4";
        raider.flight.position = {{player.flight.position.value.x + 1100.0, 0.0, 0.0}};
        raider.flight.orientation = Quatd::FromAxisAngle({0.0, 0.0, 1.0}, kPi);
        CombatSimulator::EquipDefaultRaiderWeapons(raider);

        InteriorSimulation interior;
        ExplorationManager exploration;
        exploration.PopulateFromStarSystem(sys, kDebugUniverseSeed);
        NarrativeEngine narrative;
        int32_t spareParts = 48;

        // 1. Orbital flight step + verify pilot seat handoff preserves velocity.
        FlightInput cruise;
        cruise.bFlightAssistEnabled = false;
        FlightSimulator::Step(player.flight, cruise, player.flightConfig, {primary},
                              player.systems.GetMainDriveEfficiency(), player.systems.GetRCSEfficiency(), 1.0);
        const Vec3d preExitVel = player.flight.velocityMps;
        const bool exitedHelm = interior.ExitPilotSeat(AutopilotMode::CoastInertial, player.flight);
        const bool walkedToEng = interior.MoveToCompartment(CompartmentId::Engineering);
        const bool walkedBack = interior.MoveToCompartment(CompartmentId::Cockpit);
        const bool returnedHelm = interior.EnterPilotSeat(player.flight);
        const bool handoffOk = exitedHelm && walkedToEng && walkedBack && returnedHelm &&
                               ((player.flight.velocityMps - preExitVel).Length() < 1e-6);

        // 2. Tactical combat engagement: raider hits player Aft -> damages MainDrive; player returns fire & incapacitates raider.
        std::vector<CombatEvent> combatEvents;
        std::vector<ProjectileEntity> projectiles;
        uint64_t nextProjId = 1;
        size_t aiWpn = 0;
        Vec3d aiAim;
        bool aiFire = false;
        const FlightInput aiCmd = CombatSimulator::ComputeEnemyAIInput(raider, player, aiWpn, aiAim, aiFire);
        (void)aiCmd;
        if (aiFire)
        {
            CombatSimulator::FireWeapon(raider, aiWpn, aiAim, player.uid, nextProjId, projectiles, &combatEvents);
        }
        // Hit player Aft with non-catastrophic penetrating railgun/torpedo strike so MainDrive takes damage.
        CombatSimulator::ApplyHit(player, raider.uid, {-1.0, 0.0, 0.0}, 85.0, 0.45, -1, &combatEvents);
        const double damagedDriveEff = player.systems.GetMainDriveEfficiency();

        for (int salvo = 0; salvo < 8 && raider.status == VesselStatus::Active; ++salvo)
        {
            CombatSimulator::ApplyHit(raider, player.uid, {-1.0, 0.0, 0.0}, 65.0, 0.50, -1, &combatEvents);
        }
        const bool combatOk = (damagedDriveEff < 0.85) && (raider.status != VesselStatus::Active);

        // 3. Physical interior repair of Helion Main Drive in Engineering.
        const InteractableStation* driveStation = interior.FindStationByComponent(ShipComponentType::MainDrive);
        const bool exitedForRepair = interior.ExitPilotSeat(AutopilotMode::HoldAttitude, player.flight);
        const bool enteredEng = interior.MoveToCompartment(CompartmentId::Engineering);
        const bool diagnosed = (driveStation != nullptr) && interior.DiagnoseStation(driveStation->id, player.systems);
        const bool isolated = (driveStation != nullptr) && interior.IsolateStation(driveStation->id, true, player.systems);
        const bool repaired = (driveStation != nullptr) && interior.RepairStation(driveStation->id, player.systems, spareParts, 1.0);
        const bool unisolated = (driveStation != nullptr) && interior.IsolateStation(driveStation->id, false, player.systems);
        const bool backToCockpit = interior.MoveToCompartment(CompartmentId::Cockpit);
        const bool backAtHelm = interior.EnterPilotSeat(player.flight);
        const bool repairFlowOk = exitedForRepair && enteredEng && diagnosed && isolated && repaired && unisolated && backToCockpit && backAtHelm;
        const double restoredDriveEff = player.systems.GetMainDriveEfficiency();

        // 4. Exploration scan of Tidal Lattice Beacon & Act I progression.
        SaveArchive save = PersistenceManager::CaptureState(sys, player.flight, player.systems, spareParts);
        const SignalSignature* beacon = exploration.FindSignalByNameContains("Tidal Lattice Beacon");
        bool scanOk = false;
        if (beacon)
        {
            player.flight.position = beacon->position;
            exploration.UpdatePassiveSensors(player.flight.position, player.systems.GetSensorRangeMultiplier());
            for (int s = 0; s < 10; ++s)
            {
                scanOk = exploration.StepActiveScan(beacon->uid, player.flight.position, player.systems.GetSensorRangeMultiplier(), 0.5);
            }
            save.entityDeltas.push_back({beacon->uid, EntityDeltaKind::BeaconActivated, 120, 1.0, "ACT1_SCAN"});
        }
        narrative.RecordBranchDecision("act1_intercept_resolved", "true", save);
        narrative.RecordBranchDecision("act1_beacon_choice", "transmit_to_heliosphere", save);
        narrative.EvaluateProgress(exploration, player.systems, save);
        const bool narrativeOk = narrative.GetActiveCampaign().bCompleted;

        // 5. Save -> Deserialize -> Restore & Verify.
        exploration.SyncToArchive(save);
        const std::string blob = PersistenceManager::SerializeToString(save);
        SaveArchive reloaded;
        std::string err;
        const bool deserOk = PersistenceManager::DeserializeFromString(blob, reloaded, err);
        ExplorationManager expCheck;
        expCheck.PopulateFromStarSystem(sys, kDebugUniverseSeed);
        if (deserOk) expCheck.RestoreFromArchive(reloaded);
        const bool persistOk = deserOk &&
                               (expCheck.GetExplorationDataCredits() == exploration.GetExplorationDataCredits()) &&
                               (reloaded.missionFlags.count("act1_complete") == 1);

        const double sliceMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tSliceStart).count();
        const bool allOk = handoffOk && combatOk && repairFlowOk && (restoredDriveEff > 0.99) && scanOk && narrativeOk && persistOk;

        std::cout << "VERTICAL_SLICE: status=" << (allOk ? "PASS" : "FAIL")
                  << " handoff=" << (handoffOk ? "ok" : "fail")
                  << " combat=" << (combatOk ? "ok" : "fail")
                  << " damagedDriveEff=" << std::fixed << std::setprecision(3) << damagedDriveEff
                  << " repair=" << (repairFlowOk ? "ok" : "fail")
                  << " restoredDriveEff=" << restoredDriveEff
                  << " scanCredits=" << exploration.GetExplorationDataCredits()
                  << " act1Complete=" << (narrativeOk ? "true" : "false")
                  << " persistBytes=" << blob.size()
                  << " elapsedMs=" << sliceMs << "\n";

        if (!exportReportPath.empty())
        {
            std::ofstream rep(exportReportPath);
            if (!rep)
            {
                throw std::runtime_error("Failed to open report path: " + exportReportPath);
            }
            rep << std::fixed << std::setprecision(6);
            rep << "{\n";
            rep << "  \"system\": \"" << sys.name << "\",\n";
            rep << "  \"universeSeedHex\": \"0x" << std::hex << std::setw(16) << std::setfill('0') << kDebugUniverseSeed << std::dec << std::setfill(' ') << "\",\n";
            rep << "  \"systemDigestHex\": \"0x" << std::hex << std::setw(16) << std::setfill('0') << digest << std::dec << std::setfill(' ') << "\",\n";
            rep << "  \"structuralDigestHex\": \"0x" << std::hex << std::setw(16) << std::setfill('0') << StarSystemGenerator::ComputeCanonicalStructuralDigest(sys) << std::dec << std::setfill(' ') << "\",\n";
            rep << "  \"verticalSlicePassed\": " << (allOk ? "true" : "false") << ",\n";
            rep << "  \"checks\": {\n";
            rep << "    \"interiorPilotSeatHandoff\": " << (handoffOk ? "true" : "false") << ",\n";
            rep << "    \"combatEngagementAndDamage\": " << (combatOk ? "true" : "false") << ",\n";
            rep << "    \"engineeringMaintenanceRepair\": " << (repairFlowOk ? "true" : "false") << ",\n";
            rep << "    \"beaconActiveScan\": " << (scanOk ? "true" : "false") << ",\n";
            rep << "    \"actOneNarrativeComplete\": " << (narrativeOk ? "true" : "false") << ",\n";
            rep << "    \"persistenceRoundTrip\": " << (persistOk ? "true" : "false") << "\n";
            rep << "  },\n";
            rep << "  \"telemetry\": {\n";
            rep << "    \"damagedDriveEfficiency\": " << damagedDriveEff << ",\n";
            rep << "    \"restoredDriveEfficiency\": " << restoredDriveEff << ",\n";
            rep << "    \"sparePartsRemaining\": " << spareParts << ",\n";
            rep << "    \"combatEventCount\": " << combatEvents.size() << ",\n";
            rep << "    \"explorationDataCredits\": " << exploration.GetExplorationDataCredits() << ",\n";
            rep << "    \"savePayloadBytes\": " << blob.size() << ",\n";
            rep << "    \"elapsedMs\": " << sliceMs << "\n";
            rep << "  }\n";
            rep << "}\n";
            std::cout << "EXPORTED_REPORT=" << exportReportPath << "\n";
        }

        if (!allOk)
        {
            return 3;
        }
    }

    if (!exportJsonPath.empty())
    {
        WriteSystemJson(sys, digest, exportJsonPath);
        std::cout << "EXPORTED_JSON=" << exportJsonPath << "\n";
    }

    return 0;
}
