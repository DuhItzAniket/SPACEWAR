// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SpacewarCore/ShipSystems.h"
#include "SpacewarShipSystemsComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnShipWarningChanged, const FString&, WarningKey, bool, bActive);

UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWAR_API USpacewarShipSystemsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USpacewarShipSystemsComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|ShipSystems")
    double GetMainDriveEfficiency() const { return Manager.GetMainDriveEfficiency(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|ShipSystems")
    double GetRCSEfficiency() const { return Manager.GetRCSEfficiency(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|ShipSystems")
    double GetHullTemperatureK() const { return Manager.GetTelemetry().hullTemperatureK; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|ShipSystems")
    double GetOxygenLevel() const { return Manager.GetOxygenLevel(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|ShipSystems")
    double GetHullIntegrity() const { return Manager.GetHullIntegrity(); }

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|ShipSystems")
    bool RepairComponentById(int64 ComponentId, double Amount);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Inventory")
    int32 SpareParts = 48;

    UPROPERTY(BlueprintAssignable, Category="SPACEWAR|Events")
    FOnShipWarningChanged OnShipWarningChanged;

    SpacewarCore::ShipSystemsManager& GetMutableManager() { return Manager; }

private:
    SpacewarCore::ShipSystemsManager Manager{};
    bool bPrevBrownout = false;
    bool bPrevOverheat = false;
    bool bPrevOxygen = false;
};
