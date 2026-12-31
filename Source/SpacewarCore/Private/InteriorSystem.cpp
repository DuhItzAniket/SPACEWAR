// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/InteriorSystem.h"

#include <algorithm>
#include <array>
#include <queue>

namespace SpacewarCore
{
namespace
{

size_t CompIdx(CompartmentId c)
{
    const size_t idx = static_cast<size_t>(c);
    return (idx < 4) ? idx : 0;
}

} // namespace

InteriorSimulation::InteriorSimulation()
{
    InitializeDefaultKestrel7();
}

void InteriorSimulation::InitializeDefaultKestrel7()
{
    player_ = InteriorPlayerState{};
    doors_.clear();
    stations_.clear();
    for (bool& p : pressurized_) p = true;
    lastHandoffFlight_ = FlightState{};

    // 3 connecting bulkheads: Cockpit <-> Engineering <-> CargoBay <-> Airlock
    doors_.push_back({1, "Helm Bulkhead",        CompartmentId::Cockpit,     CompartmentId::Engineering, true,  false, true, true});
    doors_.push_back({2, "Engineering Bulkhead", CompartmentId::Engineering, CompartmentId::CargoBay,    true,  false, true, true});
    doors_.push_back({3, "Airlock Inner Hatch",  CompartmentId::CargoBay,    CompartmentId::Airlock,     true,  false, true, true});

    // Interactive stations mapped to actual MV Kestrel-7 compartments & components.
    stations_.push_back({1,  "Pilot Seat & Helm Console", CompartmentId::Cockpit,     { 5.2,  0.0, 0.4}, ShipComponentType::HullPlating,       true,  false});
    stations_.push_back({2,  "Cartographic Lidar Rack",   CompartmentId::Cockpit,     { 4.6,  1.2, 0.2}, ShipComponentType::Sensors,           false, false});
    stations_.push_back({3,  "Orbital Defense Fire Ctrl", CompartmentId::Cockpit,     { 4.6, -1.2, 0.2}, ShipComponentType::WeaponArray,       false, false});
    stations_.push_back({4,  "Fusion Core Access Panel",  CompartmentId::Engineering, { 0.0,  0.0, 0.0}, ShipComponentType::Reactor,           false, false});
    stations_.push_back({5,  "Main Power Bus Breaker",    CompartmentId::Engineering, { 0.6,  1.6, 0.0}, ShipComponentType::PowerDistribution, false, false});
    stations_.push_back({6,  "Helion Drive Manifold",     CompartmentId::Engineering, {-1.8,  0.0, 0.0}, ShipComponentType::MainDrive,         false, false});
    stations_.push_back({7,  "Deflector Field Coil Bay",  CompartmentId::Engineering, { 0.6, -1.6, 0.0}, ShipComponentType::ShieldGenerator,   false, false});
    stations_.push_back({8,  "O2 Scrubber Cabinet",       CompartmentId::CargoBay,    {-4.0,  1.7, 0.0}, ShipComponentType::LifeSupport,       false, false});
    stations_.push_back({9,  "Amber Radiator Valve",      CompartmentId::CargoBay,    {-4.8, -1.7, 0.0}, ShipComponentType::ThermalRadiators,  false, false});
    stations_.push_back({10, "Spare Parts Locker",        CompartmentId::CargoBay,    {-5.4,  0.0, 0.0}, ShipComponentType::HullPlating,       false, true});
    stations_.push_back({11, "RCS Thruster Inspection",   CompartmentId::Airlock,     {-7.8,  1.0, 0.0}, ShipComponentType::ManeuveringRCS,    false, false});
    stations_.push_back({12, "Ceramic Hull Frame Hatch",  CompartmentId::Airlock,     {-8.2, -1.0, 0.0}, ShipComponentType::HullPlating,       false, false});

    SyncDoorPressureFlags();
}

bool InteriorSimulation::IsCompartmentPressurized(CompartmentId compartment) const
{
    return pressurized_[CompIdx(compartment)];
}

void InteriorSimulation::SetCompartmentPressurized(CompartmentId compartment, bool pressurized)
{
    pressurized_[CompIdx(compartment)] = pressurized;
    SyncDoorPressureFlags();
}

void InteriorSimulation::SyncDoorPressureFlags()
{
    for (auto& d : doors_)
    {
        d.bPressurizedSideA = pressurized_[CompIdx(d.compartmentA)];
        d.bPressurizedSideB = pressurized_[CompIdx(d.compartmentB)];
    }
}

bool InteriorSimulation::ExitPilotSeat(AutopilotMode autopilot, const FlightState& activeFlight)
{
    if (player_.controlMode != PlayerControlMode::Piloting || !player_.bSeatedAtHelm)
    {
        return false;
    }

    lastHandoffFlight_ = activeFlight;
    player_.controlMode = PlayerControlMode::OnFootInterior;
    player_.autopilotMode = autopilot;
    player_.currentCompartment = CompartmentId::Cockpit;
    player_.localPositionMeters = {4.2, 0.0, 0.0};
    player_.bSeatedAtHelm = false;
    return true;
}

bool InteriorSimulation::EnterPilotSeat(const FlightState& activeFlight)
{
    if (player_.controlMode == PlayerControlMode::Piloting ||
        player_.currentCompartment != CompartmentId::Cockpit)
    {
        return false;
    }

    lastHandoffFlight_ = activeFlight;
    player_.controlMode = PlayerControlMode::Piloting;
    player_.autopilotMode = AutopilotMode::Manual;
    player_.localPositionMeters = {5.2, 0.0, 0.4};
    player_.bSeatedAtHelm = true;
    return true;
}

FlightInput InteriorSimulation::BuildAutopilotFlightInput(const FlightState& activeFlight) const
{
    FlightInput out;
    out.linearThrottle = {0.0, 0.0, 0.0};
    out.angularInput = {0.0, 0.0, 0.0};

    switch (player_.autopilotMode)
    {
    case AutopilotMode::CoastInertial:
        out.bFlightAssistEnabled = false;
        break;
    case AutopilotMode::HoldAttitude:
    case AutopilotMode::OrbitalHold:
        // Counter-rotate gently to null angular drift while preserving translational orbit.
        out.bFlightAssistEnabled = true;
        out.angularInput = {
            std::clamp(-activeFlight.angularVelocityRadPs.x * 2.0, -1.0, 1.0),
            std::clamp(-activeFlight.angularVelocityRadPs.y * 2.0, -1.0, 1.0),
            std::clamp(-activeFlight.angularVelocityRadPs.z * 2.0, -1.0, 1.0)
        };
        break;
    case AutopilotMode::Manual:
    default:
        out.bFlightAssistEnabled = true;
        break;
    }
    return out;
}

BulkheadDoor* InteriorSimulation::FindDoor(uint32_t doorId)
{
    for (auto& d : doors_)
    {
        if (d.id == doorId) return &d;
    }
    return nullptr;
}

const BulkheadDoor* InteriorSimulation::FindDoor(uint32_t doorId) const
{
    for (const auto& d : doors_)
    {
        if (d.id == doorId) return &d;
    }
    return nullptr;
}

InteractableStation* InteriorSimulation::FindStation(uint32_t stationId)
{
    for (auto& s : stations_)
    {
        if (s.id == stationId) return &s;
    }
    return nullptr;
}

const InteractableStation* InteriorSimulation::FindStation(uint32_t stationId) const
{
    for (const auto& s : stations_)
    {
        if (s.id == stationId) return &s;
    }
    return nullptr;
}

const InteractableStation* InteriorSimulation::FindStationByComponent(ShipComponentType type) const
{
    for (const auto& s : stations_)
    {
        if (!s.bIsPilotSeat && !s.bIsPartsLocker && s.linkedComponentType == type)
        {
            return &s;
        }
    }
    return nullptr;
}

bool InteriorSimulation::ToggleDoor(uint32_t doorId, bool bOverridePressureSafety)
{
    BulkheadDoor* d = FindDoor(doorId);
    if (!d || d->bLocked)
    {
        return false;
    }

    if (d->bOpen)
    {
        d->bOpen = false;
        return true;
    }

    // Prevent opening a bulkhead between pressurized and depressurized compartments unless overridden.
    if (!bOverridePressureSafety && (d->bPressurizedSideA != d->bPressurizedSideB))
    {
        return false;
    }

    d->bOpen = true;
    return true;
}

bool InteriorSimulation::SetDoorLocked(uint32_t doorId, bool locked)
{
    BulkheadDoor* d = FindDoor(doorId);
    if (!d) return false;
    d->bLocked = locked;
    return true;
}

bool InteriorSimulation::HasOpenPath(CompartmentId from, CompartmentId to) const
{
    if (from == to) return true;
    std::array<bool, 4> visited{false, false, false, false};
    std::queue<CompartmentId> q;
    visited[CompIdx(from)] = true;
    q.push(from);

    while (!q.empty())
    {
        const CompartmentId cur = q.front();
        q.pop();
        for (const auto& d : doors_)
        {
            if (!d.bOpen) continue;
            if (d.compartmentA == cur && !visited[CompIdx(d.compartmentB)])
            {
                if (d.compartmentB == to) return true;
                visited[CompIdx(d.compartmentB)] = true;
                q.push(d.compartmentB);
            }
            else if (d.compartmentB == cur && !visited[CompIdx(d.compartmentA)])
            {
                if (d.compartmentA == to) return true;
                visited[CompIdx(d.compartmentA)] = true;
                q.push(d.compartmentA);
            }
        }
    }
    return false;
}

bool InteriorSimulation::MoveToCompartment(CompartmentId target)
{
    if (player_.controlMode != PlayerControlMode::OnFootInterior)
    {
        return false;
    }
    if (!HasOpenPath(player_.currentCompartment, target))
    {
        return false;
    }

    player_.currentCompartment = target;
    switch (target)
    {
    case CompartmentId::Cockpit:     player_.localPositionMeters = { 4.2, 0.0, 0.0}; break;
    case CompartmentId::Engineering: player_.localPositionMeters = { 0.0, 0.0, 0.0}; break;
    case CompartmentId::CargoBay:    player_.localPositionMeters = {-4.5, 0.0, 0.0}; break;
    case CompartmentId::Airlock:     player_.localPositionMeters = {-7.6, 0.0, 0.0}; break;
    }
    return true;
}

bool InteriorSimulation::DiagnoseStation(uint32_t stationId, ShipSystemsManager& systems)
{
    if (player_.controlMode != PlayerControlMode::OnFootInterior) return false;
    const InteractableStation* st = FindStation(stationId);
    if (!st || st->bIsPilotSeat || st->bIsPartsLocker || st->compartment != player_.currentCompartment)
    {
        return false;
    }
    ShipComponent* comp = systems.FindByType(st->linkedComponentType);
    if (!comp) return false;
    return systems.DiagnoseComponent(comp->id);
}

bool InteriorSimulation::IsolateStation(uint32_t stationId, bool isolated, ShipSystemsManager& systems)
{
    if (player_.controlMode != PlayerControlMode::OnFootInterior) return false;
    const InteractableStation* st = FindStation(stationId);
    if (!st || st->bIsPilotSeat || st->bIsPartsLocker || st->compartment != player_.currentCompartment)
    {
        return false;
    }
    ShipComponent* comp = systems.FindByType(st->linkedComponentType);
    if (!comp) return false;
    return systems.IsolateComponent(comp->id, isolated);
}

bool InteriorSimulation::RepairStation(uint32_t stationId, ShipSystemsManager& systems, int32_t& ioAvailableParts, double repairAmount)
{
    if (player_.controlMode != PlayerControlMode::OnFootInterior) return false;
    const InteractableStation* st = FindStation(stationId);
    if (!st || st->bIsPilotSeat || st->bIsPartsLocker || st->compartment != player_.currentCompartment)
    {
        return false;
    }
    ShipComponent* comp = systems.FindByType(st->linkedComponentType);
    if (!comp) return false;
    return systems.RepairComponent(comp->id, ioAvailableParts, repairAmount);
}

const char* InteriorSimulation::CompartmentName(CompartmentId compartment)
{
    switch (compartment)
    {
    case CompartmentId::Cockpit:     return "Cockpit";
    case CompartmentId::Engineering: return "Engineering";
    case CompartmentId::CargoBay:    return "CargoBay";
    case CompartmentId::Airlock:     return "Airlock";
    }
    return "Unknown";
}

} // namespace SpacewarCore
