// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpacewarHullAssembler.h"
#include "SpacewarNpcShipActor.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ENpcShipRole : uint8
{
    SurveyConvoy = 0,
    RelayPatrol = 1
};

/**
 * Friendly AI spacecraft patrolling around the Heliosphere Relay Waystation and inner system.
 * Uses USpacewarHullAssembler::BuildBulwarkSalvagerExterior (SurveyConvoy) or
 * BuildDartInterceptorExterior (RelayPatrol), carries phosphor-teal friendly IFF glow,
 * follows a deterministic closed 3D orbital circuit with soft avoidance of hostile raiders,
 * and supports zero-pop floating-origin rebasing via ApplyOriginShiftCm.
 */
UCLASS()
class SPACEWAR_API ASpacewarNpcShipActor : public AActor
{
    GENERATED_BODY()

public:
    ASpacewarNpcShipActor();

    virtual void PostInitializeComponents() override;
    virtual void Tick(float DeltaTime) override;

    /** Configures role, callsign, patrol center, orbital radius, and phase, rebuilding the PBR hull. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|NPC")
    void ConfigureNpcVessel(
        ENpcShipRole InRole,
        const FString& InCallsign,
        const FVector& InPatrolCenterCm,
        double InOrbitRadiusCm = 52000.0,
        double InInitialPhaseRad = 0.0);

    /** Builds or rebuilds the sculpted PBR hull matching ShipRole. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|NPC")
    bool RebuildNpcHull();

    /** Advances deterministic patrol motion along the inclined orbital circuit (callable from tests). */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|NPC")
    void StepPatrol(float DeltaTime);

    /** Floating-origin rebase: shifts both the actor location and its patrol center seamlessly. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Origin")
    void ApplyOriginShiftCm(const FVector& ShiftCm);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|NPC")
    FString GetCallsign() const { return Callsign; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|NPC")
    ENpcShipRole GetShipRole() const { return ShipRole; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|NPC")
    FString GetRadioHailText() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|NPC")
    FVector GetPatrolCenterWorldCm() const { return PatrolCenterWorldCm; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|NPC")
    FVector GetVelocityMps() const { return CurrentVelocityMps; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|NPC")
    int32 GetBuiltMeshCount() const { return HullRefs.TotalMeshCount; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|NPC")
    bool IsUsingAuthoredPbrMaterials() const { return HullRefs.bUsingAuthoredPbrMaterials; }

    const FSpacewarHullVisualRefs& GetHullVisualRefs() const { return HullRefs; }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USceneComponent> HullRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> FriendlyBeaconLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> FriendlyTransponderBeacon;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|NPC")
    ENpcShipRole ShipRole = ENpcShipRole::SurveyConvoy;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|NPC")
    FString Callsign = TEXT("Survey Convoy-1");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|NPC")
    FVector PatrolCenterWorldCm = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|NPC", meta=(ClampMin="5000.0"))
    double PatrolRadiusXCm = 55000.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|NPC", meta=(ClampMin="5000.0"))
    double PatrolRadiusYCm = 42000.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|NPC")
    double PatrolVerticalAmplitudeCm = 6500.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|NPC")
    double PatrolAngularSpeedRadPerSec = 0.065;

protected:
    virtual void BeginPlay() override;

private:
    FVector EvaluatePatrolPointCm(double PhaseRad) const;
    void ApplyFriendlyTransponderVisual();

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Hull")
    FSpacewarHullVisualRefs HullRefs;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> TransponderMID = nullptr;

    double CurrentPhaseRad = 0.0;
    bool bPatrolCenterInitialized = false;
    bool bHullBuilt = false;
    FVector CurrentVelocityMps = FVector::ZeroVector;
};
