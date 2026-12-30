// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputActionValue.h"
#include "SpacewarShipPawn.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
class USpacewarFlightComponent;
class USpacewarShipSystemsComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ESpacewarCameraMode : uint8
{
    FirstPersonCockpit = 0,
    ThirdPersonExternal = 1
};

/**
 * Player spacecraft pawn (MV Kestrel-7 placeholder chassis).
 * Supports seamless switching between 1P Cockpit and 3P External cameras
 * WITHOUT resetting flight state, velocity, or orientation.
 */
UCLASS()
class SPACEWAR_API ASpacewarShipPawn : public APawn
{
    GENERATED_BODY()

public:
    ASpacewarShipPawn();

    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Camera")
    void ToggleCameraMode();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Camera")
    void SetCameraMode(ESpacewarCameraMode NewMode);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Camera")
    ESpacewarCameraMode GetCameraMode() const { return ActiveCameraMode; }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> HullMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UCameraComponent> CockpitCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USpringArmComponent> ExternalSpringArm;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UCameraComponent> ExternalCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USpacewarFlightComponent> FlightComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USpacewarShipSystemsComponent> ShipSystemsComponent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputMappingContext> FlightMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> MoveThrottleAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> LookTorqueAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> ToggleCameraAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> ToggleFlightAssistAction;

protected:
    virtual void BeginPlay() override;

private:
    void HandleMoveThrottle(const FInputActionValue& Value);
    void HandleLookTorque(const FInputActionValue& Value);
    void HandleToggleCamera();
    void HandleToggleAssist();

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Camera")
    ESpacewarCameraMode ActiveCameraMode = ESpacewarCameraMode::FirstPersonCockpit;
};
