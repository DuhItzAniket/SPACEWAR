// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarFlightComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarNpcShipActor.h"
#include "SpacewarOrbitalStationActor.h"
#include "SpacewarProjectileActor.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarUniverseSubsystem.h"

namespace
{
SpacewarCore::GravitySource MakePrimaryGravitySource(const SpacewarCore::StarData& Primary)
{
    SpacewarCore::GravitySource Src;
    Src.position = {Primary.localPositionMeters};
    Src.muM3PerS2 = Primary.muM3PerS2;
    Src.sphereOfInfluenceMeters = SpacewarCore::AUToMeters(50.0);
    Src.surfaceRadiusMeters = FMath::Max(1.0e7, Primary.radiusSolar * 695700.0 * 1000.0);
    return Src;
}

const SpacewarCore::StarSystemData& GetFallbackDebugSystem()
{
    static const SpacewarCore::StarSystemData DebugSystem = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
    return DebugSystem;
}

const SpacewarCore::StarSystemData& ResolveActiveSystem(const AActor* Owner, const USpacewarUniverseSubsystem* Univ)
{
    if (!Univ && Owner)
    {
        if (UGameInstance* GI = Owner->GetGameInstance())
        {
            Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
        }
    }
    if (Univ && !Univ->GetActiveSystem().stars.empty())
    {
        return Univ->GetActiveSystem();
    }
    return GetFallbackDebugSystem();
}
} // namespace

USpacewarFlightComponent::USpacewarFlightComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    FlightState.position = {{SpacewarCore::AUToMeters(1.0), 0.0, 0.0}};
}

void USpacewarFlightComponent::SetLinearThrottle(FVector Throttle)
{
    CurrentInput.linearThrottle = {Throttle.X, Throttle.Y, Throttle.Z};
}

void USpacewarFlightComponent::SetAngularInput(FVector Angular)
{
    CurrentInput.angularInput = {Angular.X, Angular.Y, Angular.Z};
}

void USpacewarFlightComponent::ToggleFlightAssist()
{
    CurrentInput.bFlightAssistEnabled = !CurrentInput.bFlightAssistEnabled;
}

void USpacewarFlightComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    AActor* Owner = GetOwner();
    if (!Owner) return;

    UGameInstance* GI = Owner->GetGameInstance();
    USpacewarUniverseSubsystem* Univ = GI ? GI->GetSubsystem<USpacewarUniverseSubsystem>() : nullptr;
    StepFlight(DeltaTime, Univ);
}

void USpacewarFlightComponent::StepFlight(float DeltaTime, USpacewarUniverseSubsystem* Univ)
{
    AActor* Owner = GetOwner();
    if (!Owner) return;

    double EngineEff = 1.0;
    double RcsEff = 1.0;
    USpacewarShipSystemsComponent* ShipSys = Owner->FindComponentByClass<USpacewarShipSystemsComponent>();
    if (ShipSys)
    {
        EngineEff = ShipSys->GetMainDriveEfficiency();
        RcsEff = ShipSys->GetRCSEfficiency();
    }

    std::vector<SpacewarCore::GravitySource> Sources;
    if (Univ && !Univ->GetActiveSystem().stars.empty())
    {
        Sources.push_back(MakePrimaryGravitySource(Univ->GetActiveSystem().stars[0]));
    }

    SpacewarCore::FlightSimulator::Step(
        FlightState,
        CurrentInput,
        FlightConfig,
        Sources,
        EngineEff,
        RcsEff,
        static_cast<double>(DeltaTime));

    SimTimeSec += static_cast<double>(FMath::Max(0.0f, DeltaTime));
    if (Univ)
    {
        LastHazardExposure = SpacewarCore::EnvironmentalHazardSimulator::Evaluate(
            Univ->GetActiveSystem(),
            FlightState.position,
            FlightState.velocityMps,
            SimTimeSec);

        // Apply environmental tidal acceleration, pulsar thermal/shield drain, and belt micro-damage.
        if (DeltaTime > 0.0f && LastHazardExposure.overallSeverity > 0.0)
        {
            const double Dt = static_cast<double>(DeltaTime);
            FlightState.velocityMps.x += LastHazardExposure.tidalPerturbationVecMps2.x * Dt;
            FlightState.velocityMps.y += LastHazardExposure.tidalPerturbationVecMps2.y * Dt;
            FlightState.velocityMps.z += LastHazardExposure.tidalPerturbationVecMps2.z * Dt;

            if (ShipSys && LastHazardExposure.thermalLoadWatts > 1.0)
            {
                ShipSys->GetMutableManager().Update(Dt, LastHazardExposure.thermalLoadWatts);
            }
            if (ShipSys && LastHazardExposure.hullMicroDamagePerSec > 0.0)
            {
                if (const SpacewarCore::ShipComponent* HullComp = ShipSys->GetMutableManager().FindByType(SpacewarCore::ShipComponentType::HullPlating))
                {
                    ShipSys->GetMutableManager().ApplyDamage(HullComp->id, LastHazardExposure.hullMicroDamagePerSec * Dt);
                }
            }
            if (LastHazardExposure.shieldDrainPerSec > 0.0)
            {
                if (USpacewarCombatComponent* CombatComp = Owner->FindComponentByClass<USpacewarCombatComponent>())
                {
                    auto& Shields = CombatComp->GetMutableVessel().shields;
                    for (int32 q = 0; q < 4; ++q)
                    {
                        Shields.quadrantCharge[q] = FMath::Max(0.0, Shields.quadrantCharge[q] - LastHazardExposure.shieldDrainPerSec * Dt);
                    }
                    if (ShipSys)
                    {
                        ShipSys->GetMutableManager().SetShieldCharge(CombatComp->GetAverageShieldCharge());
                    }
                }
                else if (ShipSys)
                {
                    const double CurShd = ShipSys->GetMutableManager().GetTelemetry().shieldCharge;
                    ShipSys->GetMutableManager().SetShieldCharge(FMath::Max(0.0, CurShd - LastHazardExposure.shieldDrainPerSec * Dt));
                }
            }
        }
    }
    else
    {
        LastHazardExposure = SpacewarCore::HazardExposure{};
    }

    if (Univ)
    {
        const FVector PrevActorLocCm = Owner->GetActorLocation();
        const SpacewarCore::ScaleModel Scale{OrbitalDistanceCompression, 1.0e-3};
        bool bShiftedOrigin = false;
        SpacewarCore::Vec3d ShiftDelta{};
        if (Univ->GetOriginFrame().UpdateOriginIfNeeded(FlightState.position, ShiftDelta))
        {
            // Every fixed system-space object moves by -ShiftDelta in render space.
            const double CmPerMeter = OrbitalDistanceCompression * SpacewarCore::kUnrealCmPerMeter;
            LastOriginShiftCm = FVector(-ShiftDelta.x * CmPerMeter, -ShiftDelta.y * CmPerMeter, -ShiftDelta.z * CmPerMeter);
            ++OriginShiftCount;
            bShiftedOrigin = true;
            PropagateOriginShift(Univ, LastOriginShiftCm);
        }

        const SpacewarCore::UnrealRenderCoordCm RenderCm = Univ->GetOriginFrame().SystemToUnrealCm(FlightState.position, Scale);
        const FVector NewActorLocCm(RenderCm.value.x, RenderCm.value.y, RenderCm.value.z);
        Owner->SetActorLocation(NewActorLocCm, false, nullptr, ETeleportType::TeleportPhysics);

        // Guard against any uninitialized pre-shift teleport mismatch (e.g. pawn spawned away from
        // OriginFrame before Tick 1): snap chase camera directly instead of dragging lag across 1 AU.
        if (bShiftedOrigin && FVector::DistSquared(PrevActorLocCm + LastOriginShiftCm, NewActorLocCm) >= FMath::Square(5000.0))
        {
            if (ASpacewarShipPawn* ShipPawn = Cast<ASpacewarShipPawn>(Owner))
            {
                ShipPawn->HandleOriginShifted(FVector::ZeroVector, true);
            }
        }
    }

    const FQuat NewQuat(
        FlightState.orientation.x,
        FlightState.orientation.y,
        FlightState.orientation.z,
        FlightState.orientation.w);
    Owner->SetActorRotation(NewQuat);
}

void USpacewarFlightComponent::PropagateOriginShift(USpacewarUniverseSubsystem* Univ, const FVector& ShiftCm)
{
    UWorld* World = GetWorld();
    if (World && Univ)
    {
        for (TActorIterator<ASpacewarStarSystemActor> It(World); It; ++It)
        {
            It->RefreshTransformsFromOrigin(Univ->GetOriginFrame());
        }
        for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
        {
            It->ApplyOriginShiftCm(ShiftCm);
        }
        for (TActorIterator<ASpacewarProjectileActor> It(World); It; ++It)
        {
            It->ApplyOriginShiftCm(ShiftCm);
        }
        for (TActorIterator<ASpacewarOrbitalStationActor> It(World); It; ++It)
        {
            It->ApplyOriginShiftCm(ShiftCm);
        }
        for (TActorIterator<ASpacewarNpcShipActor> It(World); It; ++It)
        {
            It->ApplyOriginShiftCm(ShiftCm);
        }
    }

    // Shift the chase-camera lag history BEFORE the owner is relocated so the lagged camera
    // keeps its exact relative offset across the rebase frame (zero teleport pop).
    if (ASpacewarShipPawn* ShipPawn = Cast<ASpacewarShipPawn>(GetOwner()))
    {
        ShipPawn->HandleOriginShifted(ShiftCm);
    }
}

double USpacewarFlightComponent::GetEffectiveSensorMultiplier(double BaseSensorMultiplier) const
{
    return SpacewarCore::EnvironmentalHazardSimulator::ComputeEffectiveSensorMultiplier(
        BaseSensorMultiplier, LastHazardExposure);
}

SpacewarCore::OrbitalTelemetry USpacewarFlightComponent::ComputeCurrentOrbitalTelemetry(const USpacewarUniverseSubsystem* Univ) const
{
    const SpacewarCore::StarSystemData& Sys = ResolveActiveSystem(GetOwner(), Univ);
    if (Sys.stars.empty())
    {
        return SpacewarCore::OrbitalTelemetry{};
    }
    return SpacewarCore::FlightSimulator::ComputeOrbitalTelemetry(FlightState, MakePrimaryGravitySource(Sys.stars[0]));
}

FString USpacewarFlightComponent::GetPrimaryBodyName(const USpacewarUniverseSubsystem* Univ) const
{
    const SpacewarCore::StarSystemData& Sys = ResolveActiveSystem(GetOwner(), Univ);
    return Sys.stars.empty() ? FString() : FString(UTF8_TO_TCHAR(Sys.stars[0].name.c_str()));
}
