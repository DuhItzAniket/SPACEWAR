// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarTransitController.h"

#include "Algo/Sort.h"
#include "Algo/StableSort.h"
#include "Async/Async.h"
#include "Async/TaskGraphInterfaces.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Misc/QueuedThreadPool.h"
#include "Misc/ScopeLock.h"
#include "Spacewar.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/ExplorationNarrative.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarSaveGame.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarStarfieldComponent.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarUniverseSubsystem.h"

#include <array>
#include <concepts>
#include <string>

namespace SpacewarTransitInternal
{

// Exact syllable tables matching SpacewarCore::UniverseGenerator::MakeSystemName
// so Level-1 Galaxy Map labels are O(1) and bit-identical to StarSystemGenerator::GenerateSystem.
constexpr std::array<const TCHAR*, 16> kSystemSyllablesA = {
    TEXT("Aet"), TEXT("Ber"), TEXT("Cal"), TEXT("Dor"), TEXT("Eri"), TEXT("Fen"), TEXT("Gal"), TEXT("Hel"),
    TEXT("Ion"), TEXT("Jor"), TEXT("Kel"), TEXT("Lyr"), TEXT("Mer"), TEXT("Nor"), TEXT("Oph"), TEXT("Pel")
};

constexpr std::array<const TCHAR*, 16> kSystemSyllablesB = {
    TEXT("an"), TEXT("ar"), TEXT("el"), TEXT("en"), TEXT("is"), TEXT("on"), TEXT("or"), TEXT("um"),
    TEXT("va"), TEXT("vi"), TEXT("ra"), TEXT("ri"), TEXT("th"), TEXT("sa"), TEXT("si"), TEXT("da")
};

// C++20 constrained subsystem integration hooks: compile cleanly both before and after
// USpacewarUniverseSubsystem adds SetActiveSystem / SetActiveGalaxyConfig / GetGalaxyConfig / GetMutableArchive.
template <typename TSubsystem>
bool TrySwapActiveSystemOnSubsystem(TSubsystem* Subsystem, const SpacewarCore::StarSystemData& NewSystem)
{
    if (!Subsystem)
    {
        return false;
    }
    if constexpr (requires(TSubsystem* S, const SpacewarCore::StarSystemData& Sys) { S->SetActiveSystem(Sys); })
    {
        Subsystem->SetActiveSystem(NewSystem);
        return true;
    }
    else
    {
        (void)NewSystem;
        return false;
    }
}

template <typename TSubsystem>
bool TrySetGalaxyConfigOnSubsystem(TSubsystem* Subsystem, const SpacewarCore::GalaxyConfig& NewConfig)
{
    if (!Subsystem)
    {
        return false;
    }
    if constexpr (requires(TSubsystem* S, const SpacewarCore::GalaxyConfig& Cfg) { S->SetActiveGalaxyConfig(Cfg); })
    {
        Subsystem->SetActiveGalaxyConfig(NewConfig);
        return true;
    }
    else
    {
        (void)NewConfig;
        return false;
    }
}

template <typename TSubsystem>
SpacewarCore::GalaxyConfig ResolveGalaxyConfigFromSubsystem(const TSubsystem* Subsystem)
{
    if (Subsystem)
    {
        if constexpr (requires(const TSubsystem* S) { S->GetGalaxyConfig(); })
        {
            return Subsystem->GetGalaxyConfig();
        }
        else
        {
            SpacewarCore::GalaxyConfig Config{};
            const SpacewarCore::StarSystemData& ActiveSys = Subsystem->GetActiveSystem();
            if (ActiveSys.universeSeed.IsValid())
            {
                Config.universeSeed = ActiveSys.universeSeed;
            }
            if (ActiveSys.galaxyId.IsValid())
            {
                Config.galaxyId = ActiveSys.galaxyId;
            }
            Config.generationVersion = ActiveSys.generationVersion;
            if (const SpacewarCore::SpatialStreamingManager* Stream = Subsystem->GetStreamingManager())
            {
                Config.sectorSizeLy = Stream->GetConfig().cellSizeLy;
            }
            return Config;
        }
    }
    return SpacewarCore::GalaxyConfig{};
}

template <typename TSubsystem>
SpacewarCore::SaveArchive* TryGetMutableArchiveFromSubsystem(TSubsystem* Subsystem)
{
    if (!Subsystem)
    {
        return nullptr;
    }
    if constexpr (requires(TSubsystem* S) { { S->GetMutableArchive() } -> std::same_as<SpacewarCore::SaveArchive&>; })
    {
        return &Subsystem->GetMutableArchive();
    }
    else
    {
        return nullptr;
    }
}

template <typename TSubsystem>
const SpacewarCore::SaveArchive* TryGetConstArchiveFromSubsystem(const TSubsystem* Subsystem)
{
    if (!Subsystem)
    {
        return nullptr;
    }
    if constexpr (requires(const TSubsystem* S) { { S->GetArchive() } -> std::same_as<const SpacewarCore::SaveArchive&>; })
    {
        return &Subsystem->GetArchive();
    }
    else if constexpr (requires(TSubsystem* S) { { S->GetMutableArchive() } -> std::same_as<SpacewarCore::SaveArchive&>; })
    {
        return &const_cast<TSubsystem*>(Subsystem)->GetMutableArchive();
    }
    else
    {
        return nullptr;
    }
}

FString EntityKindToLabel(SpacewarCore::EntityKind Kind)
{
    switch (Kind)
    {
    case SpacewarCore::EntityKind::Star: return TEXT("STAR");
    case SpacewarCore::EntityKind::Planet: return TEXT("PLANET");
    case SpacewarCore::EntityKind::Moon: return TEXT("MOON");
    case SpacewarCore::EntityKind::AsteroidBelt: return TEXT("BELT");
    case SpacewarCore::EntityKind::Comet: return TEXT("COMET");
    case SpacewarCore::EntityKind::Anomaly: return TEXT("ANOMALY");
    case SpacewarCore::EntityKind::Station: return TEXT("BEACON");
    case SpacewarCore::EntityKind::Debris: return TEXT("DEBRIS");
    default: return TEXT("SIGNAL");
    }
}

FString DiscoveryStateToLabel(SpacewarCore::DiscoveryState State)
{
    switch (State)
    {
    case SpacewarCore::DiscoveryState::Undiscovered: return TEXT("UNDISCOVERED");
    case SpacewarCore::DiscoveryState::Discovered: return TEXT("DISCOVERED");
    case SpacewarCore::DiscoveryState::Scanned: return TEXT("SCANNED");
    case SpacewarCore::DiscoveryState::StoryRelevant: return TEXT("STORY");
    case SpacewarCore::DiscoveryState::PlayerModified: return TEXT("MODIFIED");
    default: return TEXT("UNKNOWN");
    }
}

int32 DiscoveryStatePriority(SpacewarCore::DiscoveryState State)
{
    switch (State)
    {
    case SpacewarCore::DiscoveryState::StoryRelevant: return 0;
    case SpacewarCore::DiscoveryState::PlayerModified: return 1;
    case SpacewarCore::DiscoveryState::Scanned: return 2;
    case SpacewarCore::DiscoveryState::Discovered: return 3;
    case SpacewarCore::DiscoveryState::Undiscovered:
    default: return 4;
    }
}

} // namespace SpacewarTransitInternal

USpacewarTransitController::USpacewarTransitController()
{
    PrimaryComponentTick.bCanEverTick = true;
    AsyncQueueState = MakeShared<FAsyncSectorQueueState, ESPMode::ThreadSafe>();
    EnsureGalaxyCatalogInitialized(nullptr);
}

void USpacewarTransitController::BeginPlay()
{
    Super::BeginPlay();

    if (USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(nullptr))
    {
        EnsureGalaxyCatalogInitialized(Univ);
        const SpacewarCore::StarSystemData& ActiveSys = Univ->GetActiveSystem();
        if (ActiveSys.systemId.IsValid())
        {
            VisitedSystemIds.Add(ActiveSys.systemId.value);
        }
        RefreshGalaxyCatalog(Univ);
    }
}

void USpacewarTransitController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (AsyncQueueState.IsValid())
    {
        AsyncQueueState->bShuttingDown.store(true, std::memory_order_release);
    }
    CancelTrackedAsyncTasks();

    Super::EndPlay(EndPlayReason);
}

void USpacewarTransitController::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    if (AsyncQueueState.IsValid())
    {
        AsyncQueueState->bShuttingDown.store(true, std::memory_order_release);
    }
    CancelTrackedAsyncTasks();

    Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void USpacewarTransitController::TickComponent(
    float DeltaTime,
    ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (AsyncQueueState.IsValid() && AsyncQueueState->CompletedCount.load(std::memory_order_acquire) > 0)
    {
        PollStreamingUpdates(nullptr);
    }
}

void USpacewarTransitController::ToggleGalaxyMap()
{
    SetGalaxyMapVisible(!bGalaxyMapVisible);
}

void USpacewarTransitController::SetGalaxyMapVisible(bool bVisible)
{
    bGalaxyMapVisible = bVisible;
    if (bGalaxyMapVisible)
    {
        RefreshGalaxyCatalog(nullptr);
        if (SelectedTargetIndex == INDEX_NONE && CachedCatalog.Num() > 0)
        {
            SelectJumpTarget(0);
        }
    }
}

int32 USpacewarTransitController::RefreshGalaxyCatalog(USpacewarUniverseSubsystem* UniverseSubsystem)
{
    USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(UniverseSubsystem);
    if (!Univ)
    {
        return 0;
    }

    PollStreamingUpdates(Univ);
    return RebuildCatalogFromStreaming(Univ, false);
}

int32 USpacewarTransitController::RefreshGalaxyCatalogSync(USpacewarUniverseSubsystem* UniverseSubsystem)
{
    USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(UniverseSubsystem);
    if (!Univ)
    {
        return 0;
    }

    PollStreamingUpdates(Univ);
    return RebuildCatalogFromStreaming(Univ, true);
}

int32 USpacewarTransitController::PollStreamingUpdates(USpacewarUniverseSubsystem* UniverseSubsystem)
{
    USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(UniverseSubsystem);
    if (!Univ)
    {
        return 0;
    }

    SpacewarCore::SpatialStreamingManager* Stream = ResolveActiveStreamingManager(Univ);
    if (!Stream)
    {
        return 0;
    }

    const int32 Committed = DrainCompletedSectorTasks(Stream);
    if (Committed > 0)
    {
        RebuildCatalogFromStreaming(Univ, false);
    }
    return Committed;
}

bool USpacewarTransitController::SelectJumpTarget(int32 Index)
{
    if (Index == INDEX_NONE)
    {
        ClearJumpTarget();
        return false;
    }

    if (!CachedCatalog.IsValidIndex(Index) || !CachedStubs.IsValidIndex(Index))
    {
        return false;
    }

    SelectedTargetIndex = Index;
    SelectedSystemId = CachedStubs[Index].systemId.value;
    LastStatusBanner.Empty();
    RefreshSelectionFlagsAndStatus(ResolveShipSystems(nullptr), ResolveFlightComponent(nullptr));
    return true;
}

int32 USpacewarTransitController::CycleJumpTarget(int32 Delta)
{
    const int32 Count = CachedCatalog.Num();
    if (Count <= 0)
    {
        ClearJumpTarget();
        return INDEX_NONE;
    }

    if (SelectedTargetIndex == INDEX_NONE || !CachedCatalog.IsValidIndex(SelectedTargetIndex))
    {
        const int32 InitialIdx = (Delta >= 0) ? 0 : (Count - 1);
        SelectJumpTarget(InitialIdx);
        return SelectedTargetIndex;
    }

    const int32 Wrapped = ((SelectedTargetIndex + Delta) % Count + Count) % Count;
    SelectJumpTarget(Wrapped);
    return SelectedTargetIndex;
}

void USpacewarTransitController::ClearJumpTarget()
{
    SelectedTargetIndex = INDEX_NONE;
    SelectedSystemId = 0;
    RefreshSelectionFlagsAndStatus(ResolveShipSystems(nullptr), ResolveFlightComponent(nullptr));
}

bool USpacewarTransitController::GetSelectedTargetEntry(FSpacewarGalaxyMapEntry& OutEntry) const
{
    if (CachedCatalog.IsValidIndex(SelectedTargetIndex))
    {
        OutEntry = CachedCatalog[SelectedTargetIndex];
        return true;
    }
    return false;
}

void USpacewarTransitController::SetLastBiomeSurveySummary(const FString& InSummary)
{
    LastBiomeSurveySummary = InSummary;
}

void USpacewarTransitController::SetJumpRangeMultiplier(double InMultiplier)
{
    JumpRangeMultiplier = FMath::Clamp(InMultiplier, 0.25, 3.0);
    RefreshSelectionFlagsAndStatus(ResolveShipSystems(nullptr), ResolveFlightComponent(nullptr));
}

bool USpacewarTransitController::SwitchActiveGalaxy(
    int32 GalaxyIndex,
    USpacewarUniverseSubsystem* UniverseSubsystem,
    ASpacewarStarSystemActor* StarSystemActor,
    USpacewarShipSystemsComponent* ShipSystems,
    USpacewarFlightComponent* FlightComponent)
{
    LastJumpResult = FSpacewarTransitJumpResult{};

    USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(UniverseSubsystem);
    USpacewarShipSystemsComponent* ShipSys = ResolveShipSystems(ShipSystems);
    USpacewarFlightComponent* Flight = ResolveFlightComponent(FlightComponent);
    EnsureGalaxyCatalogInitialized(Univ);

    if (!CachedGalaxyCatalog.IsValidIndex(GalaxyIndex) ||
        static_cast<size_t>(GalaxyIndex) >= CoreGalaxyCatalog.size())
    {
        LastJumpResult.FailureReason = FString::Printf(TEXT("Invalid galaxy index %d"), GalaxyIndex);
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    const SpacewarCore::GalaxyCatalogEntry& TargetGalaxy = CoreGalaxyCatalog[static_cast<size_t>(GalaxyIndex)];

    if (!Univ)
    {
        ActiveGalaxyIndex = GalaxyIndex;
        for (int32 i = 0; i < CachedGalaxyCatalog.Num(); ++i)
        {
            CachedGalaxyCatalog[i].bIsActive = (i == ActiveGalaxyIndex);
        }
        LastStatusBanner = FString::Printf(
            TEXT("SELECTED GALAXY %d: %s [%s]"),
            GalaxyIndex + 1,
            UTF8_TO_TCHAR(TargetGalaxy.name.c_str()),
            UTF8_TO_TCHAR(TargetGalaxy.morphologyLabel.c_str()));
        return true;
    }

    const SpacewarCore::StarSystemData& CurrentSys = Univ->GetActiveSystem();
    const uint64 PriorSystemId = CurrentSys.systemId.IsValid() ? CurrentSys.systemId.value : 0ULL;
    if (GalaxyIndex == ActiveGalaxyIndex && CurrentSys.galaxyId == TargetGalaxy.galaxyId)
    {
        LastJumpResult.bSucceeded = true;
        LastJumpResult.DestinationSystemName = UTF8_TO_TCHAR(CurrentSys.name.c_str());
        LastJumpResult.DestinationDigestHex = Univ->GetActiveSystemDigestHex();
        LastStatusBanner = FString::Printf(
            TEXT("ACTIVE GALAXY: %s [%s]"),
            UTF8_TO_TCHAR(TargetGalaxy.name.c_str()),
            UTF8_TO_TCHAR(TargetGalaxy.morphologyLabel.c_str()));
        return true;
    }

    // 1. Validate drive efficiency & relay fuel when ship components are attached.
    const double RelayPropellantKg = FMath::Max(0.0, BaseIntergalacticRelayPropellantKg * TargetGalaxy.relayFuelMultiplier);
    if (ShipSys)
    {
        const double DriveEff = ShipSys->GetMainDriveEfficiency();
        if (DriveEff < MinDriveEfficiencyForJump)
        {
            LastJumpResult.FailureReason = FString::Printf(
                TEXT("Relay jump blocked: Main Drive %.0f%% < %.0f%%"),
                DriveEff * 100.0,
                MinDriveEfficiencyForJump * 100.0);
            LastStatusBanner = LastJumpResult.FailureReason;
            return false;
        }
    }

    if (Flight && Flight->GetFlightState().propellantKg < RelayPropellantKg)
    {
        LastJumpResult.FailureReason = FString::Printf(
            TEXT("Insufficient propellant for intergalactic relay (need %.0f kg, have %.0f kg)"),
            RelayPropellantKg,
            Flight->GetFlightState().propellantKg);
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    // 2. Sync prior system discoveries before departing.
    USpacewarExplorationComponent* ExplorationComp = ResolveExplorationComponent(nullptr);
    SpacewarCore::SaveArchive* SubsystemArchive = SpacewarTransitInternal::TryGetMutableArchiveFromSubsystem(Univ);
    if (ExplorationComp && SubsystemArchive)
    {
        ExplorationComp->GetMutableExploration().SyncToArchive(*SubsystemArchive);
    }

    // 3. Deterministically generate the destination galaxy's relay entry star system.
    SpacewarCore::StarSystemData DestinationSystem =
        SpacewarCore::MultiGalaxyCatalog::GenerateRelayEntrySystem(TargetGalaxy);
    if (SubsystemArchive)
    {
        SpacewarCore::PersistenceManager::ApplyDeltasToSystem(DestinationSystem, *SubsystemArchive);
    }

    // 4. Consume relay propellant and place ship cleanly at arrival orbit.
    if (Flight)
    {
        SpacewarCore::FlightState& MutableFlight = Flight->GetMutableFlightState();
        MutableFlight.propellantKg = FMath::Max(0.0, MutableFlight.propellantKg - RelayPropellantKg);
        MutableFlight.velocityMps = {0.0, 0.0, 0.0};
        MutableFlight.angularVelocityRadPs = {0.0, 0.0, 0.0};
        const double ArrivalAU = FMath::Max(0.9, DestinationSystem.habitableZoneInnerAU * 1.05);
        MutableFlight.position = {{SpacewarCore::AUToMeters(ArrivalAU), 0.0, 0.0}};
        Univ->GetOriginFrame().ForceOrigin(MutableFlight.position);

        if (AActor* OwnerActor = GetOwner())
        {
            const SpacewarCore::ScaleModel ShipScale{Flight->OrbitalDistanceCompression, 1.0e-3};
            const SpacewarCore::UnrealRenderCoordCm ArrivalCm =
                Univ->GetOriginFrame().SystemToUnrealCm(MutableFlight.position, ShipScale);
            OwnerActor->SetActorLocation(FVector(ArrivalCm.value.x, ArrivalCm.value.y, ArrivalCm.value.z), false);
        }
    }

    if (ShipSys)
    {
        const double PostRelayTempK = FMath::Min(ShipSys->GetHullTemperatureK() + 65.0, 580.0);
        ShipSys->GetMutableManager().SetHullTemperatureK(PostRelayTempK);
    }

    // 5. Cancel stale async sector tasks, switch galaxy config & active star system.
    CancelTrackedAsyncTasks(ResolveActiveStreamingManager(Univ));

    ActiveGalaxyIndex = GalaxyIndex;
    for (int32 i = 0; i < CachedGalaxyCatalog.Num(); ++i)
    {
        CachedGalaxyCatalog[i].bIsActive = (i == ActiveGalaxyIndex);
    }

    SpacewarTransitInternal::TrySetGalaxyConfigOnSubsystem(Univ, TargetGalaxy.config);
    bool bSwapped = SpacewarTransitInternal::TrySwapActiveSystemOnSubsystem(Univ, DestinationSystem);
    if (ActiveSystemSwapCallback)
    {
        ActiveSystemSwapCallback(DestinationSystem);
        bSwapped = true;
    }

    // Ensure streaming manager matches TargetGalaxy.config (either subsystem's or owned fallback).
    ActiveGalaxyStreamingManager.Reset();
    ActiveGalaxyStreamingId = 0;
    SpacewarCore::SpatialStreamingManager* Stream = ResolveActiveStreamingManager(Univ);
    if (Stream)
    {
        Stream->GetOrLoadSectorSync(DestinationSystem.sectorIndex);
        const std::vector<SpacewarCore::PendingSectorTask> NewTasks =
            Stream->UpdateFocus(DestinationSystem.galaxyPosition, SpacewarCore::Vec3d{0.0, 0.0, 0.0});
        DispatchAsyncSectorTasks(TargetGalaxy.config, NewTasks);
    }

    if (PriorSystemId != 0ULL)
    {
        VisitedSystemIds.Add(PriorSystemId);
    }
    VisitedSystemIds.Add(DestinationSystem.systemId.value);

    // 6. Rebuild ASpacewarStarSystemActor cleanly for the new galaxy's entry system.
    ASpacewarStarSystemActor* SystemActor = StarSystemActor;
    if (!SystemActor)
    {
        if (UWorld* World = GetWorld())
        {
            for (TActorIterator<ASpacewarStarSystemActor> It(World); It; ++It)
            {
                SystemActor = *It;
                break;
            }
        }
    }

    bool bRebuiltActor = false;
    if (SystemActor)
    {
        const SpacewarCore::ScaleModel ActorScale{SystemActor->OrbitalDistanceCompression, SystemActor->BodyRadiusCompression};
        SystemActor->BuildFromData(DestinationSystem, Univ->GetOriginFrame(), ActorScale);

        if (SystemActor->StarfieldComponent && Stream)
        {
            const SpacewarCore::SectorSummary& DestSector =
                Stream->GetOrLoadSectorSync(DestinationSystem.sectorIndex);
            SystemActor->StarfieldComponent->PopulateFromSector(DestSector, DestinationSystem.galaxyPosition);
        }
        bRebuiltActor = true;
    }

    // 7. Update ExplorationManager & Act II Meridian Rift flags.
    bool bExplorationUpdated = false;
    if (ExplorationComp)
    {
        ExplorationComp->GetMutableExploration().PopulateFromStarSystem(
            DestinationSystem,
            DestinationSystem.universeSeed.value);

        if (SubsystemArchive)
        {
            ExplorationComp->GetMutableExploration().RestoreFromArchive(*SubsystemArchive);
        }

        if (Flight && ShipSys)
        {
            ExplorationComp->RunPassiveSensorSweep(Flight, ShipSys);
        }
        bExplorationUpdated = true;
    }

    ++CompletedJumpCount;

    if (SubsystemArchive)
    {
        SubsystemArchive->playerGalaxyId = TargetGalaxy.galaxyId.value;
        SubsystemArchive->playerSector = DestinationSystem.sectorIndex;
        SubsystemArchive->playerSystemId = DestinationSystem.systemId.value;
        SubsystemArchive->discoveries[DestinationSystem.uid.ToKeyString()] = SpacewarCore::DiscoveryState::Discovered;
        SubsystemArchive->missionFlags["active_galaxy_name"] = TargetGalaxy.name;
        SubsystemArchive->missionFlags["active_galaxy_morphology"] = TargetGalaxy.morphologyLabel;
        SubsystemArchive->missionFlags["last_transit_system"] = DestinationSystem.name;
        SubsystemArchive->missionFlags["transit_jump_count"] = std::to_string(CompletedJumpCount);

        if (TargetGalaxy.galaxyId.value > 1)
        {
            SpacewarCore::ActTwoCampaignEngine ActTwo;
            ActTwo.RecordIntergalacticRelayJump(TargetGalaxy.galaxyId, *SubsystemArchive);
        }
    }

    // 8. Trigger async save when auto-save is enabled and flight/systems are available.
    bool bSaveTriggered = false;
    if (bAutoSaveOnTransit && Flight && ShipSys)
    {
        SpacewarCore::SaveArchive SaveSnapshot = SpacewarCore::PersistenceManager::CaptureState(
            DestinationSystem,
            Flight->GetFlightState(),
            ShipSys->GetMutableManager(),
            ShipSys->SpareParts);
        if (SubsystemArchive)
        {
            SaveSnapshot.entityDeltas = SubsystemArchive->entityDeltas;
            SaveSnapshot.discoveries = SubsystemArchive->discoveries;
            SaveSnapshot.missionFlags = SubsystemArchive->missionFlags;
        }
        const std::string Serialized = SpacewarCore::PersistenceManager::SerializeToString(SaveSnapshot);
        USpacewarSaveGame::SaveArchiveAsync(TransitSaveSlotName, TransitSaveUserIndex, UTF8_TO_TCHAR(Serialized.c_str()));
        bSaveTriggered = true;
    }

    // 9. Populate jump result and rebuild Galaxy Map catalog around destination.
    const uint64_t DestDigest = SpacewarCore::StarSystemGenerator::ComputeSystemDigest(DestinationSystem);
    LastJumpResult.bSucceeded = true;
    LastJumpResult.DestinationSystemName = UTF8_TO_TCHAR(DestinationSystem.name.c_str());
    LastJumpResult.DestinationDigestHex = FString::Printf(TEXT("0x%016llx"), static_cast<unsigned long long>(DestDigest));
    LastJumpResult.DistanceLy = TargetGalaxy.intergalacticDistanceMly * 1.0e6;
    LastJumpResult.PropellantConsumedKg = Flight ? RelayPropellantKg : 0.0;
    LastJumpResult.bSubsystemSwapped = bSwapped;
    LastJumpResult.bStarSystemRebuilt = bRebuiltActor;
    LastJumpResult.bExplorationUpdated = bExplorationUpdated;
    LastJumpResult.bSaveTriggered = bSaveTriggered;

    SelectedTargetIndex = INDEX_NONE;
    SelectedSystemId = 0;
    LastStatusBanner = FString::Printf(
        TEXT("INTERGALACTIC RELAY -> %s [%s] // %s"),
        UTF8_TO_TCHAR(TargetGalaxy.name.c_str()),
        UTF8_TO_TCHAR(TargetGalaxy.morphologyLabel.c_str()),
        *LastJumpResult.DestinationSystemName);

    RebuildCatalogFromStreaming(Univ, false);

    UE_LOG(LogSpacewar, Log,
        TEXT("Intergalactic Relay jump completed: Galaxy %d '%s' (%s) -> '%s' (digest=%s, swapped=%s, rebuilt=%s)"),
        GalaxyIndex + 1,
        UTF8_TO_TCHAR(TargetGalaxy.name.c_str()),
        UTF8_TO_TCHAR(TargetGalaxy.morphologyLabel.c_str()),
        *LastJumpResult.DestinationSystemName,
        *LastJumpResult.DestinationDigestHex,
        bSwapped ? TEXT("yes") : TEXT("no"),
        bRebuiltActor ? TEXT("yes") : TEXT("no"));

    OnTransitCompleted.Broadcast(LastJumpResult);
    return true;
}

int32 USpacewarTransitController::CycleGalaxy(int32 Delta)
{
    USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(nullptr);
    EnsureGalaxyCatalogInitialized(Univ);

    const int32 Count = CachedGalaxyCatalog.Num();
    if (Count <= 0)
    {
        return ActiveGalaxyIndex;
    }

    const int32 NextIndex = ((ActiveGalaxyIndex + Delta) % Count + Count) % Count;
    SwitchActiveGalaxy(
        NextIndex,
        Univ,
        nullptr,
        ResolveShipSystems(nullptr),
        ResolveFlightComponent(nullptr));
    return ActiveGalaxyIndex;
}

bool USpacewarTransitController::ExecuteLatticeTransitJump(
    USpacewarUniverseSubsystem* UniverseSubsystem,
    ASpacewarStarSystemActor* StarSystemActor,
    USpacewarShipSystemsComponent* ShipSystems,
    USpacewarFlightComponent* FlightComponent)
{
    LastJumpResult = FSpacewarTransitJumpResult{};

    USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(UniverseSubsystem);
    USpacewarShipSystemsComponent* ShipSys = ResolveShipSystems(ShipSystems);
    USpacewarFlightComponent* Flight = ResolveFlightComponent(FlightComponent);

    if (!Univ)
    {
        LastJumpResult.FailureReason = TEXT("Universe subsystem unavailable");
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    if (!ShipSys || !Flight)
    {
        LastJumpResult.FailureReason = TEXT("Ship systems or flight component unavailable");
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    if (!CachedCatalog.IsValidIndex(SelectedTargetIndex) || !CachedStubs.IsValidIndex(SelectedTargetIndex))
    {
        LastJumpResult.FailureReason = TEXT("No jump target selected");
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    const FSpacewarGalaxyMapEntry TargetEntry = CachedCatalog[SelectedTargetIndex];
    const SpacewarCore::StarSystemStub TargetStub = CachedStubs[SelectedTargetIndex];
    const SpacewarCore::StarSystemData& CurrentSys = Univ->GetActiveSystem();
    const uint64 OriginSystemId = CurrentSys.systemId.value;
    const FString OriginSystemName = UTF8_TO_TCHAR(CurrentSys.name.c_str());

    if (TargetStub.systemId == CurrentSys.systemId)
    {
        LastJumpResult.FailureReason = TEXT("Already located in selected star system");
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    // 1. Validate MainDrive efficiency, effective jump range, and propellant reserves.
    const double DriveEff = ShipSys->GetMainDriveEfficiency();
    const double EffectiveRangeLy = ComputeEffectiveJumpRangeLy(DriveEff);
    const double RequiredPropellantKg = ComputeJumpPropellantCostKg(TargetEntry.DistanceLy, TargetStub.hasLatticeBeacon);
    SpacewarCore::FlightState& MutableFlight = Flight->GetMutableFlightState();

    if (DriveEff < MinDriveEfficiencyForJump)
    {
        LastJumpResult.FailureReason = FString::Printf(
            TEXT("Main Drive efficiency too low (%.0f%% < %.0f%% required)"),
            DriveEff * 100.0,
            MinDriveEfficiencyForJump * 100.0);
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    if (TargetEntry.DistanceLy > EffectiveRangeLy)
    {
        LastJumpResult.FailureReason = FString::Printf(
            TEXT("Target exceeds effective jump range (%.1f ly > %.1f ly)"),
            TargetEntry.DistanceLy,
            EffectiveRangeLy);
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    if (MutableFlight.propellantKg < RequiredPropellantKg)
    {
        LastJumpResult.FailureReason = FString::Printf(
            TEXT("Insufficient propellant (need %.0f kg, have %.0f kg)"),
            RequiredPropellantKg,
            MutableFlight.propellantKg);
        LastStatusBanner = LastJumpResult.FailureReason;
        return false;
    }

    // Resolve ASpacewarStarSystemActor from current world if caller omitted it.
    ASpacewarStarSystemActor* SystemActor = StarSystemActor;
    if (!SystemActor)
    {
        if (UWorld* World = GetWorld())
        {
            for (TActorIterator<ASpacewarStarSystemActor> It(World); It; ++It)
            {
                SystemActor = *It;
                break;
            }
        }
    }

    // 2. Sync previous-system discoveries before departing.
    USpacewarExplorationComponent* ExplorationComp = ResolveExplorationComponent(nullptr);
    SpacewarCore::SaveArchive* SubsystemArchive = SpacewarTransitInternal::TryGetMutableArchiveFromSubsystem(Univ);
    if (ExplorationComp && SubsystemArchive)
    {
        ExplorationComp->GetMutableExploration().SyncToArchive(*SubsystemArchive);
    }

    // 3. Deterministically generate the destination star system from the selected stub.
    const SpacewarCore::GalaxyConfig GalaxyCfg = ResolveActiveGalaxyConfig(Univ);
    SpacewarCore::StarSystemData DestinationSystem = SpacewarCore::StarSystemGenerator::GenerateSystem(GalaxyCfg, TargetStub);

    if (SubsystemArchive)
    {
        SpacewarCore::PersistenceManager::ApplyDeltasToSystem(DestinationSystem, *SubsystemArchive);
    }

    // 4. Consume propellant, add transit thermal load, and place ship on arrival insertion vector.
    MutableFlight.propellantKg = FMath::Max(0.0, MutableFlight.propellantKg - RequiredPropellantKg);
    MutableFlight.velocityMps = {0.0, 0.0, 0.0};
    MutableFlight.angularVelocityRadPs = {0.0, 0.0, 0.0};

    const double ArrivalAU = FMath::Max(0.9, DestinationSystem.habitableZoneInnerAU * 1.05);
    MutableFlight.position = {{SpacewarCore::AUToMeters(ArrivalAU), 0.0, 0.0}};

    const double PostTransitTempK = FMath::Min(ShipSys->GetHullTemperatureK() + 45.0, 560.0);
    ShipSys->GetMutableManager().SetHullTemperatureK(PostTransitTempK);

    Univ->GetOriginFrame().ForceOrigin(MutableFlight.position);
    if (AActor* OwnerActor = GetOwner())
    {
        const SpacewarCore::ScaleModel ShipScale{Flight->OrbitalDistanceCompression, 1.0e-3};
        const SpacewarCore::UnrealRenderCoordCm ArrivalCm =
            Univ->GetOriginFrame().SystemToUnrealCm(MutableFlight.position, ShipScale);
        OwnerActor->SetActorLocation(FVector(ArrivalCm.value.x, ArrivalCm.value.y, ArrivalCm.value.z), false);
    }

    // 5. Cancel stale async sector tasks for the previous neighborhood and swap active system.
    CancelTrackedAsyncTasks(ResolveActiveStreamingManager(Univ));

    bool bSwapped = SpacewarTransitInternal::TrySwapActiveSystemOnSubsystem(Univ, DestinationSystem);
    if (ActiveSystemSwapCallback)
    {
        ActiveSystemSwapCallback(DestinationSystem);
        bSwapped = true;
    }

    if (!bSwapped)
    {
        UE_LOG(LogSpacewar, Warning,
            TEXT("USpacewarUniverseSubsystem::SetActiveSystem hook is not yet wired; rebuilt actor/save for '%s' without mutating subsystem ActiveSystem."),
            UTF8_TO_TCHAR(DestinationSystem.name.c_str()));
    }

    SpacewarCore::SpatialStreamingManager* Stream = ResolveActiveStreamingManager(Univ);
    if (Stream)
    {
        Stream->GetOrLoadSectorSync(DestinationSystem.sectorIndex);
        const std::vector<SpacewarCore::PendingSectorTask> NewTasks =
            Stream->UpdateFocus(DestinationSystem.galaxyPosition, SpacewarCore::Vec3d{0.0, 0.0, 0.0});
        DispatchAsyncSectorTasks(GalaxyCfg, NewTasks);
    }

    VisitedSystemIds.Add(OriginSystemId);
    VisitedSystemIds.Add(DestinationSystem.systemId.value);

    // 6. Rebuild ASpacewarStarSystemActor cleanly (stars, planets, rings, beacon, belt, starfield).
    bool bRebuiltActor = false;
    if (SystemActor)
    {
        const SpacewarCore::ScaleModel ActorScale{SystemActor->OrbitalDistanceCompression, SystemActor->BodyRadiusCompression};
        SystemActor->BuildFromData(DestinationSystem, Univ->GetOriginFrame(), ActorScale);

        if (SystemActor->StarfieldComponent && Stream)
        {
            const SpacewarCore::SectorSummary& DestSector =
                Stream->GetOrLoadSectorSync(DestinationSystem.sectorIndex);
            SystemActor->StarfieldComponent->PopulateFromSector(DestSector, DestinationSystem.galaxyPosition);
        }
        bRebuiltActor = true;
    }
    else
    {
        UE_LOG(LogSpacewar, Warning,
            TEXT("ExecuteLatticeTransitJump could not locate ASpacewarStarSystemActor to rebuild for '%s'."),
            UTF8_TO_TCHAR(DestinationSystem.name.c_str()));
    }

    // 7. Update ExplorationManager and NarrativeEngine for the destination star system.
    bool bExplorationUpdated = false;
    if (ExplorationComp)
    {
        ExplorationComp->GetMutableExploration().PopulateFromStarSystem(
            DestinationSystem,
            DestinationSystem.universeSeed.value);

        if (SubsystemArchive)
        {
            ExplorationComp->GetMutableExploration().RestoreFromArchive(*SubsystemArchive);
        }

        ExplorationComp->RunPassiveSensorSweep(Flight, ShipSys);
        bExplorationUpdated = true;
    }

    ++CompletedJumpCount;

    // 8. Capture delta-based SaveArchive snapshot and trigger USpacewarSaveGame::SaveArchiveAsync.
    SpacewarCore::SaveArchive SaveSnapshot = SpacewarCore::PersistenceManager::CaptureState(
        DestinationSystem,
        Flight->GetFlightState(),
        ShipSys->GetMutableManager(),
        ShipSys->SpareParts);

    if (SubsystemArchive)
    {
        SaveSnapshot.entityDeltas = SubsystemArchive->entityDeltas;
        SaveSnapshot.discoveries = SubsystemArchive->discoveries;
        SaveSnapshot.missionFlags = SubsystemArchive->missionFlags;
    }

    if (ExplorationComp)
    {
        ExplorationComp->GetMutableExploration().SyncToArchive(SaveSnapshot);
        ExplorationComp->GetMutableNarrative().EvaluateProgress(
            ExplorationComp->GetMutableExploration(),
            ShipSys->GetMutableManager(),
            SaveSnapshot);
    }

    SaveSnapshot.discoveries[DestinationSystem.uid.ToKeyString()] = SpacewarCore::DiscoveryState::Discovered;
    SaveSnapshot.missionFlags["last_transit_system"] = DestinationSystem.name;
    SaveSnapshot.missionFlags["transit_jump_count"] = std::to_string(CompletedJumpCount);

    if (SubsystemArchive)
    {
        SubsystemArchive->discoveries = SaveSnapshot.discoveries;
        SubsystemArchive->missionFlags = SaveSnapshot.missionFlags;
    }

    bool bSaveTriggered = false;
    if (bAutoSaveOnTransit)
    {
        const std::string Serialized = SpacewarCore::PersistenceManager::SerializeToString(SaveSnapshot);
        const FString Payload = UTF8_TO_TCHAR(Serialized.c_str());
        USpacewarSaveGame::SaveArchiveAsync(TransitSaveSlotName, TransitSaveUserIndex, Payload);
        bSaveTriggered = true;
    }

    // 9. Populate jump result, clear selection, and rebuild catalog around destination.
    const uint64_t DestDigest = SpacewarCore::StarSystemGenerator::ComputeSystemDigest(DestinationSystem);
    LastJumpResult.bSucceeded = true;
    LastJumpResult.DestinationSystemName = UTF8_TO_TCHAR(DestinationSystem.name.c_str());
    LastJumpResult.DestinationDigestHex = FString::Printf(TEXT("0x%016llx"), static_cast<unsigned long long>(DestDigest));
    LastJumpResult.DistanceLy = TargetEntry.DistanceLy;
    LastJumpResult.PropellantConsumedKg = RequiredPropellantKg;
    LastJumpResult.bSubsystemSwapped = bSwapped;
    LastJumpResult.bStarSystemRebuilt = bRebuiltActor;
    LastJumpResult.bExplorationUpdated = bExplorationUpdated;
    LastJumpResult.bSaveTriggered = bSaveTriggered;

    SelectedTargetIndex = INDEX_NONE;
    SelectedSystemId = 0;
    LastStatusBanner = FString::Printf(
        TEXT("TRANSIT COMPLETE -> %s (%.1f ly, -%.0f kg)"),
        *LastJumpResult.DestinationSystemName,
        LastJumpResult.DistanceLy,
        LastJumpResult.PropellantConsumedKg);

    RebuildCatalogFromStreaming(Univ, false);

    UE_LOG(LogSpacewar, Log,
        TEXT("Lattice Transit jump #%d completed: '%s' -> '%s' (%.2f ly, propellant=%.1f kg, digest=%s, swapped=%s, rebuilt=%s, saved=%s)"),
        CompletedJumpCount,
        *OriginSystemName,
        *LastJumpResult.DestinationSystemName,
        LastJumpResult.DistanceLy,
        LastJumpResult.PropellantConsumedKg,
        *LastJumpResult.DestinationDigestHex,
        bSwapped ? TEXT("yes") : TEXT("no"),
        bRebuiltActor ? TEXT("yes") : TEXT("no"),
        bSaveTriggered ? TEXT("yes") : TEXT("no"));

    OnTransitCompleted.Broadcast(LastJumpResult);
    return true;
}

FSpacewarGalaxyHudSnapshot USpacewarTransitController::BuildHudSnapshot(
    USpacewarUniverseSubsystem* UniverseSubsystem,
    USpacewarShipSystemsComponent* ShipSystems,
    USpacewarFlightComponent* FlightComponent,
    USpacewarExplorationComponent* ExplorationComponent) const
{
    FSpacewarGalaxyHudSnapshot Snapshot;
    Snapshot.BaseJumpRangeLy = BaseJumpRangeLy;
    Snapshot.MinDriveEfficiencyRequired = MinDriveEfficiencyForJump;
    Snapshot.SelectedTargetIndex = SelectedTargetIndex;
    Snapshot.CompletedJumpCount = CompletedJumpCount;
    Snapshot.QueriedNeighborSectorCount = LastQueriedNeighborSectorCount;

    const USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(UniverseSubsystem);
    const USpacewarShipSystemsComponent* ShipSys = ResolveShipSystems(ShipSystems);
    const USpacewarFlightComponent* Flight = ResolveFlightComponent(FlightComponent);
    const USpacewarExplorationComponent* Expl = ResolveExplorationComponent(ExplorationComponent);

    // Populate Multi-Galaxy catalog & active galaxy header fields.
    Snapshot.ActiveGalaxyIndex = ActiveGalaxyIndex;
    Snapshot.GalaxyCatalog = CachedGalaxyCatalog;
    if (CachedGalaxyCatalog.IsValidIndex(ActiveGalaxyIndex))
    {
        const FSpacewarGalaxyCatalogItem& ActiveGal = CachedGalaxyCatalog[ActiveGalaxyIndex];
        Snapshot.ActiveGalaxyId = ActiveGal.GalaxyId;
        Snapshot.ActiveGalaxyName = ActiveGal.Name;
        Snapshot.ActiveGalaxyMorphology = ActiveGal.MorphologyLabel;
        Snapshot.ActiveGalaxyDistanceMly = ActiveGal.IntergalacticDistanceMly;
    }

    // Evaluate Act II: The Meridian Rift & Planetary Biome Survey state non-mutatively.
    const SpacewarCore::SaveArchive* ArchivePtr = SpacewarTransitInternal::TryGetConstArchiveFromSubsystem(Univ);
    {
        SpacewarCore::SaveArchive EvalArchive = ArchivePtr ? *ArchivePtr : SpacewarCore::SaveArchive{};
        SpacewarCore::ActTwoCampaignEngine ActTwo;
        ActTwo.EvaluateProgress(EvalArchive);
        Snapshot.ActTwoCompletedStages = ActTwo.GetCompletedStageCount();
        Snapshot.ActTwoTotalStages = static_cast<int32>(ActTwo.GetCampaign().stages.size());
        Snapshot.bActTwoCompleted = ActTwo.GetCampaign().bCompleted;
        if (const SpacewarCore::MissionStage* CurAct2 = ActTwo.GetCurrentStage())
        {
            Snapshot.ActTwoStageTitle = UTF8_TO_TCHAR(CurAct2->title.c_str());
            Snapshot.ActTwoObjectiveText = UTF8_TO_TCHAR(CurAct2->objectiveText.c_str());
        }
        else
        {
            Snapshot.ActTwoStageTitle = TEXT("Meridian Rift Charted");
            Snapshot.ActTwoObjectiveText = TEXT("All Act II expansion objectives completed across neighboring galaxies.");
        }
    }

    if (!LastBiomeSurveySummary.IsEmpty())
    {
        Snapshot.LastBiomeSurveySummary = LastBiomeSurveySummary;
    }
    else if (ArchivePtr)
    {
        const auto ItSummary = ArchivePtr->missionFlags.find("last_biome_survey");
        if (ItSummary != ArchivePtr->missionFlags.end() && !ItSummary->second.empty())
        {
            Snapshot.LastBiomeSurveySummary = UTF8_TO_TCHAR(ItSummary->second.c_str());
        }
        else
        {
            const auto ItPlanet = ArchivePtr->missionFlags.find("act2_last_surveyed_planet");
            if (ItPlanet != ArchivePtr->missionFlags.end() && !ItPlanet->second.empty())
            {
                Snapshot.LastBiomeSurveySummary = FString::Printf(
                    TEXT("%s (BIOME SURVEY LOGGED)"),
                    UTF8_TO_TCHAR(ItPlanet->second.c_str()));
            }
        }
    }

    const double DriveEff = ShipSys ? ShipSys->GetMainDriveEfficiency() : 1.0;
    const double PropellantKg = Flight ? Flight->GetRemainingPropellantKg() : 0.0;
    const double EffectiveRangeLy = ComputeEffectiveJumpRangeLy(DriveEff);

    Snapshot.MainDriveEfficiency = DriveEff;
    Snapshot.EffectiveJumpRangeLy = EffectiveRangeLy;
    Snapshot.AvailablePropellantKg = PropellantKg;

    if (Univ)
    {
        const SpacewarCore::StarSystemData& ActiveSys = Univ->GetActiveSystem();
        Snapshot.ActiveSystemName = UTF8_TO_TCHAR(ActiveSys.name.c_str());
        Snapshot.ActiveSystemDigestHex = Univ->GetActiveSystemDigestHex();
        Snapshot.ActiveGalaxyCoordinatesLy = FVector(
            ActiveSys.galaxyPosition.value.x,
            ActiveSys.galaxyPosition.value.y,
            ActiveSys.galaxyPosition.value.z);
        Snapshot.ActiveSectorIndex = FIntVector(
            ActiveSys.sectorIndex.x,
            ActiveSys.sectorIndex.y,
            ActiveSys.sectorIndex.z);
        Snapshot.ActivePlanetCount = static_cast<int32>(ActiveSys.planets.size());
        Snapshot.bActiveHasLatticeBeacon = ActiveSys.hasLatticeBeacon;
        Snapshot.bActiveBeaconActivated = ActiveSys.beaconActivated;

        if (!ActiveSys.stars.empty())
        {
            Snapshot.ActiveSpectralClassLabel = SpectralClassToLabel(ActiveSys.stars[0].spectralClass);
            Snapshot.ActiveSpectralColor = SpectralClassToColor(ActiveSys.stars[0].spectralClass);
        }
        else
        {
            Snapshot.ActiveSpectralClassLabel = TEXT("G");
        }

        if (const SpacewarCore::SpatialStreamingManager* Stream = ResolveActiveStreamingManager(const_cast<USpacewarUniverseSubsystem*>(Univ)))
        {
            Snapshot.SectorSizeLy = Stream->GetConfig().cellSizeLy;
            const SpacewarCore::StreamingTelemetry& Telemetry = Stream->GetTelemetry();
            Snapshot.LoadedSectorCount = static_cast<int32>(Telemetry.loadedCells);
            Snapshot.CachedSectorCount = static_cast<int32>(Telemetry.cachedCells);
            Snapshot.PendingAsyncSectorCount = static_cast<int32>(Telemetry.pendingAsyncTasks);
        }
    }

    // Copy catalog with live drive-efficiency range & selection state applied.
    Snapshot.CatalogEntries.Reserve(CachedCatalog.Num());
    for (int32 Idx = 0; Idx < CachedCatalog.Num(); ++Idx)
    {
        FSpacewarGalaxyMapEntry Entry = CachedCatalog[Idx];
        Entry.bWithinJumpRange = (Entry.DistanceLy > 1.0e-4 && Entry.DistanceLy <= EffectiveRangeLy);
        Entry.EstimatedPropellantCostKg = ComputeJumpPropellantCostKg(Entry.DistanceLy, Entry.bHasLatticeBeacon);
        Entry.bIsSelected = (Idx == SelectedTargetIndex);
        Snapshot.CatalogEntries.Add(MoveTemp(Entry));
    }

    if (Snapshot.CatalogEntries.IsValidIndex(SelectedTargetIndex))
    {
        Snapshot.bCanExecuteJump = EvaluateJumpReadiness(
            Snapshot.CatalogEntries[SelectedTargetIndex],
            DriveEff,
            PropellantKg,
            Snapshot.JumpStatusMessage);
    }
    else
    {
        Snapshot.bCanExecuteJump = false;
        Snapshot.JumpStatusMessage = !LastStatusBanner.IsEmpty()
            ? LastStatusBanner
            : (Snapshot.CatalogEntries.Num() > 0
                ? TEXT("SELECT TARGET ([ / ] OR CLICK)")
                : TEXT("STREAMING NEIGHBORING 50-LY SECTORS..."));
    }

    // Populate Discovery Log & Mission Log from ExplorationComponent.
    if (Expl)
    {
        const SpacewarCore::ExplorationManager& ExplMgr =
            const_cast<USpacewarExplorationComponent*>(Expl)->GetMutableExploration();
        const SpacewarCore::NarrativeEngine& NarrEng =
            const_cast<USpacewarExplorationComponent*>(Expl)->GetMutableNarrative();

        Snapshot.DiscoveredCount = ExplMgr.GetDiscoveredCount();
        Snapshot.ScannedCount = ExplMgr.GetScannedCount();
        Snapshot.ExplorationDataCredits = ExplMgr.GetExplorationDataCredits();

        const std::vector<SpacewarCore::SignalSignature>& Signals = ExplMgr.GetSignals();
        Snapshot.TotalSignalCount = static_cast<int32>(Signals.size());

        struct FSortableSignal
        {
            int32 Priority = 4;
            FSpacewarDiscoveryLogEntry Entry;
        };

        TArray<FSortableSignal> SortedSignals;
        SortedSignals.Reserve(static_cast<int32>(Signals.size()));
        for (const SpacewarCore::SignalSignature& Sig : Signals)
        {
            FSortableSignal Item;
            Item.Priority = SpacewarTransitInternal::DiscoveryStatePriority(Sig.state);
            Item.Entry.EntityName = UTF8_TO_TCHAR(Sig.name.c_str());
            Item.Entry.KindLabel = SpacewarTransitInternal::EntityKindToLabel(Sig.kind);
            Item.Entry.StateLabel = SpacewarTransitInternal::DiscoveryStateToLabel(Sig.state);
            Item.Entry.ScanProgress = static_cast<float>(FMath::Clamp(Sig.scanProgress, 0.0, 1.0));
            Item.Entry.bStoryRelevant = Sig.bStoryRelevant;
            Item.Entry.DataCredits = Sig.explorationDataValue;
            SortedSignals.Add(MoveTemp(Item));
        }

        Algo::StableSort(SortedSignals, [](const FSortableSignal& A, const FSortableSignal& B)
        {
            return A.Priority < B.Priority;
        });

        Snapshot.DiscoveryLog.Reserve(SortedSignals.Num());
        for (FSortableSignal& Item : SortedSignals)
        {
            Snapshot.DiscoveryLog.Add(MoveTemp(Item.Entry));
        }

        const SpacewarCore::MissionState& Campaign = NarrEng.GetActiveCampaign();
        Snapshot.CampaignTitle = UTF8_TO_TCHAR(Campaign.title.c_str());
        Snapshot.bCampaignCompleted = Campaign.bCompleted;

        if (const SpacewarCore::MissionStage* ActiveStage = NarrEng.GetCurrentStage())
        {
            Snapshot.ActiveObjectiveTitle = UTF8_TO_TCHAR(ActiveStage->title.c_str());
            Snapshot.ActiveObjectiveText = UTF8_TO_TCHAR(ActiveStage->objectiveText.c_str());
        }
        else
        {
            Snapshot.ActiveObjectiveTitle = TEXT("Act I Complete");
            Snapshot.ActiveObjectiveText = TEXT("All Act I calibration objectives completed. Chart new Meridians.");
        }

        Snapshot.MissionStages.Reserve(static_cast<int32>(Campaign.stages.size()));
        for (size_t i = 0; i < Campaign.stages.size(); ++i)
        {
            const SpacewarCore::MissionStage& Stage = Campaign.stages[i];
            FSpacewarMissionStageEntry Entry;
            Entry.StageId = UTF8_TO_TCHAR(Stage.id.c_str());
            Entry.Title = UTF8_TO_TCHAR(Stage.title.c_str());
            Entry.ObjectiveText = UTF8_TO_TCHAR(Stage.objectiveText.c_str());
            Entry.bCompleted = Stage.bCompleted;
            Entry.bActive = (!Campaign.bCompleted && i == Campaign.activeStageIndex);
            Snapshot.MissionStages.Add(MoveTemp(Entry));
        }
    }

    return Snapshot;
}

double USpacewarTransitController::ComputeEffectiveJumpRangeLy(double MainDriveEfficiency) const
{
    if (MainDriveEfficiency < MinDriveEfficiencyForJump)
    {
        return 0.0;
    }
    return BaseJumpRangeLy * FMath::Clamp(JumpRangeMultiplier, 0.25, 3.0) * FMath::Clamp(MainDriveEfficiency, 0.0, 1.0);
}

double USpacewarTransitController::ComputeJumpPropellantCostKg(double DistanceLy, bool bTargetHasLatticeBeacon) const
{
    const double ClampedDist = FMath::Max(0.0, DistanceLy);
    const double RawCost = BaseJumpPropellantKg + ClampedDist * PropellantKgPerLy;
    return bTargetHasLatticeBeacon ? (RawCost * BeaconMeridianFuelMultiplier) : RawCost;
}

void USpacewarTransitController::SetActiveSystemSwapCallback(
    TFunction<void(const SpacewarCore::StarSystemData&)> InCallback)
{
    ActiveSystemSwapCallback = MoveTemp(InCallback);
}

void USpacewarTransitController::SetExplorationComponentOverride(USpacewarExplorationComponent* InExploration)
{
    ExplorationOverride = InExploration;
}

FString USpacewarTransitController::DeriveDeterministicSystemName(
    uint64 UniverseSeed,
    uint64 SystemId,
    uint32 GenerationVersion)
{
    const uint64_t NameSeed = SpacewarCore::DeriveSeed(
        UniverseSeed,
        SpacewarCore::EntityKind::StarSystem,
        SystemId,
        GenerationVersion,
        SpacewarCore::StreamCategory::Name);

    SpacewarCore::PCG32 Rng(NameSeed);
    const uint32 IdxA = static_cast<uint32>(Rng.NextRangeInt(0, 15));
    const uint32 IdxB = static_cast<uint32>(Rng.NextRangeInt(0, 15));
    const int32 Num = Rng.NextRangeInt(10, 998);

    return FString::Printf(
        TEXT("%s%s-%d"),
        SpacewarTransitInternal::kSystemSyllablesA[IdxA],
        SpacewarTransitInternal::kSystemSyllablesB[IdxB],
        Num);
}

FString USpacewarTransitController::SpectralClassToLabel(SpacewarCore::SpectralClass SpectralClass)
{
    switch (SpectralClass)
    {
    case SpacewarCore::SpectralClass::O: return TEXT("O");
    case SpacewarCore::SpectralClass::B: return TEXT("B");
    case SpacewarCore::SpectralClass::A: return TEXT("A");
    case SpacewarCore::SpectralClass::F: return TEXT("F");
    case SpacewarCore::SpectralClass::G: return TEXT("G");
    case SpacewarCore::SpectralClass::K: return TEXT("K");
    case SpacewarCore::SpectralClass::M: return TEXT("M");
    case SpacewarCore::SpectralClass::NeutronStar: return TEXT("NS");
    case SpacewarCore::SpectralClass::Pulsar: return TEXT("PSR");
    case SpacewarCore::SpectralClass::BlackHole: return TEXT("BH");
    default: return TEXT("?");
    }
}

FLinearColor USpacewarTransitController::SpectralClassToColor(SpacewarCore::SpectralClass SpectralClass)
{
    double TempK = 5778.0;
    switch (SpectralClass)
    {
    case SpacewarCore::SpectralClass::O: TempK = 35000.0; break;
    case SpacewarCore::SpectralClass::B: TempK = 18000.0; break;
    case SpacewarCore::SpectralClass::A: TempK = 8800.0; break;
    case SpacewarCore::SpectralClass::F: TempK = 6700.0; break;
    case SpacewarCore::SpectralClass::G: TempK = 5778.0; break;
    case SpacewarCore::SpectralClass::K: TempK = 4400.0; break;
    case SpacewarCore::SpectralClass::M: TempK = 3100.0; break;
    case SpacewarCore::SpectralClass::NeutronStar:
        return FLinearColor(0.55f, 0.88f, 1.0f, 1.0f);
    case SpacewarCore::SpectralClass::Pulsar:
        return FLinearColor(0.35f, 0.92f, 1.0f, 1.0f);
    case SpacewarCore::SpectralClass::BlackHole:
        return FLinearColor(0.88f, 0.56f, 0.24f, 1.0f);
    default:
        break;
    }

    const SpacewarCore::ColorRGB Rgb = SpacewarCore::KelvinToLinearRGB(TempK);
    return FLinearColor(
        static_cast<float>(FMath::Clamp(Rgb.r * 1.15, 0.18, 1.0)),
        static_cast<float>(FMath::Clamp(Rgb.g * 1.15, 0.18, 1.0)),
        static_cast<float>(FMath::Clamp(Rgb.b * 1.15, 0.18, 1.0)),
        1.0f);
}

USpacewarUniverseSubsystem* USpacewarTransitController::ResolveUniverseSubsystem(
    USpacewarUniverseSubsystem* Explicit) const
{
    if (Explicit)
    {
        LastUniverseSubsystem = Explicit;
        return Explicit;
    }
    if (const AActor* Owner = GetOwner())
    {
        if (UGameInstance* GI = Owner->GetGameInstance())
        {
            if (USpacewarUniverseSubsystem* Sub = GI->GetSubsystem<USpacewarUniverseSubsystem>())
            {
                LastUniverseSubsystem = Sub;
                return Sub;
            }
        }
    }
    if (const UWorld* World = GetWorld())
    {
        if (UGameInstance* GI = World->GetGameInstance())
        {
            if (USpacewarUniverseSubsystem* Sub = GI->GetSubsystem<USpacewarUniverseSubsystem>())
            {
                LastUniverseSubsystem = Sub;
                return Sub;
            }
        }
    }
    if (LastUniverseSubsystem.IsValid())
    {
        return LastUniverseSubsystem.Get();
    }
    return nullptr;
}

USpacewarShipSystemsComponent* USpacewarTransitController::ResolveShipSystems(
    USpacewarShipSystemsComponent* Explicit) const
{
    if (Explicit)
    {
        return Explicit;
    }
    if (const AActor* Owner = GetOwner())
    {
        return Owner->FindComponentByClass<USpacewarShipSystemsComponent>();
    }
    return nullptr;
}

USpacewarFlightComponent* USpacewarTransitController::ResolveFlightComponent(
    USpacewarFlightComponent* Explicit) const
{
    if (Explicit)
    {
        return Explicit;
    }
    if (const AActor* Owner = GetOwner())
    {
        return Owner->FindComponentByClass<USpacewarFlightComponent>();
    }
    return nullptr;
}

USpacewarExplorationComponent* USpacewarTransitController::ResolveExplorationComponent(
    USpacewarExplorationComponent* Explicit) const
{
    if (Explicit)
    {
        return Explicit;
    }
    if (ExplorationOverride.IsValid())
    {
        return ExplorationOverride.Get();
    }
    if (const AActor* Owner = GetOwner())
    {
        return Owner->FindComponentByClass<USpacewarExplorationComponent>();
    }
    return nullptr;
}

void USpacewarTransitController::EnsureGalaxyCatalogInitialized(
    const USpacewarUniverseSubsystem* UniverseSubsystem)
{
    uint64 SeedVal = SpacewarCore::kDebugUniverseSeed;
    uint32 GenVer = SpacewarCore::kCurrentGenerationVersion;
    uint64 ActiveGalId = 1;

    if (UniverseSubsystem)
    {
        const SpacewarCore::StarSystemData& ActiveSys = UniverseSubsystem->GetActiveSystem();
        if (ActiveSys.universeSeed.IsValid())
        {
            SeedVal = ActiveSys.universeSeed.value;
        }
        GenVer = ActiveSys.generationVersion;
        if (ActiveSys.galaxyId.IsValid())
        {
            ActiveGalId = ActiveSys.galaxyId.value;
        }
    }

    const bool bNeedsRebuild = CoreGalaxyCatalog.empty() ||
        CachedGalaxyCatalog.Num() != static_cast<int32>(CoreGalaxyCatalog.size()) ||
        GalaxyCatalogSeed != SeedVal ||
        GalaxyCatalogGenVersion != GenVer;

    if (bNeedsRebuild)
    {
        CoreGalaxyCatalog = SpacewarCore::MultiGalaxyCatalog::BuildCatalog(
            SpacewarCore::UniverseSeed(SeedVal), GenVer);
        GalaxyCatalogSeed = SeedVal;
        GalaxyCatalogGenVersion = GenVer;

        CachedGalaxyCatalog.Reset();
        CachedGalaxyCatalog.Reserve(static_cast<int32>(CoreGalaxyCatalog.size()));
        for (const SpacewarCore::GalaxyCatalogEntry& Entry : CoreGalaxyCatalog)
        {
            FSpacewarGalaxyCatalogItem Item;
            Item.GalaxyIndex = Entry.catalogIndex;
            Item.GalaxyId = static_cast<int64>(Entry.galaxyId.value);
            Item.Name = UTF8_TO_TCHAR(Entry.name.c_str());
            Item.MorphologyLabel = UTF8_TO_TCHAR(Entry.morphologyLabel.c_str());
            Item.Description = UTF8_TO_TCHAR(Entry.description.c_str());
            Item.IntergalacticDistanceMly = Entry.intergalacticDistanceMly;
            Item.RelayEntrySector = FIntVector(
                Entry.relayEntrySector.x,
                Entry.relayEntrySector.y,
                Entry.relayEntrySector.z);
            Item.bIsActive = (Entry.catalogIndex == ActiveGalaxyIndex);
            CachedGalaxyCatalog.Add(MoveTemp(Item));
        }
    }

    if (UniverseSubsystem)
    {
        for (int32 i = 0; i < CachedGalaxyCatalog.Num(); ++i)
        {
            if (static_cast<uint64>(CachedGalaxyCatalog[i].GalaxyId) == ActiveGalId)
            {
                ActiveGalaxyIndex = i;
                break;
            }
        }
    }

    for (int32 i = 0; i < CachedGalaxyCatalog.Num(); ++i)
    {
        CachedGalaxyCatalog[i].bIsActive = (i == ActiveGalaxyIndex);
    }
}

SpacewarCore::GalaxyConfig USpacewarTransitController::ResolveActiveGalaxyConfig(
    const USpacewarUniverseSubsystem* UniverseSubsystem) const
{
    if (ActiveGalaxyIndex >= 0 && static_cast<size_t>(ActiveGalaxyIndex) < CoreGalaxyCatalog.size())
    {
        return CoreGalaxyCatalog[static_cast<size_t>(ActiveGalaxyIndex)].config;
    }
    return SpacewarTransitInternal::ResolveGalaxyConfigFromSubsystem(UniverseSubsystem);
}

SpacewarCore::SpatialStreamingManager* USpacewarTransitController::ResolveActiveStreamingManager(
    USpacewarUniverseSubsystem* UniverseSubsystem) const
{
    const SpacewarCore::GalaxyConfig ActiveCfg = ResolveActiveGalaxyConfig(UniverseSubsystem);
    if (UniverseSubsystem)
    {
        if (SpacewarCore::SpatialStreamingManager* SubStream = UniverseSubsystem->GetStreamingManager())
        {
            if (UniverseSubsystem->GetGalaxyConfig().galaxyId == ActiveCfg.galaxyId)
            {
                return SubStream;
            }
        }
    }

    if (!ActiveGalaxyStreamingManager.IsValid() || ActiveGalaxyStreamingId != ActiveCfg.galaxyId.value)
    {
        SpacewarCore::StreamingConfig StreamCfg;
        if (UniverseSubsystem && UniverseSubsystem->GetStreamingManager())
        {
            StreamCfg = UniverseSubsystem->GetStreamingManager()->GetConfig();
        }
        ActiveGalaxyStreamingManager = MakeUnique<SpacewarCore::SpatialStreamingManager>(ActiveCfg, StreamCfg);
        ActiveGalaxyStreamingId = ActiveCfg.galaxyId.value;
    }

    return ActiveGalaxyStreamingManager.Get();
}

void USpacewarTransitController::DispatchAsyncSectorTasks(
    const SpacewarCore::GalaxyConfig& GalaxyConfig,
    const std::vector<SpacewarCore::PendingSectorTask>& Tasks)
{
    if (Tasks.empty() || !AsyncQueueState.IsValid() || AsyncQueueState->bShuttingDown.load(std::memory_order_acquire))
    {
        return;
    }

    for (const SpacewarCore::PendingSectorTask& Task : Tasks)
    {
        ActiveTaskTokens.Add(Task.token);

        TSharedPtr<FAsyncSectorQueueState, ESPMode::ThreadSafe> SharedQueue = AsyncQueueState;
        const SpacewarCore::GalaxyConfig ConfigCopy = GalaxyConfig;
        const SpacewarCore::SectorGridIndex SectorIdx = Task.index;
        const SpacewarCore::CancellationToken TokenCopy = Task.token;

        auto WorkerFn = [SharedQueue, ConfigCopy, SectorIdx, TokenCopy]()
        {
            if (TokenCopy.IsCancelled() || SharedQueue->bShuttingDown.load(std::memory_order_acquire))
            {
                return;
            }

            // Pure C++ deterministic sector generation — zero UObject access on worker threads.
            SpacewarCore::SectorSummary Generated = SpacewarCore::SectorGenerator::GenerateSector(ConfigCopy, SectorIdx);

            if (TokenCopy.IsCancelled() || SharedQueue->bShuttingDown.load(std::memory_order_acquire))
            {
                return;
            }

            {
                FScopeLock Lock(&SharedQueue->Mutex);
                FCompletedSectorPayload Payload;
                Payload.Summary = MoveTemp(Generated);
                Payload.Token = TokenCopy;
                SharedQueue->Completed.Add(MoveTemp(Payload));
            }
            SharedQueue->CompletedCount.fetch_add(1, std::memory_order_release);
        };

        if (GThreadPool != nullptr)
        {
            Async(EAsyncExecution::ThreadPool, MoveTemp(WorkerFn));
        }
        else if (FTaskGraphInterface::IsRunning())
        {
            AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, MoveTemp(WorkerFn));
        }
    }
}

int32 USpacewarTransitController::DrainCompletedSectorTasks(SpacewarCore::SpatialStreamingManager* StreamingManager)
{
    if (!StreamingManager || !AsyncQueueState.IsValid())
    {
        return 0;
    }

    if (AsyncQueueState->CompletedCount.load(std::memory_order_acquire) <= 0)
    {
        return 0;
    }

    TArray<FCompletedSectorPayload> LocalPayloads;
    {
        FScopeLock Lock(&AsyncQueueState->Mutex);
        LocalPayloads = MoveTemp(AsyncQueueState->Completed);
        AsyncQueueState->Completed.Reset();
        AsyncQueueState->CompletedCount.store(0, std::memory_order_release);
    }

    int32 CommittedCount = 0;
    TSet<const void*> ProcessedTokenPtrs;
    ProcessedTokenPtrs.Reserve(LocalPayloads.Num());

    for (const FCompletedSectorPayload& Payload : LocalPayloads)
    {
        if (Payload.Token.cancelled)
        {
            ProcessedTokenPtrs.Add(Payload.Token.cancelled.get());
        }
        if (StreamingManager->CommitAsyncResult(Payload.Summary, Payload.Token))
        {
            ++CommittedCount;
        }
    }

    // Prune completed and already-cancelled tokens so ActiveTaskTokens stays bounded.
    ActiveTaskTokens.RemoveAllSwap([&ProcessedTokenPtrs](const SpacewarCore::CancellationToken& Token)
    {
        return !Token.cancelled || Token.IsCancelled() || ProcessedTokenPtrs.Contains(Token.cancelled.get());
    });

    return CommittedCount;
}

void USpacewarTransitController::CancelTrackedAsyncTasks(SpacewarCore::SpatialStreamingManager* StreamingManager)
{
    SpacewarCore::SpatialStreamingManager* Stream = StreamingManager;
    if (!Stream)
    {
        if (USpacewarUniverseSubsystem* Univ = ResolveUniverseSubsystem(nullptr))
        {
            Stream = Univ->GetStreamingManager();
        }
    }

    if (Stream)
    {
        // Clear SpatialStreamingManager::pendingTasks_ and cancel all pending tokens atomically
        // so overlapping sectors are never left deadlocked in pendingTasks_.
        Stream->CancelAllPending();
    }
    if (ActiveGalaxyStreamingManager.IsValid() && ActiveGalaxyStreamingManager.Get() != Stream)
    {
        ActiveGalaxyStreamingManager->CancelAllPending();
    }

    for (const SpacewarCore::CancellationToken& Token : ActiveTaskTokens)
    {
        Token.Cancel();
    }
    ActiveTaskTokens.Reset();

    if (AsyncQueueState.IsValid())
    {
        FScopeLock Lock(&AsyncQueueState->Mutex);
        AsyncQueueState->Completed.Reset();
        AsyncQueueState->CompletedCount.store(0, std::memory_order_release);
    }
}

int32 USpacewarTransitController::RebuildCatalogFromStreaming(
    USpacewarUniverseSubsystem* UniverseSubsystem,
    bool bAllowSyncNeighborLoad)
{
    CachedCatalog.Reset();
    CachedStubs.Reset();
    LastQueriedNeighborSectorCount = 0;

    if (!UniverseSubsystem)
    {
        SelectedTargetIndex = INDEX_NONE;
        return 0;
    }

    EnsureGalaxyCatalogInitialized(UniverseSubsystem);
    SpacewarCore::SpatialStreamingManager* Stream = ResolveActiveStreamingManager(UniverseSubsystem);
    if (!Stream)
    {
        SelectedTargetIndex = INDEX_NONE;
        return 0;
    }

    const SpacewarCore::StarSystemData& ActiveSys = UniverseSubsystem->GetActiveSystem();
    if (ActiveSys.systemId.IsValid())
    {
        VisitedSystemIds.Add(ActiveSys.systemId.value);
    }

    const SpacewarCore::GalaxyConfig GalaxyCfg = ResolveActiveGalaxyConfig(UniverseSubsystem);
    const SpacewarCore::SaveArchive* ArchivePtr = SpacewarTransitInternal::TryGetConstArchiveFromSubsystem(UniverseSubsystem);

    const int32 RadiusCells = FMath::Clamp(NeighborSectorRadius, 1, 2);
    const std::vector<SpacewarCore::SectorGridIndex> NeighborSectors =
        SpacewarCore::GetNeighboringSectors(ActiveSys.sectorIndex, RadiusCells);

    if (bAllowSyncNeighborLoad)
    {
        CancelTrackedAsyncTasks(Stream);
    }
    else
    {
        // Prime only the single active sector if a cold manager has nothing loaded yet,
        // before UpdateFocus plans async background tasks for the surrounding 50-ly neighbors.
        if (!Stream->IsSectorLoaded(ActiveSys.sectorIndex) &&
            !Stream->IsSectorCached(ActiveSys.sectorIndex))
        {
            Stream->GetOrLoadSectorSync(ActiveSys.sectorIndex);
        }

        const std::vector<SpacewarCore::PendingSectorTask> NewTasks =
            Stream->UpdateFocus(ActiveSys.galaxyPosition, SpacewarCore::Vec3d{0.0, 0.0, 0.0});
        DispatchAsyncSectorTasks(GalaxyCfg, NewTasks);
    }

    const USpacewarShipSystemsComponent* ShipSys = ResolveShipSystems(nullptr);
    const double DriveEff = ShipSys ? ShipSys->GetMainDriveEfficiency() : 1.0;
    const double EffectiveRangeLy = ComputeEffectiveJumpRangeLy(DriveEff);

    struct FSortableCatalogItem
    {
        FSpacewarGalaxyMapEntry Entry;
        SpacewarCore::StarSystemStub Stub;
    };

    TArray<FSortableCatalogItem> Collected;
    TSet<uint64> SeenSystemIds;
    SeenSystemIds.Add(ActiveSys.systemId.value);

    for (const SpacewarCore::SectorGridIndex& SecIdx : NeighborSectors)
    {
        const bool bAlreadyAvailable = Stream->IsSectorLoaded(SecIdx) || Stream->IsSectorCached(SecIdx);
        if (!bAlreadyAvailable && !bAllowSyncNeighborLoad)
        {
            continue;
        }

        const SpacewarCore::SectorSummary& Summary = Stream->GetOrLoadSectorSync(SecIdx);
        ++LastQueriedNeighborSectorCount;

        for (const SpacewarCore::StarSystemStub& Stub : Summary.systems)
        {
            if (!Stub.systemId.IsValid() || SeenSystemIds.Contains(Stub.systemId.value))
            {
                continue;
            }
            SeenSystemIds.Add(Stub.systemId.value);

            const SpacewarCore::Vec3d DeltaLy = Stub.galaxyPosition.value - ActiveSys.galaxyPosition.value;
            const double DistLy = DeltaLy.Length();

            bool bDiscovered = VisitedSystemIds.Contains(Stub.systemId.value);
            if (!bDiscovered && ArchivePtr)
            {
                SpacewarCore::EntityUID SysUid{
                    ActiveSys.universeSeed.value,
                    ActiveSys.generationVersion,
                    SpacewarCore::EntityKind::StarSystem,
                    ActiveSys.galaxyId.value,
                    Stub.sectorId.value,
                    Stub.systemId.value,
                    Stub.systemId.value
                };
                const auto It = ArchivePtr->discoveries.find(SysUid.ToKeyString());
                if (It != ArchivePtr->discoveries.end() && It->second != SpacewarCore::DiscoveryState::Undiscovered)
                {
                    bDiscovered = true;
                }
            }

            FSortableCatalogItem Item;
            Item.Stub = Stub;
            Item.Entry.SystemId = static_cast<int64>(Stub.systemId.value);
            Item.Entry.SystemName = DeriveDeterministicSystemName(
                ActiveSys.universeSeed.value,
                Stub.systemId.value,
                ActiveSys.generationVersion);
            Item.Entry.SpectralClassLabel = SpectralClassToLabel(Stub.primarySpectralHint);
            Item.Entry.SpectralColor = SpectralClassToColor(Stub.primarySpectralHint);
            Item.Entry.GalaxyCoordinatesLy = FVector(
                Stub.galaxyPosition.value.x,
                Stub.galaxyPosition.value.y,
                Stub.galaxyPosition.value.z);
            Item.Entry.SectorIndex = FIntVector(Stub.sectorIndex.x, Stub.sectorIndex.y, Stub.sectorIndex.z);
            Item.Entry.DistanceLy = DistLy;
            Item.Entry.bHasLatticeBeacon = Stub.hasLatticeBeacon;
            Item.Entry.bDiscovered = bDiscovered;
            Item.Entry.bWithinJumpRange = (DistLy > 1.0e-4 && DistLy <= EffectiveRangeLy);
            Item.Entry.EstimatedPropellantCostKg = ComputeJumpPropellantCostKg(DistLy, Stub.hasLatticeBeacon);
            Item.Entry.bIsSelected = false;

            Collected.Add(MoveTemp(Item));
        }
    }

    // Strict deterministic sort: nearest distance ascending, tie-break by SystemId ascending.
    Algo::Sort(Collected, [](const FSortableCatalogItem& A, const FSortableCatalogItem& B)
    {
        if (!FMath::IsNearlyEqual(A.Entry.DistanceLy, B.Entry.DistanceLy, 1.0e-9))
        {
            return A.Entry.DistanceLy < B.Entry.DistanceLy;
        }
        return A.Stub.systemId.value < B.Stub.systemId.value;
    });

    CachedCatalog.Reserve(Collected.Num());
    CachedStubs.Reserve(Collected.Num());

    int32 RestoredSelectionIdx = INDEX_NONE;
    for (int32 i = 0; i < Collected.Num(); ++i)
    {
        Collected[i].Entry.CatalogIndex = i;
        if (SelectedSystemId != 0 && Collected[i].Stub.systemId.value == SelectedSystemId)
        {
            RestoredSelectionIdx = i;
            Collected[i].Entry.bIsSelected = true;
        }
        CachedCatalog.Add(MoveTemp(Collected[i].Entry));
        CachedStubs.Add(Collected[i].Stub);
    }

    SelectedTargetIndex = RestoredSelectionIdx;
    if (SelectedTargetIndex == INDEX_NONE)
    {
        SelectedSystemId = 0;
    }

    RefreshSelectionFlagsAndStatus(ResolveShipSystems(nullptr), ResolveFlightComponent(nullptr));
    return CachedCatalog.Num();
}

void USpacewarTransitController::RefreshSelectionFlagsAndStatus(
    USpacewarShipSystemsComponent* ShipSystems,
    USpacewarFlightComponent* FlightComponent)
{
    const double DriveEff = ShipSystems ? ShipSystems->GetMainDriveEfficiency() : 1.0;
    const double PropellantKg = FlightComponent ? FlightComponent->GetRemainingPropellantKg() : 0.0;
    const double EffectiveRangeLy = ComputeEffectiveJumpRangeLy(DriveEff);

    for (int32 i = 0; i < CachedCatalog.Num(); ++i)
    {
        CachedCatalog[i].bIsSelected = (i == SelectedTargetIndex);
        CachedCatalog[i].bWithinJumpRange = (CachedCatalog[i].DistanceLy > 1.0e-4 && CachedCatalog[i].DistanceLy <= EffectiveRangeLy);
        CachedCatalog[i].EstimatedPropellantCostKg = ComputeJumpPropellantCostKg(
            CachedCatalog[i].DistanceLy,
            CachedCatalog[i].bHasLatticeBeacon);
    }

    if (CachedCatalog.IsValidIndex(SelectedTargetIndex))
    {
        FString Status;
        EvaluateJumpReadiness(CachedCatalog[SelectedTargetIndex], DriveEff, PropellantKg, Status);
        LastStatusBanner = Status;
    }
}

bool USpacewarTransitController::EvaluateJumpReadiness(
    const FSpacewarGalaxyMapEntry& TargetEntry,
    double DriveEfficiency,
    double AvailablePropellantKg,
    FString& OutStatusMessage) const
{
    if (DriveEfficiency < MinDriveEfficiencyForJump)
    {
        OutStatusMessage = FString::Printf(
            TEXT("LOCK BLOCKED: MAIN DRIVE %.0f%% (MIN %.0f%%)"),
            DriveEfficiency * 100.0,
            MinDriveEfficiencyForJump * 100.0);
        return false;
    }

    const double EffectiveRangeLy = ComputeEffectiveJumpRangeLy(DriveEfficiency);
    if (TargetEntry.DistanceLy > EffectiveRangeLy)
    {
        OutStatusMessage = FString::Printf(
            TEXT("OUT OF RANGE: %.1f / %.1f LY"),
            TargetEntry.DistanceLy,
            EffectiveRangeLy);
        return false;
    }

    const double CostKg = ComputeJumpPropellantCostKg(TargetEntry.DistanceLy, TargetEntry.bHasLatticeBeacon);
    if (AvailablePropellantKg < CostKg)
    {
        OutStatusMessage = FString::Printf(
            TEXT("INSUFFICIENT PROPELLANT: %.0f / %.0f KG"),
            AvailablePropellantKg,
            CostKg);
        return false;
    }

    OutStatusMessage = TargetEntry.bHasLatticeBeacon
        ? FString::Printf(TEXT("[J] MERIDIAN LOCK READY -> %s (-%.0f KG)"), *TargetEntry.SystemName, CostKg)
        : FString::Printf(TEXT("[J] LATTICE TRANSIT READY -> %s (-%.0f KG)"), *TargetEntry.SystemName, CostKg);
    return true;
}
