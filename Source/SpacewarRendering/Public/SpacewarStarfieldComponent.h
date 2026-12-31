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

    // Populates instanced sky-shell markers from a deterministic SectorSummary
    // (supplementing with deterministic 360-deg spectral stars up to MinCatalogStarCount).
    void PopulateFromSector(const SpacewarCore::SectorSummary& Sector, const SpacewarCore::GalaxyCoordLy& ViewerPosLy);

    // Populates a deterministic 360-deg spectral catalog starfield without a SectorSummary
    // (used for Editor Viewport preview and fallback when streaming is unavailable).
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Starfield")
    void PopulateDeterministicBackdrop(int64 Seed = 0, int32 StarCount = 720);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Starfield")
    bool IsUsingFallbackMaterial() const { return bUsingFallbackMaterial; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Starfield")
    UMaterialInstanceDynamic* GetStarfieldMaterialInstance() const { return StarfieldMaterialInstance; }

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    TObjectPtr<UMaterialInterface> StarfieldMaterialOverride;

    // 50,000 km sky shell: strictly beyond 25.3 AU outer planets (~3.8e9 cm) and inside
    // SkyBackdropMesh (~6.0e9 cm), pinned to render origin (0,0,0) across origin shifts.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    double SkyShellRadiusCm = 5.0e9;

    // Scaled so bright catalog stars subtend ~1.2-2.8 px crisp points on 1080p at SkyShellRadiusCm = 5.0e9 cm.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    float BaseStarScale = 90000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    float BrightnessScale = 3.2f;

    // Minimum 360-deg catalog star count guaranteed around the sky shell.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield", meta=(ClampMin="600", ClampMax="4096"))
    int32 MinCatalogStarCount = 720;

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
