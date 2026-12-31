// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SpacewarCore/ExplorationNarrative.h"
#include "SpacewarExplorationComponent.generated.h"

class USpacewarFlightComponent;
class USpacewarShipSystemsComponent;

/**
 * UE 5.9 wrapper for SpacewarCore::ExplorationManager & NarrativeEngine.
 * Handles passive sensor sweeps, active lidar scanning, discovery counts,
 * and Space War Act I campaign stage progression.
 */
UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWAR_API USpacewarExplorationComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USpacewarExplorationComponent();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Exploration")
    int32 RunPassiveSensorSweep(USpacewarFlightComponent* FlightComponent, USpacewarShipSystemsComponent* ShipSystems);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Exploration")
    int32 GetDiscoveredCount() const { return Exploration.GetDiscoveredCount(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Exploration")
    int32 GetScannedCount() const { return Exploration.GetScannedCount(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Exploration")
    int32 GetExplorationDataCredits() const { return Exploration.GetExplorationDataCredits(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Narrative")
    FString GetActiveObjectiveTitle() const;

    SpacewarCore::ExplorationManager& GetMutableExploration() { return Exploration; }
    SpacewarCore::NarrativeEngine& GetMutableNarrative() { return Narrative; }

private:
    SpacewarCore::ExplorationManager Exploration{};
    SpacewarCore::NarrativeEngine Narrative{};
};
