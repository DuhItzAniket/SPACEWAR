// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarMaterialLibrary.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "SpacewarRendering.h"
#include "UObject/Package.h"

FString USpacewarMaterialLibrary::GetMaterialAssetPath(ESpacewarMaterialSlot Slot)
{
    switch (Slot)
    {
    case ESpacewarMaterialSlot::Star:             return FString(StarMaterialPath);
    case ESpacewarMaterialSlot::Planet:           return FString(PlanetMaterialPath);
    case ESpacewarMaterialSlot::Atmosphere:       return FString(AtmosphereMaterialPath);
    case ESpacewarMaterialSlot::BlackHole:        return FString(BlackHoleMaterialPath);
    case ESpacewarMaterialSlot::Starfield:        return FString(StarfieldMaterialPath);
    case ESpacewarMaterialSlot::Ring:             return FString(RingMaterialPath);
    case ESpacewarMaterialSlot::Nebula:           return FString(NebulaMaterialPath);
    case ESpacewarMaterialSlot::InteriorHull:     return FString(InteriorHullMaterialPath);
    case ESpacewarMaterialSlot::InteriorDeck:     return FString(InteriorDeckMaterialPath);
    case ESpacewarMaterialSlot::InteriorEmissive: return FString(InteriorEmissiveMaterialPath);
    case ESpacewarMaterialSlot::InteriorGlass:    return FString(InteriorGlassMaterialPath);
    default:                                      return FString(FallbackBasicMaterialPath);
    }
}

bool USpacewarMaterialLibrary::DoesSpacewarMaterialExist(ESpacewarMaterialSlot Slot)
{
    const FString AssetPath = GetMaterialAssetPath(Slot);
    if (FindObject<UMaterialInterface>(nullptr, *AssetPath) != nullptr)
    {
        return true;
    }

    const FString PackageName = FPackageName::ObjectPathToPackageName(AssetPath);
    return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName);
}

UMaterialInterface* USpacewarMaterialLibrary::LoadSpacewarMaterial(ESpacewarMaterialSlot Slot, bool bAllowFallback)
{
    bool bUsedFallback = false;
    return LoadSpacewarMaterialWithStatus(Slot, bAllowFallback, bUsedFallback);
}

UMaterialInterface* USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(
    ESpacewarMaterialSlot Slot,
    bool bAllowFallback,
    bool& bOutUsedFallback)
{
    bOutUsedFallback = false;
    const FString AssetPath = GetMaterialAssetPath(Slot);

    if (UMaterialInterface* Existing = FindObject<UMaterialInterface>(nullptr, *AssetPath))
    {
        return Existing;
    }

    const FString PackageName = FPackageName::ObjectPathToPackageName(AssetPath);
    if (!PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
    {
        if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, *AssetPath))
        {
            return Loaded;
        }
        UE_LOG(LogSpacewarRendering, Warning,
            TEXT("SPACEWAR material package exists at '%s' but failed to load; using fallback=%s"),
            *AssetPath, bAllowFallback ? TEXT("true") : TEXT("false"));
    }

    if (!bAllowFallback)
    {
        return nullptr;
    }

    bOutUsedFallback = true;
    return LoadObject<UMaterialInterface>(nullptr, FallbackBasicMaterialPath);
}

UMaterialInstanceDynamic* USpacewarMaterialLibrary::CreateSpacewarMaterialInstance(
    UObject* Outer,
    ESpacewarMaterialSlot Slot,
    bool bAllowFallback)
{
    bool bUsedFallback = false;
    return CreateSpacewarMaterialInstanceWithStatus(Outer, Slot, bAllowFallback, bUsedFallback);
}

UMaterialInstanceDynamic* USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(
    UObject* Outer,
    ESpacewarMaterialSlot Slot,
    bool bAllowFallback,
    bool& bOutUsedFallback)
{
    UMaterialInterface* BaseMat = LoadSpacewarMaterialWithStatus(Slot, bAllowFallback, bOutUsedFallback);
    if (!BaseMat)
    {
        return nullptr;
    }

    UObject* ResolvedOuter = Outer ? Outer : static_cast<UObject*>(GetTransientPackage());
    return UMaterialInstanceDynamic::Create(BaseMat, ResolvedOuter);
}

UMaterialInterface* USpacewarMaterialLibrary::LoadNebulaMaterial(bool bAllowFallback)
{
    return LoadSpacewarMaterial(ESpacewarMaterialSlot::Nebula, bAllowFallback);
}

UMaterialInterface* USpacewarMaterialLibrary::LoadInteriorHullMaterial(bool bAllowFallback)
{
    return LoadSpacewarMaterial(ESpacewarMaterialSlot::InteriorHull, bAllowFallback);
}

UMaterialInterface* USpacewarMaterialLibrary::LoadInteriorDeckMaterial(bool bAllowFallback)
{
    return LoadSpacewarMaterial(ESpacewarMaterialSlot::InteriorDeck, bAllowFallback);
}

UMaterialInterface* USpacewarMaterialLibrary::LoadInteriorEmissiveMaterial(bool bAllowFallback)
{
    return LoadSpacewarMaterial(ESpacewarMaterialSlot::InteriorEmissive, bAllowFallback);
}

UMaterialInterface* USpacewarMaterialLibrary::LoadInteriorGlassMaterial(bool bAllowFallback)
{
    return LoadSpacewarMaterial(ESpacewarMaterialSlot::InteriorGlass, bAllowFallback);
}

bool USpacewarMaterialLibrary::DoesAtmoTransmittanceLutExist()
{
    if (FindObject<UTexture2D>(nullptr, AtmoTransmittanceLutPath) != nullptr)
    {
        return true;
    }

    const FString PackageName = FPackageName::ObjectPathToPackageName(FString(AtmoTransmittanceLutPath));
    return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName);
}

UTexture2D* USpacewarMaterialLibrary::LoadAtmoTransmittanceLut()
{
    if (UTexture2D* Existing = FindObject<UTexture2D>(nullptr, AtmoTransmittanceLutPath))
    {
        return Existing;
    }

    const FString PackageName = FPackageName::ObjectPathToPackageName(FString(AtmoTransmittanceLutPath));
    if (!PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
    {
        return LoadObject<UTexture2D>(nullptr, AtmoTransmittanceLutPath);
    }

    return nullptr;
}
