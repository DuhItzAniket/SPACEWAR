// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SpacewarMaterialLibrary.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UObject;
class UTexture2D;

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
    Ring UMETA(DisplayName = "Planetary Ring"),
    Nebula UMETA(DisplayName = "Volumetric Nebula"),
    InteriorHull UMETA(DisplayName = "Interior Hull PBR"),
    InteriorDeck UMETA(DisplayName = "Interior Deck PBR"),
    InteriorEmissive UMETA(DisplayName = "Interior Emissive"),
    InteriorGlass UMETA(DisplayName = "Interior Canopy Glass")
};

/**
 * Safe runtime material loader for SPACEWAR's procedural DX12/SM6 celestial and
 * PBR interior materials. Verifies package existence prior to LoadObject so
 * missing/unauthored assets never spam linker warnings and always fall back
 * cleanly to Engine BasicShapeMaterial.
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
    static constexpr const TCHAR* NebulaMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarNebula.M_SpacewarNebula");
    static constexpr const TCHAR* InteriorHullMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorHull.M_SpacewarInteriorHull");
    static constexpr const TCHAR* InteriorDeckMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorDeck.M_SpacewarInteriorDeck");
    static constexpr const TCHAR* InteriorEmissiveMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorEmissive.M_SpacewarInteriorEmissive");
    static constexpr const TCHAR* InteriorGlassMaterialPath =
        TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorGlass.M_SpacewarInteriorGlass");
    static constexpr const TCHAR* AtmoTransmittanceLutPath =
        TEXT("/Game/Spacewar/Textures/T_SpacewarAtmoTransmittanceLUT.T_SpacewarAtmoTransmittanceLUT");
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

    /** Convenience loaders for Sprint 2 Volumetric Nebula and MV Kestrel-7 PBR interior materials. */
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Rendering")
    static UMaterialInterface* LoadNebulaMaterial(bool bAllowFallback = true);

    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Rendering")
    static UMaterialInterface* LoadInteriorHullMaterial(bool bAllowFallback = true);

    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Rendering")
    static UMaterialInterface* LoadInteriorDeckMaterial(bool bAllowFallback = true);

    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Rendering")
    static UMaterialInterface* LoadInteriorEmissiveMaterial(bool bAllowFallback = true);

    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Rendering")
    static UMaterialInterface* LoadInteriorGlassMaterial(bool bAllowFallback = true);

    /** Returns true if the precomputed 256x64 Bruneton-Neyret Transmittance LUT asset exists. */
    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Rendering")
    static bool DoesAtmoTransmittanceLutExist();

    /** Loads /Game/Spacewar/Textures/T_SpacewarAtmoTransmittanceLUT safely (returns nullptr if absent). */
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Rendering")
    static UTexture2D* LoadAtmoTransmittanceLut();
};
