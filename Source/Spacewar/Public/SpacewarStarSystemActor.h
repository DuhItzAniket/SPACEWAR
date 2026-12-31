// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/UniverseTypes.h"
#include "SpacewarStarSystemActor.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class USpacewarStarfieldComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Instantiates a generated SpacewarCore StarSystemData into Unreal Engine 5.9:
 * - Primary star mesh + local point light (not galaxy-wide point lights)
 * - Procedural planet sphere meshes at explicitly compressed orbital transforms
 * - Instanced asteroid belt (single draw batch)
 * - GPU-batched neighboring sector starfield
 */
UCLASS()
class SPACEWAR_API ASpacewarStarSystemActor : public AActor
{
    GENERATED_BODY()

public:
    ASpacewarStarSystemActor();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|StarSystem")
    void BuildFromActiveSubsystem();

    void BuildFromData(
        const SpacewarCore::StarSystemData& SystemData,
        const SpacewarCore::OriginShiftFrame& OriginFrame,
        const SpacewarCore::ScaleModel& Scale);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    int32 GetBuiltStarCount() const { return BuiltStarCount; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    int32 GetBuiltPlanetCount() const { return PlanetMeshes.Num(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    int32 GetBuiltRingCount() const { return RingMeshes.Num(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    int32 GetBuiltAtmosphereCount() const { return AtmosphereMeshes.Num(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    int32 GetBuiltNebulaCount() const { return NebulaMeshes.Num(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    bool IsUsingAuthoredMaterials() const { return bUsingAuthoredMaterials; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    bool HasBuiltBeaconMarker() const { return BeaconMesh != nullptr; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    int32 GetAsteroidInstanceCount() const;

    /**
     * Zero-pop floating-origin rebase: re-anchors the whole assembled system (stars, companions,
     * planets, atmospheres, rings, nebulae, beacon, asteroid ISM, starfield) to the current origin
     * by moving the actor root only. No meshes are destroyed or recreated.
     */
    void RefreshTransformsFromOrigin(const SpacewarCore::OriginShiftFrame& OriginFrame);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|StarSystem")
    int32 GetOriginRefreshCount() const { return OriginRefreshCount; }

    UStaticMeshComponent* GetPlanetMeshComponent(int32 PlanetIndex) const
    {
        return PlanetMeshes.IsValidIndex(PlanetIndex) ? PlanetMeshes[PlanetIndex].Get() : nullptr;
    }

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Assets")
    TObjectPtr<UStaticMesh> SphereMeshAsset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Assets")
    TObjectPtr<UStaticMesh> RingMeshAsset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Assets")
    TObjectPtr<UStaticMesh> AsteroidMeshAsset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Assets")
    TObjectPtr<UStaticMesh> PlaneMeshAsset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Scale")
    double OrbitalDistanceCompression = 1.0e-5;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Scale")
    double BodyRadiusCompression = 1.0e-3;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USceneComponent> SystemRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> PrimaryStarMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UPointLightComponent> PrimaryStarLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UInstancedStaticMeshComponent> AsteroidBeltISM;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USpacewarStarfieldComponent> StarfieldComponent;

protected:
    virtual void BeginPlay() override;

private:
    int32 BuiltStarCount = 0;
    bool bUsingAuthoredMaterials = false;

    SpacewarCore::Vec3d BuildOriginMeters{};
    double BuildDistanceCompression = 1.0e-5;
    FVector BaseActorLocationCm = FVector::ZeroVector;
    bool bBaseActorLocationCaptured = false;
    int32 OriginRefreshCount = 0;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> CompanionStarMeshes;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> PlanetMeshes;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> AtmosphereMeshes;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> RingMeshes;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> NebulaMeshes;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BeaconMesh;
};
