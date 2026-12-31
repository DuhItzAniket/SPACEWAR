// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarShipSystemsComponent.h"

USpacewarExplorationComponent::USpacewarExplorationComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

int32 USpacewarExplorationComponent::RunPassiveSensorSweep(USpacewarFlightComponent* FlightComponent, USpacewarShipSystemsComponent* ShipSystems)
{
    if (!FlightComponent || !ShipSystems) return 0;
    return Exploration.UpdatePassiveSensors(
        FlightComponent->GetFlightState().position,
        ShipSystems->GetMutableManager().GetSensorRangeMultiplier());
}

FString USpacewarExplorationComponent::GetActiveObjectiveTitle() const
{
    if (const SpacewarCore::MissionStage* Stage = Narrative.GetCurrentStage())
    {
        return UTF8_TO_TCHAR(Stage->title.c_str());
    }
    return TEXT("Act I Complete");
}
