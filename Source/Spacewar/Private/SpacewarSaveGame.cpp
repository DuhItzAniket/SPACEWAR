// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Spacewar.h"

void USpacewarSaveGame::SaveArchiveAsync(const FString& SlotName, int32 UserIndex, const FString& ArchivePayload)
{
    USpacewarSaveGame* SaveObj = Cast<USpacewarSaveGame>(UGameplayStatics::CreateSaveGameObject(USpacewarSaveGame::StaticClass()));
    if (!SaveObj)
    {
        UE_LOG(LogSpacewar, Error, TEXT("Failed to allocate USpacewarSaveGame object for slot '%s'"), *SlotName);
        return;
    }

    SaveObj->FormatVersion = static_cast<int32>(SpacewarCore::kCurrentSaveFormatVersion);
    SaveObj->SerializedArchive = ArchivePayload;

    FAsyncSaveGameToSlotDelegate SavedDelegate;
    SavedDelegate.BindLambda([](const FString& FinishedSlot, const int32 FinishedIndex, bool bSuccess)
    {
        UE_LOG(LogSpacewar, Log, TEXT("AsyncSaveGameToSlot finished: slot='%s' user=%d success=%s"),
            *FinishedSlot, FinishedIndex, bSuccess ? TEXT("true") : TEXT("false"));
    });

    UGameplayStatics::AsyncSaveGameToSlot(SaveObj, SlotName, UserIndex, SavedDelegate);
}
