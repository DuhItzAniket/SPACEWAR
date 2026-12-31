// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/UniverseTypes.h"
#include "SpacewarStarSystemActor.generated.h"

class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USkyLightComponent;
class USpacewarStarfieldComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Instantiates a generated SpacewarCore StarSystemData into Unreal Engine 5.9:
 * - 360-deg camera/origin-centered procedural starfield sky-dome (SkyBackdropMesh)
 * - GPU-batched 360-deg spectral catalog starfield (>= 600 stars, pinned at render origin)
 * - System-wide movable PrimaryStarDirectionalLight + subtle deep-space SpaceAmbientSkyLight
 * - Legible celestial presentation scale for primary/companion stars, ringed planets, and atmospheres
 * - Instanced asteroid belt (single draw batch) & live Editor Viewport preview via OnConstruction
 */
UCLASS()
class SPACEWAR_API ASpacewarStarSystemActor : public AActor
{
    GENERATED_BODY()

public:
    ASpacewarStarSystemActor();

    virtual void OnConstruction(const FTransform& Transform) override;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|StarSystem")
    void BuildFromActiveSubsystem();

    /**
     * Populates a live canonical Dorvi-293 preview anchored at (1.0 AU, 0, 0) for the
     * Unreal Editor Viewport before pressing Play (never runs automatically in PIE/Game worlds).
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|StarSystem")
    void BuildEditorPreviewDorvi293();

    /**
     * Updates PrimaryStarDirectionalLight rotation to shine from the primary star toward
     * render origin (0,0,0) and pins SkyBackdropMesh + StarfieldComponent to (0,0,0).
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|StarSystem")
    void UpdateStarLightingFromPrimaryStar();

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
     * planets, atmospheres, rings, nebulae, beacon, asteroid ISM) to the current origin by moving
     * the actor root only, while keeping SkyBackdropMesh & StarfieldComponent pinned at (0,0,0).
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

    /** 60,000 km sky-dome radius: strictly behind 25.3 AU outer planets (~3.8e9 cm) and StarfieldComponent (5.0e9 cm). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Scale")
    double SkyDomeRadiusCm = 6.0e9;

    /** Applies legible visual presentation radii for stars (~4 deg disk) and planets (~7-10 deg nearby worlds) without altering SpacewarCore physics. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Scale")
    bool bUseCelestialPresentationScale = true;

    /** Automatically builds the Dorvi-293 Editor preview in OnConstruction for non-game Editor worlds. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Editor")
    bool bAutoBuildPreviewInEditor = true;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USceneComponent> SystemRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> SkyBackdropMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> PrimaryStarMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UPointLightComponent> PrimaryStarLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UDirectionalLightComponent> PrimaryStarDirectionalLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USkyLightComponent> SpaceAmbientSkyLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UInstancedStaticMeshComponent> AsteroidBeltISM;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USpacewarStarfieldComponent> StarfieldComponent;

protected:
    virtual void BeginPlay() override;

private:
    void EnsureSkyBackdropConfigured();

    int32 BuiltStarCount = 0;
    bool bUsingAuthoredMaterials = false;
    FLinearColor PrimaryStarLightColor = FLinearColor(1.0f, 0.92f, 0.78f, 1.0f);

    SpacewarCore::Vec3d BuildOriginMeters{};
    double BuildDistanceCompression = 1.0e-5;
    FVector BaseActorLocationCm = FVector::ZeroVector;
    bool bBaseActorLocationCaptured = false;
    int32 OriginRefreshCount = 0;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> SkyBackdropMaterialInstance;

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
