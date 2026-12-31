// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarCombatComponent.h"

USpacewarCombatComponent::USpacewarCombatComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    Vessel.callsign = "MV Kestrel-7";
    Vessel.bIsPlayer = true;
    SpacewarCore::CombatSimulator::EquipDefaultPlayerWeapons(Vessel);
}

bool USpacewarCombatComponent::FireWeaponSlot(int32 WeaponIndex, FVector AimDirectionWorld)
{
    if (WeaponIndex < 0) return false;
    const SpacewarCore::Vec3d Aim{AimDirectionWorld.X, AimDirectionWorld.Y, AimDirectionWorld.Z};
    SpacewarCore::EntityUID NoTarget{};
    return SpacewarCore::CombatSimulator::FireWeapon(
        Vessel, static_cast<size_t>(WeaponIndex), Aim, NoTarget, NextProjectileId, ActiveProjectiles);
}

void USpacewarCombatComponent::ApplyIncomingDamage(FVector IncomingFromWorldDir, double RawDamage, double ShieldPenetrationRatio)
{
    const SpacewarCore::Vec3d Dir{IncomingFromWorldDir.X, IncomingFromWorldDir.Y, IncomingFromWorldDir.Z};
    std::vector<SpacewarCore::CombatEvent> Events;
    SpacewarCore::EntityUID UnknownAttacker{};
    SpacewarCore::CombatSimulator::ApplyHit(Vessel, UnknownAttacker, Dir, RawDamage, ShieldPenetrationRatio, -1, &Events);

    for (const auto& E : Events)
    {
        const TCHAR* QuadName = TEXT("Fore");
        switch (E.quadrant)
        {
        case SpacewarCore::ShieldQuadrant::Fore:      QuadName = TEXT("Fore"); break;
        case SpacewarCore::ShieldQuadrant::Aft:       QuadName = TEXT("Aft"); break;
        case SpacewarCore::ShieldQuadrant::Port:      QuadName = TEXT("Port"); break;
        case SpacewarCore::ShieldQuadrant::Starboard: QuadName = TEXT("Starboard"); break;
        }
        if (E.kind == SpacewarCore::CombatEventKind::HullHit || E.kind == SpacewarCore::CombatEventKind::ShieldAbsorbed)
        {
            OnCombatHit.Broadcast(FString(QuadName), E.value);
        }
    }
}

FVector USpacewarCombatComponent::ComputeTargetLeadPoint(FVector ShooterPos, FVector ShooterVel, FVector TargetPos, FVector TargetVel, double ProjectileSpeedMps) const
{
    const SpacewarCore::Vec3d Lead = SpacewarCore::CombatSimulator::ComputeLeadPoint(
        {{ShooterPos.X, ShooterPos.Y, ShooterPos.Z}},
        {ShooterVel.X, ShooterVel.Y, ShooterVel.Z},
        {{TargetPos.X, TargetPos.Y, TargetPos.Z}},
        {TargetVel.X, TargetVel.Y, TargetVel.Z},
        ProjectileSpeedMps);
    return FVector(Lead.x, Lead.y, Lead.z);
}
