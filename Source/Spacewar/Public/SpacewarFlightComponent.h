// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarFlightComponent.generated.h"

/**
 * Actor component bridging SpacewarCore::FlightSimulator (6-DOF symplectic physics)
 * onto an Unreal Engine APawn without resetting momentum on camera/mode changes.
 */
UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWAR_API USpacewarFlightComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USpacewarFlightComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Flight")
    void SetLinearThrottle(FVector Throttle);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Flight")
    void SetAngularInput(FVector Angular);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Flight")
    void ToggleFlightAssist();

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Flight")
    bool IsFlightAssistEnabled() const { return CurrentInput.bFlightAssistEnabled; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Flight")
    double GetCurrentSpeedMps() const { return FlightState.velocityMps.Length(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Flight")
    double GetRemainingPropellantKg() const { return FlightState.propellantKg; }

    SpacewarCore::FlightState& GetMutableFlightState() { return FlightState; }
    const SpacewarCore::FlightState& GetFlightState() const { return FlightState; }

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Scale")
    double OrbitalDistanceCompression = 1.0e-5;

private:
    SpacewarCore::FlightConfig FlightConfig{};
    SpacewarCore::FlightState FlightState{};
    SpacewarCore::FlightInput CurrentInput{};
};
