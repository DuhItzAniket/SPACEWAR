// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarUniverseSubsystem.h"
#include "Spacewar.h"

void USpacewarUniverseSubsystem::EnsureStreamingManager()
{
    if (!StreamingManager.IsValid())
    {
        ActiveGalaxyConfig = SpacewarCore::GalaxyConfig{};
        SpacewarCore::StreamingConfig StreamCfg;
        StreamingManager = MakeUnique<SpacewarCore::SpatialStreamingManager>(ActiveGalaxyConfig, StreamCfg);
    }
}

void USpacewarUniverseSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    EnsureStreamingManager();
    GenerateDebugStarSystem();
}

void USpacewarUniverseSubsystem::Deinitialize()
{
    if (StreamingManager.IsValid())
    {
        StreamingManager->CancelAllPending();
        StreamingManager.Reset();
    }
    Super::Deinitialize();
}

FString USpacewarUniverseSubsystem::GenerateDebugStarSystem()
{
    EnsureStreamingManager();
    ActiveSystem = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
    SpacewarCore::PersistenceManager::ApplyDeltasToSystem(ActiveSystem, ActiveArchive);

    // Pre-anchor the floating-origin frame to the player's canonical 1.0 AU orbital spawn
    // before any level actors build or tick, eliminating any Tick-1 -1,496 km world shift.
    OriginFrame.ForceOrigin({{SpacewarCore::AUToMeters(1.0), 0.0, 0.0}});

    if (StreamingManager.IsValid())
    {
        StreamingManager->GetOrLoadSectorSync(ActiveSystem.sectorIndex);
    }

    const uint64_t Digest = SpacewarCore::StarSystemGenerator::ComputeSystemDigest(ActiveSystem);
    UE_LOG(LogSpacewar, Log, TEXT("Generated debug system '%s' (%d planets, digest=0x%016llx)"),
        UTF8_TO_TCHAR(ActiveSystem.name.c_str()),
        static_cast<int32>(ActiveSystem.planets.size()),
        static_cast<unsigned long long>(Digest));

    return UTF8_TO_TCHAR(ActiveSystem.name.c_str());
}

void USpacewarUniverseSubsystem::SetActiveSystem(const SpacewarCore::StarSystemData& NewSystem)
{
    EnsureStreamingManager();
    ActiveSystem = NewSystem;
    SpacewarCore::PersistenceManager::ApplyDeltasToSystem(ActiveSystem, ActiveArchive);

    if (StreamingManager.IsValid())
    {
        StreamingManager->GetOrLoadSectorSync(ActiveSystem.sectorIndex);
    }

    const uint64_t Digest = SpacewarCore::StarSystemGenerator::ComputeSystemDigest(ActiveSystem);
    UE_LOG(LogSpacewar, Log, TEXT("Activated star system '%s' (%d planets, digest=0x%016llx)"),
        UTF8_TO_TCHAR(ActiveSystem.name.c_str()),
        static_cast<int32>(ActiveSystem.planets.size()),
        static_cast<unsigned long long>(Digest));
}

void USpacewarUniverseSubsystem::SetActiveGalaxyConfig(const SpacewarCore::GalaxyConfig& NewConfig)
{
    if (StreamingManager.IsValid())
    {
        StreamingManager->CancelAllPending();
        StreamingManager.Reset();
    }

    ActiveGalaxyConfig = NewConfig;
    ActiveArchive.playerGalaxyId = NewConfig.galaxyId.value;
    SpacewarCore::StreamingConfig StreamCfg;
    StreamingManager = MakeUnique<SpacewarCore::SpatialStreamingManager>(ActiveGalaxyConfig, StreamCfg);

    UE_LOG(LogSpacewar, Log, TEXT("Switched active galaxy config -> GalaxyID=%llu"),
        static_cast<unsigned long long>(ActiveGalaxyConfig.galaxyId.value));
}

FString USpacewarUniverseSubsystem::GetActiveSystemName() const
{
    return UTF8_TO_TCHAR(ActiveSystem.name.c_str());
}

FString USpacewarUniverseSubsystem::GetActiveSystemDigestHex() const
{
    const uint64_t Digest = SpacewarCore::StarSystemGenerator::ComputeSystemDigest(ActiveSystem);
    return FString::Printf(TEXT("0x%016llx"), static_cast<unsigned long long>(Digest));
}

int32 USpacewarUniverseSubsystem::GetActivePlanetCount() const
{
    return static_cast<int32>(ActiveSystem.planets.size());
}

void USpacewarUniverseSubsystem::RecordBeaconActivated()
{
    ActiveSystem.beaconActivated = true;
    SpacewarCore::EntityDelta Delta;
    Delta.entityUid = ActiveSystem.uid;
    Delta.kind = SpacewarCore::EntityDeltaKind::BeaconActivated;
    Delta.numericValue = 1.0;
    Delta.payload = "Activated via UE5 Subsystem";
    ActiveArchive.entityDeltas.push_back(Delta);
}

FString USpacewarUniverseSubsystem::ExportActiveSaveArchive(int32 SpareParts) const
{
    SpacewarCore::FlightState DummyFlight;
    SpacewarCore::ShipSystemsManager DummyShip;
    SpacewarCore::SaveArchive Snapshot = SpacewarCore::PersistenceManager::CaptureState(
        ActiveSystem, DummyFlight, DummyShip, SpareParts);
    Snapshot.entityDeltas = ActiveArchive.entityDeltas;
    Snapshot.discoveries = ActiveArchive.discoveries;
    Snapshot.missionFlags = ActiveArchive.missionFlags;
    return UTF8_TO_TCHAR(SpacewarCore::PersistenceManager::SerializeToString(Snapshot).c_str());
}
