// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarInteriorComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarShipSystemsComponent.h"

USpacewarInteriorComponent::USpacewarInteriorComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool USpacewarInteriorComponent::ExitPilotSeat(USpacewarFlightComponent* FlightComponent, bool bHoldAttitude)
{
    if (!FlightComponent) return false;
    const SpacewarCore::AutopilotMode Mode = bHoldAttitude
        ? SpacewarCore::AutopilotMode::HoldAttitude
        : SpacewarCore::AutopilotMode::CoastInertial;
    return Simulation.ExitPilotSeat(Mode, FlightComponent->GetFlightState());
}

bool USpacewarInteriorComponent::EnterPilotSeat(USpacewarFlightComponent* FlightComponent)
{
    if (!FlightComponent) return false;
    return Simulation.EnterPilotSeat(FlightComponent->GetFlightState());
}

bool USpacewarInteriorComponent::ToggleDoor(int32 DoorId, bool bOverridePressureSafety)
{
    return Simulation.ToggleDoor(static_cast<uint32_t>(DoorId), bOverridePressureSafety);
}

bool USpacewarInteriorComponent::MoveToCompartment(ESpacewarCompartment TargetCompartment)
{
    return Simulation.MoveToCompartment(static_cast<SpacewarCore::CompartmentId>(TargetCompartment));
}

bool USpacewarInteriorComponent::DiagnoseStation(int32 StationId, USpacewarShipSystemsComponent* ShipSystems)
{
    if (!ShipSystems) return false;
    return Simulation.DiagnoseStation(static_cast<uint32_t>(StationId), ShipSystems->GetMutableManager());
}

bool USpacewarInteriorComponent::IsolateStation(int32 StationId, bool bIsolated, USpacewarShipSystemsComponent* ShipSystems)
{
    if (!ShipSystems) return false;
    return Simulation.IsolateStation(static_cast<uint32_t>(StationId), bIsolated, ShipSystems->GetMutableManager());
}

bool USpacewarInteriorComponent::RepairStation(int32 StationId, USpacewarShipSystemsComponent* ShipSystems, double RepairAmount)
{
    if (!ShipSystems) return false;
    int32_t Parts = ShipSystems->SpareParts;
    const bool bOk = Simulation.RepairStation(static_cast<uint32_t>(StationId), ShipSystems->GetMutableManager(), Parts, RepairAmount);
    ShipSystems->SpareParts = Parts;
    return bOk;
}

ESpacewarControlMode USpacewarInteriorComponent::GetControlMode() const
{
    return static_cast<ESpacewarControlMode>(Simulation.GetPlayerState().controlMode);
}

ESpacewarCompartment USpacewarInteriorComponent::GetCurrentCompartment() const
{
    return static_cast<ESpacewarCompartment>(Simulation.GetPlayerState().currentCompartment);
}
