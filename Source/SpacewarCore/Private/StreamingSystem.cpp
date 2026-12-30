// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/UniverseGenerator.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_set>

namespace SpacewarCore
{

size_t SectorIndexHash::operator()(const SectorGridIndex& idx) const
{
    uint64_t h = SplitMix64(static_cast<uint64_t>(static_cast<int64_t>(idx.x)));
    h = SplitMix64(h ^ (static_cast<uint64_t>(static_cast<int64_t>(idx.y)) * 0x9e3779b97f4a7c15ULL));
    h = SplitMix64(h ^ (static_cast<uint64_t>(static_cast<int64_t>(idx.z)) * 0x94d049bb133111ebULL));
    return static_cast<size_t>(h);
}

SpatialStreamingManager::SpatialStreamingManager(const GalaxyConfig& galaxyConfig, const StreamingConfig& streamingConfig)
    : galaxyConfig_(galaxyConfig), streamingConfig_(streamingConfig)
{
    if (streamingConfig_.unloadRadiusCells <= streamingConfig_.loadRadiusCells)
    {
        streamingConfig_.unloadRadiusCells = streamingConfig_.loadRadiusCells + 1;
    }
    if (streamingConfig_.maxCachedSectors < 1)
    {
        streamingConfig_.maxCachedSectors = 1;
    }
}

std::vector<PendingSectorTask> SpatialStreamingManager::UpdateFocus(const GalaxyCoordLy& positionLy, const Vec3d& velocityLyPerSec)
{
    const SectorGridIndex center = GalaxyCoordToSectorIndex(positionLy, streamingConfig_.cellSizeLy);
    std::unordered_set<SectorGridIndex, SectorIndexHash> desiredLoadSet;

    for (const auto& idx : GetNeighboringSectors(center, streamingConfig_.loadRadiusCells))
    {
        desiredLoadSet.insert(idx);
    }

    // Velocity-biased lookahead preloading along travel vector.
    const double speed = velocityLyPerSec.Length();
    if (speed >= streamingConfig_.lookaheadMinSpeedLyPerSec)
    {
        const GalaxyCoordLy predictedPos{positionLy.value + velocityLyPerSec * streamingConfig_.lookaheadTimeSec};
        const SectorGridIndex predictedIdx = GalaxyCoordToSectorIndex(predictedPos, streamingConfig_.cellSizeLy);
        if (!(predictedIdx == center))
        {
            desiredLoadSet.insert(predictedIdx);
        }
    }

    auto withinUnloadRadius = [&](const SectorGridIndex& idx) {
        const int32_t dx = std::abs(idx.x - center.x);
        const int32_t dy = std::abs(idx.y - center.y);
        const int32_t dz = std::abs(idx.z - center.z);
        return dx <= streamingConfig_.unloadRadiusCells &&
               dy <= streamingConfig_.unloadRadiusCells &&
               dz <= streamingConfig_.unloadRadiusCells;
    };

    // Unload sectors beyond unloadRadiusCells (hysteresis prevents thrashing).
    for (auto it = loadedSectors_.begin(); it != loadedSectors_.end();)
    {
        if (!withinUnloadRadius(it->first) && desiredLoadSet.find(it->first) == desiredLoadSet.end())
        {
            lruCache_[it->first] = std::move(it->second);
            TouchLRU(it->first);
            it = loadedSectors_.erase(it);
        }
        else
        {
            ++it;
        }
    }
    EvictCacheIfNeeded();

    // Cancel stale pending async tasks outside desiredLoadSet.
    for (auto it = pendingTasks_.begin(); it != pendingTasks_.end();)
    {
        if (desiredLoadSet.find(it->first) == desiredLoadSet.end())
        {
            it->second.Cancel();
            ++telemetry_.cancelledStaleTasks;
            it = pendingTasks_.erase(it);
        }
        else
        {
            ++it;
        }
    }

    std::vector<PendingSectorTask> newTasks;
    for (const auto& idx : desiredLoadSet)
    {
        if (loadedSectors_.find(idx) != loadedSectors_.end())
        {
            continue;
        }

        // Fast-path promotion from LRU cache.
        auto cacheIt = lruCache_.find(idx);
        if (cacheIt != lruCache_.end())
        {
            ++telemetry_.cacheHits;
            loadedSectors_[idx] = std::move(cacheIt->second);
            lruCache_.erase(cacheIt);
            lruOrder_.remove(idx);
            continue;
        }

        if (pendingTasks_.find(idx) == pendingTasks_.end())
        {
            ++telemetry_.cacheMisses;
            PendingSectorTask task;
            task.index = idx;
            task.token = CancellationToken{};
            pendingTasks_[idx] = task.token;
            newTasks.push_back(task);
        }
    }

    RefreshMemoryAndCounts();
    return newTasks;
}

bool SpatialStreamingManager::CommitAsyncResult(const SectorSummary& summary, const CancellationToken& token)
{
    if (token.IsCancelled())
    {
        ++telemetry_.cancelledStaleTasks;
        return false;
    }

    auto pendingIt = pendingTasks_.find(summary.index);
    if (pendingIt == pendingTasks_.end())
    {
        // Task is no longer wanted (player departed before worker finished).
        ++telemetry_.cancelledStaleTasks;
        return false;
    }

    if (pendingIt->second.cancelled.get() != token.cancelled.get() || pendingIt->second.IsCancelled())
    {
        ++telemetry_.cancelledStaleTasks;
        return false;
    }

    loadedSectors_[summary.index] = summary;
    pendingTasks_.erase(pendingIt);
    RefreshMemoryAndCounts();
    return true;
}

const SectorSummary& SpatialStreamingManager::GetOrLoadSectorSync(const SectorGridIndex& index)
{
    auto loadedIt = loadedSectors_.find(index);
    if (loadedIt != loadedSectors_.end())
    {
        ++telemetry_.cacheHits;
        return loadedIt->second;
    }

    auto cacheIt = lruCache_.find(index);
    if (cacheIt != lruCache_.end())
    {
        ++telemetry_.cacheHits;
        loadedSectors_[index] = std::move(cacheIt->second);
        lruCache_.erase(cacheIt);
        lruOrder_.remove(index);
        RefreshMemoryAndCounts();
        return loadedSectors_.at(index);
    }

    ++telemetry_.cacheMisses;
    const auto t0 = std::chrono::steady_clock::now();
    SectorSummary generated = SectorGenerator::GenerateSector(galaxyConfig_, index);
    const auto t1 = std::chrono::steady_clock::now();
    telemetry_.lastGenTimeUs = std::chrono::duration<double, std::micro>(t1 - t0).count();

    auto [it, inserted] = loadedSectors_.emplace(index, std::move(generated));
    pendingTasks_.erase(index);
    RefreshMemoryAndCounts();
    return it->second;
}

bool SpatialStreamingManager::IsSectorLoaded(const SectorGridIndex& index) const
{
    return loadedSectors_.find(index) != loadedSectors_.end();
}

bool SpatialStreamingManager::IsSectorCached(const SectorGridIndex& index) const
{
    return lruCache_.find(index) != lruCache_.end();
}

void SpatialStreamingManager::CancelAllPending()
{
    for (auto& [idx, token] : pendingTasks_)
    {
        token.Cancel();
        ++telemetry_.cancelledStaleTasks;
    }
    pendingTasks_.clear();
    RefreshMemoryAndCounts();
}

RepresentationLevel SpatialStreamingManager::ClassifyRepresentationLevel(double distanceMeters, bool insideShipInterior)
{
    if (insideShipInterior)
    {
        return RepresentationLevel::Level5_ShipInterior;
    }
    if (distanceMeters < 2.5e4)
    {
        return RepresentationLevel::Level4_DetailedInteraction;
    }
    if (distanceMeters < 5.0e7)
    {
        return RepresentationLevel::Level3_LocalNavigation;
    }
    if (distanceMeters < 5.0e13)
    {
        return RepresentationLevel::Level2_StarSystemCelestial;
    }
    return RepresentationLevel::Level1_GalaxyMap;
}

SimulationClass SpatialStreamingManager::ClassifySimulationClass(double distanceMeters)
{
    if (distanceMeters < 1.0e5)
    {
        return SimulationClass::ClassA_Active;
    }
    if (distanceMeters < 1.0e8)
    {
        return SimulationClass::ClassB_Nearby;
    }
    if (distanceMeters < 5.0e13)
    {
        return SimulationClass::ClassC_Distant;
    }
    return SimulationClass::ClassD_Unobserved;
}

void SpatialStreamingManager::TouchLRU(const SectorGridIndex& index)
{
    lruOrder_.remove(index);
    lruOrder_.push_front(index);
}

void SpatialStreamingManager::EvictCacheIfNeeded()
{
    while (lruCache_.size() > streamingConfig_.maxCachedSectors && !lruOrder_.empty())
    {
        const SectorGridIndex oldest = lruOrder_.back();
        lruOrder_.pop_back();
        lruCache_.erase(oldest);
    }
}

void SpatialStreamingManager::RefreshMemoryAndCounts()
{
    telemetry_.loadedCells = loadedSectors_.size();
    telemetry_.cachedCells = lruCache_.size();
    telemetry_.pendingAsyncTasks = pendingTasks_.size();

    size_t objects = 0;
    size_t bytes = 0;
    for (const auto& [idx, sec] : loadedSectors_)
    {
        objects += sec.systems.size();
        bytes += sizeof(SectorSummary) + sec.systems.size() * sizeof(StarSystemStub);
    }
    for (const auto& [idx, sec] : lruCache_)
    {
        bytes += sizeof(SectorSummary) + sec.systems.size() * sizeof(StarSystemStub);
    }
    telemetry_.activeCelestialObjects = objects;
    telemetry_.estimatedMemoryBytes = bytes;
}

} // namespace SpacewarCore
