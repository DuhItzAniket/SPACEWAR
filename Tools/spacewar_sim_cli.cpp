// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/FlightSimulation.h"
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
    int benchCount = 0;
    std::string exportJsonPath;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--verify")
        {
            doVerify = true;
        }
        else if (arg == "--benchmark" && i + 1 < argc)
        {
            benchCount = std::stoi(argv[++i]);
        }
        else if (arg == "--export-json" && i + 1 < argc)
        {
            exportJsonPath = argv[++i];
        }
    }

    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();
    const uint64_t digest = StarSystemGenerator::ComputeSystemDigest(sys);

    std::cout << "SPACEWAR: Meridian Drift — SpacewarCore CLI Simulator\n";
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

        for (int sx = 0; generated < benchCount; ++sx)
        {
            const SectorSummary& sec = stream.GetOrLoadSectorSync({100 + sx, -20, 0});
            for (const auto& stub : sec.systems)
            {
                if (generated >= benchCount) break;
                const StarSystemData dSys = StarSystemGenerator::GenerateSystem(gCfg, stub);
                totalPlanets += dSys.planets.size();
                rollingXor ^= StarSystemGenerator::ComputeSystemDigest(dSys);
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
                  << std::dec << std::setfill(' ') << "\n";
    }

    if (!exportJsonPath.empty())
    {
        WriteSystemJson(sys, digest, exportJsonPath);
        std::cout << "EXPORTED_JSON=" << exportJsonPath << "\n";
    }

    return 0;
}
