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

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Assets")
    TObjectPtr<UStaticMesh> SphereMeshAsset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Assets")
    TObjectPtr<UStaticMesh> AsteroidMeshAsset;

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
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> PlanetMeshes;
};
