// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpacewarCore/CombatSystem.h"
#include "SpacewarHullAssembler.h"
#include "SpacewarEnemyShipActor.generated.h"

class ASpacewarProjectileActor;
class ASpacewarShipPawn;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * Hostile AI spacecraft (Vespera Raider-4) wrapping SpacewarCore::CombatVessel and
 * CombatSimulator::ComputeEnemyAIInput. Fires live 3D ASpacewarProjectileActor salvos
 * respecting cooldown, thermal discipline, and engagement range, displays directional
 * shield-impact pulses and incapacitated/destroyed hull states, exposes an unscaled
 * HullRoot + AdoptCustomHullVisuals hook for sculpted multi-part exteriors
 * (USpacewarHullAssembler::BuildVesperaRaiderExterior), and exposes live spatial &
 * 4-quadrant shield telemetry for HUD lead-angle targeting.
 */
UCLASS()
class SPACEWAR_API ASpacewarEnemyShipActor : public AActor
{
    GENERATED_BODY()

public:
    ASpacewarEnemyShipActor();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostInitializeComponents() override;
    virtual void Tick(float DeltaTime) override;

    /**
     * Steps AI maneuvering, cooldowns, thermal/shield systems, visual state pulses, and
     * live 3D projectile salvo firing. Invoked automatically in Tick() and directly callable
     * from headless automation tests with an explicit TargetShip.
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Combat")
    bool StepCombatAI(float DeltaTime, ASpacewarShipPawn* TargetShip = nullptr);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Combat")
    void ApplyDamageFromPlayer(FVector IncomingFromWorldDir, double RawDamage, double ShieldPenetrationRatio = 0.45);

    /**
     * Full CombatSimulator::ApplyHit entrypoint used by ASpacewarProjectileActor and
     * ApplyDamageFromPlayer. Triggers shield-hit emissive pulse, updates hull visual state,
     * and records Act I intercept resolution when incapacitated or destroyed.
     */
    bool ApplyProjectileImpact(
        const SpacewarCore::EntityUID& SourceUid,
        const FVector& IncomingFromWorldDir,
        double RawDamage,
        double ShieldPenetrationRatio,
        std::vector<SpacewarCore::CombatEvent>* OutEvents = nullptr);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Combat")
    void SetExplicitTargetShip(ASpacewarShipPawn* InTargetShip);

    /** Floating-origin rebase: shifts render location and mirrored CombatVessel position by ShiftCm. */
    void ApplyOriginShiftCm(const FVector& ShiftCm);

    /**
     * Replaces the default placeholder cone hull with external multi-part hull geometry
     * attached to HullRoot (e.g., USpacewarHullAssembler::BuildVesperaRaiderExterior)
     * while preserving shield-hit pulses, damage tinting, thruster shutdown, and all
     * CombatSimulator state.
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Visuals")
    bool EnsureSculptedRaiderHullBuilt();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Visuals")
    void AdoptCustomHullVisuals(
        const TArray<UMaterialInstanceDynamic*>& InHullMaterials,
        const TArray<UStaticMeshComponent*>& InThrusterPlumeMeshes,
        UStaticMeshComponent* InOverrideShieldShell = nullptr);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Visuals")
    bool IsUsingCustomHullVisuals() const { return bUsingCustomHullVisuals; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Components")
    USceneComponent* GetHullRoot() const { return HullRoot; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FString GetCallsign() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FVector GetWorldLocationCm() const { return GetActorLocation(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FVector GetVelocityMps() const;

    /** Returns (Fore, Aft, Port, Starboard) shield quadrant charge ratios in [0..1]. */
    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FVector4 GetShieldQuadrants() const;

    void GetShieldQuadrantsArray(double OutQuadrants[4]) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    double GetHullIntegrity() const { return Vessel.systems.GetHullIntegrity(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    double GetHullTemperatureK() const { return Vessel.systems.GetTelemetry().hullTemperatureK; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    double GetAverageShieldCharge() const { return Vessel.shields.GetAverageCharge(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    double GetBoundingRadiusCm() const { return Vessel.boundingRadiusMeters * 100.0; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    bool IsActive() const { return Vessel.status == SpacewarCore::VesselStatus::Active; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    bool IsIncapacitated() const { return Vessel.status == SpacewarCore::VesselStatus::Incapacitated; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    bool IsDestroyed() const { return Vessel.status == SpacewarCore::VesselStatus::Destroyed; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FString GetStatusText() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    int32 GetTotalShotsFired() const { return TotalShotsFired; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    float GetShieldPulseAlpha() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    ASpacewarProjectileActor* GetLastSpawnedProjectile() const { return LastSpawnedProjectile.Get(); }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Hull")
    FSpacewarHullVisualRefs RaiderHullRefs;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USceneComponent> HullRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> HullMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> ShieldShellMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> ThrusterGlowMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UPointLightComponent> ShieldHitLight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Combat")
    bool bEnableLiveWeaponFire = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Combat", meta=(ClampMin="100.0"))
    double MuzzleOffsetCm = 480.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Combat", meta=(ClampMin="0.0"))
    double AIFireCooldownBiasSec = 0.55;

    SpacewarCore::CombatVessel& GetMutableVessel() { return Vessel; }
    const SpacewarCore::CombatVessel& GetVessel() const { return Vessel; }

protected:
    virtual void BeginPlay() override;

private:
    ASpacewarShipPawn* ResolveTargetShip(ASpacewarShipPawn* ExplicitTarget) const;
    void SyncVesselTransformFromActorIfNeeded();
    void EnsureVisualMaterials();
    void UpdateVisualDamageAndPulse(float DeltaTime);
    void RecordInterceptResolvedInArchive();

    SpacewarCore::CombatVessel Vessel{};
    std::vector<SpacewarCore::ProjectileEntity> ActiveProjectiles;
    uint64_t NextProjectileId = 5000ULL;

    TWeakObjectPtr<ASpacewarShipPawn> ExplicitTargetShip;
    TWeakObjectPtr<ASpacewarProjectileActor> LastSpawnedProjectile;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> HullMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ShieldMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ThrusterMID;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> CustomHullMIDs;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> CustomThrusterPlumeMeshes;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> ActiveShieldShellMesh;

    bool bUsingCustomHullVisuals = false;
    bool bPositionSyncedFromActor = false;
    bool bShieldUsesFallbackMat = false;
    bool bThrusterUsesFallbackMat = false;
    bool bInterceptFlagRecorded = false;

    float ShieldPulseRemainingSec = 0.0f;
    float ShieldPulseDurationSec = 0.40f;
    float VisualElapsedSec = 0.0f;
    FVector LastShieldHitDirWorld = FVector::ForwardVector;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Combat")
    int32 TotalShotsFired = 0;
};
