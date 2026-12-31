// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SpacewarHullAssembler.generated.h"

class AActor;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * Holds references to the procedural multi-part spacecraft exterior mesh hierarchy
 * assembled by USpacewarHullAssembler (MV Kestrel-7 or Vespera Raider-4).
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarHullVisualRefs
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TObjectPtr<USceneComponent> HullAssemblyRoot = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TArray<TObjectPtr<UStaticMeshComponent>> StructuralMeshes;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TArray<TObjectPtr<UStaticMeshComponent>> EmissiveMeshes;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TArray<TObjectPtr<UStaticMeshComponent>> GlassMeshes;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TArray<TObjectPtr<UStaticMeshComponent>> RadiatorFinMeshes;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TObjectPtr<UStaticMeshComponent> LeftPlumeMesh = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TObjectPtr<UStaticMeshComponent> RightPlumeMesh = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TArray<TObjectPtr<UStaticMeshComponent>> ExtraPlumeMeshes;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TObjectPtr<UStaticMeshComponent> ShieldShellMesh = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TObjectPtr<UPointLightComponent> ThrusterLight = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TObjectPtr<UPointLightComponent> PortNavLight = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TObjectPtr<UPointLightComponent> StarboardNavLight = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> LeftPlumeMID = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> RightPlumeMID = nullptr;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> ExtraPlumeMIDs;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> RadiatorFinMIDs;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> HullArmorMIDs;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ShieldShellMID = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    FVector BasePlumeScale = FVector(1.0, 1.0, 1.0);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    FVector BaseLeftPlumeNozzleCm = FVector::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    FVector BaseRightPlumeNozzleCm = FVector::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    TArray<FVector> ExtraPlumeNozzlesCm;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    bool bUsingAuthoredPbrMaterials = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    bool bUsingAuthoredGlass = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    bool bShieldUsesFallbackMaterial = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    int32 TotalMeshCount = 0;

    bool IsValidAssembly() const { return HullAssemblyRoot != nullptr && TotalMeshCount > 0; }
};

/**
 * Procedural multi-part spacecraft exterior hull assembler for UE 5.9.
 * Replaces single-cone placeholder hulls with sculpted, PBR-clad spacecraft silhouettes:
 *  - MV Kestrel-7 Class-IV Survey Cutter (ceramic-titanium fuselage, armored canopy,
 *    swept delta wings, port/starboard nav strobes, dorsal amber radiator fins,
 *    ventral docking collar, exposed propellant spheres, twin Helion nacelles + plumes, RCS verniers).
 *  - Vespera Raider-4 Interceptor (twin-boom forward-swept crimson-slate hull,
 *    dorsal railgun spine, glowing twin red-orange ion plumes, Fresnel shield shell).
 *
 * Uses SetUsingAbsoluteScale(true) on HullAssemblyRoot so attaching to pawns with scaled
 * placeholder roots never introduces non-uniform distortion.
 */
UCLASS()
class SPACEWAR_API USpacewarHullAssembler : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** Builds the sculpted MV Kestrel-7 (Class-IV Survey Cutter) exterior under Root using authored PBR materials with safe fallback. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Hull")
    static bool BuildKestrel7Exterior(AActor* Owner, USceneComponent* Root, FSpacewarHullVisualRefs& OutRefs);

    /** Builds the sculpted Class-II Dart Interceptor exterior (needle nose, swept forward-cant fins, single cyan-white plume). */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Hull")
    static bool BuildDartInterceptorExterior(AActor* Owner, USceneComponent* Root, FSpacewarHullVisualRefs& OutRefs);

    /** Builds the sculpted Class-VI Bulwark Heavy Salvager exterior (twin-pontoon hull, dorsal amber cargo frames, dual salvage bays, quad plumes). */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Hull")
    static bool BuildBulwarkSalvagerExterior(AActor* Owner, USceneComponent* Root, FSpacewarHullVisualRefs& OutRefs);

    /** Dynamically updates spacecraft plasma plume scale/emissive (1, 2, or 4 plumes) and dorsal radiator heat glow. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Hull")
    static void UpdateKestrel7Thrusters(
        const FSpacewarHullVisualRefs& Refs,
        float ForwardThrottle,
        float DriveEfficiency,
        bool bOverheating);

    /** Builds the sculpted Vespera Raider-4 hostile interceptor exterior under Root. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Hull")
    static bool BuildVesperaRaiderExterior(AActor* Owner, USceneComponent* Root, FSpacewarHullVisualRefs& OutRefs);

    /** Dynamically updates Vespera Raider-4 ion plumes, battle-damage darkening, and shield pulse. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Hull")
    static void UpdateVesperaRaiderVisuals(
        const FSpacewarHullVisualRefs& Refs,
        float DriveEfficiency,
        float HullIntegrity,
        bool bIncapacitated,
        bool bDestroyed,
        float ElapsedSeconds = 0.0f);

    /** Toggles visibility of the assembled exterior meshes & nav/thruster lights (e.g. 1P cockpit / on-foot). */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Hull")
    static void SetHullVisibility(const FSpacewarHullVisualRefs& Refs, bool bVisible);

    /** Destroys any previously assembled exterior components in Refs cleanly. */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Hull")
    static void ClearHullAssembly(FSpacewarHullVisualRefs& Refs);
};
