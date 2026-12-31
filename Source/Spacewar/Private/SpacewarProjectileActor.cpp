// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarProjectileActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Spacewar.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarMaterialLibrary.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace SpacewarProjectileInternal
{

double ClosestSegmentParamAndDistSq(
    const FVector& SegStart,
    const FVector& SegEnd,
    const FVector& Point,
    double& OutParamT)
{
    const FVector Ab = SegEnd - SegStart;
    const double AbLenSq = Ab.SizeSquared();
    if (AbLenSq <= 1.0e-8)
    {
        OutParamT = 0.0;
        return FVector::DistSquared(Point, SegStart);
    }

    const double T = FMath::Clamp(FVector::DotProduct(Point - SegStart, Ab) / AbLenSq, 0.0, 1.0);
    OutParamT = T;
    const FVector Closest = SegStart + Ab * T;
    return FVector::DistSquared(Point, Closest);
}

UMaterialInstanceDynamic* CreateEmissiveProjectileMID(
    UObject* Outer,
    const FLinearColor& TintColor,
    float EmissiveIntensity)
{
    bool bUsedFallback = false;
    UMaterialInstanceDynamic* MID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(
        Outer,
        ESpacewarMaterialSlot::Star,
        true,
        bUsedFallback);

    if (MID)
    {
        if (bUsedFallback)
        {
            MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                TintColor.R * 3.0f,
                TintColor.G * 3.0f,
                TintColor.B * 3.0f,
                1.0f));
        }
        else
        {
            MID->SetVectorParameterValue(TEXT("Color"), TintColor);
            MID->SetScalarParameterValue(TEXT("UseTemperature"), 0.0f);
            MID->SetScalarParameterValue(TEXT("EmissiveIntensity"), EmissiveIntensity);
            MID->SetScalarParameterValue(TEXT("GranulationScale"), 1.6f);
        }
    }
    return MID;
}

uint64 GenerateFallbackProjectileId()
{
    static uint64 Counter = 100000ULL;
    return ++Counter;
}

} // namespace SpacewarProjectileInternal

ASpacewarProjectileActor::ASpacewarProjectileActor()
{
    PrimaryActorTick.bCanEverTick = true;

    ProjectileRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ProjectileRoot"));
    SetRootComponent(ProjectileRoot);

    CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
    CoreMesh->SetupAttachment(ProjectileRoot);
    CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CoreMesh->SetCastShadow(false);
    CoreMesh->bReceivesDecals = false;

    TrailMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TrailMesh"));
    TrailMesh->SetupAttachment(ProjectileRoot);
    TrailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TrailMesh->SetCastShadow(false);
    TrailMesh->bReceivesDecals = false;

    GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
    GlowLight->SetupAttachment(ProjectileRoot);
    GlowLight->SetCastShadows(false);
    GlowLight->SetAttenuationRadius(2400.0f);
    GlowLight->SetIntensity(7500.0f);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultSphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (DefaultSphere.Succeeded())
    {
        SphereMeshAsset = DefaultSphere.Object;
        CoreMesh->SetStaticMesh(SphereMeshAsset);
        TrailMesh->SetStaticMesh(SphereMeshAsset);
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (DefaultCylinder.Succeeded())
    {
        CylinderMeshAsset = DefaultCylinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    if (DefaultCone.Succeeded())
    {
        ConeMeshAsset = DefaultCone.Object;
    }
}

void ASpacewarProjectileActor::InitializeFromCoreProjectile(
    AActor* InOwnerShipActor,
    const FVector& InMuzzleLocationCm,
    const SpacewarCore::ProjectileEntity& InCoreProjectile,
    AActor* InHomingTargetActor)
{
    OwnerShipActor = InOwnerShipActor;
    HomingTargetActor = InHomingTargetActor;
    ProjectileData = InCoreProjectile;
    ProjectileData.position = {{InMuzzleLocationCm.X / 100.0, InMuzzleLocationCm.Y / 100.0, InMuzzleLocationCm.Z / 100.0}};
    ProjectileData.bActive = true;
    bProjectileActive = true;
    LastHitReport = FSpacewarProjectileHitReport{};

    const FVector VelMps(ProjectileData.velocityMps.x, ProjectileData.velocityMps.y, ProjectileData.velocityMps.z);
    const FVector ForwardDir = VelMps.GetSafeNormal();
    const FQuat InitialRot = ForwardDir.IsNearlyZero() ? FQuat::Identity : ForwardDir.ToOrientationQuat();

    SetActorLocationAndRotation(InMuzzleLocationCm, InitialRot, false, nullptr, ETeleportType::TeleportPhysics);
    ConfigureVisualsForWeaponType(ProjectileData.weaponType);
}

ASpacewarProjectileActor* ASpacewarProjectileActor::SpawnFromCoreProjectile(
    UWorld* World,
    AActor* InOwnerShipActor,
    const FVector& InMuzzleLocationCm,
    const SpacewarCore::ProjectileEntity& InCoreProjectile,
    AActor* InHomingTargetActor)
{
    if (!World)
    {
        return nullptr;
    }

    const FVector VelMps(InCoreProjectile.velocityMps.x, InCoreProjectile.velocityMps.y, InCoreProjectile.velocityMps.z);
    const FRotator InitialRot = VelMps.IsNearlyZero() ? FRotator::ZeroRotator : VelMps.GetSafeNormal().Rotation();

    FActorSpawnParameters SpawnParams;
    SpawnParams.Owner = InOwnerShipActor;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    ASpacewarProjectileActor* Projectile = World->SpawnActor<ASpacewarProjectileActor>(
        ASpacewarProjectileActor::StaticClass(),
        InMuzzleLocationCm,
        InitialRot,
        SpawnParams);

    if (Projectile)
    {
        Projectile->InitializeFromCoreProjectile(InOwnerShipActor, InMuzzleLocationCm, InCoreProjectile, InHomingTargetActor);
    }
    return Projectile;
}

ASpacewarProjectileActor* ASpacewarProjectileActor::SpawnProjectile(
    UWorld* World,
    AActor* InOwnerShipActor,
    const SpacewarCore::EntityUID& InOwnerShipUid,
    const FVector& InMuzzleLocationCm,
    const FVector& InShooterVelocityMps,
    const FVector& InAimDirectionWorld,
    const SpacewarCore::WeaponSpec& InWeaponSpec,
    AActor* InHomingTargetActor,
    uint64 InProjectileId)
{
    if (!World)
    {
        return nullptr;
    }

    const FVector AimDir = InAimDirectionWorld.GetSafeNormal();
    if (AimDir.IsNearlyZero())
    {
        return nullptr;
    }

    SpacewarCore::ProjectileEntity CoreProj{};
    CoreProj.id = (InProjectileId != 0) ? InProjectileId : SpacewarProjectileInternal::GenerateFallbackProjectileId();
    CoreProj.ownerShipId = InOwnerShipUid;
    CoreProj.weaponType = InWeaponSpec.type;
    CoreProj.position = {{InMuzzleLocationCm.X / 100.0, InMuzzleLocationCm.Y / 100.0, InMuzzleLocationCm.Z / 100.0}};
    // True Newtonian velocity inheritance: shooter velocity + muzzle velocity along world aim vector.
    CoreProj.velocityMps = {
        InShooterVelocityMps.X + AimDir.X * InWeaponSpec.muzzleSpeedMps,
        InShooterVelocityMps.Y + AimDir.Y * InWeaponSpec.muzzleSpeedMps,
        InShooterVelocityMps.Z + AimDir.Z * InWeaponSpec.muzzleSpeedMps
    };
    CoreProj.fuelRemainingSec = InWeaponSpec.torpedoFuelSec;
    CoreProj.turnAccelMps2 = InWeaponSpec.torpedoTurnAccelMps2;
    CoreProj.damage = InWeaponSpec.damage;
    CoreProj.shieldPenetrationRatio = InWeaponSpec.shieldPenetrationRatio;
    CoreProj.lifetimeRemainingSec = InWeaponSpec.maxLifetimeSec;
    CoreProj.bActive = true;

    return SpawnFromCoreProjectile(World, InOwnerShipActor, InMuzzleLocationCm, CoreProj, InHomingTargetActor);
}

ASpacewarProjectileActor* ASpacewarProjectileActor::FireFromCombatComponent(
    USpacewarCombatComponent* CombatComponent,
    AActor* InOwnerShipActor,
    int32 WeaponSlot,
    const FVector& MuzzleLocationCm,
    const FVector& ShooterVelocityMps,
    const FVector& AimDirectionWorld,
    AActor* InHomingTargetActor)
{
    if (!CombatComponent || !InOwnerShipActor || WeaponSlot < 0)
    {
        return nullptr;
    }

    UWorld* World = InOwnerShipActor->GetWorld();
    if (!World)
    {
        return nullptr;
    }

    SpacewarCore::CombatVessel& Vessel = CombatComponent->GetMutableVessel();
    if (static_cast<size_t>(WeaponSlot) >= Vessel.weapons.size())
    {
        return nullptr;
    }

    // Ensure vessel uid, orientation, velocity, and weapon array condition match live ship state.
    if (Vessel.uid.localEntityId == 0)
    {
        Vessel.uid = {
            SpacewarCore::kDebugUniverseSeed,
            SpacewarCore::kCurrentGenerationVersion,
            SpacewarCore::EntityKind::Ship,
            1, 1, 1, 1
        };
    }

    const FQuat ShipQuat = InOwnerShipActor->GetActorQuat();
    Vessel.flight.orientation = {ShipQuat.W, ShipQuat.X, ShipQuat.Y, ShipQuat.Z};
    Vessel.flight.position = {{MuzzleLocationCm.X / 100.0, MuzzleLocationCm.Y / 100.0, MuzzleLocationCm.Z / 100.0}};
    Vessel.flight.velocityMps = {ShooterVelocityMps.X, ShooterVelocityMps.Y, ShooterVelocityMps.Z};

    USpacewarShipSystemsComponent* ShipSys = InOwnerShipActor->FindComponentByClass<USpacewarShipSystemsComponent>();
    if (ShipSys)
    {
        const SpacewarCore::ShipSystemsManager& LiveMgr = ShipSys->GetMutableManager();
        Vessel.systems.SetHullTemperatureK(LiveMgr.GetTelemetry().hullTemperatureK);
        if (const SpacewarCore::ShipComponent* LiveWpn = LiveMgr.FindByType(SpacewarCore::ShipComponentType::WeaponArray))
        {
            if (SpacewarCore::ShipComponent* VesselWpn = Vessel.systems.FindByType(SpacewarCore::ShipComponentType::WeaponArray))
            {
                VesselWpn->health = LiveWpn->health;
                VesselWpn->bIsolated = LiveWpn->bIsolated;
                VesselWpn->bPowered = LiveWpn->bPowered;
                VesselWpn->allocatedPowerKw = LiveWpn->allocatedPowerKw;
            }
        }
    }

    SpacewarCore::EntityUID TargetUid{};
    if (const ASpacewarEnemyShipActor* EnemyTarget = Cast<ASpacewarEnemyShipActor>(InHomingTargetActor))
    {
        TargetUid = EnemyTarget->GetVessel().uid;
    }

    const SpacewarCore::Vec3d AimVec{AimDirectionWorld.X, AimDirectionWorld.Y, AimDirectionWorld.Z};
    uint64_t NextId = SpacewarProjectileInternal::GenerateFallbackProjectileId();
    std::vector<SpacewarCore::ProjectileEntity> SpawnedBatch;
    std::vector<SpacewarCore::CombatEvent> FireEvents;

    const bool bFired = SpacewarCore::CombatSimulator::FireWeapon(
        Vessel,
        static_cast<size_t>(WeaponSlot),
        AimVec,
        TargetUid,
        NextId,
        SpawnedBatch,
        &FireEvents);

    if (!bFired || SpawnedBatch.empty())
    {
        return nullptr;
    }

    // Mirror weapon thermal heat injection back to live ShipSystemsComponent.
    if (ShipSys)
    {
        ShipSys->GetMutableManager().SetHullTemperatureK(Vessel.systems.GetTelemetry().hullTemperatureK);
    }

    return SpawnFromCoreProjectile(World, InOwnerShipActor, MuzzleLocationCm, SpawnedBatch.front(), InHomingTargetActor);
}

void ASpacewarProjectileActor::StepVesselCombatTimers(
    USpacewarCombatComponent* CombatComponent,
    USpacewarShipSystemsComponent* ShipSystems,
    float DeltaTime)
{
    if (!CombatComponent || DeltaTime <= 0.0f)
    {
        return;
    }

    const double Dt = static_cast<double>(DeltaTime);
    SpacewarCore::CombatVessel& Vessel = CombatComponent->GetMutableVessel();
    for (SpacewarCore::WeaponMount& Mount : Vessel.weapons)
    {
        Mount.cooldownRemainingSec = FMath::Max(0.0, Mount.cooldownRemainingSec - Dt);
    }

    const double ShieldRegen = ShipSystems
        ? ShipSystems->GetMutableManager().GetShieldRegenRate()
        : Vessel.systems.GetShieldRegenRate();
    Vessel.shields.Recharge(ShieldRegen, Dt);

    if (ShipSystems)
    {
        ShipSystems->GetMutableManager().SetShieldCharge(Vessel.shields.GetAverageCharge());
    }
}

void ASpacewarProjectileActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    StepSimulation(DeltaTime);
}

bool ASpacewarProjectileActor::StepSimulation(float DeltaTime)
{
    if (!bProjectileActive || !ProjectileData.bActive || DeltaTime <= 0.0f)
    {
        return false;
    }

    const double Dt = static_cast<double>(DeltaTime);
    ProjectileData.lifetimeRemainingSec -= Dt;
    if (ProjectileData.lifetimeRemainingSec <= 0.0)
    {
        FinalizeAndCleanup();
        return false;
    }

    // Guided torpedo Newtonian homing acceleration while thruster fuel remains.
    if (ProjectileData.weaponType == SpacewarCore::WeaponType::GuidedTorpedo &&
        ProjectileData.fuelRemainingSec > 0.0 &&
        HomingTargetActor.IsValid())
    {
        bool bTargetAlive = true;
        if (const ASpacewarEnemyShipActor* EnemyTarget = Cast<ASpacewarEnemyShipActor>(HomingTargetActor.Get()))
        {
            bTargetAlive = !EnemyTarget->IsDestroyed();
        }

        if (bTargetAlive)
        {
            const FVector ToTarget = (HomingTargetActor->GetActorLocation() - GetActorLocation()).GetSafeNormal();
            if (!ToTarget.IsNearlyZero())
            {
                const double DeltaV = ProjectileData.turnAccelMps2 * Dt;
                ProjectileData.velocityMps.x += ToTarget.X * DeltaV;
                ProjectileData.velocityMps.y += ToTarget.Y * DeltaV;
                ProjectileData.velocityMps.z += ToTarget.Z * DeltaV;
                ProjectileData.fuelRemainingSec = FMath::Max(0.0, ProjectileData.fuelRemainingSec - Dt);
            }
        }
    }

    const FVector PrevPosCm = GetActorLocation();
    const FVector VelCmPerSec(
        ProjectileData.velocityMps.x * 100.0,
        ProjectileData.velocityMps.y * 100.0,
        ProjectileData.velocityMps.z * 100.0);
    const FVector NextPosCm = PrevPosCm + VelCmPerSec * Dt;

    // Swept segment-vs-sphere collision check across live ASpacewarEnemyShipActor and ASpacewarShipPawn targets.
    if (UWorld* World = GetWorld())
    {
        AActor* BestHitActor = nullptr;
        double BestHitT = 2.0;
        bool bBestIsEnemy = false;

        for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
        {
            ASpacewarEnemyShipActor* Candidate = *It;
            if (!Candidate || Candidate == OwnerShipActor.Get() || Candidate->IsDestroyed())
            {
                continue;
            }
            if (ProjectileData.ownerShipId.localEntityId != 0 &&
                Candidate->GetVessel().uid == ProjectileData.ownerShipId)
            {
                continue;
            }

            const double RadiusCm = FMath::Max(300.0, Candidate->GetBoundingRadiusCm() * HitRadiusScale);
            double ParamT = 0.0;
            const double DistSq = SpacewarProjectileInternal::ClosestSegmentParamAndDistSq(
                PrevPosCm,
                NextPosCm,
                Candidate->GetWorldLocationCm(),
                ParamT);
            if (DistSq <= RadiusCm * RadiusCm && ParamT < BestHitT)
            {
                BestHitT = ParamT;
                BestHitActor = Candidate;
                bBestIsEnemy = true;
            }
        }

        for (TActorIterator<ASpacewarShipPawn> It(World); It; ++It)
        {
            ASpacewarShipPawn* Candidate = *It;
            if (!Candidate || Candidate == OwnerShipActor.Get())
            {
                continue;
            }

            double RadiusCm = 2800.0 * HitRadiusScale;
            if (Candidate->CombatComponent)
            {
                if (ProjectileData.ownerShipId.localEntityId != 0 &&
                    Candidate->CombatComponent->GetVessel().uid == ProjectileData.ownerShipId)
                {
                    continue;
                }
                if (Candidate->CombatComponent->GetVessel().status == SpacewarCore::VesselStatus::Destroyed)
                {
                    continue;
                }
                RadiusCm = FMath::Max(300.0, Candidate->CombatComponent->GetVessel().boundingRadiusMeters * 100.0 * HitRadiusScale);
            }

            double ParamT = 0.0;
            const double DistSq = SpacewarProjectileInternal::ClosestSegmentParamAndDistSq(
                PrevPosCm,
                NextPosCm,
                Candidate->GetActorLocation(),
                ParamT);
            if (DistSq <= RadiusCm * RadiusCm && ParamT < BestHitT)
            {
                BestHitT = ParamT;
                BestHitActor = Candidate;
                bBestIsEnemy = false;
            }
        }

        if (BestHitActor)
        {
            const FVector ImpactPosCm = FMath::Lerp(PrevPosCm, NextPosCm, BestHitT);
            const FVector TargetPosCm = BestHitActor->GetActorLocation();
            FVector IncomingFromWorldDir = (PrevPosCm - TargetPosCm).GetSafeNormal();
            if (IncomingFromWorldDir.IsNearlyZero())
            {
                IncomingFromWorldDir = (-VelCmPerSec).GetSafeNormal();
            }

            SetActorLocation(ImpactPosCm, false, nullptr, ETeleportType::TeleportPhysics);
            ProjectileData.position = {{ImpactPosCm.X / 100.0, ImpactPosCm.Y / 100.0, ImpactPosCm.Z / 100.0}};

            if (bBestIsEnemy)
            {
                ApplyImpactToEnemyShip(Cast<ASpacewarEnemyShipActor>(BestHitActor), IncomingFromWorldDir, ImpactPosCm);
            }
            else
            {
                ApplyImpactToPlayerShip(Cast<ASpacewarShipPawn>(BestHitActor), IncomingFromWorldDir, ImpactPosCm);
            }

            OnProjectileImpact.Broadcast(this, LastHitReport);
            FinalizeAndCleanup();
            return true;
        }
    }

    // No impact this step: advance position and align forward orientation to live velocity.
    ProjectileData.position = {{NextPosCm.X / 100.0, NextPosCm.Y / 100.0, NextPosCm.Z / 100.0}};
    const FVector ForwardDir = VelCmPerSec.GetSafeNormal();
    if (!ForwardDir.IsNearlyZero())
    {
        SetActorLocationAndRotation(NextPosCm, ForwardDir.ToOrientationQuat(), false);
    }
    else
    {
        SetActorLocation(NextPosCm, false);
    }

    return true;
}

void ASpacewarProjectileActor::ApplyOriginShiftCm(const FVector& ShiftCm)
{
    const FVector NewLocCm = GetActorLocation() + ShiftCm;
    SetActorLocation(NewLocCm, false, nullptr, ETeleportType::TeleportPhysics);
    ProjectileData.position = {{NewLocCm.X / 100.0, NewLocCm.Y / 100.0, NewLocCm.Z / 100.0}};
}

ESpacewarWeaponType ASpacewarProjectileActor::GetWeaponType() const
{
    switch (ProjectileData.weaponType)
    {
    case SpacewarCore::WeaponType::PulseLaser:    return ESpacewarWeaponType::PulseLaser;
    case SpacewarCore::WeaponType::GuidedTorpedo: return ESpacewarWeaponType::GuidedTorpedo;
    case SpacewarCore::WeaponType::KineticRailgun:
    default:                                      return ESpacewarWeaponType::KineticRailgun;
    }
}

FVector ASpacewarProjectileActor::GetVelocityMps() const
{
    return FVector(ProjectileData.velocityMps.x, ProjectileData.velocityMps.y, ProjectileData.velocityMps.z);
}

void ASpacewarProjectileActor::ConfigureVisualsForWeaponType(SpacewarCore::WeaponType WeaponType)
{
    if (!CoreMesh || !TrailMesh || !GlowLight)
    {
        return;
    }

    switch (WeaponType)
    {
    case SpacewarCore::WeaponType::KineticRailgun:
    {
        // Bright molten amber tungsten slug + elongated amber-gold tracer wake.
        const FLinearColor AmberCore(1.0f, 0.78f, 0.28f, 1.0f);
        const FLinearColor AmberTrail(1.0f, 0.56f, 0.14f, 1.0f);

        if (SphereMeshAsset)
        {
            CoreMesh->SetStaticMesh(SphereMeshAsset);
            TrailMesh->SetStaticMesh(SphereMeshAsset);
        }
        CoreMesh->SetRelativeLocation(FVector::ZeroVector);
        CoreMesh->SetRelativeRotation(FRotator::ZeroRotator);
        CoreMesh->SetRelativeScale3D(FVector(2.2f, 0.26f, 0.26f));

        TrailMesh->SetRelativeLocation(FVector(-420.0f, 0.0f, 0.0f));
        TrailMesh->SetRelativeRotation(FRotator::ZeroRotator);
        TrailMesh->SetRelativeScale3D(FVector(7.2f, 0.14f, 0.14f));

        CoreMID = SpacewarProjectileInternal::CreateEmissiveProjectileMID(this, AmberCore, 12.0f);
        TrailMID = SpacewarProjectileInternal::CreateEmissiveProjectileMID(this, AmberTrail, 7.0f);
        GlowLight->SetLightColor(AmberCore);
        GlowLight->SetIntensity(8500.0f);
        GlowLight->SetAttenuationRadius(2400.0f);
        break;
    }

    case SpacewarCore::WeaponType::PulseLaser:
    {
        // High-energy cyan-white beam bolt.
        const FLinearColor CyanCore(0.85f, 0.98f, 1.0f, 1.0f);
        const FLinearColor CyanHalo(0.28f, 0.92f, 1.0f, 1.0f);

        if (CylinderMeshAsset)
        {
            CoreMesh->SetStaticMesh(CylinderMeshAsset);
            TrailMesh->SetStaticMesh(CylinderMeshAsset);
        }
        else if (SphereMeshAsset)
        {
            CoreMesh->SetStaticMesh(SphereMeshAsset);
            TrailMesh->SetStaticMesh(SphereMeshAsset);
        }

        // Engine Cylinder aligns along +Z; rotate -90 deg pitch so beam axis points along +X.
        CoreMesh->SetRelativeLocation(FVector::ZeroVector);
        CoreMesh->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
        CoreMesh->SetRelativeScale3D(FVector(0.14f, 0.14f, 9.5f));

        TrailMesh->SetRelativeLocation(FVector(-260.0f, 0.0f, 0.0f));
        TrailMesh->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
        TrailMesh->SetRelativeScale3D(FVector(0.24f, 0.24f, 13.5f));

        CoreMID = SpacewarProjectileInternal::CreateEmissiveProjectileMID(this, CyanCore, 15.0f);
        TrailMID = SpacewarProjectileInternal::CreateEmissiveProjectileMID(this, CyanHalo, 9.0f);
        GlowLight->SetLightColor(CyanHalo);
        GlowLight->SetIntensity(11000.0f);
        GlowLight->SetAttenuationRadius(2800.0f);
        break;
    }

    case SpacewarCore::WeaponType::GuidedTorpedo:
    default:
    {
        // Homing orange-white micro-torpedo warhead + thruster exhaust plume.
        const FLinearColor WarheadColor(1.0f, 0.88f, 0.72f, 1.0f);
        const FLinearColor PlumeColor(1.0f, 0.44f, 0.10f, 1.0f);

        if (ConeMeshAsset)
        {
            CoreMesh->SetStaticMesh(ConeMeshAsset);
            CoreMesh->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
            CoreMesh->SetRelativeScale3D(FVector(0.45f, 0.45f, 2.2f));
        }
        else if (SphereMeshAsset)
        {
            CoreMesh->SetStaticMesh(SphereMeshAsset);
            CoreMesh->SetRelativeRotation(FRotator::ZeroRotator);
            CoreMesh->SetRelativeScale3D(FVector(2.2f, 0.45f, 0.45f));
        }
        CoreMesh->SetRelativeLocation(FVector(60.0f, 0.0f, 0.0f));

        if (SphereMeshAsset)
        {
            TrailMesh->SetStaticMesh(SphereMeshAsset);
        }
        TrailMesh->SetRelativeLocation(FVector(-260.0f, 0.0f, 0.0f));
        TrailMesh->SetRelativeRotation(FRotator::ZeroRotator);
        TrailMesh->SetRelativeScale3D(FVector(4.6f, 0.30f, 0.30f));

        CoreMID = SpacewarProjectileInternal::CreateEmissiveProjectileMID(this, WarheadColor, 10.0f);
        TrailMID = SpacewarProjectileInternal::CreateEmissiveProjectileMID(this, PlumeColor, 13.0f);
        GlowLight->SetLightColor(PlumeColor);
        GlowLight->SetIntensity(12500.0f);
        GlowLight->SetAttenuationRadius(3200.0f);
        break;
    }
    }

    if (CoreMID)
    {
        CoreMesh->SetMaterial(0, CoreMID);
    }
    if (TrailMID)
    {
        TrailMesh->SetMaterial(0, TrailMID);
    }
}

void ASpacewarProjectileActor::ApplyImpactToPlayerShip(
    ASpacewarShipPawn* TargetShip,
    const FVector& IncomingFromWorldDir,
    const FVector& ImpactPosCm)
{
    LastHitReport = FSpacewarProjectileHitReport{};
    LastHitReport.bHit = true;
    LastHitReport.HitActor = TargetShip;
    LastHitReport.ImpactLocationCm = ImpactPosCm;

    if (!TargetShip || !TargetShip->CombatComponent)
    {
        return;
    }

    SpacewarCore::CombatVessel& TargetVessel = TargetShip->CombatComponent->GetMutableVessel();
    const FQuat ShipQuat = TargetShip->GetActorQuat();
    TargetVessel.flight.orientation = {ShipQuat.W, ShipQuat.X, ShipQuat.Y, ShipQuat.Z};

    USpacewarShipSystemsComponent* ShipSys = TargetShip->ShipSystemsComponent;
    if (ShipSys)
    {
        // Keep CombatVessel component health synchronized with live ShipSystemsComponent (e.g., after Engineering repairs).
        for (const SpacewarCore::ShipComponent& LiveComp : ShipSys->GetMutableManager().GetComponents())
        {
            if (SpacewarCore::ShipComponent* VesselComp = TargetVessel.systems.FindByType(LiveComp.type))
            {
                VesselComp->health = LiveComp.health;
                VesselComp->bIsolated = LiveComp.bIsolated;
                VesselComp->bPowered = LiveComp.bPowered;
                VesselComp->damageState = LiveComp.damageState;
            }
        }
        if (ShipSys->GetHullIntegrity() >= 0.20 && TargetVessel.status == SpacewarCore::VesselStatus::Incapacitated)
        {
            TargetVessel.status = SpacewarCore::VesselStatus::Active;
        }
    }

    const SpacewarCore::Vec3d IncomingDir{
        IncomingFromWorldDir.X,
        IncomingFromWorldDir.Y,
        IncomingFromWorldDir.Z
    };

    std::vector<SpacewarCore::CombatEvent> Events;
    SpacewarCore::CombatSimulator::ApplyHit(
        TargetVessel,
        ProjectileData.ownerShipId,
        IncomingDir,
        ProjectileData.damage,
        ProjectileData.shieldPenetrationRatio,
        -1,
        &Events);

    for (const SpacewarCore::CombatEvent& Ev : Events)
    {
        const FString QuadStr = QuadrantToString(Ev.quadrant);
        if (LastHitReport.HitQuadrant.IsEmpty())
        {
            LastHitReport.HitQuadrant = QuadStr;
        }

        if (Ev.kind == SpacewarCore::CombatEventKind::ShieldAbsorbed)
        {
            LastHitReport.ShieldAbsorbed += Ev.value;
            TargetShip->CombatComponent->OnCombatHit.Broadcast(QuadStr, Ev.value);
        }
        else if (Ev.kind == SpacewarCore::CombatEventKind::HullHit)
        {
            LastHitReport.HullDamage += Ev.value;
            TargetShip->CombatComponent->OnCombatHit.Broadcast(QuadStr, Ev.value);
            if (ShipSys)
            {
                if (SpacewarCore::ShipComponent* HullComp = ShipSys->GetMutableManager().FindByType(SpacewarCore::ShipComponentType::HullPlating))
                {
                    ShipSys->GetMutableManager().ApplyDamage(HullComp->id, Ev.value / 220.0);
                }
            }
        }
        else if (Ev.kind == SpacewarCore::CombatEventKind::ComponentDamaged)
        {
            LastHitReport.DamagedComponent = ComponentTypeToString(Ev.damagedComponent);
            if (ShipSys)
            {
                if (SpacewarCore::ShipComponent* SubComp = ShipSys->GetMutableManager().FindByType(Ev.damagedComponent))
                {
                    ShipSys->GetMutableManager().ApplyDamage(SubComp->id, Ev.value);
                }
            }
        }
    }

    if (ShipSys)
    {
        ShipSys->GetMutableManager().SetShieldCharge(TargetVessel.shields.GetAverageCharge());
    }

    UE_LOG(LogSpacewar, Log,
        TEXT("Projectile #%llu struck MV Kestrel-7 [%s]: shieldAbsorbed=%.1f hullDmg=%.1f subsystem=%s"),
        static_cast<unsigned long long>(ProjectileData.id),
        *LastHitReport.HitQuadrant,
        LastHitReport.ShieldAbsorbed,
        LastHitReport.HullDamage,
        LastHitReport.DamagedComponent.IsEmpty() ? TEXT("None") : *LastHitReport.DamagedComponent);
}

void ASpacewarProjectileActor::ApplyImpactToEnemyShip(
    ASpacewarEnemyShipActor* TargetEnemy,
    const FVector& IncomingFromWorldDir,
    const FVector& ImpactPosCm)
{
    LastHitReport = FSpacewarProjectileHitReport{};
    LastHitReport.bHit = true;
    LastHitReport.HitActor = TargetEnemy;
    LastHitReport.ImpactLocationCm = ImpactPosCm;

    if (!TargetEnemy)
    {
        return;
    }

    std::vector<SpacewarCore::CombatEvent> Events;
    TargetEnemy->ApplyProjectileImpact(
        ProjectileData.ownerShipId,
        IncomingFromWorldDir,
        ProjectileData.damage,
        ProjectileData.shieldPenetrationRatio,
        &Events);

    for (const SpacewarCore::CombatEvent& Ev : Events)
    {
        if (LastHitReport.HitQuadrant.IsEmpty())
        {
            LastHitReport.HitQuadrant = QuadrantToString(Ev.quadrant);
        }
        if (Ev.kind == SpacewarCore::CombatEventKind::ShieldAbsorbed)
        {
            LastHitReport.ShieldAbsorbed += Ev.value;
        }
        else if (Ev.kind == SpacewarCore::CombatEventKind::HullHit)
        {
            LastHitReport.HullDamage += Ev.value;
        }
        else if (Ev.kind == SpacewarCore::CombatEventKind::ComponentDamaged)
        {
            LastHitReport.DamagedComponent = ComponentTypeToString(Ev.damagedComponent);
        }
    }
}

void ASpacewarProjectileActor::FinalizeAndCleanup()
{
    bProjectileActive = false;
    ProjectileData.bActive = false;

    if (CoreMesh) CoreMesh->SetVisibility(false);
    if (TrailMesh) TrailMesh->SetVisibility(false);
    if (GlowLight) GlowLight->SetIntensity(0.0f);

    if (bAutoDestroyOnFinish && !IsActorBeingDestroyed())
    {
        Destroy();
    }
}

FString ASpacewarProjectileActor::QuadrantToString(SpacewarCore::ShieldQuadrant Quadrant)
{
    switch (Quadrant)
    {
    case SpacewarCore::ShieldQuadrant::Fore:      return TEXT("Fore");
    case SpacewarCore::ShieldQuadrant::Aft:       return TEXT("Aft");
    case SpacewarCore::ShieldQuadrant::Port:      return TEXT("Port");
    case SpacewarCore::ShieldQuadrant::Starboard: return TEXT("Starboard");
    default:                                      return TEXT("Unknown");
    }
}

FString ASpacewarProjectileActor::ComponentTypeToString(SpacewarCore::ShipComponentType ComponentType)
{
    switch (ComponentType)
    {
    case SpacewarCore::ShipComponentType::Reactor:           return TEXT("Reactor");
    case SpacewarCore::ShipComponentType::MainDrive:         return TEXT("MainDrive");
    case SpacewarCore::ShipComponentType::ManeuveringRCS:    return TEXT("ManeuveringRCS");
    case SpacewarCore::ShipComponentType::PowerDistribution: return TEXT("PowerDistribution");
    case SpacewarCore::ShipComponentType::ThermalRadiators:  return TEXT("ThermalRadiators");
    case SpacewarCore::ShipComponentType::LifeSupport:       return TEXT("LifeSupport");
    case SpacewarCore::ShipComponentType::Sensors:           return TEXT("Sensors");
    case SpacewarCore::ShipComponentType::ShieldGenerator:   return TEXT("ShieldGenerator");
    case SpacewarCore::ShipComponentType::WeaponArray:       return TEXT("WeaponArray");
    case SpacewarCore::ShipComponentType::HullPlating:       return TEXT("HullPlating");
    default:                                                 return TEXT("Unknown");
    }
}
