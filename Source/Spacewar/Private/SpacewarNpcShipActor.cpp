// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarNpcShipActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Spacewar.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarMaterialLibrary.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
const FLinearColor kFriendlyTealGlow(0.22f, 0.92f, 0.86f, 1.0f);
constexpr double kEnemyAvoidanceRadiusCm = 2800.0;
} // namespace

ASpacewarNpcShipActor::ASpacewarNpcShipActor()
{
    PrimaryActorTick.bCanEverTick = true;

    HullRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HullRoot"));
    SetRootComponent(HullRoot);

    FriendlyBeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FriendlyBeaconLight"));
    FriendlyBeaconLight->SetupAttachment(HullRoot);
    FriendlyBeaconLight->SetRelativeLocation(FVector(0.0f, 0.0f, 220.0f));
    FriendlyBeaconLight->SetLightColor(kFriendlyTealGlow);
    FriendlyBeaconLight->SetIntensity(4200.0f);
    FriendlyBeaconLight->SetAttenuationRadius(2600.0f);
    FriendlyBeaconLight->SetCastShadows(false);

    FriendlyTransponderBeacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FriendlyTransponderBeacon"));
    FriendlyTransponderBeacon->SetupAttachment(HullRoot);
    FriendlyTransponderBeacon->SetRelativeLocation(FVector(40.0f, 0.0f, 210.0f));
    FriendlyTransponderBeacon->SetRelativeScale3D(FVector(0.38f, 0.38f, 0.38f));
    FriendlyTransponderBeacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FriendlyTransponderBeacon->SetCastShadow(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (SphereFinder.Succeeded())
    {
        FriendlyTransponderBeacon->SetStaticMesh(SphereFinder.Object);
    }
}

void ASpacewarNpcShipActor::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    if (!HasAnyFlags(RF_ClassDefaultObject) && GetWorld())
    {
        RebuildNpcHull();
    }
}

void ASpacewarNpcShipActor::BeginPlay()
{
    Super::BeginPlay();

    if (!bPatrolCenterInitialized)
    {
        PatrolCenterWorldCm = GetActorLocation();
        bPatrolCenterInitialized = true;
    }

    if (!bHullBuilt)
    {
        RebuildNpcHull();
    }

    ApplyFriendlyTransponderVisual();
}

void ASpacewarNpcShipActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    StepPatrol(DeltaTime);
}

void ASpacewarNpcShipActor::ConfigureNpcVessel(
    ENpcShipRole InRole,
    const FString& InCallsign,
    const FVector& InPatrolCenterCm,
    double InOrbitRadiusCm,
    double InInitialPhaseRad)
{
    ShipRole = InRole;
    if (!InCallsign.IsEmpty())
    {
        Callsign = InCallsign;
    }
    else
    {
        Callsign = (ShipRole == ENpcShipRole::SurveyConvoy) ? TEXT("Survey Convoy-1") : TEXT("Relay Patrol-2");
    }

    PatrolCenterWorldCm = InPatrolCenterCm;
    bPatrolCenterInitialized = true;

    const double SafeRadius = FMath::Max(8000.0, InOrbitRadiusCm);
    PatrolRadiusXCm = SafeRadius;
    PatrolRadiusYCm = SafeRadius * ((ShipRole == ENpcShipRole::SurveyConvoy) ? 0.78 : 0.88);
    PatrolVerticalAmplitudeCm = (ShipRole == ENpcShipRole::SurveyConvoy) ? 6200.0 : 8800.0;
    PatrolAngularSpeedRadPerSec = (ShipRole == ENpcShipRole::SurveyConvoy) ? 0.055 : 0.095;
    CurrentPhaseRad = InInitialPhaseRad;

    RebuildNpcHull();

    // Place smoothly onto the initial spline point facing tangent direction.
    const FVector StartPos = EvaluatePatrolPointCm(CurrentPhaseRad);
    const FVector NextPos = EvaluatePatrolPointCm(CurrentPhaseRad + 0.02);
    const FVector Tangent = (NextPos - StartPos).GetSafeNormal();
    SetActorLocationAndRotation(
        StartPos,
        Tangent.IsNearlyZero() ? FRotator::ZeroRotator : Tangent.Rotation(),
        false,
        nullptr,
        ETeleportType::TeleportPhysics);
}

bool ASpacewarNpcShipActor::RebuildNpcHull()
{
    if (HasAnyFlags(RF_ClassDefaultObject) || !HullRoot)
    {
        return false;
    }

    bool bBuilt = false;
    if (ShipRole == ENpcShipRole::RelayPatrol)
    {
        bBuilt = USpacewarHullAssembler::BuildDartInterceptorExterior(this, HullRoot, HullRefs);
        if (FriendlyTransponderBeacon)
        {
            FriendlyTransponderBeacon->SetRelativeLocation(FVector(-60.0f, 0.0f, 118.0f));
        }
    }
    else
    {
        bBuilt = USpacewarHullAssembler::BuildBulwarkSalvagerExterior(this, HullRoot, HullRefs);
        if (FriendlyTransponderBeacon)
        {
            FriendlyTransponderBeacon->SetRelativeLocation(FVector(165.0f, 0.0f, 224.0f));
        }
    }

    bHullBuilt = bBuilt;
    ApplyFriendlyTransponderVisual();
    return bBuilt;
}

void ASpacewarNpcShipActor::ApplyFriendlyTransponderVisual()
{
    if (!FriendlyTransponderBeacon)
    {
        return;
    }

    bool bFallback = true;
    UMaterialInterface* EmissiveMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(
        ESpacewarMaterialSlot::InteriorEmissive,
        true,
        bFallback);
    if (!EmissiveMat)
    {
        return;
    }

    UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(EmissiveMat, this);
    if (MID)
    {
        TransponderMID = MID;
        const FLinearColor EffectiveCol = bFallback
            ? FLinearColor(kFriendlyTealGlow.R * 3.0f, kFriendlyTealGlow.G * 3.0f, kFriendlyTealGlow.B * 3.0f, 1.0f)
            : kFriendlyTealGlow;
        MID->SetVectorParameterValue(TEXT("Color"), EffectiveCol);
        MID->SetScalarParameterValue(TEXT("EmissiveIntensity"), 3.2f);
        MID->SetScalarParameterValue(TEXT("PulseSpeed"), 1.2f);
        FriendlyTransponderBeacon->SetMaterial(0, MID);
    }
}

FVector ASpacewarNpcShipActor::EvaluatePatrolPointCm(double PhaseRad) const
{
    const double X = FMath::Cos(PhaseRad) * PatrolRadiusXCm;
    const double Y = FMath::Sin(PhaseRad) * PatrolRadiusYCm;
    const double Z = FMath::Sin(PhaseRad * 2.0) * PatrolVerticalAmplitudeCm;
    return PatrolCenterWorldCm + FVector(X, Y, Z);
}

void ASpacewarNpcShipActor::StepPatrol(float DeltaTime)
{
    if (DeltaTime <= 0.0f)
    {
        return;
    }

    if (!bPatrolCenterInitialized)
    {
        PatrolCenterWorldCm = GetActorLocation();
        bPatrolCenterInitialized = true;
    }

    const double Dt = static_cast<double>(FMath::Min(DeltaTime, 0.25f));
    const FVector PrevPos = GetActorLocation();

    CurrentPhaseRad = FMath::Fmod(CurrentPhaseRad + PatrolAngularSpeedRadPerSec * Dt, UE_DOUBLE_TWO_PI);
    FVector TargetPos = EvaluatePatrolPointCm(CurrentPhaseRad);

    // Soft lateral avoidance keeps friendly NPC circuits well clear of hostile ASpacewarEnemyShipActor hulls.
    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
        {
            const ASpacewarEnemyShipActor* Enemy = *It;
            if (!IsValid(Enemy)) continue;

            const FVector Away = TargetPos - Enemy->GetActorLocation();
            const double DistSq = Away.SizeSquared();
            if (DistSq < (kEnemyAvoidanceRadiusCm * kEnemyAvoidanceRadiusCm))
            {
                const FVector SafeDir = (DistSq > 1.0) ? Away.GetSafeNormal() : FVector(0.0, 0.0, 1.0);
                TargetPos = Enemy->GetActorLocation() + SafeDir * kEnemyAvoidanceRadiusCm;
            }
        }
    }

    const FVector DeltaCm = TargetPos - PrevPos;
    CurrentVelocityMps = (Dt > 1.0e-5) ? (DeltaCm / (100.0 * Dt)) : FVector::ZeroVector;

    const FVector ForwardDir = DeltaCm.GetSafeNormal();
    const FRotator NewRot = ForwardDir.IsNearlyZero() ? GetActorRotation() : ForwardDir.Rotation();
    SetActorLocationAndRotation(TargetPos, NewRot, false);

    if (HullRefs.IsValidAssembly())
    {
        const float CruiseThrottle = (ShipRole == ENpcShipRole::RelayPatrol) ? 0.65f : 0.42f;
        USpacewarHullAssembler::UpdateKestrel7Thrusters(HullRefs, CruiseThrottle, 1.0f, false);
    }
}

void ASpacewarNpcShipActor::ApplyOriginShiftCm(const FVector& ShiftCm)
{
    PatrolCenterWorldCm += ShiftCm;
    SetActorLocation(GetActorLocation() + ShiftCm, false, nullptr, ETeleportType::TeleportPhysics);
}

FString ASpacewarNpcShipActor::GetRadioHailText() const
{
    if (ShipRole == ENpcShipRole::RelayPatrol)
    {
        return FString::Printf(
            TEXT("[%s] Perimeter clear around Heliosphere Relay Waystation — docking beacon active, Kestrel-7."),
            *Callsign.ToUpper());
    }
    return FString::Printf(
        TEXT("[%s] Heavy salvage holds nominal on inner-system transfer — watch the Resonance Shear, Kestrel-7."),
        *Callsign.ToUpper());
}
