// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "SpacewarCore/UniverseTypes.h"
#include "SpacewarStarfieldComponent.generated.h"

/**
 * GPU-batched starfield catalog component.
 * Replaces thousands of individual point-light Actors with a single instanced
 * rendering draw batch populated deterministically from SpacewarCore sectors.
 */
UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWARRENDERING_API USpacewarStarfieldComponent : public UInstancedStaticMeshComponent
{
    GENERATED_BODY()

public:
    USpacewarStarfieldComponent();

    // Populates instanced sky-shell markers from a deterministic SectorSummary.
    void PopulateFromSector(const SpacewarCore::SectorSummary& Sector, const SpacewarCore::GalaxyCoordLy& ViewerPosLy);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    double SkyShellRadiusCm = 5.0e7;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    float BaseStarScale = 35.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Starfield")
    bool bEnableSubtleScintillation = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Starfield")
    int32 RenderedStarCount = 0;
};
