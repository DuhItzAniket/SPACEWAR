// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SpacewarCore/CombatSystem.h"
#include "SpacewarCombatComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSpacewarCombatHit, const FString&, QuadrantName, double, Damage);

/**
 * UE 5.9 wrapper around SpacewarCore::CombatSimulator providing directional shields,
 * velocity-inheriting weapons, lead-angle targeting, and subsystem combat damage.
 */
UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWAR_API USpacewarCombatComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USpacewarCombatComponent();

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    double GetAverageShieldCharge() const { return Vessel.shields.GetAverageCharge(); }

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Combat")
    bool FireWeaponSlot(int32 WeaponIndex, FVector AimDirectionWorld);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Combat")
    void ApplyIncomingDamage(FVector IncomingFromWorldDir, double RawDamage, double ShieldPenetrationRatio = 0.25);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FVector ComputeTargetLeadPoint(FVector ShooterPos, FVector ShooterVel, FVector TargetPos, FVector TargetVel, double ProjectileSpeedMps) const;

    UPROPERTY(BlueprintAssignable, Category="SPACEWAR|Combat")
    FOnSpacewarCombatHit OnCombatHit;

    SpacewarCore::CombatVessel& GetMutableVessel() { return Vessel; }
    const SpacewarCore::CombatVessel& GetVessel() const { return Vessel; }

private:
    SpacewarCore::CombatVessel Vessel{};
    std::vector<SpacewarCore::ProjectileEntity> ActiveProjectiles;
    uint64_t NextProjectileId = 1;
};
