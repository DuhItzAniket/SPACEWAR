// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarSaveGame.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSpacewarSaveCompleted, const FString&, SlotName, bool, bSuccess);

/**
 * USaveGame container holding a versioned SpacewarCore delta archive string.
 * Designed for asynchronous disk writes via UGameplayStatics::AsyncSaveGameToSlot.
 */
UCLASS()
class SPACEWAR_API USpacewarSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Save")
    int32 FormatVersion = static_cast<int32>(SpacewarCore::kCurrentSaveFormatVersion);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Save")
    FString SerializedArchive;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Save")
    static void SaveArchiveAsync(const FString& SlotName, int32 UserIndex, const FString& ArchivePayload);
};
