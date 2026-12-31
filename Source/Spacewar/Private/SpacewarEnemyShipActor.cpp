// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarEnemyShipActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Spacewar.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarShipPawn.h"
#include "UObject/ConstructorHelpers.h"

ASpacewarEnemyShipActor::ASpacewarEnemyShipActor()
{
    PrimaryActorTick.bCanEverTick = true;

    HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
    SetRootComponent(HullMesh);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    if (DefaultCone.Succeeded())
    {
        HullMesh->SetStaticMesh(DefaultCone.Object);
        HullMesh->SetRelativeScale3D(FVector(2.6f, 1.3f, 0.85f));
    }

    Vessel.uid = {SpacewarCore::kDebugUniverseSeed, SpacewarCore::kCurrentGenerationVersion, SpacewarCore::EntityKind::Ship, 1, 1, 1, 404};
    Vessel.callsign = "Vespera Raider-4";
    Vessel.bIsPlayer = false;
    SpacewarCore::CombatSimulator::EquipDefaultRaiderWeapons(Vessel);
}

void ASpacewarEnemyShipActor::BeginPlay()
{
    Super::BeginPlay();

    if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
    {
        UMaterialInstanceDynamic* RaiderMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        RaiderMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.16f, 0.14f));
        HullMesh->SetMaterial(0, RaiderMID);
    }

    const FVector Loc = GetActorLocation();
    Vessel.flight.position = {{Loc.X / 100.0, Loc.Y / 100.0, Loc.Z / 100.0}};
}

void ASpacewarEnemyShipActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (Vessel.status == SpacewarCore::VesselStatus::Destroyed) return;

    ASpacewarShipPawn* PlayerPawn = Cast<ASpacewarShipPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (!PlayerPawn || !PlayerPawn->FlightComponent) return;

    SpacewarCore::CombatVessel PlayerProxy;
    PlayerProxy.uid = {SpacewarCore::kDebugUniverseSeed, SpacewarCore::kCurrentGenerationVersion, SpacewarCore::EntityKind::Ship, 1, 1, 1, 1};
    const FVector PlayerLoc = PlayerPawn->GetActorLocation();
    PlayerProxy.flight.position = {{PlayerLoc.X / 100.0, PlayerLoc.Y / 100.0, PlayerLoc.Z / 100.0}};
    PlayerProxy.flight.velocityMps = PlayerPawn->FlightComponent->GetFlightState().velocityMps;

    size_t DesiredWpn = 0;
    SpacewarCore::Vec3d AimDir;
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

    std::vector<SpacewarCore::CombatVessel> Vessels{Vessel};
    SpacewarCore::CombatSimulator::Step(Vessels, ActiveProjectiles, {}, static_cast<double>(DeltaTime));
    Vessel = Vessels[0];

    SetActorLocation(FVector(
        Vessel.flight.position.value.x * 100.0,
        Vessel.flight.position.value.y * 100.0,
        Vessel.flight.position.value.z * 100.0));
    SetActorRotation(FQuat(
        Vessel.flight.orientation.x,
        Vessel.flight.orientation.y,
        Vessel.flight.orientation.z,
        Vessel.flight.orientation.w));
}

void ASpacewarEnemyShipActor::ApplyDamageFromPlayer(FVector IncomingFromWorldDir, double RawDamage, double ShieldPenetrationRatio)
{
    const SpacewarCore::EntityUID PlayerUid{SpacewarCore::kDebugUniverseSeed, SpacewarCore::kCurrentGenerationVersion, SpacewarCore::EntityKind::Ship, 1, 1, 1, 1};
    const SpacewarCore::Vec3d Dir{IncomingFromWorldDir.X, IncomingFromWorldDir.Y, IncomingFromWorldDir.Z};
    SpacewarCore::CombatSimulator::ApplyHit(Vessel, PlayerUid, Dir, RawDamage, ShieldPenetrationRatio, -1);
    UE_LOG(LogSpacewar, Log, TEXT("Enemy '%s' took %.1f dmg -> status=%s hull=%.0f%% shields=%.0f%%"),
        *GetCallsign(), RawDamage, *GetStatusText(), GetHullIntegrity() * 100.0, GetAverageShieldCharge() * 100.0);
}

FString ASpacewarEnemyShipActor::GetCallsign() const
{
    return UTF8_TO_TCHAR(Vessel.callsign.c_str());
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
