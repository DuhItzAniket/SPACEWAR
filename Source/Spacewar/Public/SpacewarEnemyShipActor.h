// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpacewarCore/CombatSystem.h"
#include "SpacewarEnemyShipActor.generated.h"

class UStaticMeshComponent;

/**
 * Hostile AI spacecraft wrapping SpacewarCore::CombatVessel and CombatSimulator::ComputeEnemyAIInput.
 */
UCLASS()
class SPACEWAR_API ASpacewarEnemyShipActor : public AActor
{
    GENERATED_BODY()

public:
    ASpacewarEnemyShipActor();

    virtual void Tick(float DeltaTime) override;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Combat")
    void ApplyDamageFromPlayer(FVector IncomingFromWorldDir, double RawDamage, double ShieldPenetrationRatio = 0.45);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FString GetCallsign() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    double GetHullIntegrity() const { return Vessel.systems.GetHullIntegrity(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    double GetAverageShieldCharge() const { return Vessel.shields.GetAverageCharge(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    bool IsActive() const { return Vessel.status == SpacewarCore::VesselStatus::Active; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Combat")
    FString GetStatusText() const;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Components")
    TObjectPtr<UStaticMeshComponent> HullMesh;

    SpacewarCore::CombatVessel& GetMutableVessel() { return Vessel; }
    const SpacewarCore::CombatVessel& GetVessel() const { return Vessel; }

protected:
    virtual void BeginPlay() override;

private:
    SpacewarCore::CombatVessel Vessel{};
    std::vector<SpacewarCore::ProjectileEntity> ActiveProjectiles;
    uint64_t NextProjectileId = 1;
};
