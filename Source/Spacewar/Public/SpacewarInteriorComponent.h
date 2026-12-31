// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SpacewarCore/InteriorSystem.h"
#include "SpacewarInteriorComponent.generated.h"

class USpacewarFlightComponent;
class USpacewarShipSystemsComponent;

UENUM(BlueprintType)
enum class ESpacewarControlMode : uint8
{
    Piloting = 0,
    OnFootInterior = 1,
    EVA = 2
};

UENUM(BlueprintType)
enum class ESpacewarCompartment : uint8
{
    Cockpit = 0,
    Engineering = 1,
    CargoBay = 2,
    Airlock = 3
};

/**
 * Exposes MV Kestrel-7 interior traversal, bulkhead pressure interlocks,
 * seamless pilot-seat handoff (preserving USpacewarFlightComponent state),
 * and compartment-gated maintenance to UE 5.9 Blueprints and Actors.
 */
UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWAR_API USpacewarInteriorComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USpacewarInteriorComponent();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    bool ExitPilotSeat(USpacewarFlightComponent* FlightComponent, bool bHoldAttitude = true);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    bool EnterPilotSeat(USpacewarFlightComponent* FlightComponent);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    bool ToggleDoor(int32 DoorId, bool bOverridePressureSafety = false);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    bool MoveToCompartment(ESpacewarCompartment TargetCompartment);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Maintenance")
    bool DiagnoseStation(int32 StationId, USpacewarShipSystemsComponent* ShipSystems);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Maintenance")
    bool IsolateStation(int32 StationId, bool bIsolated, USpacewarShipSystemsComponent* ShipSystems);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Maintenance")
    bool RepairStation(int32 StationId, USpacewarShipSystemsComponent* ShipSystems, double RepairAmount);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    ESpacewarControlMode GetControlMode() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    ESpacewarCompartment GetCurrentCompartment() const;

    SpacewarCore::InteriorSimulation& GetMutableSimulation() { return Simulation; }
    const SpacewarCore::InteriorSimulation& GetSimulation() const { return Simulation; }

private:
    SpacewarCore::InteriorSimulation Simulation{};
};
