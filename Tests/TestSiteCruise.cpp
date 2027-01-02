// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// The planet is really there: you can reach it, go around it and come back.

#include "TestHarness.h"
#include "SpacewarCore/SiteSimulation.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace SpacewarCore;

namespace
{
constexpr double kDt = SiteSimulation::kStepSeconds;
const Vec3d kZ{0.0, 0.0, 1.0};

struct Dice
{
    uint32_t state;
    double Next()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<double>(state) / 4294967296.0;
    }
    double Signed() { return Next() * 2.0 - 1.0; }
    Vec3d Unit()
    {
        const double z = Signed();
        const double a = Next() * kTwoPi;
        const double r = std::sqrt(1.0 - z * z);
        return {r * std::cos(a), r * std::sin(a), z};
    }
};

// Nose along "forward", top of the ship toward "up".
Quatd Look(const Vec3d& forward, const Vec3d& up)
{
    const Vec3d f = forward.Normalized();
    const Vec3d side = Vec3d{1.0, 0.0, 0.0}.Cross(f);
    Quatd q = side.Length() > 1e-9 ? Quatd::FromAxisAngle(side, std::acos(std::clamp(f.x, -1.0, 1.0)))
                                   : (f.x > 0.0 ? Quatd::Identity() : Quatd::FromAxisAngle(kZ, kPi));
    const double roll = std::atan2(f.Dot(q.Up().Cross(up)), q.Up().Dot(up));
    return (Quatd::FromAxisAngle(f, roll) * q).Normalized();
}

SiteConfig Calm()
{
    SiteConfig c;
    c.maxRaiders = 0;
    return c;
}
SiteConfig NoRocks()
{
    SiteConfig c = Calm();
    c.ringRocks = 0;
    c.clusterRocks = 0;
    return c;
}
// Over the planet, with the nose this far below the horizon.
SiteConfig Above(double altitude, double noseDownRad, const Vec3d& up = kZ)
{
    SiteConfig c = NoRocks();
    const Vec3d level = (std::abs(up.x) < 0.9 ? up.Cross({1.0, 0.0, 0.0}) : up.Cross({0.0, 1.0, 0.0})).Normalized();
    c.playerStart = c.planet.centreMeters + up * (c.planet.radiusMeters + altitude);
    c.playerStartVelocity = {};
    c.playerStartOrientation = Look(level * std::cos(noseDownRad) - up * std::sin(noseDownRad), up);
    return c;
}
PilotCommand Cruising()
{
    PilotCommand cmd;
    cmd.bCruise = true;
    return cmd;
}
void Run(SiteSimulation& sim, double seconds, const PilotCommand& cmd)
{
    const int steps = static_cast<int>(std::lround(seconds / kDt));
    for (int i = 0; i < steps; ++i) { sim.StepOnce(cmd); }
}
int Count(const std::vector<SiteEvent>& events, SiteEventKind kind)
{
    return static_cast<int>(std::count_if(events.begin(), events.end(), [&](const SiteEvent& e) { return e.kind == kind; }));
}
double PlumbDistance(const SiteSimulation& sim)
{
    return (sim.Player().body.positionMeters - sim.Config().plumb.positionMeters).Length();
}
// A pilot holding the nose on a mark.
void SteerAt(const SiteSimulation& sim, const Vec3d& target, PilotCommand& cmd)
{
    const RigidState& b = sim.Player().body;
    const Vec3d to = b.orientation.Conjugate().Rotate((target - b.positionMeters).Normalized());
    const double yaw = std::atan2(to.y, to.x);
    const double pitch = std::atan2(to.z, std::hypot(to.x, to.y));
    cmd.yawRight = std::clamp(yaw * 2.5 - b.bodyRatesRadPs.z * 0.9, -1.0, 1.0);
    cmd.pitchUp = std::clamp(pitch * 2.5 - b.bodyRatesRadPs.y * 0.9, -1.0, 1.0);
}
bool Finite(const Vec3d& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
} // namespace

SW_TEST(SiteCruise, StartsAfterThreeSecondsAndFliesNormallyUntilThen)
{
    SiteSimulation sim(NoRocks());
    SiteSimulation plain(NoRocks());
    PilotCommand cmd = Cruising();
    cmd.thrust.x = 1.0;
    cmd.yawRight = 0.3;
    PilotCommand without = cmd;
    without.bCruise = false;
    Run(sim, 2.9, cmd);
    Run(plain, 2.9, without);
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::Spooling);
    SW_EXPECT_TRUE(sim.PlayerCanFight());
    SW_EXPECT_NEAR(sim.Cruise().spool01, 2.9 / 3.0, 0.01);
    SW_EXPECT_NEAR((sim.Player().body.positionMeters - plain.Player().body.positionMeters).Length(), 0.0, 1e-9);
    Run(sim, 0.2, cmd);
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::On);
    SW_EXPECT_FALSE(sim.PlayerCanFight());
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::CruiseStarted), 1);
}

SW_TEST(SiteCruise, AHullHitStartsTheSpoolAgainButAShieldHitDoesNot)
{
    SiteSimulation sim(NoRocks());
    Run(sim, 2.0, Cruising());
    sim.Hit(sim.MutablePlayer(), 10.0, {});
    sim.StepOnce(Cruising());
    SW_EXPECT_TRUE(sim.Cruise().spool01 > 0.6);
    sim.Hit(sim.MutablePlayer(), 60.0, {}); // 50 left in the shield
    sim.StepOnce(Cruising());
    SW_EXPECT_TRUE(sim.Player().hull < 100.0);
    SW_EXPECT_TRUE(sim.Cruise().spool01 < 0.01);
    Run(sim, 2.8, Cruising());
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::Spooling);
    Run(sim, 0.3, Cruising());
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::On);
}

SW_TEST(SiteCruise, RefusesOnceTooCloseToThePlumbAndNeedsReleasing)
{
    SiteConfig c = NoRocks();
    c.playerStart = {-4800.0, 0.0, 0.0};
    c.playerStartVelocity = {};
    c.playerStartOrientation = Look({-1.0, 0.0, 0.0}, kZ);
    SiteSimulation sim(c);
    Run(sim, 2.0, Cruising());
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::CruiseRefused), 1);
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::Off && sim.Cruise().bMustRelease);

    // Far enough away now, but the button was never let go.
    sim.MutablePlayer().body.positionMeters = {-6000.0, 0.0, 0.0};
    Run(sim, 4.0, Cruising());
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::Off);
    sim.StepOnce({});
    SW_EXPECT_FALSE(sim.Cruise().bMustRelease);
    Run(sim, 3.1, Cruising());
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::On);
    Run(sim, 3.0, Cruising());
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::On); // flying away from it is fine

    // Aimed straight into the Plumb from just outside, it says no instead of starting and stopping.
    c.playerStart = {-7000.0, 0.0, 0.0};
    c.playerStartOrientation = Quatd::Identity();
    SiteSimulation in(c);
    Run(in, 3.5, Cruising());
    const std::vector<SiteEvent> events = in.TakeEvents();
    SW_EXPECT_EQ(Count(events, SiteEventKind::CruiseRefused), 1);
    SW_EXPECT_EQ(Count(events, SiteEventKind::CruiseStarted), 0);
}

SW_TEST(SiteCruise, LettingGoStopsItAtOnce)
{
    SiteSimulation sim(Above(2.0e6, -1.0));
    Run(sim, 8.0, Cruising());
    SW_EXPECT_TRUE(sim.Cruise().speedMps > 3.0e5);
    sim.TakeEvents();
    sim.StepOnce({});
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::Off && !sim.Cruise().bMustRelease);
    SW_EXPECT_TRUE(sim.PlayerCanFight());
    SW_EXPECT_NEAR(sim.Player().body.velocityMps.Dot(sim.Player().body.orientation.Forward()), 300.0, 0.1);
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::CruiseEnded), 1);

    // Called off while spooling: nothing started, so nothing changes.
    Run(sim, 1.0, Cruising());
    const Vec3d before = sim.Player().body.velocityMps;
    sim.StepOnce({});
    SW_EXPECT_NEAR((sim.Player().body.velocityMps - before).Length(), 0.0, 1e-3);
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::CruiseEnded), 0);
}

SW_TEST(SiteCruise, HullDamageKnocksItOutOfCruise)
{
    SiteSimulation sim(Above(2.0e6, 0.0));
    Run(sim, 6.0, Cruising());
    sim.Hit(sim.MutablePlayer(), 20.0, {});
    Run(sim, 0.1, Cruising());
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::On);
    sim.Hit(sim.MutablePlayer(), 50.0, {});
    sim.StepOnce(Cruising());
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::Off && sim.Cruise().bMustRelease);
    SW_EXPECT_NEAR(sim.Player().body.velocityMps.Length(), 300.0, 1.0);
    Run(sim, 4.0, Cruising());
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::Off);
}

SW_TEST(SiteCruise, VelocityIsTrueAndAlongTheNoseAndBrakingLooksCarefully)
{
    SiteSimulation sim(Above(1.0e6, 0.0));
    PilotCommand cmd = Cruising();
    Run(sim, 8.0, cmd);
    cmd.bBoost = true;
    cmd.thrust.x = 1.0;
    cmd.yawRight = 0.4;
    cmd.rollRight = -0.7;
    for (int i = 0; i < 360; ++i)
    {
        sim.StepOnce(cmd);
        const RigidState& b = sim.Player().body;
        const Vec3d moved = (b.positionMeters - sim.PlayerPrevious().positionMeters) / kDt;
        const double speed = b.velocityMps.Length();
        SW_EXPECT_NEAR((moved - b.velocityMps).Length() / speed, 0.0, 1e-3);
        SW_EXPECT_NEAR((b.velocityMps / speed - b.orientation.Forward()).Length(), 0.0, 1e-9);
    }
    SW_EXPECT_TRUE(sim.Cruise().speedMps <= sim.AltitudeMeters() / 3.0 * 1.001); // boost adds nothing
    SW_EXPECT_FALSE(sim.Player().bBoosting);
    PilotCommand slow = Cruising();
    slow.thrust.x = -1.0;
    Run(sim, 2.0, slow);
    SW_EXPECT_NEAR(sim.Cruise().speedMps / (sim.AltitudeMeters() / 3.0), 0.25, 0.01);
    slow = Cruising();
    slow.bBrake = true;
    Run(sim, 1.0, slow);
    SW_EXPECT_NEAR(sim.Cruise().speedMps / (sim.AltitudeMeters() / 3.0), 0.25, 0.01);
}

SW_TEST(SiteCruise, TheStickFeelsTheSameAsInNormalFlight)
{
    SiteConfig c = NoRocks();
    c.playerStart = {-3.0e7, 0.0, 0.0}; // far from everything that bends the path
    c.playerStartVelocity = {};
    SiteSimulation cruise(c);
    SiteSimulation normal(c);
    Run(cruise, 3.0, Cruising());
    Run(normal, 3.0, {});
    PilotCommand cmd;
    cmd.pitchUp = 0.8;
    cmd.yawRight = -0.5;
    cmd.rollRight = 1.0;
    PilotCommand cruising = cmd;
    cruising.bCruise = true;
    Run(cruise, 1.7, cruising);
    Run(normal, 1.7, cmd);
    SW_EXPECT_NEAR((cruise.Player().body.orientation.Forward() - normal.Player().body.orientation.Forward()).Length(), 0.0, 1e-9);
    SW_EXPECT_NEAR((cruise.Player().body.orientation.Up() - normal.Player().body.orientation.Up()).Length(), 0.0, 1e-9);
}

SW_TEST(SiteCruise, ThePlanetIsUnderAMinuteAwayFromTheStart)
{
    SiteConfig c = Calm();
    c.playerStartOrientation = Look(c.planet.centreMeters - c.playerStart, kZ);
    SiteSimulation sim(c);
    while (sim.AltitudeMeters() > 300.0e3 && sim.Seconds() < 90.0) { sim.StepOnce(Cruising()); }
    SW_EXPECT_TRUE(sim.Seconds() < 50.0);
    // This course runs six kilometres past the Plumb. That is passing by, not arriving.
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::On);
    SW_EXPECT_NEAR(sim.Player().hull, 100.0, 1e-9);
}

SW_TEST(SiteCruise, NeverOvershootsFromAnyDirection)
{
    Dice dice{20270102u};
    for (int run = 0; run < 40; ++run)
    {
        SiteConfig c = NoRocks();
        const Vec3d from = dice.Unit();
        c.playerStart = c.planet.centreMeters + from * (c.planet.radiusMeters * (1.1 + 4.0 * dice.Next()));
        c.playerStartVelocity = {};
        const Vec3d aim = c.planet.centreMeters + dice.Unit() * (c.planet.radiusMeters * 0.9 * dice.Next());
        c.playerStartOrientation = Look(aim - c.playerStart, kZ);
        SiteSimulation sim(c);
        PilotCommand cmd = Cruising();
        cmd.bBoost = true;
        cmd.thrust.x = 1.0;
        for (int i = 0; i < 120 * 90 && sim.Player().state == CraftState::Flying; ++i)
        {
            const double nearest = std::min(PlumbDistance(sim), sim.AltitudeMeters());
            sim.StepOnce(cmd);
            SW_EXPECT_TRUE(sim.AltitudeMeters() > 34.0e3);
            SW_EXPECT_TRUE(sim.Cruise().speedMps <= std::max(400.0, nearest / 3.0) * (1.0 + 1e-9));
            SW_EXPECT_TRUE(sim.Cruise().speedMps <= 3.0e6);
        }
        SW_EXPECT_TRUE(sim.Player().state != CraftState::Flying); // every one of these was a dive
    }
}

SW_TEST(SiteCruise, HandsOffLevelFlightGoesAllTheWayRound)
{
    Dice dice{5u};
    for (const double altitude : {1000.0e3, 300.0e3})
    {
        const Vec3d up = dice.Unit();
        const SiteConfig c = Above(altitude, 0.0, up);
        SiteSimulation sim(c);
        Run(sim, 3.0, Cruising());
        double angle = 0.0;
        double low = altitude;
        double high = altitude;
        Vec3d previous = up;
        const double start = sim.Seconds();
        while (angle < kTwoPi && sim.Seconds() < 900.0)
        {
            sim.StepOnce(Cruising());
            const Vec3d now = (sim.Player().body.positionMeters - c.planet.centreMeters).Normalized();
            angle += std::atan2(previous.Cross(now).Length(), previous.Dot(now));
            previous = now;
            low = std::min(low, sim.AltitudeMeters());
            high = std::max(high, sim.AltitudeMeters());
        }
        SW_EXPECT_TRUE(low > altitude * 0.99 && high < altitude * 1.01);
        SW_EXPECT_TRUE(sim.Seconds() - start < (altitude > 500.0e3 ? 180.0 : 480.0)); // a few minutes
        SW_EXPECT_NEAR(sim.Player().body.orientation.Up().Dot(previous), 1.0, 1e-3);   // the ground stays below
        SW_EXPECT_NEAR(sim.Player().hull, 100.0, 1e-9);
    }
}

SW_TEST(SiteCruise, AlmostLevelSettlesOnTheHorizonButADiveStaysADive)
{
    for (const double down : {3.0, -3.0})
    {
        SiteSimulation sim(Above(300.0e3, down * kPi / 180.0));
        Run(sim, 120.0, Cruising());
        SW_EXPECT_TRUE(sim.AltitudeMeters() > 250.0e3 && sim.AltitudeMeters() < 350.0e3);
    }
    SiteSimulation dive(Above(300.0e3, 10.0 * kPi / 180.0));
    Run(dive, 6.0, Cruising());
    const Vec3d up = (dive.Player().body.positionMeters - dive.Config().planet.centreMeters).Normalized();
    SW_EXPECT_NEAR(dive.Player().body.orientation.Forward().Dot(up), -std::sin(10.0 * kPi / 180.0), 1e-3);
}

SW_TEST(SiteCruise, TheWayHomeEndsNearThePlumbAlive)
{
    Dice dice{99u};
    for (int run = 0; run < 8; ++run)
    {
        // Anywhere over the half of the planet that faces home.
        const SiteConfig shape = NoRocks();
        const Vec3d home = (shape.plumb.positionMeters - shape.planet.centreMeters).Normalized();
        const Vec3d up = (home * 1.5 + dice.Unit()).Normalized();
        SiteConfig c = Above(300.0e3 + 700.0e3 * dice.Next(), 0.0, up);
        c.ringRocks = run < 2 ? 260 : 0;
        c.clusterRocks = run < 2 ? 90 : 0;
        c.seed = 100u + static_cast<uint32_t>(run);
        SiteSimulation sim(c);
        PilotCommand cmd = Cruising();
        while (sim.Seconds() < 90.0 && !sim.Cruise().bMustRelease)
        {
            SteerAt(sim, c.plumb.positionMeters, cmd);
            sim.StepOnce(cmd);
        }
        SW_EXPECT_TRUE(sim.Seconds() < 60.0);
        SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::Off);
        SW_EXPECT_TRUE(PlumbDistance(sim) < 7500.0 && PlumbDistance(sim) > 7400.0);
        SW_EXPECT_TRUE(sim.Player().body.velocityMps.Length() < 301.0);
        // Time to take over: ten seconds of doing nothing is survivable.
        Run(sim, 10.0, {});
        SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying);
    }
}

SW_TEST(SiteCruise, RocksNearTheStartAreNeverHitBecauseOfSpeed)
{
    Dice dice{31u};
    for (int run = 0; run < 40; ++run)
    {
        SiteConfig c = Calm();
        c.seed = 1u + static_cast<uint32_t>(run);
        c.playerStartOrientation = Look(dice.Unit(), kZ);
        SiteSimulation sim(c);
        // Headings into the Plumb end when the drive lets go; what happens after that is not its doing.
        const auto away = [&] { return (sim.Player().body.positionMeters - c.playerStart).Length(); };
        while (sim.Seconds() < 25.0 && !sim.Cruise().bMustRelease && away() < 6000.0) { sim.StepOnce(Cruising()); }
        SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::Collision), 0);
        SW_EXPECT_NEAR(sim.Player().hull, 100.0, 1e-9);
    }
}

SW_TEST(SiteCruise, ARockInTheWayStopsTheShipAndGoingAroundItWorks)
{
    SiteConfig c = NoRocks();
    c.playerStart = {-20000.0, 0.0, 0.0};
    c.playerStartVelocity = {};
    c.playerStartOrientation = Look({-1.0, 0.0, 0.0}, kZ);
    SiteSimulation sim(c);
    sim.AddRock({-26000.0, 20.0, 10.0}, 100.0);
    Run(sim, 40.0, Cruising());
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::Collision), 0);
    SW_EXPECT_TRUE(sim.Cruise().speedMps < 10.0);
    SW_EXPECT_TRUE(sim.Player().body.positionMeters.x > -25900.0 && sim.Player().body.positionMeters.x < -25500.0);
    PilotCommand turn = Cruising();
    turn.pitchUp = 1.0;
    Run(sim, 2.2, turn);
    Run(sim, 5.0, Cruising());
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::Collision), 0);
    SW_EXPECT_TRUE(sim.Cruise().speedMps > 1000.0);
}

SW_TEST(SiteCruise, DivingIsFatalButAPullUpAfterTheWarningSavesYou)
{
    for (const double degrees : {90.0, 60.0, 30.0})
    {
        const SiteConfig c = Above(600.0e3, degrees * kPi / 180.0);
        SiteSimulation lost(c);
        double warned = -1.0;
        while (lost.Player().state == CraftState::Flying && lost.Seconds() < 90.0)
        {
            lost.StepOnce(Cruising());
            if (warned < 0.0 && lost.AirHeat01() > 0.0) { warned = lost.Seconds(); }
        }
        SW_EXPECT_TRUE(lost.Player().state != CraftState::Flying);
        SW_EXPECT_TRUE(lost.Seconds() - warned > 5.0 && lost.Seconds() - warned < 20.0);

        SiteSimulation saved(c);
        warned = -1.0;
        while (saved.Seconds() < 60.0)
        {
            PilotCommand cmd = Cruising();
            const RigidState& b = saved.Player().body;
            const Vec3d up = (b.positionMeters - c.planet.centreMeters).Normalized();
            if (warned >= 0.0 && saved.Seconds() > warned + 3.0 && b.orientation.Forward().Dot(up) < 0.4) { cmd.pitchUp = 1.0; }
            saved.StepOnce(cmd);
            if (warned < 0.0 && saved.AirHeat01() > 0.0) { warned = saved.Seconds(); }
        }
        SW_EXPECT_TRUE(saved.Player().state == CraftState::Flying && saved.AltitudeMeters() > 120.0e3);
        SW_EXPECT_TRUE(saved.Player().hull > 80.0);
    }
}

SW_TEST(SiteCruise, TheAirBurnsThroughTheShieldWithoutCruiseToo)
{
    SiteSimulation high(Above(90.0e3, 0.0));
    Run(high, 10.0, {});
    SW_EXPECT_NEAR(high.Player().hull, 100.0, 1e-9); // only glow up here
    SW_EXPECT_TRUE(high.AirHeat01() > 0.3);

    SiteSimulation burning(Above(50.0e3, 0.0));
    burning.TakeEvents();
    Run(burning, 1.0, {});
    SW_EXPECT_NEAR(burning.Player().hull, 100.0 - 60.0 * 25.0 / 40.0, 0.5);
    SW_EXPECT_NEAR(burning.Player().shield, 60.0, 1e-9);
    Run(burning, 2.0, {});
    SW_EXPECT_TRUE(burning.Player().state == CraftState::Breaking);

    // A fast dive that reaches the loss line. The wreck must not fall to the ground either.
    SiteConfig c = Above(60.0e3, kPi / 2.0);
    c.playerStartVelocity = Vec3d{0.0, 0.0, -1.0} * 40000.0;
    SiteSimulation deep(c);
    deep.TakeEvents();
    std::vector<SiteEvent> events;
    for (int i = 0; i < 120 * 6; ++i)
    {
        deep.StepOnce({});
        for (const SiteEvent& e : deep.TakeEvents()) { events.push_back(e); }
        SW_EXPECT_TRUE(deep.AltitudeMeters() > 15.0e3);
    }
    SW_EXPECT_EQ(Count(events, SiteEventKind::BurnedUp), 1);
    SW_EXPECT_EQ(Count(events, SiteEventKind::CraftDestroyed), 1);
    SW_EXPECT_EQ(deep.PlayerLosses(), 1);
}

SW_TEST(SiteCruise, FrameRateDoesNotChangeTheTrip)
{
    SiteConfig c = NoRocks();
    c.playerStartOrientation = Look(c.planet.centreMeters - c.playerStart + Vec3d{0.0, 0.0, 5.0e6}, kZ);
    std::vector<Vec3d> ends;
    for (const double fps : {30.0, 60.0, 144.0})
    {
        SiteSimulation sim(c);
        const int frames = static_cast<int>(40.0 * fps);
        for (int i = 0; i < frames; ++i) { sim.Advance(1.0 / fps, Cruising()); }
        while (sim.Seconds() < 41.0) { sim.StepOnce(Cruising()); } // rounding may leave one step over
        ends.push_back(sim.Player().body.positionMeters);
    }
    SW_EXPECT_NEAR((ends[0] - ends[1]).Length(), 0.0, 1.0);
    SW_EXPECT_NEAR((ends[0] - ends[2]).Length(), 0.0, 1.0);
}

SW_TEST(SiteCruise, LongWildRunsStaySane)
{
    for (uint32_t seed = 1; seed <= 6; ++seed)
    {
        Dice dice{seed * 7919u};
        SiteConfig c;
        if (seed % 2 == 0)
        {
            c = Above(400.0e3, 0.5);
            c.maxRaiders = 2;
        }
        c.ringRocks = seed == 1 ? 260 : 0;
        c.clusterRocks = seed % 2 == 0 ? 0 : 60;
        c.seed = seed;
        c.firstRaiderSeconds = 5.0;
        SiteSimulation sim(c);
        PilotCommand cmd;
        for (int i = 0; i < 120 * 150; ++i)
        {
            if (i % 90 == 0)
            {
                cmd.thrust = {dice.Signed() * 1.5, dice.Signed(), dice.Signed()};
                cmd.pitchUp = dice.Next() < 0.5 ? 0.0 : dice.Signed();
                cmd.yawRight = dice.Next() < 0.5 ? 0.0 : dice.Signed();
                cmd.rollRight = dice.Next() < 0.5 ? 0.0 : dice.Signed() * 2.0;
                cmd.bCruise = dice.Next() < 0.9;
                cmd.bBrake = dice.Next() < 0.15;
                cmd.bBoost = dice.Next() < 0.5;
                cmd.bFire = dice.Next() < 0.3;
                cmd.bMatchTarget = dice.Next() < 0.1;
            }
            sim.StepOnce(cmd);
            const RigidState& b = sim.Player().body;
            SW_EXPECT_TRUE(Finite(b.positionMeters) && Finite(b.velocityMps) && Finite(b.bodyRatesRadPs));
            SW_EXPECT_NEAR(b.orientation.w * b.orientation.w + b.orientation.x * b.orientation.x
                + b.orientation.y * b.orientation.y + b.orientation.z * b.orientation.z, 1.0, 1e-9);
            SW_EXPECT_TRUE(sim.AltitudeMeters() > 0.0);
            SW_EXPECT_TRUE(b.velocityMps.Length() <= 3.0e6 * 1.0001);
            if (sim.Cruise().phase != CruisePhase::On) { SW_EXPECT_TRUE(b.velocityMps.Length() < 20000.0); }
            SW_EXPECT_TRUE(sim.Cruise().spool01 >= 0.0 && sim.Cruise().spool01 <= 1.0);
            SW_EXPECT_TRUE(sim.Shots().size() < 1000 && sim.Wreckage().size() < 1000 && sim.Rocks().size() < 2000);
            sim.TakeEvents();
        }
    }
}
