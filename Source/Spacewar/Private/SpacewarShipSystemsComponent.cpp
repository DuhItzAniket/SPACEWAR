// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarShipSystemsComponent.h"

USpacewarShipSystemsComponent::USpacewarShipSystemsComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void USpacewarShipSystemsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    Manager.Update(static_cast<double>(DeltaTime), 0.0);

    const SpacewarCore::ShipTelemetry& T = Manager.GetTelemetry();
    if (T.bBrownoutActive != bPrevBrownout)
    {
        bPrevBrownout = T.bBrownoutActive;
        OnShipWarningChanged.Broadcast(TEXT("BROWNOUT"), bPrevBrownout);
    }
    if (T.bOverheatWarning != bPrevOverheat)
    {
        bPrevOverheat = T.bOverheatWarning;
        OnShipWarningChanged.Broadcast(TEXT("OVERHEAT"), bPrevOverheat);
    }
    if (T.bOxygenWarning != bPrevOxygen)
    {
        bPrevOxygen = T.bOxygenWarning;
        OnShipWarningChanged.Broadcast(TEXT("OXYGEN_LOW"), bPrevOxygen);
    }
}

bool USpacewarShipSystemsComponent::RepairComponentById(int64 ComponentId, double Amount)
{
    return Manager.RepairComponent(SpacewarCore::ComponentID(static_cast<uint64_t>(ComponentId)), SpareParts, Amount);
}
