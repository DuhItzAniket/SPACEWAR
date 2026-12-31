// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarScalabilityManager.h"
#include "HAL/IConsoleManager.h"
#include "Spacewar.h"

namespace
{
ESpacewarQualityPreset GActiveSpacewarPreset = ESpacewarQualityPreset::High;
FSpacewarScalabilitySettings GActiveSpacewarSettings =
    USpacewarScalabilityManager::GetSettingsForPreset(ESpacewarQualityPreset::High);
int32 GLastAppliedCVarCount = 0;

bool SetIntCVarSafe(const TCHAR* Name, int32 Value, EConsoleVariableFlags Priority = ECVF_SetByGameSetting)
{
    if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
    {
        CVar->Set(Value, Priority);
        return true;
    }
    return false;
}

bool SetFloatCVarSafe(const TCHAR* Name, float Value, EConsoleVariableFlags Priority = ECVF_SetByGameSetting)
{
    if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
    {
        CVar->Set(Value, Priority);
        return true;
    }
    return false;
}
} // namespace

FSpacewarScalabilitySettings USpacewarScalabilityManager::GetSettingsForPreset(ESpacewarQualityPreset Preset)
{
    FSpacewarScalabilitySettings Out;
    Out.Preset = Preset;
    Out.PresetLabel = GetPresetDisplayName(Preset);

    switch (Preset)
    {
    case ESpacewarQualityPreset::Low:
        Out.ViewDistanceScale = 0.55f;
        Out.StarfieldDensityScale = 0.45f;
        Out.VolumetricSteps = 8;
        Out.PlanetDetailTier = 0;
        Out.ShadowQuality = 0;
        Out.PostProcessQuality = 0;
        Out.ResolutionScalePercent = 75.0f;
        Out.bLumenGlobalIllumination = false;
        break;

    case ESpacewarQualityPreset::Medium:
        Out.ViewDistanceScale = 0.80f;
        Out.StarfieldDensityScale = 0.75f;
        Out.VolumetricSteps = 14;
        Out.PlanetDetailTier = 1;
        Out.ShadowQuality = 1;
        Out.PostProcessQuality = 1;
        Out.ResolutionScalePercent = 85.0f;
        Out.bLumenGlobalIllumination = true;
        break;

    case ESpacewarQualityPreset::Ultra:
        Out.ViewDistanceScale = 1.35f;
        Out.StarfieldDensityScale = 1.25f;
        Out.VolumetricSteps = 28;
        Out.PlanetDetailTier = 3;
        Out.ShadowQuality = 3;
        Out.PostProcessQuality = 3;
        Out.ResolutionScalePercent = 100.0f;
        Out.bLumenGlobalIllumination = true;
        break;

    case ESpacewarQualityPreset::High:
    default:
        Out.Preset = ESpacewarQualityPreset::High;
        Out.PresetLabel = TEXT("High");
        Out.ViewDistanceScale = 1.0f;
        Out.StarfieldDensityScale = 1.0f;
        Out.VolumetricSteps = 20;
        Out.PlanetDetailTier = 2;
        Out.ShadowQuality = 2;
        Out.PostProcessQuality = 2;
        Out.ResolutionScalePercent = 100.0f;
        Out.bLumenGlobalIllumination = true;
        break;
    }

    return Out;
}

FSpacewarScalabilitySettings USpacewarScalabilityManager::ApplyQualityPreset(
    ESpacewarQualityPreset Preset,
    bool bApplyConsoleVariables)
{
    GActiveSpacewarSettings = GetSettingsForPreset(Preset);
    GActiveSpacewarPreset = GActiveSpacewarSettings.Preset;

    int32 AppliedCount = 0;
    if (bApplyConsoleVariables)
    {
        const int32 Tier = static_cast<int32>(GActiveSpacewarPreset);
        if (SetIntCVarSafe(TEXT("sg.ViewDistanceQuality"), Tier)) ++AppliedCount;
        if (SetIntCVarSafe(TEXT("sg.ShadowQuality"), GActiveSpacewarSettings.ShadowQuality)) ++AppliedCount;
        if (SetIntCVarSafe(TEXT("sg.PostProcessQuality"), GActiveSpacewarSettings.PostProcessQuality)) ++AppliedCount;
        if (SetIntCVarSafe(TEXT("sg.EffectsQuality"), Tier)) ++AppliedCount;
        if (SetIntCVarSafe(TEXT("sg.AntiAliasingQuality"), FMath::Clamp(Tier, 0, 3))) ++AppliedCount;
        if (SetFloatCVarSafe(TEXT("r.ViewDistanceScale"), GActiveSpacewarSettings.ViewDistanceScale, ECVF_SetByScalability)) ++AppliedCount;
        if (SetFloatCVarSafe(TEXT("r.ScreenPercentage"), GActiveSpacewarSettings.ResolutionScalePercent)) ++AppliedCount;
        if (SetIntCVarSafe(TEXT("r.DynamicGlobalIlluminationMethod"), GActiveSpacewarSettings.bLumenGlobalIllumination ? 1 : 0, ECVF_SetByGameOverride)) ++AppliedCount;
    }
    GLastAppliedCVarCount = AppliedCount;

    UE_LOG(LogSpacewar, Log,
        TEXT("USpacewarScalabilityManager applied preset '%s' (ViewDist=%.2f, StarDensity=%.2f, VolSteps=%d, PlanetTier=%d, Shadow=%d, PP=%d, CVars=%d)"),
        *GActiveSpacewarSettings.PresetLabel,
        GActiveSpacewarSettings.ViewDistanceScale,
        GActiveSpacewarSettings.StarfieldDensityScale,
        GActiveSpacewarSettings.VolumetricSteps,
        GActiveSpacewarSettings.PlanetDetailTier,
        GActiveSpacewarSettings.ShadowQuality,
        GActiveSpacewarSettings.PostProcessQuality,
        AppliedCount);

    return GActiveSpacewarSettings;
}

FSpacewarScalabilitySettings USpacewarScalabilityManager::CycleQualityPreset(
    int32 Delta,
    bool bApplyConsoleVariables)
{
    const int32 Current = static_cast<int32>(GActiveSpacewarPreset);
    const int32 Wrapped = ((Current + Delta) % 4 + 4) % 4;
    return ApplyQualityPreset(PresetFromIndex(Wrapped), bApplyConsoleVariables);
}

ESpacewarQualityPreset USpacewarScalabilityManager::GetActiveQualityPreset()
{
    return GActiveSpacewarPreset;
}

FSpacewarScalabilitySettings USpacewarScalabilityManager::GetActiveSettings()
{
    return GActiveSpacewarSettings;
}

FString USpacewarScalabilityManager::GetPresetDisplayName(ESpacewarQualityPreset Preset)
{
    switch (Preset)
    {
    case ESpacewarQualityPreset::Low:    return TEXT("Low");
    case ESpacewarQualityPreset::Medium: return TEXT("Medium");
    case ESpacewarQualityPreset::High:   return TEXT("High");
    case ESpacewarQualityPreset::Ultra:  return TEXT("Ultra");
    default:                             return TEXT("High");
    }
}

ESpacewarQualityPreset USpacewarScalabilityManager::PresetFromIndex(int32 PresetIndex)
{
    switch (FMath::Clamp(PresetIndex, 0, 3))
    {
    case 0:  return ESpacewarQualityPreset::Low;
    case 1:  return ESpacewarQualityPreset::Medium;
    case 2:  return ESpacewarQualityPreset::High;
    default: return ESpacewarQualityPreset::Ultra;
    }
}

int32 USpacewarScalabilityManager::GetAppliedConsoleVariableCount()
{
    return GLastAppliedCVarCount;
}
