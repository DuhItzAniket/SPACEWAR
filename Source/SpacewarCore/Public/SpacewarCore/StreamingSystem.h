// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/UniverseTypes.h"

#include <atomic>
#include <cstdint>
#include <list>
#include <memory>
#include <unordered_map>
#include <vector>

namespace SpacewarCore
{

// 5-tier representation LOD hierarchy (Part 6).
enum class RepresentationLevel : uint32_t
{
    Level1_GalaxyMap = 1,
    Level2_StarSystemCelestial = 2,
    Level3_LocalNavigation = 3,
    Level4_DetailedInteraction = 4,
    Level5_ShipInterior = 5
};

// 4-tier simulation frequency classes (Part 17).
enum class SimulationClass : uint32_t
{
    ClassA_Active = 0,
    ClassB_Nearby = 1,
    ClassC_Distant = 2,
    ClassD_Unobserved = 3
};

struct CancellationToken
{
    std::shared_ptr<std::atomic<bool>> cancelled = std::make_shared<std::atomic<bool>>(false);

    void Cancel() const { cancelled->store(true, std::memory_order_release); }
    bool IsCancelled() const { return cancelled->load(std::memory_order_acquire); }
};

struct StreamingConfig
{
    double cellSizeLy = kDefaultSectorSizeLy;
    int32_t loadRadiusCells = 1;
    // Must exceed loadRadiusCells to prevent load/unload thrashing at boundaries.
    int32_t unloadRadiusCells = 2;
    double lookaheadTimeSec = 10.0;
    double lookaheadMinSpeedLyPerSec = 0.05;
    size_t maxCachedSectors = 64;
};

struct StreamingTelemetry
{
    size_t loadedCells = 0;
    size_t cachedCells = 0;
    size_t activeCelestialObjects = 0;
    double lastGenTimeUs = 0.0;
    uint64_t cacheHits = 0;
    uint64_t cacheMisses = 0;
    size_t pendingAsyncTasks = 0;
    uint64_t cancelledStaleTasks = 0;
    size_t estimatedMemoryBytes = 0;
};

struct PendingSectorTask
{
    SectorGridIndex index{};
    CancellationToken token{};
};

struct SectorIndexHash
{
    size_t operator()(const SectorGridIndex& idx) const;
};

// Deterministic sector streaming manager with hysteresis, velocity-biased
// lookahead preloading, cancellable async task tracking, and bounded LRU cache.
// Pure C++ data layer: zero UObject manipulation inside worker generation paths.
class SPACEWARCORE_API SpatialStreamingManager
{
public:
    SpatialStreamingManager(const GalaxyConfig& galaxyConfig, const StreamingConfig& streamingConfig);

    // Plans load/unload/lookahead cell transitions based on player position and velocity.
    // Returns newly queued async task descriptors (each carrying a CancellationToken).
    std::vector<PendingSectorTask> UpdateFocus(const GalaxyCoordLy& positionLy, const Vec3d& velocityLyPerSec);

    // Commits a worker-thread-generated SectorSummary if its token has NOT been cancelled.
    // Returns false and increments cancelledStaleTasks if stale.
    bool CommitAsyncResult(const SectorSummary& summary, const CancellationToken& token);

    // Synchronously fetches or generates a sector (updating LRU cache and telemetry).
    const SectorSummary& GetOrLoadSectorSync(const SectorGridIndex& index);

    bool IsSectorLoaded(const SectorGridIndex& index) const;
    bool IsSectorCached(const SectorGridIndex& index) const;
    void CancelAllPending();

    static RepresentationLevel ClassifyRepresentationLevel(double distanceMeters, bool insideShipInterior);
    static SimulationClass ClassifySimulationClass(double distanceMeters);

    const StreamingTelemetry& GetTelemetry() const { return telemetry_; }
    const StreamingConfig& GetConfig() const { return streamingConfig_; }

private:
    void TouchLRU(const SectorGridIndex& index);
    void EvictCacheIfNeeded();
    void RefreshMemoryAndCounts();

    GalaxyConfig galaxyConfig_;
    StreamingConfig streamingConfig_;
    StreamingTelemetry telemetry_{};

    std::unordered_map<SectorGridIndex, SectorSummary, SectorIndexHash> loadedSectors_;
    std::unordered_map<SectorGridIndex, SectorSummary, SectorIndexHash> lruCache_;
    std::list<SectorGridIndex> lruOrder_;
    std::unordered_map<SectorGridIndex, CancellationToken, SectorIndexHash> pendingTasks_;
};

} // namespace SpacewarCore
