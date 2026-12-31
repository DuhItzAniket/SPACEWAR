// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "SpacewarCore/UniverseTypes.h"
#include "SpacewarStarfieldComponent.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;

/**
 * GPU-batched starfield catalog component.
 * Replaces thousands of individual point-light Actors with a single instanced
 * rendering draw batch populated deterministically from SpacewarCore sectors.
 * Automatically binds /Game/Spacewar/Materials/M_SpacewarStarfield when present,
 * falling back cleanly to BasicShapeMaterial otherwise.
 */
UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWARRENDERING_API USpacewarStarfieldComponent : public UInstancedStaticMeshComponent
{
    GENERATED_BODY()

public:
    USpacewarStarfieldComponent();

    // Ensures M_SpacewarStarfield (or safe fallback) is bound and synchronized with component parameters.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Starfield")
    UMaterialInterface* EnsureStarfieldMaterialLoaded();

    // Populates instanced sky-shell markers from a deterministic SectorSummary.
    void PopulateFromSector(const SpacewarCore::SectorSummary& Sector, const SpacewarCore::GalaxyCoordLy& ViewerPosLy);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Starfield")
    bool IsUsingFallbackMaterial() const { return bUsingFallbackMaterial; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Starfield")
    UMaterialInstanceDynamic* GetStarfieldMaterialInstance() const { return StarfieldMaterialInstance; }

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    TObjectPtr<UMaterialInterface> StarfieldMaterialOverride;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    double SkyShellRadiusCm = 5.0e7;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    float BaseStarScale = 35.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    float BrightnessScale = 3.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    bool bEnableSubtleScintillation = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Starfield")
    int32 RenderedStarCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Starfield")
    bool bUsingFallbackMaterial = false;

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> StarfieldMaterialInstance;
};
