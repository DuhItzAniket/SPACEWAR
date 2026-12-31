// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SpacewarCore/ExpansionSystems.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarFlightComponent.generated.h"

class USpacewarUniverseSubsystem;

/**
 * Actor component bridging SpacewarCore::FlightSimulator (6-DOF symplectic physics)
 * onto an Unreal Engine APawn without resetting momentum on camera/mode changes.
 *
 * Owns the zero-pop floating-origin rebase: whenever USpacewarUniverseSubsystem's
 * OriginShiftFrame recenters on the ship, every ASpacewarStarSystemActor, hostile
 * ASpacewarEnemyShipActor, live ASpacewarProjectileActor, and the owning pawn's chase
 * camera lag history are shifted by the exact same render-space delta in the same frame,
 * so relative (celestial - camera) positions never jump.
 */
UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWAR_API USpacewarFlightComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USpacewarFlightComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    /**
     * Advances 6-DOF flight + primary-star gravity, performs the floating-origin rebase
     * (propagating the shift to all world actors), and updates the owner's render transform.
     * Called by TickComponent; directly callable from headless automation tests.
     */
    void StepFlight(float DeltaTime, USpacewarUniverseSubsystem* UniverseSubsystem);

    /**
     * Live Keplerian orbital elements relative to the active primary star. Uses the supplied
     * subsystem, else the owner's GameInstance subsystem, else the canonical Dorvi-293 debug system.
     */
    SpacewarCore::OrbitalTelemetry ComputeCurrentOrbitalTelemetry(const USpacewarUniverseSubsystem* UniverseSubsystem = nullptr) const;

    /** Display name of the primary gravity body used by ComputeCurrentOrbitalTelemetry. */
    FString GetPrimaryBodyName(const USpacewarUniverseSubsystem* UniverseSubsystem = nullptr) const;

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

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Origin")
    int32 GetOriginShiftCount() const { return OriginShiftCount; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Origin")
    FVector GetLastOriginShiftCm() const { return LastOriginShiftCm; }

    SpacewarCore::FlightState& GetMutableFlightState() { return FlightState; }
    const SpacewarCore::FlightState& GetFlightState() const { return FlightState; }

    void SetFlightConfig(const SpacewarCore::FlightConfig& InConfig) { FlightConfig = InConfig; }
    const SpacewarCore::FlightConfig& GetFlightConfig() const { return FlightConfig; }

    const SpacewarCore::HazardExposure& GetLastHazardExposure() const { return LastHazardExposure; }
    double GetEffectiveSensorMultiplier(double BaseSensorMultiplier) const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Scale")
    double OrbitalDistanceCompression = 1.0e-5;

private:
    void PropagateOriginShift(USpacewarUniverseSubsystem* UniverseSubsystem, const FVector& ShiftCm);

    SpacewarCore::FlightConfig FlightConfig{};
    SpacewarCore::FlightState FlightState{};
    SpacewarCore::FlightInput CurrentInput{};
    SpacewarCore::HazardExposure LastHazardExposure{};

    double SimTimeSec = 0.0;
    int32 OriginShiftCount = 0;
    FVector LastOriginShiftCm = FVector::ZeroVector;
};
