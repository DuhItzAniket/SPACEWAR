// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarGameMode.h"
#include "Engine/World.h"
#include "Spacewar.h"
#include "SpacewarShipPawn.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarUniverseSubsystem.h"

ASpacewarGameMode::ASpacewarGameMode()
{
    DefaultPawnClass = ASpacewarShipPawn::StaticClass();
}

void ASpacewarGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (UWorld* World = GetWorld())
    {
        FActorSpawnParameters Params;
        Params.Name = TEXT("ActiveStarSystemActor");
        World->SpawnActor<ASpacewarStarSystemActor>(ASpacewarStarSystemActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
        UE_LOG(LogSpacewar, Log, TEXT("SpacewarGameMode spawned ASpacewarStarSystemActor for initial playable system."));
    }
}
