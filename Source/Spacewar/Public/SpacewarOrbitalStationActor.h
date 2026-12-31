// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpacewarOrbitalStationActor.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class USpacewarFlightComponent;
class USpacewarShipSystemsComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * Physical orbital waystation (Heliosphere Relay Waystation) built from PBR-clad
 * procedural meshes (central docking spine, counter-rotating habitation rings,
 * glowing teal/amber docking collar, solar/radiator arrays, and nav beacons).
 *
 * Supports zero-pop floating-origin rebasing via ApplyOriginShiftCm and provides
 * full orbital docking resupply/repair services via ExecuteDockingService.
 */
UCLASS()
class SPACEWAR_API ASpacewarOrbitalStationActor : public AActor
{
    GENERATED_BODY()

public:
    ASpacewarOrbitalStationActor();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostInitializeComponents() override;
    virtual void Tick(float DeltaTime) override;

    /** Constructs the PBR-clad waystation geometry (idempotent). */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Station")
    void BuildStationGeometry();

    /** Advances counter-rotating habitation rings and docking beacon pulse (callable from tests). */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Station")
    void StepStationAnimation(float DeltaTime);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    FString GetStationName() const { return StationName; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    double GetDockingRadiusCm() const { return DockingRadiusCm; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    bool IsLocationInDockingRange(const FVector& WorldLocCm) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    double GetDistanceToLocationMeters(const FVector& WorldLocCm) const;

    /** Floating-origin rebase: shifts station world transform cleanly without teleport pop. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Origin")
    void ApplyOriginShiftCm(const FVector& ShiftCm);

    /**
     * Full orbital docking overhaul:
     *  - Refuels propellant up to MaxPropellantKg
     *  - Clears isolation & repairs all damaged ship components to 100%
     *  - Cools hull temperature to 295 K and restores oxygen & shields to 100%
     *  - Tops up spare parts inventory to MaxSpareParts
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Station")
    bool ExecuteDockingService(
        USpacewarFlightComponent* FlightComp,
        USpacewarShipSystemsComponent* ShipSys,
        int32 MaxSpareParts,
        double MaxPropellantKg,
        int32& OutPartsRestored,
        double& OutFuelAdded,
        int32& OutComponentsRepaired);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    int32 GetBuiltMeshCount() const { return GeneratedMeshes.Num(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    bool IsUsingAuthoredMaterials() const { return bUsingAuthoredPbrMaterials; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    float GetOuterRingYawDeg() const { return OuterRingYawDeg; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    float GetCounterRingYawDeg() const { return CounterRingYawDeg; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Station")
    int32 GetTotalServicesCompleted() const { return TotalServicesCompleted; }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Station")
    TObjectPtr<USceneComponent> StationRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Station")
    TObjectPtr<USceneComponent> OuterHabRingPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Station")
    TObjectPtr<USceneComponent> InnerCounterRingPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> DockingBayLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> CoreBeaconLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Station")
    TObjectPtr<UTextRenderComponent> StationCallsignText;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Station")
    FString StationName = TEXT("Heliosphere Relay Waystation");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Station", meta=(ClampMin="1000.0"))
    double DockingRadiusCm = 45000.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Station")
    float OuterRingSpinDegPerSec = 6.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Station")
    float CounterRingSpinDegPerSec = -9.5f;

protected:
    virtual void BeginPlay() override;

private:
    UStaticMeshComponent* AddStationMesh(
        USceneComponent* Parent,
        UStaticMesh* MeshAsset,
        const FString& NameHint,
        const FVector& RelLocCm,
        const FRotator& RelRot,
        const FVector& RelScale,
        UMaterialInterface* BaseMat,
        const FLinearColor& Color,
        bool bIsEmissive,
        float Metallic = 0.42f,
        float Roughness = 0.46f,
        float EmissiveIntensity = 1.5f,
        UMaterialInstanceDynamic** OutMID = nullptr);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> GeneratedMeshes;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DockingCollarMID = nullptr;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> NavBeaconMIDs;

    bool bStationBuilt = false;
    bool bUsingAuthoredPbrMaterials = false;
    float OuterRingYawDeg = 0.0f;
    float CounterRingYawDeg = 0.0f;
    float AnimationElapsedSec = 0.0f;
    float ServiceFlashRemainingSec = 0.0f;
    int32 TotalServicesCompleted = 0;
};
