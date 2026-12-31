// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Spacewar.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarHUD.h"
#include "SpacewarNpcShipActor.h"
#include "SpacewarOrbitalStationActor.h"
#include "SpacewarShipPawn.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarUniverseSubsystem.h"

ASpacewarGameMode::ASpacewarGameMode()
{
    DefaultPawnClass = ASpacewarShipPawn::StaticClass();
    HUDClass = ASpacewarHUD::StaticClass();
}

void ASpacewarGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (UWorld* World = GetWorld())
    {
        bool bHasStarSystem = false;
        for (TActorIterator<ASpacewarStarSystemActor> It(World); It; ++It)
        {
            bHasStarSystem = true;
            break;
        }
        if (!bHasStarSystem)
        {
            FActorSpawnParameters Params;
            Params.Name = TEXT("ActiveStarSystemActor");
            World->SpawnActor<ASpacewarStarSystemActor>(ASpacewarStarSystemActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
        }

        bool bHasRaider = false;
        for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
        {
            bHasRaider = true;
            break;
        }
        if (!bHasRaider)
        {
            FActorSpawnParameters RaiderParams;
            RaiderParams.Name = TEXT("VesperaRaiderActor");
            World->SpawnActor<ASpacewarEnemyShipActor>(ASpacewarEnemyShipActor::StaticClass(), FVector(18000.0f, 6000.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), RaiderParams);
        }

        // Phase 8 Expansion: spawn Heliosphere Relay Waystation + 2 friendly NPC convoy/patrol ships
        const FVector WaystationLoc(32000.0, -18000.0, 4000.0);
        ASpacewarOrbitalStationActor* Waystation = nullptr;
        for (TActorIterator<ASpacewarOrbitalStationActor> It(World); It; ++It)
        {
            Waystation = *It;
            break;
        }
        if (!Waystation)
        {
            FActorSpawnParameters StationParams;
            StationParams.Name = TEXT("HeliosphereRelayWaystation");
            Waystation = World->SpawnActor<ASpacewarOrbitalStationActor>(
                ASpacewarOrbitalStationActor::StaticClass(), WaystationLoc, FRotator::ZeroRotator, StationParams);
        }

        int32 ExistingNpcCount = 0;
        for (TActorIterator<ASpacewarNpcShipActor> It(World); It; ++It)
        {
            ++ExistingNpcCount;
        }
        if (ExistingNpcCount == 0)
        {
            const FVector PatrolCenter = Waystation ? Waystation->GetActorLocation() : WaystationLoc;

            FActorSpawnParameters ConvoyParams;
            ConvoyParams.Name = TEXT("SurveyConvoyActor");
            if (ASpacewarNpcShipActor* Convoy = World->SpawnActor<ASpacewarNpcShipActor>(
                    ASpacewarNpcShipActor::StaticClass(), PatrolCenter + FVector(52000.0, 0.0, 0.0), FRotator::ZeroRotator, ConvoyParams))
            {
                Convoy->ConfigureNpcVessel(ENpcShipRole::SurveyConvoy, TEXT("Survey Convoy-1"), PatrolCenter, 52000.0, 0.0);
            }

            FActorSpawnParameters PatrolParams;
            PatrolParams.Name = TEXT("RelayPatrolActor");
            if (ASpacewarNpcShipActor* Patrol = World->SpawnActor<ASpacewarNpcShipActor>(
                    ASpacewarNpcShipActor::StaticClass(), PatrolCenter + FVector(-38000.0, 0.0, 0.0), FRotator::ZeroRotator, PatrolParams))
            {
                Patrol->ConfigureNpcVessel(ENpcShipRole::RelayPatrol, TEXT("Relay Patrol-2"), PatrolCenter, 38000.0, UE_DOUBLE_PI);
            }
        }

        UE_LOG(LogSpacewar, Log, TEXT("SpacewarGameMode verified StarSystemActor, VesperaRaider, HeliosphereRelayWaystation, and friendly NPC fleet."));
    }
}
