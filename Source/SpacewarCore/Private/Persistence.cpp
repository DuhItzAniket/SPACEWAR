// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/Persistence.h"

#include <iomanip>
#include <limits>
#include <sstream>

namespace SpacewarCore
{
namespace
{

std::string EscapeToken(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (char ch : s)
    {
        if (ch == '\\' || ch == '|' || ch == '\n' || ch == '\r')
        {
            out.push_back('\\');
            if (ch == '\n') out.push_back('n');
            else if (ch == '\r') out.push_back('r');
            else out.push_back(ch);
        }
        else
        {
            out.push_back(ch);
        }
    }
    return out;
}

std::vector<std::string> SplitEscaped(const std::string& line)
{
    std::vector<std::string> parts;
    std::string cur;
    for (size_t i = 0; i < line.size(); ++i)
    {
        if (line[i] == '\\' && i + 1 < line.size())
        {
            const char next = line[++i];
            if (next == 'n') cur.push_back('\n');
            else if (next == 'r') cur.push_back('\r');
            else cur.push_back(next);
        }
        else if (line[i] == '|')
        {
            parts.push_back(std::move(cur));
            cur.clear();
        }
        else
        {
            cur.push_back(line[i]);
        }
    }
    parts.push_back(std::move(cur));
    return parts;
}

void AppendDouble(std::ostringstream& oss, double v)
{
    oss << std::setprecision(std::numeric_limits<double>::max_digits10) << v;
}

} // namespace

SaveArchive PersistenceManager::CaptureState(
    const StarSystemData& activeSystem,
    const FlightState& flightState,
    const ShipSystemsManager& shipSystems,
    int32_t spareParts)
{
    SaveArchive a;
    a.formatVersion = kCurrentSaveFormatVersion;
    a.universeSeed = activeSystem.universeSeed.value;
    a.generationVersion = activeSystem.generationVersion;
    a.playerGalaxyId = activeSystem.galaxyId.value;
    a.playerSector = activeSystem.sectorIndex;
    a.playerSystemId = activeSystem.systemId.value;
    a.flightState = flightState;
    a.sparePartsInventory = spareParts;
    a.hullTemperatureK = shipSystems.GetTelemetry().hullTemperatureK;
    a.oxygenLevel = shipSystems.GetTelemetry().oxygenLevel;
    a.shieldCharge = shipSystems.GetTelemetry().shieldCharge;

    for (const auto& c : shipSystems.GetComponents())
    {
        SavedComponentState sc;
        sc.componentId = c.id.value;
        sc.health = c.health;
        sc.priority = c.priority;
        sc.bIsolated = c.bIsolated;
        sc.bDiagnosed = c.bDiagnosed;
        a.shipComponents.push_back(sc);
    }

    return a;
}

void PersistenceManager::RestoreShipState(
    const SaveArchive& archive,
    FlightState& outFlightState,
    ShipSystemsManager& outShipSystems,
    int32_t& outSpareParts)
{
    outFlightState = archive.flightState;
    outSpareParts = archive.sparePartsInventory;
    outShipSystems.InitializeDefaultKestrel7();
    outShipSystems.SetHullTemperatureK(archive.hullTemperatureK);
    outShipSystems.SetOxygenLevel(archive.oxygenLevel);
    outShipSystems.SetShieldCharge(archive.shieldCharge);

    for (const auto& sc : archive.shipComponents)
    {
        if (ShipComponent* c = outShipSystems.FindComponent(ComponentID(sc.componentId)))
        {
            c->health = sc.health;
            c->priority = sc.priority;
            c->bIsolated = sc.bIsolated;
            c->bDiagnosed = sc.bDiagnosed;
        }
    }
    outShipSystems.Update(0.0);
}

void PersistenceManager::ApplyDeltasToSystem(StarSystemData& system, const SaveArchive& archive)
{
    for (const auto& delta : archive.entityDeltas)
    {
        if (delta.entityUid.universeSeed != system.universeSeed.value ||
            delta.entityUid.systemId != system.systemId.value)
        {
            continue;
        }

        if (delta.entityUid.kind == EntityKind::StarSystem)
        {
            if (delta.kind == EntityDeltaKind::BeaconActivated)
            {
                system.beaconActivated = true;
            }
            continue;
        }

        for (auto& planet : system.planets)
        {
            if (planet.uid == delta.entityUid)
            {
                if (delta.kind == EntityDeltaKind::Destroyed) planet.destroyed = true;
                else if (delta.kind == EntityDeltaKind::Scanned) planet.scanned = true;
                else if (delta.kind == EntityDeltaKind::ResourceDepleted) planet.resourceRichness = delta.numericValue;
            }
            for (auto& moon : planet.moons)
            {
                if (moon.uid == delta.entityUid && delta.kind == EntityDeltaKind::Destroyed)
                {
                    moon.destroyed = true;
                }
            }
        }

        for (auto& ph : system.phenomena)
        {
            if (ph.uid == delta.entityUid)
            {
                if (delta.kind == EntityDeltaKind::Destroyed || delta.kind == EntityDeltaKind::ResourceDepleted)
                {
                    ph.clearedOrDepleted = true;
                }
                else if (delta.kind == EntityDeltaKind::BeaconActivated || delta.kind == EntityDeltaKind::Repaired)
                {
                    ph.activated = true;
                }
            }
        }
    }
}

std::string PersistenceManager::SerializeToString(const SaveArchive& archive)
{
    std::ostringstream oss;
    oss << "SPACEWAR_SAVE|" << archive.formatVersion << '\n';
    oss << "UNIVERSE|" << archive.universeSeed << '|' << archive.generationVersion << '|'
        << archive.playerGalaxyId << '|' << archive.playerSector.x << '|' << archive.playerSector.y << '|'
        << archive.playerSector.z << '|' << archive.playerSystemId << '\n';

    oss << "FLIGHT|";
    AppendDouble(oss, archive.flightState.position.value.x); oss << '|';
    AppendDouble(oss, archive.flightState.position.value.y); oss << '|';
    AppendDouble(oss, archive.flightState.position.value.z); oss << '|';
    AppendDouble(oss, archive.flightState.velocityMps.x); oss << '|';
    AppendDouble(oss, archive.flightState.velocityMps.y); oss << '|';
    AppendDouble(oss, archive.flightState.velocityMps.z); oss << '|';
    AppendDouble(oss, archive.flightState.orientation.w); oss << '|';
    AppendDouble(oss, archive.flightState.orientation.x); oss << '|';
    AppendDouble(oss, archive.flightState.orientation.y); oss << '|';
    AppendDouble(oss, archive.flightState.orientation.z); oss << '|';
    AppendDouble(oss, archive.flightState.angularVelocityRadPs.x); oss << '|';
    AppendDouble(oss, archive.flightState.angularVelocityRadPs.y); oss << '|';
    AppendDouble(oss, archive.flightState.angularVelocityRadPs.z); oss << '|';
    AppendDouble(oss, archive.flightState.propellantKg); oss << '|';
    AppendDouble(oss, archive.flightState.generatedHeatJoules); oss << '\n';

    oss << "SHIP|" << archive.sparePartsInventory << '|';
    AppendDouble(oss, archive.hullTemperatureK); oss << '|';
    AppendDouble(oss, archive.oxygenLevel); oss << '|';
    AppendDouble(oss, archive.shieldCharge); oss << '\n';

    for (const auto& c : archive.shipComponents)
    {
        oss << "COMP|" << c.componentId << '|';
        AppendDouble(oss, c.health);
        oss << '|' << c.priority << '|' << (c.bIsolated ? 1 : 0) << '|' << (c.bDiagnosed ? 1 : 0) << '\n';
    }

    for (const auto& [key, state] : archive.discoveries)
    {
        oss << "DISC|" << EscapeToken(key) << '|' << static_cast<uint32_t>(state) << '\n';
    }

    for (const auto& d : archive.entityDeltas)
    {
        oss << "DELTA|" << d.entityUid.universeSeed << '|' << d.entityUid.generationVersion << '|'
            << static_cast<uint32_t>(d.entityUid.kind) << '|' << d.entityUid.galaxyId << '|'
            << d.entityUid.sectorId << '|' << d.entityUid.systemId << '|' << d.entityUid.localEntityId << '|'
            << static_cast<uint32_t>(d.kind) << '|' << d.timestampSec << '|';
        AppendDouble(oss, d.numericValue);
        oss << '|' << EscapeToken(d.payload) << '\n';
    }

    for (const auto& [k, v] : archive.missionFlags)
    {
        oss << "FLAG|" << EscapeToken(k) << '|' << EscapeToken(v) << '\n';
    }

    return oss.str();
}

bool PersistenceManager::DeserializeFromString(const std::string& data, SaveArchive& outArchive, std::string& outError)
{
    std::istringstream iss(data);
    std::string line;
    if (!std::getline(iss, line))
    {
        outError = "Empty save payload";
        return false;
    }

    auto header = SplitEscaped(line);
    if (header.size() < 2 || header[0] != "SPACEWAR_SAVE")
    {
        outError = "Invalid save header magic";
        return false;
    }

    outArchive = SaveArchive{};
    outArchive.formatVersion = static_cast<uint32_t>(std::stoul(header[1]));

    try
    {
        while (std::getline(iss, line))
        {
            if (line.empty()) continue;
            const auto t = SplitEscaped(line);
            if (t[0] == "UNIVERSE" && t.size() >= 8)
            {
                outArchive.universeSeed = std::stoull(t[1]);
                outArchive.generationVersion = static_cast<uint32_t>(std::stoul(t[2]));
                outArchive.playerGalaxyId = std::stoull(t[3]);
                outArchive.playerSector = {std::stoi(t[4]), std::stoi(t[5]), std::stoi(t[6])};
                outArchive.playerSystemId = std::stoull(t[7]);
            }
            else if (t[0] == "FLIGHT" && t.size() >= 16)
            {
                outArchive.flightState.position = {{std::stod(t[1]), std::stod(t[2]), std::stod(t[3])}};
                outArchive.flightState.velocityMps = {std::stod(t[4]), std::stod(t[5]), std::stod(t[6])};
                outArchive.flightState.orientation = {std::stod(t[7]), std::stod(t[8]), std::stod(t[9]), std::stod(t[10])};
                outArchive.flightState.angularVelocityRadPs = {std::stod(t[11]), std::stod(t[12]), std::stod(t[13])};
                outArchive.flightState.propellantKg = std::stod(t[14]);
                outArchive.flightState.generatedHeatJoules = std::stod(t[15]);
            }
            else if (t[0] == "SHIP" && t.size() >= 5)
            {
                outArchive.sparePartsInventory = std::stoi(t[1]);
                outArchive.hullTemperatureK = std::stod(t[2]);
                outArchive.oxygenLevel = std::stod(t[3]);
                outArchive.shieldCharge = std::stod(t[4]);
            }
            else if (t[0] == "COMP" && t.size() >= 6)
            {
                SavedComponentState sc;
                sc.componentId = std::stoull(t[1]);
                sc.health = std::stod(t[2]);
                sc.priority = std::stoi(t[3]);
                sc.bIsolated = (t[4] == "1");
                sc.bDiagnosed = (t[5] == "1");
                outArchive.shipComponents.push_back(sc);
            }
            else if (t[0] == "DISC" && t.size() >= 3)
            {
                outArchive.discoveries[t[1]] = static_cast<DiscoveryState>(std::stoul(t[2]));
            }
            else if (t[0] == "DELTA" && t.size() >= 12)
            {
                EntityDelta d;
                d.entityUid.universeSeed = std::stoull(t[1]);
                d.entityUid.generationVersion = static_cast<uint32_t>(std::stoul(t[2]));
                d.entityUid.kind = static_cast<EntityKind>(std::stoul(t[3]));
                d.entityUid.galaxyId = std::stoull(t[4]);
                d.entityUid.sectorId = std::stoull(t[5]);
                d.entityUid.systemId = std::stoull(t[6]);
                d.entityUid.localEntityId = std::stoull(t[7]);
                d.kind = static_cast<EntityDeltaKind>(std::stoul(t[8]));
                d.timestampSec = std::stoull(t[9]);
                d.numericValue = std::stod(t[10]);
                d.payload = t[11];
                outArchive.entityDeltas.push_back(std::move(d));
            }
            else if (t[0] == "FLAG" && t.size() >= 3)
            {
                outArchive.missionFlags[t[1]] = t[2];
            }
        }
    }
    catch (const std::exception& ex)
    {
        outError = std::string("Parse failure: ") + ex.what();
        return false;
    }

    if (!MigrateArchiveIfNeeded(outArchive))
    {
        outError = "Unsupported save format version";
        return false;
    }

    return true;
}

bool PersistenceManager::MigrateArchiveIfNeeded(SaveArchive& archive)
{
    if (archive.formatVersion == kCurrentSaveFormatVersion)
    {
        return true;
    }
    if (archive.formatVersion == 0)
    {
        // Legacy v0 migration hook: normalize missing version metadata and default consumables.
        archive.formatVersion = kCurrentSaveFormatVersion;
        if (archive.generationVersion == 0)
        {
            archive.generationVersion = kCurrentGenerationVersion;
        }
        if (archive.hullTemperatureK < 4.0)
        {
            archive.hullTemperatureK = 295.0;
        }
        if (archive.oxygenLevel <= 0.0)
        {
            archive.oxygenLevel = 1.0;
        }
        return true;
    }
    return false;
}

} // namespace SpacewarCore
