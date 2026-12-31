// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarGameMode.h"
#include "Engine/World.h"
#include "Spacewar.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarHUD.h"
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
        FActorSpawnParameters Params;
        Params.Name = TEXT("ActiveStarSystemActor");
        World->SpawnActor<ASpacewarStarSystemActor>(ASpacewarStarSystemActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);

        FActorSpawnParameters RaiderParams;
        RaiderParams.Name = TEXT("VesperaRaiderActor");
        World->SpawnActor<ASpacewarEnemyShipActor>(ASpacewarEnemyShipActor::StaticClass(), FVector(18000.0f, 6000.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), RaiderParams);

        UE_LOG(LogSpacewar, Log, TEXT("SpacewarGameMode spawned ASpacewarStarSystemActor and ASpacewarEnemyShipActor."));
    }
}
