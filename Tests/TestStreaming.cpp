// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarCore/UniverseGenerator.h"

using namespace SpacewarCore;

SW_TEST(Streaming, HysteresisPreventsBoundaryThrashing)
{
    GalaxyConfig gCfg;
    StreamingConfig sCfg;
    sCfg.cellSizeLy = 50.0;
    sCfg.loadRadiusCells = 1;
    sCfg.unloadRadiusCells = 2;

    SpatialStreamingManager mgr(gCfg, sCfg);
    const auto tasks = mgr.UpdateFocus({{25.0, 25.0, 25.0}}, {0.0, 0.0, 0.0});
    SW_EXPECT_EQ(tasks.size(), 27ULL);

    for (const auto& t : tasks)
    {
        const SectorSummary sec = SectorGenerator::GenerateSector(gCfg, t.index);
        SW_EXPECT_TRUE(mgr.CommitAsyncResult(sec, t.token));
    }
    SW_EXPECT_EQ(mgr.GetTelemetry().loadedCells, 27ULL);

    // Move just across boundary into sector (1,0,0).
    // Sector (-1,0,0) is distance 2 == unloadRadiusCells, so hysteresis keeps it loaded!
    (void)mgr.UpdateFocus({{52.0, 25.0, 25.0}}, {0.0, 0.0, 0.0});
    SW_EXPECT_TRUE(mgr.IsSectorLoaded({-1, 0, 0}));

    // Move far away: old sector unloads into LRU cache.
    (void)mgr.UpdateFocus({{400.0, 25.0, 25.0}}, {0.0, 0.0, 0.0});
    SW_EXPECT_FALSE(mgr.IsSectorLoaded({-1, 0, 0}));
    SW_EXPECT_TRUE(mgr.IsSectorCached({-1, 0, 0}));
}

SW_TEST(Streaming, LookaheadAndStaleTaskCancellation)
{
    GalaxyConfig gCfg;
    StreamingConfig sCfg;
    sCfg.cellSizeLy = 50.0;
    sCfg.loadRadiusCells = 0;
    sCfg.unloadRadiusCells = 1;
    sCfg.lookaheadTimeSec = 10.0;

    SpatialStreamingManager mgr(gCfg, sCfg);
    // Moving quickly along +X should queue both (0,0,0) and lookahead (3,0,0).
    const auto tasks = mgr.UpdateFocus({{10.0, 10.0, 10.0}}, {15.0, 0.0, 0.0});
    SW_EXPECT_TRUE(tasks.size() == 2ULL);

    // Player immediately reverses direction before async worker completes.
    (void)mgr.UpdateFocus({{10.0, 10.0, 10.0}}, {-15.0, 0.0, 0.0});
    bool cancelledObserved = false;
    for (const auto& t : tasks)
    {
        if (t.index == SectorGridIndex{3, 0, 0})
        {
            SW_EXPECT_TRUE(t.token.IsCancelled());
            const SectorSummary stale = SectorGenerator::GenerateSector(gCfg, t.index);
            SW_EXPECT_FALSE(mgr.CommitAsyncResult(stale, t.token));
            SW_EXPECT_FALSE(mgr.IsSectorLoaded(t.index));
            cancelledObserved = true;
        }
    }
    SW_EXPECT_TRUE(cancelledObserved);
    SW_EXPECT_TRUE(mgr.GetTelemetry().cancelledStaleTasks >= 1ULL);
}
