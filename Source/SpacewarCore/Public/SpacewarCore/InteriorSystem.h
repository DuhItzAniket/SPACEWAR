// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/CoreTypes.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarCore/ShipSystems.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SpacewarCore
{

enum class PlayerControlMode : uint32_t
{
    Piloting = 0,
    OnFootInterior = 1,
    EVA = 2
};

enum class AutopilotMode : uint32_t
{
    Manual = 0,
    CoastInertial = 1,
    HoldAttitude = 2,
    OrbitalHold = 3
};

struct BulkheadDoor
{
    uint32_t id = 0;
    std::string name;
    CompartmentId compartmentA = CompartmentId::Cockpit;
    CompartmentId compartmentB = CompartmentId::Engineering;
    bool bOpen = true;
    bool bLocked = false;
    bool bPressurizedSideA = true;
    bool bPressurizedSideB = true;
};

struct InteractableStation
{
    uint32_t id = 0;
    std::string name;
    CompartmentId compartment = CompartmentId::Cockpit;
    Vec3d localPosMeters{};
    ShipComponentType linkedComponentType = ShipComponentType::HullPlating;
    bool bIsPilotSeat = false;
    bool bIsPartsLocker = false;
};

struct InteriorPlayerState
{
    PlayerControlMode controlMode = PlayerControlMode::Piloting;
    AutopilotMode autopilotMode = AutopilotMode::Manual;
    CompartmentId currentCompartment = CompartmentId::Cockpit;
    Vec3d localPositionMeters{};
    bool bSeatedAtHelm = true;
};

// Walkable 4-compartment interior simulation for the MV Kestrel-7 (Phases 2 & 3).
// Enforces bulkhead connectivity, airlock pressurization safety, pilot-seat handoff
// preserving live FlightState, and compartment-gated physical maintenance actions.
class SPACEWARCORE_API InteriorSimulation
{
public:
    InteriorSimulation();

    void InitializeDefaultKestrel7();

    const InteriorPlayerState& GetPlayerState() const { return player_; }
    const std::vector<BulkheadDoor>& GetDoors() const { return doors_; }
    const std::vector<InteractableStation>& GetStations() const { return stations_; }
    const FlightState& GetLastHandoffFlightSnapshot() const { return lastHandoffFlight_; }

    bool IsCompartmentPressurized(CompartmentId compartment) const;
    void SetCompartmentPressurized(CompartmentId compartment, bool pressurized);

    // Exits the pilot seat into OnFootInterior mode while preserving the ship's exact
    // velocity, angular velocity, orientation, and position snapshot.
    bool ExitPilotSeat(AutopilotMode autopilot, const FlightState& activeFlight);

    // Returns from Cockpit on-foot position to the helm while preserving activeFlight.
    bool EnterPilotSeat(const FlightState& activeFlight);

    // Computes neutral/stabilized flight input according to the active autopilot mode
    // while the player walks inside the ship.
    FlightInput BuildAutopilotFlightInput(const FlightState& activeFlight) const;

    // Toggles a bulkhead door. Blocks opening across a pressurized/depressurized boundary
    // unless bOverridePressureSafety is true.
    bool ToggleDoor(uint32_t doorId, bool bOverridePressureSafety = false);
    bool SetDoorLocked(uint32_t doorId, bool locked);

    // Moves the on-foot player to target compartment if connected by an open bulkhead path.
    bool MoveToCompartment(CompartmentId target);

    // Compartment-gated physical maintenance wrappers forwarding to ShipSystemsManager.
    bool DiagnoseStation(uint32_t stationId, ShipSystemsManager& systems);
    bool IsolateStation(uint32_t stationId, bool isolated, ShipSystemsManager& systems);
    bool RepairStation(uint32_t stationId, ShipSystemsManager& systems, int32_t& ioAvailableParts, double repairAmount);

    // Helper lookups
    BulkheadDoor* FindDoor(uint32_t doorId);
    const BulkheadDoor* FindDoor(uint32_t doorId) const;
    InteractableStation* FindStation(uint32_t stationId);
    const InteractableStation* FindStation(uint32_t stationId) const;
    const InteractableStation* FindStationByComponent(ShipComponentType type) const;

    static const char* CompartmentName(CompartmentId compartment);

private:
    bool HasOpenPath(CompartmentId from, CompartmentId to) const;
    void SyncDoorPressureFlags();

    InteriorPlayerState player_{};
    std::vector<BulkheadDoor> doors_;
    std::vector<InteractableStation> stations_;
    bool pressurized_[4] = {true, true, true, true};
    FlightState lastHandoffFlight_{};
};

} // namespace SpacewarCore
