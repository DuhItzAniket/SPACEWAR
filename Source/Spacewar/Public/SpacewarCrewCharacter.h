// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarCrewCharacter.generated.h"

class AController;
class APlayerController;
class ASpacewarInteriorActor;
class ASpacewarShipPawn;
class UCameraComponent;
class UInputAction;
class UInputComponent;
class UInputMappingContext;
class UPointLightComponent;
struct FSpacewarInteriorStationPoint;

UENUM(BlueprintType)
enum class ESpacewarInteractTargetType : uint8
{
    None = 0,
    BulkheadDoor = 1,
    PilotSeat = 2,
    PartsLocker = 3,
    SystemStation = 4
};

USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarInteractTarget
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Crew")
    ESpacewarInteractTargetType TargetType = ESpacewarInteractTargetType::None;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Crew")
    int32 TargetId = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Crew")
    FString DisplayName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Crew")
    FString ActionPrompt;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Crew")
    FVector LocalLocationCm = FVector::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Crew")
    float DistanceCm = 0.0f;

    bool IsValid() const { return TargetType != ESpacewarInteractTargetType::None && TargetId > 0; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCrewReturnedToPilotSeat, ASpacewarCrewCharacter*, CrewCharacter, ASpacewarShipPawn*, ShipPawn);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCrewInteractionExecuted, const FSpacewarInteractTarget&, Target, const FString&, StatusMessage);

/**
 * First-person walkable crew character operating strictly inside the MV Kestrel-7's
 * attached local coordinate frame (ASpacewarInteriorActor).
 *
 * Movement, look rotation, bulkhead traversal, and explicit station maintenance controls
 * ([E] Diagnose/Interact/Sit, [I] Toggle Isolation Breaker, [R] Physical Repair,
 * [T] Toggle Nearest Bulkhead Door, [F] Return to Pilot Seat from Cockpit) run entirely
 * in ship-local space so exiting or re-entering the pilot seat NEVER resets
 * USpacewarFlightComponent velocity, orientation, or orbital state.
 */
UCLASS()
class SPACEWAR_API ASpacewarCrewCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ASpacewarCrewCharacter();

    virtual void Tick(float DeltaTime) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void PossessedBy(AController* NewController) override;
    virtual void UnPossessed() override;

    // Transitions the player from ASpacewarShipPawn into the physical interior without altering flight velocity/orbit.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool EnterInteriorFromShip(
        ASpacewarShipPawn* InShip,
        ASpacewarInteriorActor* InInterior,
        APlayerController* InPlayerController = nullptr,
        bool bHoldAttitude = true);

    // Returns control from the Cockpit to ASpacewarShipPawn without altering USpacewarFlightComponent state.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool RequestReturnToPilotSeat(bool bForceMoveToCockpit = false);

    // Moves the character in the ship's local XY deck plane using forward/right normalized input.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    void ApplyLocalMovement(FVector2D ForwardRightInput, float DeltaTime);

    // Rotates ship-local first-person yaw & clamped pitch without touching world gravity/ControlRotation.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    void ApplyLocalLookDelta(FVector2D YawPitchDeltaDeg);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    void SetLocalLookAngles(float InYawDeg, float InPitchDeg);

    // Moves directly to another compartment if an open bulkhead path exists in USpacewarInteriorComponent.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool TeleportToCompartment(ESpacewarCompartment TargetCompartment);

    // Recomputes the station or bulkhead door currently in the player's first-person look cone.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    FSpacewarInteractTarget RefreshFocusedInteractable();

    // [E] Context-sensitive interact: Diagnose/Interact station, sit at Pilot Seat, inspect locker, or toggle focused door.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool TriggerInteract();

    // [T] Toggles the focused or nearest adjoining bulkhead door (respecting pressure interlocks).
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool ToggleNearestBulkheadDoor(bool bOverridePressureSafety = false);

    // [C] Cycles Ventral Airlock depressurization/re-pressurization when in CargoBay or Airlock.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Airlock")
    bool TriggerAirlockCycle();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool InteractWithDoor(int32 DoorId, bool bOverridePressureSafety = false);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool InteractWithStation(int32 StationId);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool DiagnoseFocusedStation();

    // [I] Toggles isolation breaker at the focused or nearest station in the current compartment.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool ToggleIsolateFocusedStation();

    // [R] Executes physical repair (consuming spare parts & enforcing isolation safety) at focused or nearest station.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    bool RepairFocusedStation(double InRepairAmount = 0.5);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Crew")
    void ToggleHelmetLight();

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    FVector GetShipLocalPositionCm() const { return ShipLocalPositionCm; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    float GetLocalYawDeg() const { return LocalYawDeg; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    float GetLocalPitchDeg() const { return LocalPitchDeg; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    ESpacewarCompartment GetCurrentCompartment() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    FSpacewarInteractTarget GetFocusedInteractable() const { return FocusedTarget; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    FString GetFocusedInteractionPrompt() const { return FocusedTarget.ActionPrompt; }

    // Rich live HUD telemetry line for the focused (or nearest) station / bulkhead door.
    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    FString GetFocusedStationStatusText() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    FString GetLastInteractionStatus() const { return LastInteractionStatus; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    bool IsActiveInInterior() const { return bActiveInInterior; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    bool IsHelmetLightEnabled() const { return bHelmetLightEnabled; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    ASpacewarShipPawn* GetOwningShip() const { return OwningShip.Get(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Crew")
    ASpacewarInteriorActor* GetInteriorActor() const { return InteriorActor.Get(); }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Camera")
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> SuitHelmetLight;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputMappingContext> CrewMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> MoveAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> LookAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> InteractAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> IsolateAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> RepairAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> ToggleDoorAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> CycleAirlockAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> ReturnToSeatAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> HelmetLightAction;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Crew")
    float WalkSpeedCmPerSec = 240.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Crew")
    float MouseSensitivity = 1.25f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Crew")
    bool bInvertPitch = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Crew")
    float MaxInteractDistanceCm = 260.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Crew")
    double DefaultRepairStepAmount = 0.5;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Crew")
    bool bHideShipPlaceholderHullOnFoot = true;

    UPROPERTY(BlueprintAssignable, Category="SPACEWAR|Events")
    FOnCrewReturnedToPilotSeat OnReturnedToPilotSeat;

    UPROPERTY(BlueprintAssignable, Category="SPACEWAR|Events")
    FOnCrewInteractionExecuted OnInteractionExecuted;

protected:
    virtual void BeginPlay() override;

private:
    void EnsureRuntimeInputAssets();
    void ApplyInputContextToController(APlayerController* PC, bool bAdd);
    void SyncRelativeTransformToInterior();
    void SyncCompartmentWithSimulation();
    int32 FindBestMaintenanceStationId() const;
    int32 FindNearestBulkheadDoorId(float MaxDistanceCm) const;
    FString BuildStationActionPrompt(const FSpacewarInteriorStationPoint& Station) const;
    FString BuildStationStatusReadout(const FSpacewarInteriorStationPoint& Station) const;

    void HandleMove(const FInputActionValue& Value);
    void HandleLook(const FInputActionValue& Value);
    void HandleInteract();
    void HandleIsolate();
    void HandleRepair();
    void HandleToggleNearestDoor();
    void HandleCycleAirlock();
    void HandleReturnToSeat();
    void HandleToggleHelmetLight();
    void HandleSelectCompartment0();
    void HandleSelectCompartment1();
    void HandleSelectCompartment2();
    void HandleSelectCompartment3();

    TWeakObjectPtr<ASpacewarShipPawn> OwningShip;
    TWeakObjectPtr<ASpacewarInteriorActor> InteriorActor;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> RuntimeCrewMappingContext = nullptr;

    FVector ShipLocalPositionCm = FVector(420.0, 0.0, 0.0);
    float LocalYawDeg = 0.0f;
    float LocalPitchDeg = 0.0f;
    FVector2D PendingMoveInput = FVector2D::ZeroVector;

    FSpacewarInteractTarget FocusedTarget{};
    FString LastInteractionStatus;

    bool bActiveInInterior = false;
    bool bHidShipHullMesh = false;
    bool bHelmetLightEnabled = false;
};
