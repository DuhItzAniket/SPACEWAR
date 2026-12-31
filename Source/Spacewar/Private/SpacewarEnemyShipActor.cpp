// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarEnemyShipActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Spacewar.h"
#include "SpacewarCrewCharacter.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarMaterialLibrary.h"
#include "SpacewarProjectileActor.h"
#include "SpacewarShipPawn.h"
#include "SpacewarUniverseSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ASpacewarEnemyShipActor::ASpacewarEnemyShipActor()
{
    PrimaryActorTick.bCanEverTick = true;

    // Unscaled root allows sculpted multi-part hulls (USpacewarHullAssembler::BuildVesperaRaiderExterior)
    // to attach cleanly at 1:1 physical proportions without inheriting placeholder cone scaling.
    HullRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HullRoot"));
    SetRootComponent(HullRoot);

    HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
    HullMesh->SetupAttachment(HullRoot);
    HullMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

    ShieldShellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShieldShellMesh"));
    ShieldShellMesh->SetupAttachment(HullRoot);
    ShieldShellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShieldShellMesh->SetCastShadow(false);
    ShieldShellMesh->bReceivesDecals = false;
    ShieldShellMesh->SetRelativeScale3D(FVector(5.2f, 4.0f, 2.8f));
    ShieldShellMesh->SetVisibility(false);
    ActiveShieldShellMesh = ShieldShellMesh;

    ThrusterGlowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThrusterGlowMesh"));
    ThrusterGlowMesh->SetupAttachment(HullRoot);
    ThrusterGlowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ThrusterGlowMesh->SetCastShadow(false);
    ThrusterGlowMesh->bReceivesDecals = false;
    ThrusterGlowMesh->SetRelativeLocation(FVector(-160.0f, 0.0f, 0.0f));
    ThrusterGlowMesh->SetRelativeScale3D(FVector(0.9f, 0.42f, 0.42f));

    ShieldHitLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ShieldHitLight"));
    ShieldHitLight->SetupAttachment(HullRoot);
    ShieldHitLight->SetCastShadows(false);
    ShieldHitLight->SetAttenuationRadius(3200.0f);
    ShieldHitLight->SetIntensity(0.0f);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    if (DefaultCone.Succeeded())
    {
        HullMesh->SetStaticMesh(DefaultCone.Object);
        HullMesh->SetRelativeScale3D(FVector(2.6f, 1.3f, 0.85f));
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultSphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (DefaultSphere.Succeeded())
    {
        ShieldShellMesh->SetStaticMesh(DefaultSphere.Object);
        ThrusterGlowMesh->SetStaticMesh(DefaultSphere.Object);
    }

    Vessel.uid = {
        SpacewarCore::kDebugUniverseSeed,
        SpacewarCore::kCurrentGenerationVersion,
        SpacewarCore::EntityKind::Ship,
        1, 1, 1, 404
    };
    Vessel.callsign = "Vespera Raider-4";
    Vessel.bIsPlayer = false;
    Vessel.aiFireCooldownBiasSec = AIFireCooldownBiasSec;
    SpacewarCore::CombatSimulator::EquipDefaultRaiderWeapons(Vessel);
}

void ASpacewarEnemyShipActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    EnsureSculptedRaiderHullBuilt();
}

void ASpacewarEnemyShipActor::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    EnsureSculptedRaiderHullBuilt();
}

void ASpacewarEnemyShipActor::BeginPlay()
{
    Super::BeginPlay();

    EnsureSculptedRaiderHullBuilt();
    EnsureVisualMaterials();
    SyncVesselTransformFromActorIfNeeded();
    UpdateVisualDamageAndPulse(0.0f);
}

bool ASpacewarEnemyShipActor::EnsureSculptedRaiderHullBuilt()
{
    if (HasAnyFlags(RF_ClassDefaultObject))
    {
        return false;
    }
    if (RaiderHullRefs.IsValidAssembly())
    {
        return true;
    }
    if (!HullRoot)
    {
        return false;
    }

    if (!USpacewarHullAssembler::BuildVesperaRaiderExterior(this, HullRoot, RaiderHullRefs))
    {
        return false;
    }

    TArray<UMaterialInstanceDynamic*> RawArmorMIDs;
    RawArmorMIDs.Reserve(RaiderHullRefs.HullArmorMIDs.Num());
    for (const TObjectPtr<UMaterialInstanceDynamic>& MID : RaiderHullRefs.HullArmorMIDs)
    {
        if (MID)
        {
            RawArmorMIDs.Add(MID.Get());
        }
    }

    TArray<UStaticMeshComponent*> Plumes;
    if (RaiderHullRefs.LeftPlumeMesh)
    {
        Plumes.Add(RaiderHullRefs.LeftPlumeMesh.Get());
    }
    if (RaiderHullRefs.RightPlumeMesh)
    {
        Plumes.Add(RaiderHullRefs.RightPlumeMesh.Get());
    }

    AdoptCustomHullVisuals(RawArmorMIDs, Plumes, RaiderHullRefs.ShieldShellMesh.Get());
    return true;
}

void ASpacewarEnemyShipActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    StepCombatAI(DeltaTime, nullptr);
}

void ASpacewarEnemyShipActor::AdoptCustomHullVisuals(
    const TArray<UMaterialInstanceDynamic*>& InHullMaterials,
    const TArray<UStaticMeshComponent*>& InThrusterPlumeMeshes,
    UStaticMeshComponent* InOverrideShieldShell)
{
    bUsingCustomHullVisuals = true;

    // Hide the placeholder cone and single fallback thruster sphere without destroying
    // components (preserves reflection/property references and shield/light subobjects).
    if (HullMesh)
    {
        HullMesh->SetVisibility(false, false);
        HullMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (ThrusterGlowMesh)
    {
        ThrusterGlowMesh->SetVisibility(false, false);
    }

    CustomHullMIDs.Reset();
    for (UMaterialInstanceDynamic* MID : InHullMaterials)
    {
        if (MID)
        {
            CustomHullMIDs.Add(MID);
        }
    }

    CustomThrusterPlumeMeshes.Reset();
    for (UStaticMeshComponent* Plume : InThrusterPlumeMeshes)
    {
        if (Plume)
        {
            CustomThrusterPlumeMeshes.Add(Plume);
        }
    }

    if (InOverrideShieldShell)
    {
        if (ShieldShellMesh && ShieldShellMesh != InOverrideShieldShell)
        {
            ShieldShellMesh->SetVisibility(false, false);
        }
        ActiveShieldShellMesh = InOverrideShieldShell;
        ActiveShieldShellMesh->SetVisibility(false, false);
        EnsureVisualMaterials();
        if (ShieldMID)
        {
            ActiveShieldShellMesh->SetMaterial(0, ShieldMID);
        }
    }
    else
    {
        ActiveShieldShellMesh = ShieldShellMesh;
    }

    UpdateVisualDamageAndPulse(0.0f);
}

bool ASpacewarEnemyShipActor::StepCombatAI(float DeltaTime, ASpacewarShipPawn* TargetShip)
{
    if (DeltaTime <= 0.0f)
    {
        return false;
    }

    EnsureVisualMaterials();
    SyncVesselTransformFromActorIfNeeded();
    VisualElapsedSec += DeltaTime;

    // 1. Step weapon cooldowns, thermal radiators, power bus, and shield recharge.
    // Live 3D projectiles are simulated by ASpacewarProjectileActor; keep core scratch vector empty.
    ActiveProjectiles.clear();
    std::vector<SpacewarCore::CombatVessel> Vessels{Vessel};
    SpacewarCore::CombatSimulator::Step(Vessels, ActiveProjectiles, {}, static_cast<double>(DeltaTime));
    Vessel = Vessels[0];

    bool bFiredThisStep = false;

    if (Vessel.status == SpacewarCore::VesselStatus::Active)
    {
        ASpacewarShipPawn* PlayerPawn = ResolveTargetShip(TargetShip);
        if (PlayerPawn && PlayerPawn->FlightComponent)
        {
            SpacewarCore::CombatVessel PlayerProxy;
            PlayerProxy.uid = {
                SpacewarCore::kDebugUniverseSeed,
                SpacewarCore::kCurrentGenerationVersion,
                SpacewarCore::EntityKind::Ship,
                1, 1, 1, 1
            };
            const FVector PlayerLoc = PlayerPawn->GetActorLocation();
            PlayerProxy.flight.position = {{PlayerLoc.X / 100.0, PlayerLoc.Y / 100.0, PlayerLoc.Z / 100.0}};
            PlayerProxy.flight.velocityMps = PlayerPawn->FlightComponent->GetFlightState().velocityMps;

            size_t DesiredWpn = 0;
            SpacewarCore::Vec3d AimDir{1.0, 0.0, 0.0};
            bool bShouldFire = false;
            const SpacewarCore::FlightInput AICmd = SpacewarCore::CombatSimulator::ComputeEnemyAIInput(
                Vessel, PlayerProxy, DesiredWpn, AimDir, bShouldFire);

            SpacewarCore::FlightSimulator::Step(
                Vessel.flight,
                AICmd,
                Vessel.flightConfig,
                {},
                Vessel.systems.GetMainDriveEfficiency(),
                Vessel.systems.GetRCSEfficiency(),
                static_cast<double>(DeltaTime));

            SetActorLocation(FVector(
                Vessel.flight.position.value.x * 100.0,
                Vessel.flight.position.value.y * 100.0,
                Vessel.flight.position.value.z * 100.0));
            SetActorRotation(FQuat(
                Vessel.flight.orientation.x,
                Vessel.flight.orientation.y,
                Vessel.flight.orientation.z,
                Vessel.flight.orientation.w));

            // Fire live 3D ASpacewarProjectileActor salvo when AI reports ready, cool, and in range.
            if (bShouldFire && bEnableLiveWeaponFire)
            {
                std::vector<SpacewarCore::ProjectileEntity> SpawnedBatch;
                std::vector<SpacewarCore::CombatEvent> FireEvents;
                const bool bCoreFired = SpacewarCore::CombatSimulator::FireWeapon(
                    Vessel,
                    DesiredWpn,
                    AimDir,
                    PlayerProxy.uid,
                    NextProjectileId,
                    SpawnedBatch,
                    &FireEvents);

                if (bCoreFired && !SpawnedBatch.empty())
                {
                    if (DesiredWpn < Vessel.weapons.size())
                    {
                        Vessel.weapons[DesiredWpn].cooldownRemainingSec += FMath::Max(0.0, AIFireCooldownBiasSec);
                    }

                    const FVector AimVec(AimDir.x, AimDir.y, AimDir.z);
                    const FVector SafeAim = AimVec.GetSafeNormal();
                    const FVector MuzzleLocCm = GetActorLocation() + SafeAim * MuzzleOffsetCm;

                    ASpacewarProjectileActor* LiveProj = ASpacewarProjectileActor::SpawnFromCoreProjectile(
                        GetWorld(),
                        this,
                        MuzzleLocCm,
                        SpawnedBatch.front(),
                        PlayerPawn);

                    if (LiveProj)
                    {
                        LastSpawnedProjectile = LiveProj;
                        ++TotalShotsFired;
                        bFiredThisStep = true;
                    }
                }
            }
        }
    }
    else if (Vessel.status == SpacewarCore::VesselStatus::Incapacitated)
    {
        // Incapacitated hull drifts on inertia with slow uncontrolled tumble and zero weapons fire.
        SpacewarCore::FlightInput DriftCmd{};
        DriftCmd.bFlightAssistEnabled = false;
        SpacewarCore::FlightSimulator::Step(
            Vessel.flight,
            DriftCmd,
            Vessel.flightConfig,
            {},
            0.0,
            0.0,
            static_cast<double>(DeltaTime));

        const FQuat DriftSpin(FVector(0.35, 0.85, 0.40).GetSafeNormal(), 0.28 * static_cast<double>(DeltaTime));
        const FQuat CurrentQuat(Vessel.flight.orientation.x, Vessel.flight.orientation.y, Vessel.flight.orientation.z, Vessel.flight.orientation.w);
        const FQuat NextQuat = (DriftSpin * CurrentQuat).GetNormalized();
        Vessel.flight.orientation = {NextQuat.W, NextQuat.X, NextQuat.Y, NextQuat.Z};

        SetActorLocationAndRotation(
            FVector(
                Vessel.flight.position.value.x * 100.0,
                Vessel.flight.position.value.y * 100.0,
                Vessel.flight.position.value.z * 100.0),
            NextQuat);
    }
    else
    {
        // Destroyed derelict rotates slowly in place.
        const FQuat Tumble(FVector(0.6, 0.25, 0.75).GetSafeNormal(), 0.14 * static_cast<double>(DeltaTime));
        AddActorWorldRotation(Tumble);
    }

    UpdateVisualDamageAndPulse(DeltaTime);
    return bFiredThisStep;
}

void ASpacewarEnemyShipActor::ApplyDamageFromPlayer(
    FVector IncomingFromWorldDir,
    double RawDamage,
    double ShieldPenetrationRatio)
{
    const SpacewarCore::EntityUID PlayerUid{
        SpacewarCore::kDebugUniverseSeed,
        SpacewarCore::kCurrentGenerationVersion,
        SpacewarCore::EntityKind::Ship,
        1, 1, 1, 1
    };
    ApplyProjectileImpact(PlayerUid, IncomingFromWorldDir, RawDamage, ShieldPenetrationRatio, nullptr);
}

bool ASpacewarEnemyShipActor::ApplyProjectileImpact(
    const SpacewarCore::EntityUID& SourceUid,
    const FVector& IncomingFromWorldDir,
    double RawDamage,
    double ShieldPenetrationRatio,
    std::vector<SpacewarCore::CombatEvent>* OutEvents)
{
    if (RawDamage <= 0.0 || Vessel.status == SpacewarCore::VesselStatus::Destroyed)
    {
        return false;
    }

    EnsureVisualMaterials();
    SyncVesselTransformFromActorIfNeeded();

    const FVector SafeDir = IncomingFromWorldDir.GetSafeNormal();
    const SpacewarCore::Vec3d Dir{SafeDir.X, SafeDir.Y, SafeDir.Z};

    std::vector<SpacewarCore::CombatEvent> LocalEvents;
    SpacewarCore::CombatSimulator::ApplyHit(Vessel, SourceUid, Dir, RawDamage, ShieldPenetrationRatio, -1, &LocalEvents);

    bool bAbsorbedByShields = false;
    for (const SpacewarCore::CombatEvent& Ev : LocalEvents)
    {
        if (Ev.kind == SpacewarCore::CombatEventKind::ShieldAbsorbed && Ev.value > 0.0)
        {
            bAbsorbedByShields = true;
        }
    }

    if (OutEvents)
    {
        OutEvents->insert(OutEvents->end(), LocalEvents.begin(), LocalEvents.end());
    }

    if (bAbsorbedByShields)
    {
        ShieldPulseRemainingSec = ShieldPulseDurationSec;
        LastShieldHitDirWorld = SafeDir.IsNearlyZero() ? FVector::ForwardVector : SafeDir;
    }

    if (Vessel.status != SpacewarCore::VesselStatus::Active)
    {
        RecordInterceptResolvedInArchive();
    }

    UpdateVisualDamageAndPulse(0.0f);

    UE_LOG(LogSpacewar, Log,
        TEXT("Enemy '%s' took %.1f dmg -> status=%s hull=%.0f%% shields=%.0f%%"),
        *GetCallsign(),
        RawDamage,
        *GetStatusText(),
        GetHullIntegrity() * 100.0,
        GetAverageShieldCharge() * 100.0);

    return true;
}

void ASpacewarEnemyShipActor::SetExplicitTargetShip(ASpacewarShipPawn* InTargetShip)
{
    ExplicitTargetShip = InTargetShip;
}

void ASpacewarEnemyShipActor::ApplyOriginShiftCm(const FVector& ShiftCm)
{
    SyncVesselTransformFromActorIfNeeded();
    const FVector NewLocCm = GetActorLocation() + ShiftCm;
    SetActorLocation(NewLocCm, false, nullptr, ETeleportType::TeleportPhysics);
    Vessel.flight.position = {{NewLocCm.X / 100.0, NewLocCm.Y / 100.0, NewLocCm.Z / 100.0}};
}

FString ASpacewarEnemyShipActor::GetCallsign() const
{
    return UTF8_TO_TCHAR(Vessel.callsign.c_str());
}

FVector ASpacewarEnemyShipActor::GetVelocityMps() const
{
    return FVector(Vessel.flight.velocityMps.x, Vessel.flight.velocityMps.y, Vessel.flight.velocityMps.z);
}

FVector4 ASpacewarEnemyShipActor::GetShieldQuadrants() const
{
    return FVector4(
        Vessel.shields.quadrantCharge[0],
        Vessel.shields.quadrantCharge[1],
        Vessel.shields.quadrantCharge[2],
        Vessel.shields.quadrantCharge[3]);
}

void ASpacewarEnemyShipActor::GetShieldQuadrantsArray(double OutQuadrants[4]) const
{
    for (int32 i = 0; i < 4; ++i)
    {
        OutQuadrants[i] = Vessel.shields.quadrantCharge[i];
    }
}

FString ASpacewarEnemyShipActor::GetStatusText() const
{
    switch (Vessel.status)
    {
    case SpacewarCore::VesselStatus::Active:        return TEXT("ACTIVE");
    case SpacewarCore::VesselStatus::Incapacitated: return TEXT("INCAPACITATED");
    case SpacewarCore::VesselStatus::Destroyed:     return TEXT("DESTROYED");
    }
    return TEXT("UNKNOWN");
}

float ASpacewarEnemyShipActor::GetShieldPulseAlpha() const
{
    if (ShieldPulseDurationSec <= 1.0e-4f || ShieldPulseRemainingSec <= 0.0f)
    {
        return 0.0f;
    }
    return FMath::Clamp(ShieldPulseRemainingSec / ShieldPulseDurationSec, 0.0f, 1.0f);
}

ASpacewarShipPawn* ASpacewarEnemyShipActor::ResolveTargetShip(ASpacewarShipPawn* ExplicitTarget) const
{
    if (ExplicitTarget)
    {
        return ExplicitTarget;
    }
    if (ExplicitTargetShip.IsValid())
    {
        return ExplicitTargetShip.Get();
    }

    APawn* PlayerPawnRaw = UGameplayStatics::GetPlayerPawn(this, 0);
    if (ASpacewarShipPawn* DirectShip = Cast<ASpacewarShipPawn>(PlayerPawnRaw))
    {
        return DirectShip;
    }
    if (ASpacewarCrewCharacter* Crew = Cast<ASpacewarCrewCharacter>(PlayerPawnRaw))
    {
        return Crew->GetOwningShip();
    }
    return nullptr;
}

void ASpacewarEnemyShipActor::SyncVesselTransformFromActorIfNeeded()
{
    if (bPositionSyncedFromActor)
    {
        return;
    }

    const FVector Loc = GetActorLocation();
    const FQuat Rot = GetActorQuat();
    Vessel.flight.position = {{Loc.X / 100.0, Loc.Y / 100.0, Loc.Z / 100.0}};
    Vessel.flight.orientation = {Rot.W, Rot.X, Rot.Y, Rot.Z};
    bPositionSyncedFromActor = true;
}

void ASpacewarEnemyShipActor::EnsureVisualMaterials()
{
    if (!bUsingCustomHullVisuals && !HullMID && HullMesh)
    {
        if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
        {
            HullMID = UMaterialInstanceDynamic::Create(BaseMat, this);
            if (HullMID)
            {
                HullMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.16f, 0.14f, 1.0f));
                HullMesh->SetMaterial(0, HullMID);
            }
        }
    }

    UStaticMeshComponent* TargetShieldMesh = ActiveShieldShellMesh ? ActiveShieldShellMesh.Get() : ShieldShellMesh.Get();
    if (!ShieldMID && TargetShieldMesh)
    {
        ShieldMID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(
            this,
            ESpacewarMaterialSlot::Atmosphere,
            true,
            bShieldUsesFallbackMat);
        if (ShieldMID)
        {
            TargetShieldMesh->SetMaterial(0, ShieldMID);
        }
    }

    if (!bUsingCustomHullVisuals && !ThrusterMID && ThrusterGlowMesh)
    {
        ThrusterMID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(
            this,
            ESpacewarMaterialSlot::Star,
            true,
            bThrusterUsesFallbackMat);
        if (ThrusterMID)
        {
            if (bThrusterUsesFallbackMat)
            {
                ThrusterMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.52f, 0.14f, 1.0f));
            }
            else
            {
                ThrusterMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.52f, 0.14f, 1.0f));
                ThrusterMID->SetScalarParameterValue(TEXT("UseTemperature"), 0.0f);
                ThrusterMID->SetScalarParameterValue(TEXT("EmissiveIntensity"), 7.0f);
                ThrusterMID->SetScalarParameterValue(TEXT("GranulationScale"), 2.0f);
            }
            ThrusterGlowMesh->SetMaterial(0, ThrusterMID);
        }
    }
}

void ASpacewarEnemyShipActor::UpdateVisualDamageAndPulse(float DeltaTime)
{
    if (ShieldPulseRemainingSec > 0.0f)
    {
        ShieldPulseRemainingSec = FMath::Max(0.0f, ShieldPulseRemainingSec - DeltaTime);
    }

    const float PulseAlpha = GetShieldPulseAlpha();
    const double HullPct = GetHullIntegrity();
    const double AvgShield = GetAverageShieldCharge();

    // 1. Update hull tint based on operational status & hull integrity (placeholder or custom sculpted MIDs).
    FLinearColor HullColor(0.85f, 0.16f, 0.14f, 1.0f);
    if (Vessel.status == SpacewarCore::VesselStatus::Destroyed)
    {
        HullColor = FLinearColor(0.07f, 0.07f, 0.08f, 1.0f);
    }
    else if (Vessel.status == SpacewarCore::VesselStatus::Incapacitated)
    {
        const float Flicker = 0.75f + 0.25f * FMath::Sin(VisualElapsedSec * 14.0f);
        HullColor = FLinearColor(0.32f * Flicker, 0.12f * Flicker, 0.08f, 1.0f);
    }
    else
    {
        const float DamageDarken = static_cast<float>(FMath::Clamp(0.45 + 0.55 * HullPct, 0.45, 1.0));
        HullColor = FLinearColor(0.85f * DamageDarken, 0.16f * DamageDarken, 0.14f * DamageDarken, 1.0f);
    }

    if (bUsingCustomHullVisuals)
    {
        if (Vessel.status != SpacewarCore::VesselStatus::Active || HullPct < 0.99)
        {
            for (UMaterialInstanceDynamic* CustomMID : CustomHullMIDs)
            {
                if (CustomMID)
                {
                    CustomMID->SetVectorParameterValue(TEXT("Color"), HullColor);
                }
            }
        }
    }
    else if (HullMID)
    {
        HullMID->SetVectorParameterValue(TEXT("Color"), HullColor);
    }

    // 2. Update thruster engine glow visibility (active only while operational).
    const bool bDriveOnline = (Vessel.status == SpacewarCore::VesselStatus::Active) &&
                              (Vessel.systems.GetMainDriveEfficiency() > 0.05);
    if (bUsingCustomHullVisuals)
    {
        for (UStaticMeshComponent* Plume : CustomThrusterPlumeMeshes)
        {
            if (Plume)
            {
                Plume->SetVisibility(bDriveOnline, false);
            }
        }
        if (RaiderHullRefs.IsValidAssembly())
        {
            USpacewarHullAssembler::UpdateVesperaRaiderVisuals(
                RaiderHullRefs,
                static_cast<float>(Vessel.systems.GetMainDriveEfficiency()),
                static_cast<float>(HullPct),
                Vessel.status == SpacewarCore::VesselStatus::Incapacitated,
                Vessel.status == SpacewarCore::VesselStatus::Destroyed,
                VisualElapsedSec);
        }
    }
    else if (ThrusterGlowMesh)
    {
        ThrusterGlowMesh->SetVisibility(bDriveOnline);
    }

    // 3. Update shield-hit emissive bubble pulse & dynamic flash light.
    UStaticMeshComponent* TargetShieldMesh = ActiveShieldShellMesh ? ActiveShieldShellMesh.Get() : ShieldShellMesh.Get();
    if (TargetShieldMesh)
    {
        const bool bShowShieldPulse = (PulseAlpha > 0.01f) && (Vessel.status != SpacewarCore::VesselStatus::Destroyed);
        TargetShieldMesh->SetVisibility(bShowShieldPulse);

        if (bShowShieldPulse && ShieldMID)
        {
            const FLinearColor ShieldTint = (AvgShield >= 0.35)
                ? FLinearColor(0.26f, 0.88f, 1.0f, 1.0f)
                : FLinearColor(1.0f, 0.58f, 0.18f, 1.0f);

            if (bShieldUsesFallbackMat)
            {
                const float Scale = PulseAlpha * 2.5f;
                ShieldMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                    ShieldTint.R * Scale,
                    ShieldTint.G * Scale,
                    ShieldTint.B * Scale,
                    1.0f));
            }
            else
            {
                ShieldMID->SetVectorParameterValue(TEXT("RayleighColor"), ShieldTint);
                ShieldMID->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(
                    static_cast<float>(LastShieldHitDirWorld.X),
                    static_cast<float>(LastShieldHitDirWorld.Y),
                    static_cast<float>(LastShieldHitDirWorld.Z),
                    0.0f));
                ShieldMID->SetScalarParameterValue(TEXT("OpticalDepth"), 1.6f);
                ShieldMID->SetScalarParameterValue(TEXT("MieFactor"), 0.45f);
                ShieldMID->SetScalarParameterValue(TEXT("Intensity"), PulseAlpha * 8.5f);
            }
        }
    }

    if (ShieldHitLight)
    {
        if (PulseAlpha > 0.01f)
        {
            const FLinearColor FlashCol = (AvgShield >= 0.35)
                ? FLinearColor(0.30f, 0.90f, 1.0f)
                : FLinearColor(1.0f, 0.58f, 0.18f);
            ShieldHitLight->SetLightColor(FlashCol);
            ShieldHitLight->SetIntensity(PulseAlpha * 18000.0f);
        }
        else if (Vessel.status == SpacewarCore::VesselStatus::Incapacitated)
        {
            const float Arc = (FMath::Sin(VisualElapsedSec * 19.0f) > 0.55f) ? 1.0f : 0.15f;
            ShieldHitLight->SetLightColor(FLinearColor(1.0f, 0.45f, 0.12f));
            ShieldHitLight->SetIntensity(Arc * 3500.0f);
        }
        else
        {
            ShieldHitLight->SetIntensity(0.0f);
        }
    }
}

void ASpacewarEnemyShipActor::RecordInterceptResolvedInArchive()
{
    if (bInterceptFlagRecorded)
    {
        return;
    }

    if (UGameInstance* GI = GetGameInstance())
    {
        if (USpacewarUniverseSubsystem* Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>())
        {
            Univ->GetMutableArchive().missionFlags["act1_intercept_resolved"] = "true";
            bInterceptFlagRecorded = true;
        }
    }
}
