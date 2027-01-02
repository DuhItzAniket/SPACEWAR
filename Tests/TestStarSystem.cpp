// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Every star system is the same each time you visit it, safe to arrive in and worth the trip.

#include "TestHarness.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/StarSystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string>
#include <vector>

using namespace SpacewarCore;

namespace
{
constexpr double kDt = SiteSimulation::kStepSeconds;
constexpr double kDegree = kPi / 180.0;

uint64_t Somewhere(uint64_t i) { return SplitMix64(0xA11CEull + i); }
double Degrees(const Vec3d& a, const Vec3d& b) { return std::acos(std::clamp(a.Normalized().Dot(b.Normalized()), -1.0, 1.0)) / kDegree; }
bool Finite(const Vec3d& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// Nose along "forward"; the roll does not matter here.
Quatd Look(const Vec3d& forward)
{
    const Vec3d f = forward.Normalized();
    const Vec3d side = Vec3d{1.0, 0.0, 0.0}.Cross(f);
    return side.Length() > 1e-9 ? Quatd::FromAxisAngle(side, std::acos(std::clamp(f.x, -1.0, 1.0)))
                                : (f.x > 0.0 ? Quatd::Identity() : Quatd::FromAxisAngle({0.0, 0.0, 1.0}, kPi));
}
Vec3d Tilted(const Vec3d& way, double degrees) { return Quatd::FromAxisAngle(way.Cross({0.3, 0.9, 0.1}), degrees * kDegree).Rotate(way); }

void Run(SiteSimulation& sim, double seconds, const PilotCommand& cmd)
{
    const int steps = static_cast<int>(std::lround(seconds / kDt));
    for (int i = 0; i < steps; ++i) { sim.StepOnce(cmd); }
}
int Count(const std::vector<SiteEvent>& events, SiteEventKind kind)
{
    return static_cast<int>(std::count_if(events.begin(), events.end(), [kind](const SiteEvent& e) { return e.kind == kind; }));
}
// The same site with only the rocks that could matter to a ship on this path, to save time.
SiteSimulation WithNearbyRocks(const SiteConfig& site, const std::vector<Vec3d>& path, double reachMeters)
{
    SiteSimulation sim(site);
    std::erase_if(sim.MutableRocks(), [&](const Rock& rock) {
        return std::none_of(path.begin(), path.end(), [&](const Vec3d& p) { return (rock.positionMeters - p).Length() < reachMeters + rock.radiusMeters; });
    });
    return sim;
}
// A pilot holding the nose on a far mark.
void SteerAlong(const SiteSimulation& sim, const Vec3d& direction, PilotCommand& cmd)
{
    const RigidState& b = sim.Player().body;
    const Vec3d to = b.orientation.Conjugate().Rotate(direction);
    cmd.yawRight = std::clamp(std::atan2(to.y, to.x) * 2.5 - b.bodyRatesRadPs.z * 0.9, -1.0, 1.0);
    cmd.pitchUp = std::clamp(std::atan2(to.z, std::hypot(to.x, to.y)) * 2.5 - b.bodyRatesRadPs.y * 0.9, -1.0, 1.0);
}
uint64_t Digest(const StarSystem& s, const std::array<StarNeighbour, 3>& ways)
{
    Fnv1a64 sum;
    auto add = [&sum](const Vec3d& v) { sum.UpdateDouble(v.x); sum.UpdateDouble(v.y); sum.UpdateDouble(v.z); };
    sum.UpdateString(s.name);
    sum.UpdateUInt64(s.worldSeed);
    sum.UpdateInt32(static_cast<int32_t>(s.world));
    sum.UpdateBool(s.bRings);
    sum.UpdateDouble(s.star.kelvin);
    sum.UpdateDouble(s.star.brightness);
    sum.UpdateDouble(s.star.discDegrees);
    add(s.star.color);
    add(s.toSun);
    add(s.site.planet.centreMeters);
    add(s.site.playerStart);
    add(s.site.playerStartVelocity);
    add(s.site.playerStartOrientation.Forward());
    add(s.site.playerStartOrientation.Up());
    sum.UpdateDouble(s.site.planet.radiusMeters);
    sum.UpdateDouble(s.site.plumb.muM3PerS2);
    sum.UpdateUInt32(s.site.seed);
    sum.UpdateInt32(s.site.ringRocks);
    sum.UpdateInt32(s.site.clusterRocks);
    for (const StarNeighbour& way : ways)
    {
        sum.UpdateUInt64(way.seed);
        sum.UpdateDouble(way.lightYears);
        add(way.direction);
        add(way.color);
    }
    return sum.Digest();
}
// Only what no compiler can round differently.
uint64_t CoarseDigest(uint64_t seed)
{
    const StarSystem s = MakeStarSystem(seed);
    Fnv1a64 sum;
    sum.UpdateString(s.name);
    sum.UpdateUInt64(s.worldSeed);
    sum.UpdateInt32(static_cast<int32_t>(s.world));
    sum.UpdateBool(s.bRings);
    sum.UpdateInt32(static_cast<int32_t>(s.star.kelvin));
    sum.UpdateInt32(static_cast<int32_t>(s.site.planet.radiusMeters * 1e-3));
    const Vec3d planet = s.site.planet.centreMeters.Normalized();
    for (const double part : {planet.x, planet.y, planet.z}) { sum.UpdateInt32(static_cast<int32_t>(std::lround(part * 50.0))); }
    sum.UpdateUInt32(s.site.seed);
    sum.UpdateInt32(s.site.ringRocks);
    sum.UpdateInt32(s.site.clusterRocks);
    for (const StarNeighbour& way : NeighboursOf(seed, 0)) { sum.UpdateUInt64(way.seed); }
    return sum.Digest();
}

// What the neighbours of a system promise, whoever asks.
void CheckNeighbours(const StarSystem& s, const std::array<StarNeighbour, 3>& ways)
{
    const SiteConfig& c = s.site;
    const Vec3d planet = c.planet.centreMeters - c.playerStart;
    const double disc = std::asin(c.planet.radiusMeters / planet.Length()) / kDegree;
    for (size_t i = 0; i < ways.size(); ++i)
    {
        const StarNeighbour& way = ways[i];
        SW_EXPECT_TRUE(way.seed != 0 && way.seed != s.seed);
        SW_EXPECT_NEAR(way.direction.Length(), 1.0, 1e-9);
        SW_EXPECT_TRUE(way.lightYears >= 2.0 && way.lightYears <= 14.0);
        SW_EXPECT_TRUE(Degrees(way.direction, planet) >= disc + 25.0); // so it is never hidden either
        SW_EXPECT_TRUE(Degrees(way.direction, s.toSun) >= 25.0);
        SW_EXPECT_TRUE(Degrees(way.direction, c.plumb.positionMeters - c.playerStart) >= 25.0);
        const StarSystem there = MakeStarSystem(way.seed);
        SW_EXPECT_TRUE(there.star.color == way.color);
        for (size_t j = 0; j < i; ++j)
        {
            SW_EXPECT_TRUE(ways[j].seed != way.seed);
            SW_EXPECT_TRUE(Degrees(ways[j].direction, way.direction) >= 40.0);
            SW_EXPECT_TRUE(MakeStarSystem(ways[j].seed).world != there.world);
        }
    }
}

// Empty space near home, with two stars to jump to and nobody else around.
const Vec3d kStarA = Vec3d{-0.2, 0.9, 0.35}.Normalized();
const Vec3d kStarB = Vec3d{-0.5, -0.3, 0.8}.Normalized();
SiteConfig Crossroads(const Vec3d& nose = kStarA)
{
    SiteConfig c;
    c.maxRaiders = 0;
    c.ringRocks = 0;
    c.clusterRocks = 0;
    c.jumpWays = {kStarA, kStarB};
    c.playerStartOrientation = Look(nose);
    return c;
}
PilotCommand Jumping()
{
    PilotCommand cmd;
    cmd.bJump = true;
    return cmd;
}
} // namespace

// ---------------------------------------------------------------- systems

SW_TEST(StarSystem, TheHomeSystemIsTheOneTheGameStartsIn)
{
    const StarSystem s = MakeStarSystem(HomeSystemSeed());
    const SiteConfig usual;
    const StarLight light;
    SW_EXPECT_EQ(s.seed, kDebugUniverseSeed);
    SW_EXPECT_EQ(s.name, std::string("Dorvi-293"));
    SW_EXPECT_TRUE(s.world == WorldKind::Ocean && s.bRings);
    SW_EXPECT_EQ(s.worldSeed, kDebugUniverseSeed ^ 0x51ull);
    SW_EXPECT_TRUE(s.toSun == (Vec3d{-0.6196, -0.5796, 0.5296}));
    SW_EXPECT_TRUE(s.star.color == light.color && s.star.kelvin == light.kelvin && s.star.brightness == light.brightness);
    SW_EXPECT_TRUE(s.star.discDegrees == light.discDegrees);
    SW_EXPECT_TRUE(s.site.playerStart == usual.playerStart && s.site.playerStartVelocity == usual.playerStartVelocity);
    SW_EXPECT_TRUE(s.site.planet.centreMeters == usual.planet.centreMeters && s.site.planet.radiusMeters == usual.planet.radiusMeters);
    SW_EXPECT_TRUE(s.site.planet.airTopMeters == usual.planet.airTopMeters && s.site.planet.lossMeters == usual.planet.lossMeters);
    SW_EXPECT_TRUE(s.site.plumb.muM3PerS2 == usual.plumb.muM3PerS2 && s.site.plumb.lossRadiusMeters == usual.plumb.lossRadiusMeters);
    SW_EXPECT_TRUE(s.site.seed == usual.seed && s.site.ringRocks == usual.ringRocks && s.site.clusterRocks == usual.clusterRocks);
    const Quatd turn = Quatd{0.9270, 0.0614, 0.1743, -0.3265}.Normalized();
    SW_EXPECT_NEAR((s.site.playerStartOrientation.Forward() - turn.Forward()).Length(), 0.0, 1e-12);
}

SW_TEST(StarSystem, TheSameSeedGivesTheSameSystem)
{
    std::set<uint64_t> all;
    for (uint64_t i = 0; i < 40; ++i)
    {
        const uint64_t seed = Somewhere(i);
        const uint64_t first = Digest(MakeStarSystem(seed), NeighboursOf(seed, 0));
        MakeStarSystem(Somewhere(i + 900)); // what was made in between must not matter
        SW_EXPECT_EQ(first, Digest(MakeStarSystem(seed), NeighboursOf(seed, 0)));
        all.insert(first);
    }
    SW_EXPECT_EQ(all.size(), size_t{40});
}

SW_TEST(StarSystem, KnownSeedsNeverChange)
{
    // If this fails, every place players already know has moved. Only change it on purpose.
    SW_EXPECT_EQ(CoarseDigest(HomeSystemSeed()), 0x31c53bd9d67e27fdull);
    SW_EXPECT_EQ(CoarseDigest(1), 0x3b91b05798ad8e7cull);
    SW_EXPECT_EQ(CoarseDigest(0xFFFFFFFFFFFFFFFFull), 0xba1dc5a08daf4f27ull);
}

SW_TEST(StarSystem, FourHundredSystemsAreAllBelievable)
{
    std::array<int, kWorldKindCount> kinds{};
    int ringed = 0;
    int empty = 0;
    int dense = 0;
    int cool = 0;
    int hot = 0;
    std::set<std::string> names;
    for (uint64_t i = 0; i < 400; ++i)
    {
        const StarSystem s = MakeStarSystem(Somewhere(i));
        const SiteConfig& c = s.site;
        const PlanetSpec& p = c.planet;
        const double r = p.radiusMeters;
        ++kinds[static_cast<size_t>(s.world)];
        ringed += s.bRings ? 1 : 0;
        names.insert(s.name);

        // The star: bright enough to see by, and as wide as its warmth demands.
        SW_EXPECT_TRUE(s.star.kelvin >= 2800.0 && s.star.kelvin <= 9500.0);
        SW_EXPECT_TRUE(s.star.brightness >= 0.6 && s.star.brightness <= 1.5);
        SW_EXPECT_TRUE(s.star.discDegrees >= 0.25 && s.star.discDegrees <= 2.2);
        const Vec3d col = s.star.color;
        SW_EXPECT_NEAR(std::max({col.x, col.y, col.z}), 1.0, 1e-12);
        SW_EXPECT_TRUE(std::min({col.x, col.y, col.z}) > 0.05);
        if (s.star.kelvin < 3600.0) { ++cool; SW_EXPECT_TRUE(s.star.discDegrees > 1.0 && col.x > col.y && col.y > col.z); }
        if (s.star.kelvin > 7900.0) { ++hot; SW_EXPECT_TRUE(s.star.discDegrees < 0.4 && col.z > col.x); }

        // The world.
        const bool bGiant = s.world == WorldKind::GasGiant;
        const bool bMoon = s.world == WorldKind::Moon;
        SW_EXPECT_TRUE(bGiant ? r >= 35.0e6 && r <= 70.0e6 : bMoon ? r >= 1.2e6 && r <= 2.6e6 : r >= 4.0e6 && r <= 7.5e6);
        SW_EXPECT_TRUE(p.airTopMeters > p.burnMeters && p.burnMeters > p.lossMeters && p.lossMeters > 0.0);
        SW_EXPECT_TRUE(!bMoon || (p.airTopMeters <= 1500.0 && !s.bRings));
        const Vec3d way = p.centreMeters.Normalized();
        const double fill = 2.0 * std::asin(r / p.centreMeters.Length()) / kDegree;
        SW_EXPECT_TRUE(fill >= 47.9 && fill <= 70.1);

        // The sun lights more than half of what you see and never stands behind the planet or in your eyes.
        SW_EXPECT_NEAR(s.toSun.Length(), 1.0, 1e-9);
        SW_EXPECT_TRUE(s.toSun.Dot(way) < 0.0);
        SW_EXPECT_TRUE(Degrees(s.toSun, c.playerStartOrientation.Forward()) > 90.0);
        if (s.bRings)
        {
            SW_EXPECT_TRUE(std::abs(way.z) > 0.17 && std::abs(way.z) < 0.5);
            SW_EXPECT_TRUE(s.toSun.z * way.z < 0.0); // the lit side
        }

        // The Plumb and the start.
        SW_EXPECT_TRUE(c.plumb.muM3PerS2 >= 1.99e8 && c.plumb.muM3PerS2 <= 6.51e8);
        const double edge = c.plumb.AccelerationAt(c.plumb.positionMeters + Vec3d{c.plumb.tideDamageRadiusMeters, 0.0, 0.0}).Length();
        SW_EXPECT_NEAR(edge, 160.0, 0.01);
        SW_EXPECT_NEAR(c.plumb.lossRadiusMeters / c.plumb.tideDamageRadiusMeters, 0.4, 1e-9);
        const Vec3d out = c.playerStart - c.plumb.positionMeters;
        SW_EXPECT_TRUE(out.Length() >= 7999.0 && out.Length() <= 11001.0);
        SW_EXPECT_NEAR(out.Normalized().Dot(c.playerStartVelocity.Normalized()), 0.0, 1e-9);
        SW_EXPECT_TRUE(Degrees(c.playerStartOrientation.Forward(), p.centreMeters - c.playerStart) < 0.1);
        SW_EXPECT_TRUE(Degrees(c.playerStartOrientation.Forward(), -out) > 30.0);
        SW_EXPECT_TRUE(c.ringRocks >= 0 && c.ringRocks <= 330 && c.clusterRocks >= 0 && c.clusterRocks <= 120);
        empty += c.ringRocks + c.clusterRocks < 50 ? 1 : 0;
        dense += c.ringRocks + c.clusterRocks > 330 ? 1 : 0;
        SW_EXPECT_TRUE(Finite(p.centreMeters) && Finite(c.playerStart) && Finite(c.playerStartVelocity) && Finite(s.toSun));
        SW_EXPECT_TRUE(c.jumpWays.empty()); // the caller fills them from NeighboursOf

        const std::array<StarNeighbour, 3> ways = NeighboursOf(s.seed, 0);
        CheckNeighbours(s, ways);
        for (const StarNeighbour& next : ways) { SW_EXPECT_TRUE(MakeStarSystem(next.seed).world != s.world); }
    }
    for (const int n : kinds) { SW_EXPECT_TRUE(n > 30 && n < 110); }
    SW_EXPECT_TRUE(ringed > 400 * 35 / 100 && ringed < 400 * 55 / 100);
    SW_EXPECT_TRUE(empty > 40 && dense > 60 && cool > 50 && hot > 30);
    SW_EXPECT_TRUE(names.size() > 390);
}

SW_TEST(StarSystem, TheFirstJourneyOffersThreeVeryDifferentPlaces)
{
    const std::array<StarNeighbour, 3> ways = NeighboursOf(HomeSystemSeed(), 0);
    CheckNeighbours(MakeStarSystem(HomeSystemSeed()), ways);
    const StarSystem giant = MakeStarSystem(ways[0].seed);
    const StarSystem dry = MakeStarSystem(ways[1].seed);
    const StarSystem last = MakeStarSystem(ways[2].seed);
    SW_EXPECT_TRUE(giant.world == WorldKind::GasGiant && giant.bRings);
    SW_EXPECT_TRUE(dry.world == WorldKind::Rust || dry.world == WorldKind::Ice);
    SW_EXPECT_TRUE(last.world == WorldKind::Moon || last.world == WorldKind::RedGarden);
    SW_EXPECT_TRUE(std::abs(std::log(dry.star.kelvin / giant.star.kelvin)) > 0.4);
}

SW_TEST(StarSystem, TheSkyKeepsItsStarsWhereverYouComeFrom)
{
    for (uint64_t i = 0; i < 30; ++i)
    {
        const uint64_t here = i == 0 ? HomeSystemSeed() : Somewhere(i);
        const StarSystem system = MakeStarSystem(here);
        const std::array<StarNeighbour, 3> own = NeighboursOf(here, 0);
        for (uint64_t k = 0; k < 4; ++k)
        {
            const uint64_t from = k < 3 ? own[k].seed : Somewhere(5000 + i);
            const std::array<StarNeighbour, 3> ways = NeighboursOf(here, from);
            SW_EXPECT_EQ(ways[0].seed, from);
            CheckNeighbours(system, ways);
            int same = 0;
            for (const StarNeighbour& a : own)
            {
                for (const StarNeighbour& b : ways) { same += a.seed == b.seed && a.direction == b.direction ? 1 : 0; }
            }
            SW_EXPECT_TRUE(same == (k < 3 ? 3 : 2));
            // Seen from there it is exactly as far.
            const std::array<StarNeighbour, 3> back = NeighboursOf(from, here);
            SW_EXPECT_EQ(back[0].seed, here);
            SW_EXPECT_NEAR(back[0].lightYears, ways[0].lightYears, 1e-12);
        }
    }
}

// ---------------------------------------------------------------- arriving

SW_TEST(StarSystem, DoingNothingIsSafeForAMinuteEverywhere)
{
    for (uint64_t i = 0; i < 60; ++i)
    {
        const SiteConfig c = MakeStarSystem(Somewhere(i)).site;
        SiteSimulation sim = WithNearbyRocks(c, SiteSimulation(c).PredictCoast(c.playerStart, c.playerStartVelocity, 65.0, 65), 1000.0);
        Run(sim, 60.0, {});
        SW_EXPECT_EQ(sim.PlayerLosses(), 0);
        SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying);
        SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::Collision), 0);
    }
}

SW_TEST(StarSystem, ABeginnerWhoOnlyPushesForwardLivesEverywhere)
{
    PilotCommand cmd;
    cmd.thrust.x = 1.0;
    for (uint64_t i = 0; i < 60; ++i)
    {
        // The assist holds it near the line of the nose; the Plumb bends that by less than the reach.
        SiteConfig c = MakeStarSystem(Somewhere(i)).site;
        c.maxRaiders = 0; // whether a fight is fair is not the place's business
        std::vector<Vec3d> line;
        for (int k = 0; k < 40; ++k) { line.push_back(c.playerStart + c.playerStartOrientation.Forward() * (500.0 * k)); }
        SiteSimulation sim = WithNearbyRocks(c, line, 2500.0);
        Run(sim, 42.0, cmd);
        SW_EXPECT_TRUE(sim.Player().body.positionMeters.Length() > 15.0e3); // out of the rocks by now
        sim.MutableRocks().clear();
        Run(sim, 18.0, cmd);
        SW_EXPECT_EQ(sim.PlayerLosses(), 0);
        SW_EXPECT_NEAR(sim.Player().hull, 100.0, 1e-9);
    }
}

SW_TEST(StarSystem, EveryWorldCanBeReachedByCruise)
{
    std::array<int, kWorldKindCount> seen{};
    int flown = 0;
    for (uint64_t i = 0; i < 400 && flown < 20; ++i)
    {
        StarSystem s = MakeStarSystem(Somewhere(i));
        if (seen[static_cast<size_t>(s.world)] >= 4)
        {
            continue;
        }
        ++seen[static_cast<size_t>(s.world)];
        ++flown;
        s.site.maxRaiders = 0;
        SiteSimulation sim(s.site);
        PilotCommand cmd;
        cmd.bCruise = true;
        const double close = std::max(300.0e3, s.site.planet.airTopMeters * 1.5);
        while (sim.Seconds() < 75.0 && sim.AltitudeMeters() > close)
        {
            sim.StepOnce(cmd);
            // Far out the rocks no longer matter, they only cost time.
            if (sim.Player().body.positionMeters.Length() > 200.0e3) { sim.MutableRocks().clear(); }
        }
        SW_EXPECT_TRUE(sim.Seconds() < 75.0);
        Run(sim, 10.0, {}); // letting go of the drive is enough to stop
        SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying && sim.PlayerLosses() == 0);
        SW_EXPECT_NEAR(sim.Player().hull, 100.0, 1e-9);
        SW_EXPECT_TRUE(sim.AltitudeMeters() > s.site.planet.airTopMeters);
    }
    SW_EXPECT_EQ(flown, 20);
    for (const int n : seen) { SW_EXPECT_TRUE(n > 0); }
}

SW_TEST(StarSystem, DivingIntoAnyWorldIsFatalAndOnlyThere)
{
    std::array<int, kWorldKindCount> seen{};
    for (uint64_t i = 0; i < 100; ++i)
    {
        StarSystem s = MakeStarSystem(Somewhere(i));
        if (seen[static_cast<size_t>(s.world)]++ > 0)
        {
            continue;
        }
        SiteConfig& c = s.site;
        c.maxRaiders = 0;
        c.ringRocks = c.clusterRocks = 0;
        const Vec3d up = -c.planet.centreMeters.Normalized();
        c.playerStart = c.planet.centreMeters + up * (c.planet.radiusMeters + c.planet.airTopMeters + 50.0e3);
        c.playerStartVelocity = {};
        c.playerStartOrientation = Look(-up);
        SiteSimulation sim(c);
        PilotCommand cmd;
        cmd.bCruise = true;
        double lowest = 1e30;
        while (sim.Seconds() < 90.0 && sim.Player().state == CraftState::Flying)
        {
            lowest = sim.AltitudeMeters();
            SW_EXPECT_TRUE(std::isfinite(sim.AirHeat01()));
            SW_EXPECT_TRUE(lowest > c.planet.burnMeters || (sim.AirHeat01() > 0.0) == c.planet.bAir);
            sim.StepOnce(cmd);
        }
        SW_EXPECT_TRUE(sim.Player().state != CraftState::Flying);
        SW_EXPECT_TRUE(lowest < c.planet.burnMeters && lowest > 0.0);
        SW_EXPECT_EQ(c.planet.bAir, s.world != WorldKind::Moon);
        if (!c.planet.bAir) { SW_EXPECT_TRUE(lowest < c.planet.lossMeters + 10.0 && sim.Player().hull <= 0.0); } // no air to die in, only the ground
        // The ground is solid: neither the view nor the pieces fall through it.
        while (sim.Player().state != CraftState::Flying && sim.Seconds() < 120.0)
        {
            sim.StepOnce({});
            SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying || sim.AltitudeMeters() > 0.0);
            for (const WreckPiece& piece : sim.Wreckage())
            {
                SW_EXPECT_TRUE((piece.body.positionMeters - c.planet.centreMeters).Length() > c.planet.radiusMeters - 1.0);
            }
        }
        SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying);
    }
    for (const int n : seen) { SW_EXPECT_TRUE(n > 0); }
}

// ---------------------------------------------------------------- the jump

SW_TEST(StarSystem, TheNosePicksTheNearestStarWithinNineDegrees)
{
    SiteConfig c = Crossroads(Tilted(kStarA, 8.9));
    SW_EXPECT_EQ(SiteSimulation(c).Jump().aimed, -1); // known from the first step on
    auto aimed = [](const SiteConfig& config) { SiteSimulation sim(config); sim.StepOnce({}); return sim.Jump().aimed; };
    SW_EXPECT_EQ(aimed(c), 0);
    SW_EXPECT_EQ(aimed(Crossroads(Tilted(kStarA, 9.1))), -1);
    SW_EXPECT_EQ(aimed(Crossroads(Tilted(kStarB, 5.0))), 1);
    c = Crossroads(Tilted(kStarA, 5.0));
    c.jumpWays = {kStarA, Tilted(kStarA, 8.0)};
    SW_EXPECT_EQ(aimed(c), 1);
    c.jumpWays = {c.planet.centreMeters.Normalized()}; // behind the planet
    c.playerStartOrientation = Look(c.jumpWays[0]);
    SW_EXPECT_EQ(aimed(c), -1);
    c.jumpWays.clear();
    SW_EXPECT_EQ(aimed(c), -1);
}

SW_TEST(StarSystem, TheJumpTakesFiveSecondsAndThenNothingMoves)
{
    SiteConfig c = Crossroads();
    c.ringRocks = 40;
    SiteSimulation sim(c);
    sim.SpawnRaider(c.playerStart + Vec3d{-900.0, 300.0, 0.0}, c.playerStartVelocity);
    PilotCommand cmd = Jumping();
    cmd.thrust.x = 0.5;
    cmd.bFire = true;
    Run(sim, 4.5, cmd);
    SW_EXPECT_TRUE(sim.Jump().bSpooling && !sim.Jump().bGone);
    SW_EXPECT_TRUE(sim.Jump().spool01 > 0.3 && sim.PlayerCanFight());
    SW_EXPECT_FALSE(sim.Shots().empty());
    sim.LaunchMissile(sim.MutablePlayer(), {14.0, 0.0, -5.0}, 0);
    for (int i = 0; i < 120 * 30 && !sim.Jump().bGone; ++i) { sim.StepOnce(cmd); } // a hull hit may cost it some seconds
    SW_EXPECT_TRUE(sim.Jump().bGone);
    SW_EXPECT_EQ(sim.Jump().destination, 0);
    SW_EXPECT_FALSE(sim.PlayerCanFight());
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::JumpStarted), 1);

    const RigidState then = sim.Player().body;
    const Vec3d rock = sim.Rocks().front().positionMeters;
    cmd.bCruise = true;
    cmd.weapon = WeaponKind::Missile;
    Run(sim, 50.0, cmd);
    cmd.bJump = false;
    Run(sim, 1.0, cmd);
    SW_EXPECT_TRUE(sim.Jump().bGone && sim.Jump().destination == 0);
    SW_EXPECT_TRUE(sim.Player().body.positionMeters == then.positionMeters && sim.Player().body.velocityMps == then.velocityMps);
    SW_EXPECT_TRUE(sim.Rocks().front().positionMeters == rock);
    SW_EXPECT_TRUE(sim.Shots().empty() && sim.Missiles().empty() && sim.Raiders().empty() && sim.RaidersPrevious().empty());
    SW_EXPECT_TRUE(sim.TakeEvents().empty() && !sim.Beam().bOn);
    SW_EXPECT_TRUE(std::isfinite(sim.AltitudeMeters()) && std::isfinite(sim.AirHeat01()) && !sim.TargetRaider());
}

SW_TEST(StarSystem, TheSpoolIsExactAndAHullHitStartsItAgain)
{
    SiteSimulation sim(Crossroads());
    Run(sim, 4.9, Jumping());
    SW_EXPECT_NEAR(sim.Jump().spool01, 0.98, 0.001);
    sim.Hit(sim.MutablePlayer(), 20.0, {}); // the shield holds
    sim.StepOnce(Jumping());
    SW_EXPECT_TRUE(sim.Jump().spool01 > 0.98);
    sim.Hit(sim.MutablePlayer(), 60.0, {});
    sim.StepOnce(Jumping());
    SW_EXPECT_TRUE(sim.Jump().bSpooling && sim.Jump().spool01 < 0.01);
    Run(sim, 4.9, Jumping());
    SW_EXPECT_FALSE(sim.Jump().bGone);
    Run(sim, 0.2, Jumping());
    SW_EXPECT_TRUE(sim.Jump().bGone);
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::JumpRefused), 0);
}

SW_TEST(StarSystem, LettingGoIsSilentAndDriftingOffIsNot)
{
    SiteSimulation sim(Crossroads());
    Run(sim, 2.0, Jumping());
    sim.StepOnce({});
    SW_EXPECT_TRUE(!sim.Jump().bSpooling && sim.Jump().spool01 == 0.0 && !sim.Jump().bMustRelease && sim.Jump().destination == -1);
    SW_EXPECT_TRUE(sim.TakeEvents().empty());

    // A short slip is forgiven, eleven degrees for ever, more than half a second too far off is not.
    Run(sim, 1.0, Jumping());
    sim.MutablePlayer().body.orientation = Look(Tilted(kStarA, 14.0));
    Run(sim, 0.4, Jumping());
    SW_EXPECT_TRUE(sim.Jump().bSpooling && sim.Jump().aimed == 0);
    sim.MutablePlayer().body.orientation = Look(Tilted(kStarA, 11.0));
    Run(sim, 1.0, Jumping());
    SW_EXPECT_TRUE(sim.Jump().bSpooling && sim.Jump().spool01 > 0.45);
    sim.MutablePlayer().body.orientation = Look(Tilted(kStarA, 14.0));
    Run(sim, 0.55, Jumping());
    SW_EXPECT_TRUE(!sim.Jump().bSpooling && sim.Jump().bMustRelease && sim.Jump().spool01 == 0.0);
    sim.MutablePlayer().body.orientation = Look(kStarA);
    Run(sim, 8.0, Jumping()); // still holding: it waits for the button
    SW_EXPECT_FALSE(sim.Jump().bSpooling || sim.Jump().bGone);
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::JumpRefused), 1);
    sim.StepOnce({});
    SW_EXPECT_FALSE(sim.Jump().bMustRelease);
    Run(sim, 5.1, Jumping());
    SW_EXPECT_TRUE(sim.Jump().bGone);
}

SW_TEST(StarSystem, ItRefusesOnceWhereItCannotStart)
{
    auto refused = [](const SiteConfig& c, PilotCommand cmd) {
        SiteSimulation sim(c);
        Run(sim, 2.0, cmd);
        const int n = Count(sim.TakeEvents(), SiteEventKind::JumpRefused);
        SW_EXPECT_TRUE(n <= 1 && sim.Jump().bMustRelease == (n == 1) && sim.Jump().bSpooling == (n == 0));
        return n == 1;
    };
    SiteConfig c = Crossroads();
    SW_EXPECT_FALSE(refused(c, Jumping()));
    SW_EXPECT_TRUE(refused(Crossroads(Tilted(kStarA, 20.0)), Jumping())); // no star ahead
    c.playerStart = {-4800.0, 0.0, 0.0};                                  // too close to the Plumb
    SW_EXPECT_TRUE(refused(c, Jumping()));
    c = Crossroads();
    c.jumpWays.clear();
    SW_EXPECT_TRUE(refused(c, Jumping()));
    // Over the planet: clear of the air by 200 km, or not at all.
    const Vec3d up = kStarA;
    c = Crossroads();
    c.playerStartVelocity = {};
    c.playerStart = c.planet.centreMeters + up * (c.planet.radiusMeters + c.planet.airTopMeters + 190.0e3);
    SW_EXPECT_TRUE(refused(c, Jumping()));
    c.playerStart = c.planet.centreMeters + up * (c.planet.radiusMeters + c.planet.airTopMeters + 210.0e3);
    SW_EXPECT_FALSE(refused(c, Jumping()));

    // While cruising, and when the cruise drive is switched on in the middle of it.
    SiteSimulation sim(Crossroads());
    PilotCommand both;
    both.bCruise = true;
    Run(sim, 4.0, both);
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::On);
    both.bJump = true;
    Run(sim, 1.0, both);
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::JumpRefused), 1);
    SW_EXPECT_TRUE(sim.Cruise().phase == CruisePhase::On && !sim.Jump().bSpooling);
}

SW_TEST(StarSystem, OnePressHandsOverFromCruiseToTheJump)
{
    for (const double seconds : {1.5, 8.0}) // while it winds up, and under way
    {
        SiteSimulation sim(Crossroads());
        sim.MutablePlayer().body.velocityMps = kStarA * 100.0;
        PilotCommand cruise;
        cruise.bCruise = true;
        Run(sim, seconds, cruise);
        SW_EXPECT_TRUE(sim.Cruise().phase == (seconds < 3.0 ? CruisePhase::Spooling : CruisePhase::On));
        sim.TakeEvents();
        sim.StepOnce(Jumping());
        SW_EXPECT_TRUE(sim.Jump().bSpooling && sim.Cruise().phase == CruisePhase::Off);
        for (const SiteEvent& e : sim.TakeEvents()) { SW_EXPECT_TRUE(e.kind != SiteEventKind::JumpRefused); }
        Run(sim, 5.2, Jumping());
        SW_EXPECT_TRUE(sim.Jump().bGone);
    }
}

SW_TEST(StarSystem, ARefusedJumpSaysWhy)
{
    SiteSimulation off(Crossroads(Tilted(kStarA, 30.0)));
    off.StepOnce(Jumping());
    SW_EXPECT_TRUE(off.Jump().refusal == JumpRefusal::NoStar);
    SiteSimulation near(Crossroads());
    near.MutablePlayer().body.positionMeters = {-4000.0, 0.0, 0.0};
    near.StepOnce(Jumping());
    SW_EXPECT_TRUE(near.Jump().refusal == JumpRefusal::Plumb);
    SiteSimulation low(Crossroads());
    const PlanetSpec& planet = low.Config().planet;
    low.MutablePlayer().body.positionMeters = planet.centreMeters + kStarA * (planet.radiusMeters + planet.airTopMeters + 50.0e3);
    low.StepOnce(Jumping());
    SW_EXPECT_TRUE(low.Jump().refusal == JumpRefusal::Planet);
    SW_EXPECT_EQ(low.Jump().hiddenMask & 1u, 0u); // straight up is open
    low.MutablePlayer().body.positionMeters = planet.centreMeters - kStarA * (planet.radiusMeters + planet.airTopMeters + 50.0e3);
    low.StepOnce({});
    SW_EXPECT_EQ(low.Jump().hiddenMask & 1u, 1u); // and from the other side the planet is in the way
}

SW_TEST(StarSystem, RunningAwayIsNotAWin)
{
    SiteConfig c = Crossroads();
    c.maxRaiders = 1;
    SiteSimulation old(c);
    SW_EXPECT_EQ(old.SpawnRaider(c.playerStart + Vec3d{-2500.0, 0.0, 2000.0}, {}).missilesLeft, 0);
    SiteSimulation next(c);
    next.CarryOver(old);
    SW_EXPECT_EQ(next.SpawnRaider(c.playerStart + Vec3d{-2500.0, 0.0, 2000.0}, {}).missilesLeft, 0);
}

SW_TEST(StarSystem, AShipLostWhileWindingUpDoesNotLeave)
{
    SiteSimulation sim(Crossroads());
    Run(sim, 3.0, Jumping());
    sim.Hit(sim.MutablePlayer(), 1000.0, {});
    Run(sim, 0.05, Jumping());
    SW_EXPECT_TRUE(!sim.Jump().bSpooling && sim.Jump().spool01 == 0.0); // a wreck winds nothing up
    Run(sim, 4.0, Jumping());
    SW_EXPECT_FALSE(sim.Jump().bGone);
    Run(sim, 30.0, {});
    SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying && !sim.Jump().bSpooling && sim.Jump().spool01 == 0.0);
}

SW_TEST(StarSystem, TheShipArrivesAsItLeftButRested)
{
    SiteConfig c = Crossroads();
    c.maxRaiders = 2;
    SiteSimulation old(c);
    old.SetDifficulty(Difficulty::Hard);
    for (int i = 0; i < 2; ++i)
    {
        Raider& raider = old.SpawnRaider(c.playerStart + Vec3d{-2500.0, 0.0, 2000.0}, {});
        raider.bHurtByPlayer = true;
        old.Hit(raider.craft, 1000.0, {});
        Run(old, 1.5, {});
    }
    SW_EXPECT_EQ(old.RaidersDestroyed(), 2);
    old.Hit(old.MutablePlayer(), 97.0, {}); // 60 into the shield, 37 into the hull
    old.MutableArms().missiles = 3;
    old.MutableArms().missileReload01 = 0.25;
    old.MutableArms().beamHeat01 = 0.9;
    for (int i = 0; i < 120 * 8 && !old.Jump().bGone; ++i) { old.StepOnce(Jumping()); }
    SW_EXPECT_TRUE(old.Jump().bGone);

    const StarSystem there = MakeStarSystem(Somewhere(3));
    SiteSimulation sim(there.site);
    sim.CarryOver(old);
    const Craft& ship = sim.Player();
    SW_EXPECT_TRUE(ship.hull == old.Player().hull && ship.hull < 70.0);
    SW_EXPECT_TRUE(ship.shield == ship.shieldMax && ship.boostCharge == 1.0 && !ship.bBoostSpent);
    SW_EXPECT_TRUE(ship.body.positionMeters == there.site.playerStart);
    SW_EXPECT_TRUE(sim.Arms().missiles == old.Arms().missiles && sim.Arms().missileReload01 == old.Arms().missileReload01);
    SW_EXPECT_TRUE(sim.Arms().beamHeat01 == 0.0 && !sim.Arms().bBeamOverheated && sim.Arms().railReload01 == 1.0);
    SW_EXPECT_TRUE(sim.GetDifficulty() == Difficulty::Hard);
    SW_EXPECT_TRUE(sim.RaidersDestroyed() == 2 && sim.PlayerLosses() == 0);
    SW_EXPECT_TRUE(sim.Raiders().empty() && sim.Shots().empty() && sim.Missiles().empty() && sim.Wreckage().empty());
    SW_EXPECT_TRUE(!sim.Jump().bGone && sim.Jump().destination == -1);

    // A calm start again, then the second raider joins at once because you have shown you can win.
    Run(sim, there.site.firstRaiderSeconds - 0.5, {});
    SW_EXPECT_TRUE(sim.Raiders().empty());
    Run(sim, 1.0, {});
    SW_EXPECT_EQ(sim.Raiders().size(), size_t{1});
    SW_EXPECT_EQ(sim.Raiders()[0].missilesLeft, 3); // and it knows
    Run(sim, there.site.nextRaiderSeconds + 0.5, {});
    SW_EXPECT_TRUE(Count(sim.TakeEvents(), SiteEventKind::RaiderArrived) == 2);
}

SW_TEST(StarSystem, AGrandTourOfTwelveJumpsAndTheWayBack)
{
    struct Stop { uint64_t seed; uint64_t cameFrom; };
    std::vector<Stop> log{{HomeSystemSeed(), 0}};
    std::set<uint64_t> visited{HomeSystemSeed()};
    std::set<WorldKind> worlds;
    auto site = [](const Stop& stop) {
        SiteConfig c = MakeStarSystem(stop.seed).site;
        for (const StarNeighbour& way : NeighboursOf(stop.seed, stop.cameFrom)) { c.jumpWays.push_back(way.direction); }
        return c;
    };
    // Turns the ship by its own controls and leaves. Returns the seed it went to.
    auto jump = [](SiteSimulation& sim, const Stop& at, int32_t which) {
        const std::array<StarNeighbour, 3> ways = NeighboursOf(at.seed, at.cameFrom);
        while (!sim.Jump().bGone && sim.Seconds() < 30.0)
        {
            PilotCommand cmd;
            SteerAlong(sim, ways[static_cast<size_t>(which)].direction, cmd);
            cmd.bJump = sim.Jump().aimed == which || sim.Jump().bSpooling;
            sim.StepOnce(cmd);
        }
        SW_EXPECT_TRUE(sim.Jump().bGone);
        SW_EXPECT_EQ(sim.Jump().destination, which);
        return ways[static_cast<size_t>(which)].seed;
    };
    SiteSimulation sim(site(log.back()));
    sim.MutablePlayer().hull = 55.0;
    sim.MutableArms().missiles = 2;
    for (int32_t i = 0; i < 12; ++i)
    {
        const Stop here = log.back();
        const uint64_t next = jump(sim, here, i == 0 ? 0 : 1 + i % 2); // never back
        SW_EXPECT_TRUE(visited.insert(next).second);
        worlds.insert(MakeStarSystem(next).world);
        log.push_back({next, here.seed});
        SiteSimulation arrived(site(log.back()));
        arrived.CarryOver(sim);
        SW_EXPECT_EQ(arrived.Player().hull, sim.Player().hull);
        SW_EXPECT_EQ(arrived.Arms().missiles, sim.Arms().missiles);
        sim = arrived;
    }
    SW_EXPECT_TRUE(worlds.size() >= 4);
    SW_EXPECT_TRUE(sim.PlayerLosses() == 0);
    while (log.size() > 1)
    {
        const uint64_t back = jump(sim, log.back(), 0);
        log.pop_back();
        SW_EXPECT_EQ(back, log.back().seed);
        SiteSimulation arrived(site(log.back()));
        arrived.CarryOver(sim);
        sim = arrived;
    }
    SW_EXPECT_EQ(log.back().seed, HomeSystemSeed());
}
