// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SpacewarMaterialLibrary.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UObject;

/**
 * Canonical procedural material slots generated under /Game/Spacewar/Materials/.
 */
UENUM(BlueprintType)
enum class ESpacewarMaterialSlot : uint8
{
    Star UMETA(DisplayName = "Star"),
    Planet UMETA(DisplayName = "Planet"),
    Atmosphere UMETA(DisplayName = "Atmosphere"),
    BlackHole UMETA(DisplayName = "Black Hole"),
    Starfield UMETA(DisplayName = "Starfield"),
    Ring UMETA(DisplayName = "Planetary Ring")
};

/**
 * Safe runtime material loader for SPACEWAR's procedural DX12/SM6 materials.
 * Verifies package existence prior to LoadObject so missing/unauthored assets never
 * spam linker warnings and always fall back cleanly to Engine BasicShapeMaterial.
 */
UCLASS()
class SPACEWARRENDERING_API USpacewarMaterialLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    static constexpr const TCHAR* StarMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarStar.M_SpacewarStar");
    static constexpr const TCHAR* PlanetMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarPlanet.M_SpacewarPlanet");
    static constexpr const TCHAR* AtmosphereMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarAtmosphere.M_SpacewarAtmosphere");
    static constexpr const TCHAR* BlackHoleMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarBlackHole.M_SpacewarBlackHole");
    static constexpr const TCHAR* StarfieldMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarStarfield.M_SpacewarStarfield");
    static constexpr const TCHAR* RingMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarRing.M_SpacewarRing");
    static constexpr const TCHAR* FallbackBasicMaterialPath =
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

    /** Returns the canonical /Game/Spacewar/Materials/* object path for a slot. */
    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Rendering")
    static FString GetMaterialAssetPath(ESpacewarMaterialSlot Slot);

    /** Returns true if the generated /Game/Spacewar/Materials/* package exists on disk or in memory. */
    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Rendering")
    static bool DoesSpacewarMaterialExist(ESpacewarMaterialSlot Slot);

    /** Loads the authored SPACEWAR material, or BasicShapeMaterial when bAllowFallback is true. */
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Rendering")
    static UMaterialInterface* LoadSpacewarMaterial(ESpacewarMaterialSlot Slot, bool bAllowFallback = true);

    /** C++ overload reporting whether the safe fallback material was used. */
    static UMaterialInterface* LoadSpacewarMaterialWithStatus(
        ESpacewarMaterialSlot Slot,
        bool bAllowFallback,
        bool& bOutUsedFallback);

    /** Creates a dynamic material instance for the requested slot with optional safe fallback. */
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Rendering")
    static UMaterialInstanceDynamic* CreateSpacewarMaterialInstance(
        UObject* Outer,
        ESpacewarMaterialSlot Slot,
        bool bAllowFallback = true);

    /** C++ overload creating a MID and reporting whether fallback BasicShapeMaterial was used. */
    static UMaterialInstanceDynamic* CreateSpacewarMaterialInstanceWithStatus(
        UObject* Outer,
        ESpacewarMaterialSlot Slot,
        bool bAllowFallback,
        bool& bOutUsedFallback);
};
