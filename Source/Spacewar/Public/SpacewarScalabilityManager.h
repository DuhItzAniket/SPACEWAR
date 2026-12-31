// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SpacewarScalabilityManager.generated.h"

/**
 * Part 17 graphics & simulation scalability presets for SPACEWAR.
 */
UENUM(BlueprintType)
enum class ESpacewarQualityPreset : uint8
{
    Low = 0 UMETA(DisplayName = "Low"),
    Medium = 1 UMETA(DisplayName = "Medium"),
    High = 2 UMETA(DisplayName = "High"),
    Ultra = 3 UMETA(DisplayName = "Ultra")
};

/**
 * Active scalability configuration shared between the renderer, star-system assembly,
 * volumetric nebula shaders, and HUD/settings menus without circular dependencies.
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarScalabilitySettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    ESpacewarQualityPreset Preset = ESpacewarQualityPreset::High;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    FString PresetLabel = TEXT("High");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    float ViewDistanceScale = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    float StarfieldDensityScale = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    int32 VolumetricSteps = 20;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    int32 PlanetDetailTier = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    int32 ShadowQuality = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    int32 PostProcessQuality = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    float ResolutionScalePercent = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Scalability")
    bool bLumenGlobalIllumination = true;
};

/**
 * Part 17 Scalability Manager applying Low/Medium/High/Ultra presets safely to UE 5.9
 * console variables (IConsoleManager) and exposing active settings to HUD/Menu/Rendering.
 */
UCLASS(BlueprintType)
class SPACEWAR_API USpacewarScalabilityManager : public UObject
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Scalability")
    static FSpacewarScalabilitySettings GetSettingsForPreset(ESpacewarQualityPreset Preset);

    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Scalability")
    static FSpacewarScalabilitySettings ApplyQualityPreset(
        ESpacewarQualityPreset Preset,
        bool bApplyConsoleVariables = true);

    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Scalability")
    static FSpacewarScalabilitySettings CycleQualityPreset(
        int32 Delta = 1,
        bool bApplyConsoleVariables = true);

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Scalability")
    static ESpacewarQualityPreset GetActiveQualityPreset();

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Scalability")
    static FSpacewarScalabilitySettings GetActiveSettings();

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Scalability")
    static FString GetPresetDisplayName(ESpacewarQualityPreset Preset);

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Scalability")
    static ESpacewarQualityPreset PresetFromIndex(int32 PresetIndex);

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Scalability")
    static int32 GetAppliedConsoleVariableCount();
};
