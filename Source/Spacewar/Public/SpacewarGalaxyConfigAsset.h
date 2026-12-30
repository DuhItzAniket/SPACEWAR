// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SpacewarCore/UniverseTypes.h"
#include "SpacewarGalaxyConfigAsset.generated.h"

UENUM(BlueprintType)
enum class ESpacewarGalaxyMorphology : uint8
{
    Spiral = 0,
    BarredSpiral = 1,
    Elliptical = 2,
    Irregular = 3,
    DenseCluster = 4
};

/**
 * Editor-facing DataAsset configuring deterministic galaxy generation parameters.
 */
UCLASS(BlueprintType)
class SPACEWAR_API USpacewarGalaxyConfigAsset : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Universe")
    int64 UniverseSeed = static_cast<int64>(SpacewarCore::kDebugUniverseSeed);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Universe")
    int32 GenerationVersion = static_cast<int32>(SpacewarCore::kCurrentGenerationVersion);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Galaxy")
    ESpacewarGalaxyMorphology Morphology = ESpacewarGalaxyMorphology::Spiral;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Galaxy")
    double RadiusLy = 50000.0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Galaxy")
    double DiskThicknessLy = 1200.0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Galaxy")
    double SectorSizeLy = 50.0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Galaxy")
    int32 SpiralArmCount = 4;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Galaxy")
    double ArmPitchDeg = 18.0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scale")
    double OrbitalDistanceCompression = 1.0e-5;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scale")
    double BodyRadiusCompression = 1.0e-3;

    SpacewarCore::GalaxyConfig ToCoreConfig() const
    {
        SpacewarCore::GalaxyConfig Cfg;
        Cfg.universeSeed = SpacewarCore::UniverseSeed(static_cast<uint64_t>(UniverseSeed));
        Cfg.generationVersion = static_cast<uint32_t>(FMath::Max(1, GenerationVersion));
        Cfg.morphology = static_cast<SpacewarCore::GalaxyMorphology>(Morphology);
        Cfg.radiusLy = RadiusLy;
        Cfg.diskThicknessLy = DiskThicknessLy;
        Cfg.sectorSizeLy = SectorSizeLy;
        Cfg.spiralArmCount = SpiralArmCount;
        Cfg.armPitchDeg = ArmPitchDeg;
        return Cfg;
    }

    SpacewarCore::ScaleModel ToScaleModel() const
    {
        return {OrbitalDistanceCompression, BodyRadiusCompression};
    }
};
