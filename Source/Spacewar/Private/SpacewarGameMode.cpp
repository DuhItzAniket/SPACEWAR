// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarGameMode.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Spacewar.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarHUD.h"
#include "SpacewarNpcShipActor.h"
#include "SpacewarOrbitalStationActor.h"
#include "SpacewarShipPawn.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarUniverseSubsystem.h"

namespace
{
// Canonical opening orbital vista coordinates at Origin = (1.0 AU, 0, 0) with ShipPawn at (0,0,0) Yaw=+145 deg:
// frames Dorvi-293 A (Yaw +180), Vespera Raider (Yaw +166), Waystation (Yaw +136.8), Dorvi-293 I (Yaw +128.8), and Dorvi-293 II (Yaw +108.9).
const FVector kDefaultWaystationLocCm(-32000.0, 30000.0, 4200.0);
const FVector kDefaultRaiderLocCm(-56000.0, 14000.0, -1800.0);

void EnsureOriginAnchoredAtOrbitalSpawn(UGameInstance* GI)
{
    if (!GI)
    {
        return;
    }
    if (USpacewarUniverseSubsystem* Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>())
    {
        if (Univ->GetOriginFrame().GetOrigin().value.LengthSquared() < 1.0)
        {
            Univ->GetOriginFrame().ForceOrigin({{SpacewarCore::AUToMeters(1.0), 0.0, 0.0}});
        }
    }
}
} // namespace

ASpacewarGameMode::ASpacewarGameMode()
{
    DefaultPawnClass = ASpacewarShipPawn::StaticClass();
    HUDClass = ASpacewarHUD::StaticClass();
}

void ASpacewarGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);

    // Anchor OriginFrame to 1.0 AU BEFORE UWorld::BeginPlay runs on persistent map actors
    // (such as L_Dorvi293's pre-placed ASpacewarStarSystemActor) so everything builds at local (0,0,0).
    EnsureOriginAnchoredAtOrbitalSpawn(GetGameInstance());
}

void ASpacewarGameMode::BeginPlay()
{
    Super::BeginPlay();

    EnsureOriginAnchoredAtOrbitalSpawn(GetGameInstance());

    if (UWorld* World = GetWorld())
    {
        // 1. Reuse persistent ASpacewarStarSystemActor placed in L_Dorvi293.umap (no duplicates),
        //    or spawn one in transient worlds, ensuring it is synced to the active 1.0 AU OriginFrame.
        ASpacewarStarSystemActor* StarSystemActor = nullptr;
        for (TActorIterator<ASpacewarStarSystemActor> It(World); It; ++It)
        {
            if (IsValid(*It))
            {
                StarSystemActor = *It;
                break;
            }
        }
        if (!StarSystemActor)
        {
            FActorSpawnParameters Params;
            Params.Name = TEXT("ActiveStarSystemActor");
            StarSystemActor = World->SpawnActor<ASpacewarStarSystemActor>(
                ASpacewarStarSystemActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
        }
        else
        {
            StarSystemActor->BuildFromActiveSubsystem();
        }

        // 2. Reuse persistent Heliosphere Relay Waystation placed in L_Dorvi293.umap (no duplicates),
        //    or spawn it ahead-left at 440.6 m (inside the 450 m docking envelope) in transient worlds.
        ASpacewarOrbitalStationActor* Waystation = nullptr;
        for (TActorIterator<ASpacewarOrbitalStationActor> It(World); It; ++It)
        {
            if (IsValid(*It))
            {
                Waystation = *It;
                break;
            }
        }
        if (!Waystation)
        {
            FActorSpawnParameters StationParams;
            StationParams.Name = TEXT("HeliosphereRelayWaystation");
            Waystation = World->SpawnActor<ASpacewarOrbitalStationActor>(
                ASpacewarOrbitalStationActor::StaticClass(), kDefaultWaystationLocCm, FRotator::ZeroRotator, StationParams);
        }

        // 3. Spawn hostile Vespera Raider-4 at standoff range in the opening vista facing the player spawn.
        bool bHasRaider = false;
        for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
        {
            if (IsValid(*It))
            {
                bHasRaider = true;
                break;
            }
        }
        if (!bHasRaider)
        {
            FActorSpawnParameters RaiderParams;
            RaiderParams.Name = TEXT("VesperaRaiderActor");
            const FRotator RaiderFacingPlayer = (FVector::ZeroVector - kDefaultRaiderLocCm).GetSafeNormal().Rotation();
            World->SpawnActor<ASpacewarEnemyShipActor>(
                ASpacewarEnemyShipActor::StaticClass(), kDefaultRaiderLocCm, RaiderFacingPlayer, RaiderParams);
        }

        // 4. Spawn friendly NPC convoy & patrol vessels cruising visibly around the Waystation.
        int32 ExistingNpcCount = 0;
        for (TActorIterator<ASpacewarNpcShipActor> It(World); It; ++It)
        {
            if (IsValid(*It))
            {
                ++ExistingNpcCount;
            }
        }
        if (ExistingNpcCount == 0)
        {
            const FVector PatrolCenter = Waystation ? Waystation->GetActorLocation() : kDefaultWaystationLocCm;

            FActorSpawnParameters ConvoyParams;
            ConvoyParams.Name = TEXT("SurveyConvoyActor");
            if (ASpacewarNpcShipActor* Convoy = World->SpawnActor<ASpacewarNpcShipActor>(
                    ASpacewarNpcShipActor::StaticClass(), PatrolCenter + FVector(-29000.0, 23000.0, 0.0), FRotator::ZeroRotator, ConvoyParams))
            {
                Convoy->ConfigureNpcVessel(ENpcShipRole::SurveyConvoy, TEXT("Survey Convoy-1"), PatrolCenter, 42000.0, 2.35);
            }

            FActorSpawnParameters PatrolParams;
            PatrolParams.Name = TEXT("RelayPatrolActor");
            if (ASpacewarNpcShipActor* Patrol = World->SpawnActor<ASpacewarNpcShipActor>(
                    ASpacewarNpcShipActor::StaticClass(), PatrolCenter + FVector(25000.0, -14000.0, 0.0), FRotator::ZeroRotator, PatrolParams))
            {
                Patrol->ConfigureNpcVessel(ENpcShipRole::RelayPatrol, TEXT("Relay Patrol-2"), PatrolCenter, 30000.0, -0.55);
            }
        }

        UE_LOG(LogSpacewar, Log, TEXT("SpacewarGameMode verified StarSystemActor, VesperaRaider, HeliosphereRelayWaystation, and friendly NPC fleet."));
    }
}
