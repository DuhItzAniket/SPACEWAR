// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SpacewarGameMode.generated.h"

UCLASS()
class SPACEWAR_API ASpacewarGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ASpacewarGameMode();

protected:
    virtual void BeginPlay() override;
};
