// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HAL/CriticalSection.h"
#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarCore/UniverseTypes.h"
#include "Templates/Function.h"
#include "Templates/SharedPointer.h"
#include <atomic>
#include "SpacewarTransitController.generated.h"

class ASpacewarStarSystemActor;
class USpacewarExplorationComponent;
class USpacewarFlightComponent;
class USpacewarShipSystemsComponent;
class USpacewarUniverseSubsystem;

/**
 * Navigable star-system entry in the Level-1 Galaxy Map catalog.
 * Built strictly from cached/streamed SpacewarCore::SectorSummary stubs without
 * blocking the game thread or instantiating full planetary systems.
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarGalaxyMapEntry
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    int32 CatalogIndex = INDEX_NONE;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    int64 SystemId = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    FString SystemName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    FString SpectralClassLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    FLinearColor SpectralColor = FLinearColor::White;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    FVector GalaxyCoordinatesLy = FVector::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    FIntVector SectorIndex = FIntVector::ZeroValue;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    double DistanceLy = 0.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    bool bHasLatticeBeacon = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    bool bDiscovered = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    bool bWithinJumpRange = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    double EstimatedPropellantCostKg = 0.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|GalaxyMap")
    bool bIsSelected = false;
};

/**
 * Single signal/body entry in the active star-system Discovery Log.
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarDiscoveryLogEntry
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Discovery")
    FString EntityName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Discovery")
    FString KindLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Discovery")
    FString StateLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Discovery")
    float ScanProgress = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Discovery")
    bool bStoryRelevant = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Discovery")
    int32 DataCredits = 0;
};

/**
 * Single authored campaign stage entry in the Mission Log.
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarMissionStageEntry
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Mission")
    FString StageId;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Mission")
    FString Title;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Mission")
    FString ObjectiveText;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Mission")
    bool bCompleted = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Mission")
    bool bActive = false;
};

/**
 * Result report produced by ExecuteLatticeTransitJump for HUD feedback and automation verification.
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarTransitJumpResult
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    bool bSucceeded = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    FString FailureReason;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    FString DestinationSystemName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    FString DestinationDigestHex;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    double DistanceLy = 0.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    double PropellantConsumedKg = 0.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    bool bSubsystemSwapped = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    bool bStarSystemRebuilt = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    bool bExplorationUpdated = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Transit")
    bool bSaveTriggered = false;
};

/**
 * Self-contained Galaxy Map, Discovery Log, and Mission Log snapshot consumed by ASpacewarHUD
 * and FSpacewarGalaxyMapRenderer without mutating core simulation state during canvas drawing.
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarGalaxyHudSnapshot
{
    GENERATED_BODY()

    // Active star system origin metadata
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FString ActiveSystemName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FString ActiveSystemDigestHex;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FString ActiveSpectralClassLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FLinearColor ActiveSpectralColor = FLinearColor(1.0f, 0.92f, 0.65f, 1.0f);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FVector ActiveGalaxyCoordinatesLy = FVector::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FIntVector ActiveSectorIndex = FIntVector::ZeroValue;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 ActivePlanetCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    bool bActiveHasLatticeBeacon = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    bool bActiveBeaconActivated = false;

    // Lattice Transit & propulsion telemetry
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    double SectorSizeLy = SpacewarCore::kDefaultSectorSizeLy;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    double BaseJumpRangeLy = 75.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    double EffectiveJumpRangeLy = 75.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    double MainDriveEfficiency = 1.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    double MinDriveEfficiencyRequired = 0.35;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    double AvailablePropellantKg = 0.0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 SelectedTargetIndex = INDEX_NONE;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    bool bCanExecuteJump = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FString JumpStatusMessage;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 CompletedJumpCount = 0;

    // Streaming telemetry
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 LoadedSectorCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 CachedSectorCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 PendingAsyncSectorCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 QueriedNeighborSectorCount = 0;

    // Galaxy Map catalog
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    TArray<FSpacewarGalaxyMapEntry> CatalogEntries;

    // Discovery Log
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 TotalSignalCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 DiscoveredCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 ScannedCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    int32 ExplorationDataCredits = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    TArray<FSpacewarDiscoveryLogEntry> DiscoveryLog;

    // Mission Log
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FString CampaignTitle;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FString ActiveObjectiveTitle;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    FString ActiveObjectiveText;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    bool bCampaignCompleted = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|HUD")
    TArray<FSpacewarMissionStageEntry> MissionStages;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSpacewarTransitCompleted, const FSpacewarTransitJumpResult&, JumpResult);

/**
 * Manages Galaxy Map cartography, non-blocking neighboring 50-ly sector queries via
 * SpacewarCore::SpatialStreamingManager, Meridian jump-target selection, deterministic
 * interstellar Lattice Transit jumps, ExplorationManager updates, async persistence,
 * and HUD snapshot generation for ASpacewarHUD.
 */
UCLASS(ClassGroup=(SPACEWAR), meta=(BlueprintSpawnableComponent))
class SPACEWAR_API USpacewarTransitController : public UActorComponent
{
    GENERATED_BODY()

public:
    USpacewarTransitController();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // Galaxy Map overlay toggle (bound to G key via ASpacewarShipPawn)
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    void ToggleGalaxyMap();

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    void SetGalaxyMapVisible(bool bVisible);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Transit")
    bool IsGalaxyMapVisible() const { return bGalaxyMapVisible; }

    /**
     * Non-blocking catalog refresh: drains completed async worker sectors, dispatches
     * background generation for unloaded 50-ly neighbors via SpatialStreamingManager,
     * and rebuilds the sorted navigable Galaxy Map catalog from loaded/cached summaries.
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    int32 RefreshGalaxyCatalog(USpacewarUniverseSubsystem* UniverseSubsystem = nullptr);

    /**
     * Explicit synchronous catalog population across the neighboring 50-ly sector cube
     * (useful for deterministic headless automation tests that do not tick worker pools).
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    int32 RefreshGalaxyCatalogSync(USpacewarUniverseSubsystem* UniverseSubsystem = nullptr);

    /**
     * Drains completed background sector generation results onto SpatialStreamingManager
     * on the game thread and refreshes the catalog if any new sectors committed.
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    int32 PollStreamingUpdates(USpacewarUniverseSubsystem* UniverseSubsystem = nullptr);

    // Target selection
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    bool SelectJumpTarget(int32 Index);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    int32 CycleJumpTarget(int32 Delta = 1);

    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    void ClearJumpTarget();

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Transit")
    int32 GetSelectedTargetIndex() const { return SelectedTargetIndex; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Transit")
    int32 GetCatalogCount() const { return CachedCatalog.Num(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Transit")
    const TArray<FSpacewarGalaxyMapEntry>& GetGalaxyMapCatalog() const { return CachedCatalog; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Transit")
    bool GetSelectedTargetEntry(FSpacewarGalaxyMapEntry& OutEntry) const;

    /**
     * Validates MainDrive efficiency, effective jump range, and propellant reserves;
     * generates the deterministic destination SpacewarCore::StarSystemData; swaps the
     * active system on USpacewarUniverseSubsystem (via SetActiveSystem hook); rebuilds
     * ASpacewarStarSystemActor cleanly; updates ExplorationManager; and triggers
     * USpacewarSaveGame::SaveArchiveAsync.
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Transit")
    bool ExecuteLatticeTransitJump(
        USpacewarUniverseSubsystem* UniverseSubsystem,
        ASpacewarStarSystemActor* StarSystemActor,
        USpacewarShipSystemsComponent* ShipSystems,
        USpacewarFlightComponent* FlightComponent);

    /**
     * Builds an immutable Galaxy Map + Discovery Log + Mission Log snapshot for ASpacewarHUD.
     * Any omitted pointer is auto-resolved from GetOwner() / GameInstance when available.
     */
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|HUD")
    FSpacewarGalaxyHudSnapshot BuildHudSnapshot(
        USpacewarUniverseSubsystem* UniverseSubsystem = nullptr,
        USpacewarShipSystemsComponent* ShipSystems = nullptr,
        USpacewarFlightComponent* FlightComponent = nullptr,
        USpacewarExplorationComponent* ExplorationComponent = nullptr) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Transit")
    const FSpacewarTransitJumpResult& GetLastJumpResult() const { return LastJumpResult; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Transit")
    double ComputeEffectiveJumpRangeLy(double MainDriveEfficiency) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Transit")
    double ComputeJumpPropellantCostKg(double DistanceLy, bool bTargetHasLatticeBeacon) const;

    /**
     * Optional C++ injection hook invoked when swapping the active star system if the
     * caller wants custom interception in addition to USpacewarUniverseSubsystem::SetActiveSystem.
     */
    void SetActiveSystemSwapCallback(TFunction<void(const SpacewarCore::StarSystemData&)> InCallback);

    /**
     * Optional explicit ExplorationComponent override (otherwise resolved from GetOwner()).
     */
    void SetExplorationComponentOverride(USpacewarExplorationComponent* InExploration);

    /**
     * Deterministic O(1) system-name derivation matching SpacewarCore::StarSystemGenerator.
     */
    static FString DeriveDeterministicSystemName(uint64 UniverseSeed, uint64 SystemId, uint32 GenerationVersion);

    static FString SpectralClassToLabel(SpacewarCore::SpectralClass SpectralClass);
    static FLinearColor SpectralClassToColor(SpacewarCore::SpectralClass SpectralClass);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Transit", meta=(ClampMin="1", ClampMax="2"))
    int32 NeighborSectorRadius = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Transit", meta=(ClampMin="10.0"))
    double BaseJumpRangeLy = 75.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Transit", meta=(ClampMin="0.05", ClampMax="1.0"))
    double MinDriveEfficiencyForJump = 0.35;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Transit", meta=(ClampMin="0.0"))
    double BaseJumpPropellantKg = 150.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Transit", meta=(ClampMin="0.0"))
    double PropellantKgPerLy = 12.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Transit", meta=(ClampMin="0.1", ClampMax="1.0"))
    double BeaconMeridianFuelMultiplier = 0.80;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Save")
    bool bAutoSaveOnTransit = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Save")
    FString TransitSaveSlotName = TEXT("SpacewarAutoSave");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Save")
    int32 TransitSaveUserIndex = 0;

    UPROPERTY(BlueprintAssignable, Category="SPACEWAR|Transit")
    FOnSpacewarTransitCompleted OnTransitCompleted;

private:
    struct FCompletedSectorPayload
    {
        SpacewarCore::SectorSummary Summary{};
        SpacewarCore::CancellationToken Token{};
    };

    struct FAsyncSectorQueueState
    {
        FCriticalSection Mutex;
        TArray<FCompletedSectorPayload> Completed;
        std::atomic<int32> CompletedCount{0};
        std::atomic<bool> bShuttingDown{false};
    };

    USpacewarUniverseSubsystem* ResolveUniverseSubsystem(USpacewarUniverseSubsystem* Explicit) const;
    USpacewarShipSystemsComponent* ResolveShipSystems(USpacewarShipSystemsComponent* Explicit) const;
    USpacewarFlightComponent* ResolveFlightComponent(USpacewarFlightComponent* Explicit) const;
    USpacewarExplorationComponent* ResolveExplorationComponent(USpacewarExplorationComponent* Explicit) const;

    void DispatchAsyncSectorTasks(
        const SpacewarCore::GalaxyConfig& GalaxyConfig,
        const std::vector<SpacewarCore::PendingSectorTask>& Tasks);
    int32 DrainCompletedSectorTasks(SpacewarCore::SpatialStreamingManager* StreamingManager);
    void CancelTrackedAsyncTasks(SpacewarCore::SpatialStreamingManager* StreamingManager = nullptr);

    int32 RebuildCatalogFromStreaming(
        USpacewarUniverseSubsystem* UniverseSubsystem,
        bool bAllowSyncNeighborLoad);

    void RefreshSelectionFlagsAndStatus(
        USpacewarShipSystemsComponent* ShipSystems,
        USpacewarFlightComponent* FlightComponent);

    bool EvaluateJumpReadiness(
        const FSpacewarGalaxyMapEntry& TargetEntry,
        double DriveEfficiency,
        double AvailablePropellantKg,
        FString& OutStatusMessage) const;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Transit")
    bool bGalaxyMapVisible = false;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Transit")
    int32 SelectedTargetIndex = INDEX_NONE;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Transit")
    int32 CompletedJumpCount = 0;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Transit")
    TArray<FSpacewarGalaxyMapEntry> CachedCatalog;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Transit")
    FSpacewarTransitJumpResult LastJumpResult;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Transit")
    FString LastStatusBanner;

    TArray<SpacewarCore::StarSystemStub> CachedStubs;
    TSet<uint64> VisitedSystemIds;
    uint64 SelectedSystemId = 0;
    int32 LastQueriedNeighborSectorCount = 0;

    TSharedPtr<FAsyncSectorQueueState, ESPMode::ThreadSafe> AsyncQueueState;
    TArray<SpacewarCore::CancellationToken> ActiveTaskTokens;

    TFunction<void(const SpacewarCore::StarSystemData&)> ActiveSystemSwapCallback;
    TWeakObjectPtr<USpacewarExplorationComponent> ExplorationOverride;
    mutable TWeakObjectPtr<USpacewarUniverseSubsystem> LastUniverseSubsystem;
};
