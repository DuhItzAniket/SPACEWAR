// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// These check what a player would notice: it moves, it falls, it can be lost, and fights are fair.

#include "TestHarness.h"
#include "SpacewarCore/SiteSimulation.h"

#include <algorithm>
#include <cmath>

using namespace SpacewarCore;

namespace
{
SiteConfig Quiet()
{
    SiteConfig c;
    c.maxRaiders = 0;
    c.ringRocks = 0;
    c.clusterRocks = 0;
    return c;
}
SiteConfig EmptySpace()
{
    SiteConfig c = Quiet();
    c.plumb.positionMeters = {1e12, 0.0, 0.0};
    c.playerStart = {};
    c.playerStartVelocity = {};
    return c;
}
void Run(SiteSimulation& sim, double seconds, const PilotCommand& cmd = {})
{
    const int steps = static_cast<int>(std::lround(seconds / SiteSimulation::kStepSeconds));
    for (int i = 0; i < steps; ++i) { sim.StepOnce(cmd); }
}
double Energy(const SiteSimulation& sim)
{
    const RigidState& b = sim.Player().body;
    return 0.5 * b.velocityMps.LengthSquared() - sim.Config().plumb.muM3PerS2 / (b.positionMeters - sim.Config().plumb.positionMeters).Length();
}
} // namespace

SW_TEST(SiteSimulation, FullThrottleCoversTheExpectedDistance)
{
    SiteSimulation sim(EmptySpace());
    PilotCommand cmd;
    cmd.thrust.x = 1.0;
    Run(sim, 10.0, cmd);
    SW_EXPECT_NEAR(sim.Player().body.positionMeters.x, 0.5 * 35.0 * 100.0, 5.0);
    SW_EXPECT_NEAR(sim.Player().body.velocityMps.x, 350.0, 0.5);
}

SW_TEST(SiteSimulation, HandsOffCoastsForeverEvenWithAssist)
{
    SiteConfig c = EmptySpace();
    c.playerStartVelocity = {120.0, 40.0, -15.0};
    SiteSimulation sim(c);
    Run(sim, 60.0);
    SW_EXPECT_NEAR((sim.Player().body.velocityMps - c.playerStartVelocity).Length(), 0.0, 1e-6);
}

SW_TEST(SiteSimulation, CanFlyToAStationEighteenKilometresAway)
{
    SiteSimulation sim(EmptySpace());
    const double goal = 18000.0;
    double t = 0.0;
    while (t < 120.0)
    {
        const RigidState& b = sim.Player().body;
        const double left = goal - b.positionMeters.x;
        PilotCommand cmd;
        const double stopping = b.velocityMps.x * b.velocityMps.x / (2.0 * 28.0);
        if (left > stopping + 60.0) { cmd.thrust.x = 1.0; } else { cmd.bBrake = true; }
        sim.StepOnce(cmd);
        t += SiteSimulation::kStepSeconds;
        if (std::abs(left) < 250.0 && b.velocityMps.Length() < 5.0) { break; }
    }
    SW_EXPECT_TRUE(t < 75.0);
}

SW_TEST(SiteSimulation, NinetyDegreeTurnIsResponsive)
{
    SiteSimulation sim(EmptySpace());
    PilotCommand cmd;
    cmd.yawRight = 1.0;
    double t = 0.0;
    while (sim.Player().body.orientation.Forward().x > 0.0 && t < 10.0) { sim.StepOnce(cmd); t += SiteSimulation::kStepSeconds; }
    SW_EXPECT_TRUE(t > 1.5 && t < 3.0);
    SW_EXPECT_TRUE(sim.Player().body.orientation.Forward().y > 0.9); // right is right
}

SW_TEST(SiteSimulation, PitchAndRollGoTheRightWay)
{
    SiteSimulation up(EmptySpace());
    PilotCommand cmd;
    cmd.pitchUp = 1.0;
    Run(up, 0.8, cmd);
    SW_EXPECT_TRUE(up.Player().body.orientation.Forward().z > 0.1);
    SiteSimulation roll(EmptySpace());
    cmd = {};
    cmd.rollRight = 1.0;
    Run(roll, 0.5, cmd);
    SW_EXPECT_TRUE(roll.Player().body.orientation.Right().z < -0.1); // right wing drops
}

SW_TEST(SiteSimulation, AssistRemovesSkidWhileThrusting)
{
    SiteConfig c = EmptySpace();
    c.playerStartVelocity = {0.0, 100.0, 0.0};
    PilotCommand cmd;
    cmd.thrust.x = 1.0;
    SiteSimulation with(c);
    Run(with, 9.0, cmd);
    SW_EXPECT_TRUE(std::abs(with.Player().body.velocityMps.y) < 2.0);
    cmd.bAssist = false;
    SiteSimulation without(c);
    Run(without, 9.0, cmd);
    SW_EXPECT_NEAR(without.Player().body.velocityMps.y, 100.0, 1e-6);
}

SW_TEST(SiteSimulation, CircularOrbitStaysClosedAndKeepsItsEnergy)
{
    SiteConfig c = Quiet();
    c.playerStart = {4000.0, 0.0, 0.0};
    c.playerStartVelocity = {0.0, 300.0, 0.0};
    SiteSimulation sim(c);
    const double e0 = Energy(sim);
    double nearest = 1e9;
    double farthest = 0.0;
    for (int i = 0; i < 120 * 84 * 5; ++i) // five orbits
    {
        sim.StepOnce({});
        const double r = sim.Player().body.positionMeters.Length();
        nearest = std::min(nearest, r);
        farthest = std::max(farthest, r);
    }
    SW_EXPECT_TRUE(nearest > 3990.0 && farthest < 4010.0);
    SW_EXPECT_NEAR(Energy(sim) / e0, 1.0, 1e-4);
}

SW_TEST(SiteSimulation, BurningAtClosestApproachFlingsTheShipOutFaster)
{
    auto exitSpeed = [](bool burn) {
        SiteConfig c = Quiet();
        c.playerStart = {-9000.0, 2600.0, 0.0};
        c.playerStartVelocity = {135.0, 80.0, 0.0}; // passes about 1.8 km from the centre
        SiteSimulation sim(c);
        double burned = 0.0;
        double previous = 1e9;
        bool passed = false;
        for (int i = 0; i < 120 * 200; ++i)
        {
            const double r = sim.Player().body.positionMeters.Length();
            passed = passed || r > previous;
            previous = r;
            PilotCommand cmd;
            if (burn && passed && burned < 110.0)
            {
                Craft& ship = sim.MutablePlayer();
                const Vec3d v = ship.body.velocityMps.Normalized();
                const Vec3d axis = Vec3d{1.0, 0.0, 0.0}.Cross(v);
                ship.body.orientation = Quatd::FromAxisAngle(axis, std::atan2(axis.Length(), v.x));
                cmd.thrust.x = 1.0;
                burned += 35.0 * SiteSimulation::kStepSeconds;
            }
            sim.StepOnce(cmd);
            if (sim.Player().state != CraftState::Flying) { return -1.0; }
            if (passed && r > 9000.0) { return sim.Player().body.velocityMps.Length(); }
        }
        return 0.0;
    };
    const double coast = exitSpeed(false);
    const double burn = exitSpeed(true);
    SW_EXPECT_TRUE(coast > 100.0);
    SW_EXPECT_TRUE(burn > coast + 180.0); // a 110 m/s burn buys far more than 110 m/s
}

SW_TEST(SiteSimulation, ThePlumbCanDestroyYouAndYouRestart)
{
    SiteConfig c = Quiet();
    c.playerStart = {2500.0, 0.0, 0.0};
    c.playerStartVelocity = {};
    SiteSimulation sim(c);
    Run(sim, 12.0);
    SW_EXPECT_EQ(sim.PlayerLosses(), 1);
    c.playerStart = {20000.0, 0.0, 0.0};
    SiteSimulation again(c);
    again.MutablePlayer().body.positionMeters = {700.0, 0.0, 0.0};
    Run(again, 1.0);
    SW_EXPECT_TRUE(again.Player().state == CraftState::Destroyed);
    Run(again, 7.0);
    SW_EXPECT_TRUE(again.Player().state == CraftState::Flying);
    SW_EXPECT_NEAR(again.Player().hull, 100.0, 1e-9);
}

SW_TEST(SiteSimulation, IdlePlayerSurvivesTheFirstMinuteButNotForever)
{
    SiteSimulation sim{SiteConfig{}};
    Run(sim, 60.0);
    SW_EXPECT_EQ(sim.PlayerLosses(), 0);
    Run(sim, 240.0);
    SW_EXPECT_TRUE(sim.PlayerLosses() >= 1);
}

SW_TEST(SiteSimulation, RaiderNeverFiresSideways)
{
    SiteSimulation sim{SiteConfig{}};
    int shots = 0;
    for (int i = 0; i < 120 * 150; ++i)
    {
        sim.StepOnce({});
        for (const SiteEvent& e : sim.TakeEvents())
        {
            if (e.kind != SiteEventKind::ShotFired || e.craftId == SiteSimulation::kPlayerId) { continue; }
            ++shots;
            for (const Raider& r : sim.Raiders())
            {
                if (r.craft.id == e.craftId)
                {
                    const Vec3d to = (sim.Player().body.positionMeters - r.craft.body.positionMeters).Normalized();
                    SW_EXPECT_TRUE(r.craft.body.orientation.Forward().Dot(to) > 0.5);
                }
            }
        }
    }
    SW_EXPECT_TRUE(shots >= 8);
}

SW_TEST(SiteSimulation, APlayerWhoFightsBackWins)
{
    SiteSimulation sim{SiteConfig{}};
    for (int i = 0; i < 120 * 180 && sim.RaidersDestroyed() == 0; ++i)
    {
        PilotCommand cmd;
        if (const Raider* r = sim.NearestRaider())
        {
            Vec3d aim;
            double t = 0.0;
            const RigidState& b = sim.Player().body;
            sim.SolveAim(b.positionMeters, b.velocityMps, r->craft.body.positionMeters, r->craft.body.velocityMps, SiteSimulation::kPlayerShotSpeed, aim, t);
            const Vec3d local = b.orientation.Conjugate().Rotate(aim);
            cmd.yawRight = std::atan2(local.y, local.x) * 2.5;
            cmd.pitchUp = std::atan2(local.z, std::hypot(local.x, local.y)) * 2.5;
            cmd.bFire = local.x > 0.985 && t < 3.0;
        }
        sim.StepOnce(cmd);
    }
    SW_EXPECT_EQ(sim.PlayerLosses(), 0);
    SW_EXPECT_TRUE(sim.RaidersDestroyed() >= 1);
}

SW_TEST(SiteSimulation, ShotsBendAroundThePlumb)
{
    SiteSimulation sim(Quiet());
    const std::vector<Vec3d> path = sim.PredictCoast({-4000.0, 1500.0, 0.0}, {800.0, 0.0, 0.0}, 10.0, 50);
    const Vec3d end = (path.back() - path[path.size() - 2]).Normalized();
    const double degrees = std::acos(std::clamp(end.x, -1.0, 1.0)) * 180.0 / kPi;
    SW_EXPECT_TRUE(degrees > 30.0 && degrees < 60.0);
}

SW_TEST(SiteSimulation, FrameRateDoesNotChangeTheFlight)
{
    PilotCommand cmd;
    cmd.thrust.x = 1.0;
    cmd.yawRight = 0.4;
    auto fly = [&cmd](double frame) {
        SiteSimulation sim(Quiet());
        const int frames = static_cast<int>(std::lround(12.0 / frame));
        for (int i = 0; i < frames; ++i) { sim.Advance(frame, cmd); }
        return sim.Player().body.positionMeters;
    };
    SW_EXPECT_TRUE((fly(1.0 / 30.0) - fly(1.0 / 144.0)).Length() < 6.0);
}

SW_TEST(SiteSimulation, RocksStopShipsAndShots)
{
    SiteConfig c = EmptySpace();
    c.playerStartVelocity = {40.0, 0.0, 0.0};
    SiteSimulation ram(c);
    ram.AddRock({400.0, 0.0, 0.0}, 60.0);
    double deepest = 1e9;
    for (int i = 0; i < 120 * 15; ++i)
    {
        ram.StepOnce({});
        deepest = std::min(deepest, 400.0 - ram.Player().body.positionMeters.x);
    }
    SW_EXPECT_TRUE(deepest > 60.0 + 9.0 + 33.0);      // the nose never enters the rock
    SW_EXPECT_TRUE(ram.Player().body.velocityMps.x < 0.0);
    SW_EXPECT_TRUE(ram.Player().shield < 60.0);

    SiteSimulation shoot(EmptySpace());
    shoot.AddRock({600.0, 0.0, 0.0}, 120.0);
    PilotCommand fire;
    fire.bFire = true;
    bool struck = false;
    for (int i = 0; i < 240; ++i)
    {
        shoot.StepOnce(fire);
        for (const SiteEvent& e : shoot.TakeEvents()) { struck = struck || e.kind == SiteEventKind::RockHit; }
        for (const Shot& shot : shoot.Shots()) { SW_EXPECT_TRUE((shot.positionMeters - Vec3d{600.0, 0.0, 0.0}).Length() > 119.0); }
    }
    SW_EXPECT_TRUE(struck);
}

SW_TEST(SiteSimulation, TurboOnAnEmptyChargeDoesNotStutter)
{
    for (const double frame : {1.0 / 60.0, 1.0 / 90.0, 1.0 / 144.0})
    {
        SiteSimulation sim(EmptySpace());
        PilotCommand cmd;
        cmd.thrust.x = 1.0;
        cmd.bBoost = true;
        int starts = 0;
        bool before = false;
        for (double t = 0.0; t < 14.5; t += frame)
        {
            sim.Advance(frame, cmd);
            starts += sim.Player().bBoosting && !before ? 1 : 0;
            before = sim.Player().bBoosting;
        }
        SW_EXPECT_EQ(starts, 2); // once at the start and once after a full recharge
        cmd.bBoost = false;
        sim.Advance(0.1, cmd);
        cmd.bBoost = true;
        sim.Advance(0.1, cmd);
        SW_EXPECT_TRUE(sim.Player().bBoosting || sim.Player().boostCharge < 0.05); // a fresh press works at any charge
    }
}

SW_TEST(SiteSimulation, WalkingAroundTheShipIsSafe)
{
    // The seat is empty and the ship holds itself still, as the pawn asks for.
    for (uint32_t seed = 1; seed <= 4; ++seed)
    {
        SiteConfig c;
        c.seed = seed;
        SiteSimulation sim(c);
        PilotCommand cmd;
        cmd.bHelmEmpty = true;
        cmd.bBrake = true;
        Run(sim, 240.0, cmd);
        SW_EXPECT_EQ(sim.PlayerLosses(), 0);
        SW_EXPECT_TRUE(sim.Raiders().empty());
        SW_EXPECT_NEAR(sim.Player().hull, 100.0, 1e-9);
    }
}

SW_TEST(SiteSimulation, ABeginnerWhoOnlyPushesForwardLives)
{
    // The heading the game starts with: toward the planet, past the Plumb.
    for (uint32_t seed = 1; seed <= 4; ++seed)
    {
        SiteConfig c;
        c.seed = seed;
        c.maxRaiders = 0;
        c.playerStartOrientation = Quatd{0.9270, 0.0614, 0.1743, -0.3265}.Normalized();
        SW_EXPECT_TRUE(c.playerStartOrientation.Forward().Dot(c.planet.centreMeters.Normalized()) > 0.999);
        SiteSimulation sim(c);
        PilotCommand cmd;
        cmd.thrust.x = 1.0;
        Run(sim, 60.0, cmd);
        SW_EXPECT_EQ(sim.PlayerLosses(), 0);
        SW_EXPECT_NEAR(sim.Player().hull, 100.0, 1e-9);
    }
}

SW_TEST(SiteSimulation, NothingLiesOnTheWayAfterARestart)
{
    SiteConfig c;
    c.maxRaiders = 0;
    for (uint32_t seed = 1; seed <= 6; ++seed)
    {
        c.seed = seed;
        SiteSimulation sim(c);
        for (int life = 0; life < 3; ++life)
        {
            sim.RestartPlayer();
            sim.TakeEvents();
            Run(sim, 35.0);
            for (const SiteEvent& e : sim.TakeEvents()) { SW_EXPECT_TRUE(e.kind != SiteEventKind::Collision); }
        }
    }
}

SW_TEST(SiteSimulation, TheTargetIsTheOneInFrontAndStays)
{
    SiteConfig c = EmptySpace();
    SiteSimulation sim(c);
    const uint32_t front = sim.SpawnRaider({1500.0, 0.0, 0.0}, {}).craft.id;
    sim.SpawnRaider({-900.0, 0.0, 0.0}, {});
    sim.StepOnce({});
    SW_EXPECT_TRUE(sim.TargetRaider() && sim.TargetRaider()->craft.id == front);
}

SW_TEST(SiteSimulation, AViewOfALossAtThePlumbStaysOutside)
{
    SiteConfig c = Quiet();
    c.playerStart = {2200.0, 0.0, 0.0};
    c.playerStartVelocity = {};
    SiteSimulation sim(c);
    bool lost = false;
    for (int i = 0; i < 120 * 20 && !(lost && sim.Player().state == CraftState::Flying); ++i)
    {
        sim.StepOnce({});
        lost = lost || sim.Player().state == CraftState::Destroyed;
        SW_EXPECT_TRUE(sim.Player().body.positionMeters.Length() > 500.0);
    }
    SW_EXPECT_TRUE(lost);
}
