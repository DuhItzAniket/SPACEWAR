// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputActionValue.h"
#include "SpacewarShipPawn.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UPointLightComponent;
class USpringArmComponent;
class USpacewarCombatComponent;
class USpacewarExplorationComponent;
class USpacewarFlightComponent;
class USpacewarInteriorComponent;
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
 * Integrates 6-DOF flight, ship systems, interior seat handoff, combat,
 * exploration scanner, and seamless 1P Cockpit / 3P Chase camera switching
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

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|HUD")
    void ToggleStarSystemMap();

    UFUNCTION(BlueprintPure, Category="SPACEWAR|HUD")
    bool IsStarSystemMapVisible() const { return bShowStarSystemMap; }

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    void TogglePilotSeat();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    void MoveInteriorCompartment(int32 CompartmentIndex);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Combat")
    bool FirePrimaryWeapon();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Exploration")
    int32 TriggerSensorScan();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Maintenance")
    bool TriggerQuickRepair();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> HullMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UPointLightComponent> CockpitLight;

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

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USpacewarInteriorComponent> InteriorComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USpacewarCombatComponent> CombatComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USpacewarExplorationComponent> ExplorationComponent;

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

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> ToggleMapAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> ToggleSeatAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> FireWeaponAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> SensorScanAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="SPACEWAR|Input")
    TObjectPtr<UInputAction> QuickRepairAction;

protected:
    virtual void BeginPlay() override;

private:
    void EnsureRuntimeInputAssets();
    void HandleMoveThrottle(const FInputActionValue& Value);
    void HandleLookTorque(const FInputActionValue& Value);
    void HandleToggleCamera();
    void HandleToggleAssist();
    void HandleToggleMap();
    void HandleToggleSeat();
    void HandleFireWeapon();
    void HandleSensorScan();
    void HandleQuickRepair();
    void HandleSelectCompartment0();
    void HandleSelectCompartment1();
    void HandleSelectCompartment2();
    void HandleSelectCompartment3();

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Camera")
    ESpacewarCameraMode ActiveCameraMode = ESpacewarCameraMode::ThirdPersonExternal;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|HUD")
    bool bShowStarSystemMap = false;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> RuntimeMappingContext;
};
