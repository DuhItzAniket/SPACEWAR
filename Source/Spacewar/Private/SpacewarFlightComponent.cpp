// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarFlightComponent.h"
#include "GameFramework/Actor.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarUniverseSubsystem.h"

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

    double EngineEff = 1.0;
    double RcsEff = 1.0;
    if (USpacewarShipSystemsComponent* ShipSys = Owner->FindComponentByClass<USpacewarShipSystemsComponent>())
    {
        EngineEff = ShipSys->GetMainDriveEfficiency();
        RcsEff = ShipSys->GetRCSEfficiency();
    }

    std::vector<SpacewarCore::GravitySource> Sources;
    UGameInstance* GI = Owner->GetGameInstance();
    USpacewarUniverseSubsystem* Univ = GI ? GI->GetSubsystem<USpacewarUniverseSubsystem>() : nullptr;
    if (Univ && !Univ->GetActiveSystem().stars.empty())
    {
        const SpacewarCore::StarData& Primary = Univ->GetActiveSystem().stars[0];
        SpacewarCore::GravitySource Src;
        Src.position = {Primary.localPositionMeters};
        Src.muM3PerS2 = Primary.muM3PerS2;
        Src.sphereOfInfluenceMeters = SpacewarCore::AUToMeters(50.0);
        Src.surfaceRadiusMeters = FMath::Max(1.0e7, Primary.radiusSolar * 695700.0 * 1000.0);
        Sources.push_back(Src);
    }

    SpacewarCore::FlightSimulator::Step(
        FlightState,
        CurrentInput,
        FlightConfig,
        Sources,
        EngineEff,
        RcsEff,
        static_cast<double>(DeltaTime));

    if (Univ)
    {
        SpacewarCore::Vec3d ShiftDelta{};
        Univ->GetOriginFrame().UpdateOriginIfNeeded(FlightState.position, ShiftDelta);
        const SpacewarCore::ScaleModel Scale{OrbitalDistanceCompression, 1.0e-3};
        const SpacewarCore::UnrealRenderCoordCm RenderCm = Univ->GetOriginFrame().SystemToUnrealCm(FlightState.position, Scale);
        Owner->SetActorLocation(FVector(RenderCm.value.x, RenderCm.value.y, RenderCm.value.z), false);
    }

    const FQuat NewQuat(
        FlightState.orientation.x,
        FlightState.orientation.y,
        FlightState.orientation.z,
        FlightState.orientation.w);
    Owner->SetActorRotation(NewQuat);
}
