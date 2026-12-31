// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpacewarCore/CombatSystem.h"
#include "SpacewarProjectileActor.generated.h"

class ASpacewarEnemyShipActor;
class ASpacewarShipPawn;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class USpacewarCombatComponent;
class USpacewarShipSystemsComponent;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ESpacewarWeaponType : uint8
{
    KineticRailgun = 0,
    PulseLaser = 1,
    GuidedTorpedo = 2
};

/**
 * Structured impact telemetry emitted whenever a live 3D projectile intersects
 * an ASpacewarShipPawn or ASpacewarEnemyShipActor along its swept Tick segment.
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarProjectileHitReport
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Combat")
    bool bHit = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Combat")
    TWeakObjectPtr<AActor> HitActor;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Combat")
    FVector ImpactLocationCm = FVector::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Combat")
    FString HitQuadrant;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Combat")
    FString DamagedComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Combat")
    double ShieldAbsorbed = 0.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Combat")
    double HullDamage = 0.0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnSpacewarProjectileImpact,
    ASpacewarProjectileActor*,
    Projectile,
    const FSpacewarProjectileHitReport&,
    HitReport);

/**
 * Physical 3D moving spacecraft projectile / energy bolt / homing torpedo actor.
 * Inherits true Newtonian shooter velocity from SpacewarCore::CombatSimulator,
 * performs swept segment-vs-sphere hit checks each Tick against ASpacewarShipPawn
 * and ASpacewarEnemyShipActor, applies directional shield absorption and real
 * subsystem damage via CombatSimulator::ApplyHit, and cleans up safely on impact
 * or lifetime expiry.
 */
UCLASS()
class SPACEWAR_API ASpacewarProjectileActor : public AActor
{
    GENERATED_BODY()

public:
    ASpacewarProjectileActor();

    virtual void Tick(float DeltaTime) override;

    /**
     * Initializes this projectile directly from a SpacewarCore::ProjectileEntity
     * produced by CombatSimulator::FireWeapon. Safe in headless automation tests
     * even without BeginPlay.
     */
    void InitializeFromCoreProjectile(
        AActor* InOwnerShipActor,
        const FVector& InMuzzleLocationCm,
        const SpacewarCore::ProjectileEntity& InCoreProjectile,
        AActor* InHomingTargetActor = nullptr);

    /**
     * Spawns and initializes a live 3D projectile from a SpacewarCore::ProjectileEntity.
     */
    static ASpacewarProjectileActor* SpawnFromCoreProjectile(
        UWorld* World,
        AActor* InOwnerShipActor,
        const FVector& InMuzzleLocationCm,
        const SpacewarCore::ProjectileEntity& InCoreProjectile,
        AActor* InHomingTargetActor = nullptr);

    /**
     * Spawns and initializes a live 3D projectile from a SpacewarCore::WeaponSpec
     * with true Newtonian velocity inheritance (ShooterVelocityMps + AimDir * MuzzleSpeed).
     */
    static ASpacewarProjectileActor* SpawnProjectile(
        UWorld* World,
        AActor* InOwnerShipActor,
        const SpacewarCore::EntityUID& InOwnerShipUid,
        const FVector& InMuzzleLocationCm,
        const FVector& InShooterVelocityMps,
        const FVector& InAimDirectionWorld,
        const SpacewarCore::WeaponSpec& InWeaponSpec,
        AActor* InHomingTargetActor = nullptr,
        uint64 InProjectileId = 0);

    /**
     * Fires the specified weapon slot on a USpacewarCombatComponent (enforcing cooldown,
     * ammo, WeaponArray health/power, and injecting thermal heat into ShipSystemsComponent)
     * and spawns the live 3D ASpacewarProjectileActor in the world.
     */
    static ASpacewarProjectileActor* FireFromCombatComponent(
        USpacewarCombatComponent* CombatComponent,
        AActor* InOwnerShipActor,
        int32 WeaponSlot,
        const FVector& MuzzleLocationCm,
        const FVector& ShooterVelocityMps,
        const FVector& AimDirectionWorld,
        AActor* InHomingTargetActor = nullptr);

    /**
     * Steps weapon cooldowns and directional shield recharge for a USpacewarCombatComponent
     * (synced with USpacewarShipSystemsComponent shield regen rate).
     */
    static void StepVesselCombatTimers(
        USpacewarCombatComponent* CombatComponent,
        USpacewarShipSystemsComponent* ShipSystems,
        float DeltaTime);

    /**
     * Advances Newtonian motion, guided torpedo homing, lifetime expiry, and swept
     * segment-vs-sphere hit checks. Invoked automatically by Tick() and directly
     * callable from deterministic headless automation tests.
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Combat")
    bool StepSimulation(float DeltaTime);

    /** Floating-origin rebase: shifts render location and mirrored core projectile position by ShiftCm. */
    void ApplyOriginShiftCm(const FVector& ShiftCm);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    bool IsProjectileActive() const { return bProjectileActive && ProjectileData.bActive; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    ESpacewarWeaponType GetWeaponType() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FVector GetVelocityMps() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    double GetLifetimeRemainingSec() const { return ProjectileData.lifetimeRemainingSec; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    const FSpacewarProjectileHitReport& GetLastHitReport() const { return LastHitReport; }

    const SpacewarCore::ProjectileEntity& GetCoreProjectile() const { return ProjectileData; }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<USceneComponent> ProjectileRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> CoreMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> TrailMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UPointLightComponent> GlowLight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Combat", meta=(ClampMin="0.1", ClampMax="4.0"))
    double HitRadiusScale = 1.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Combat")
    bool bAutoDestroyOnFinish = true;

    UPROPERTY(BlueprintAssignable, Category="SPACEWAR|Combat")
    FOnSpacewarProjectileImpact OnProjectileImpact;

private:
    void ConfigureVisualsForWeaponType(SpacewarCore::WeaponType WeaponType);
    void ApplyImpactToPlayerShip(ASpacewarShipPawn* TargetShip, const FVector& IncomingFromWorldDir, const FVector& ImpactPosCm);
    void ApplyImpactToEnemyShip(ASpacewarEnemyShipActor* TargetEnemy, const FVector& IncomingFromWorldDir, const FVector& ImpactPosCm);
    void FinalizeAndCleanup();

    static FString QuadrantToString(SpacewarCore::ShieldQuadrant Quadrant);
    static FString ComponentTypeToString(SpacewarCore::ShipComponentType ComponentType);

    SpacewarCore::ProjectileEntity ProjectileData{};
    TWeakObjectPtr<AActor> OwnerShipActor;
    TWeakObjectPtr<AActor> HomingTargetActor;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SphereMeshAsset;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CylinderMeshAsset;

    UPROPERTY()
    TObjectPtr<UStaticMesh> ConeMeshAsset;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CoreMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> TrailMID;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Combat")
    bool bProjectileActive = false;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Combat")
    FSpacewarProjectileHitReport LastHitReport;
};
