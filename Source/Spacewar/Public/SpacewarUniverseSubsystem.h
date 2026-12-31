// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarUniverseSubsystem.generated.h"

/**
 * Owns the active SpacewarCore universe generator, streaming manager, floating-origin
 * frame, and discovery/delta archive across level transitions.
 */
UCLASS()
class SPACEWAR_API USpacewarUniverseSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Universe")
    FString GenerateDebugStarSystem();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Universe")
    FString GetActiveSystemName() const;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Universe")
    FString GetActiveSystemDigestHex() const;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Universe")
    int32 GetActivePlanetCount() const;

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Save")
    void RecordBeaconActivated();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Save")
    FString ExportActiveSaveArchive(int32 SpareParts) const;

    // Swaps the active star system cleanly (used by Lattice Transit jump & tests).
    void SetActiveSystem(const SpacewarCore::StarSystemData& NewSystem);

    // Switches active galaxy configuration and recreates SpatialStreamingManager for intergalactic relay transit.
    void SetActiveGalaxyConfig(const SpacewarCore::GalaxyConfig& NewConfig);

    const SpacewarCore::GalaxyConfig& GetGalaxyConfig() const { return ActiveGalaxyConfig; }
    const SpacewarCore::StarSystemData& GetActiveSystem() const { return ActiveSystem; }
    SpacewarCore::SaveArchive& GetMutableArchive() { return ActiveArchive; }
    const SpacewarCore::SaveArchive& GetArchive() const { return ActiveArchive; }
    SpacewarCore::OriginShiftFrame& GetOriginFrame() { return OriginFrame; }
    const SpacewarCore::OriginShiftFrame& GetOriginFrame() const { return OriginFrame; }
    SpacewarCore::SpatialStreamingManager* GetStreamingManager() const { return StreamingManager.Get(); }

private:
    void EnsureStreamingManager();

    SpacewarCore::GalaxyConfig ActiveGalaxyConfig{};
    SpacewarCore::StarSystemData ActiveSystem{};
    SpacewarCore::OriginShiftFrame OriginFrame{SpacewarCore::kDefaultOriginShiftThresholdMeters};
    SpacewarCore::SaveArchive ActiveArchive{};
    TUniquePtr<SpacewarCore::SpatialStreamingManager> StreamingManager;
};
