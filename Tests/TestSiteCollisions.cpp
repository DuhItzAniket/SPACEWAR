// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Crashes push, spin and break things the way mass says they should.

#include "TestHarness.h"
#include "SpacewarCore/SiteSimulation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

using namespace SpacewarCore;

namespace
{
constexpr double kDt = SiteSimulation::kStepSeconds;

SiteConfig Quiet()
{
    SiteConfig c;
    c.maxRaiders = 0;
    c.ringRocks = 0;
    c.clusterRocks = 0;
    return c;
}

SiteConfig EmptySpace(const Vec3d& velocity = {})
{
    SiteConfig c = Quiet();
    c.plumb.positionMeters = {1e12, 0.0, 0.0};
    c.playerStart = {};
    c.playerStartVelocity = velocity;
    return c;
}

// One crash of the Kestrel with one rock, seen up to half a second after it.
struct Crash
{
    double speed = 0.0;
    double damage = 0.0;
    Vec3d shipVelocity{};
    Vec3d shipRates{};     // straight after the hit, before the pilot's controls calm it down
    Vec3d rockVelocity{};
    double rockMass = 0.0;
    double shipMass = 0.0;
    int events = 0;
    int broken = 0;
    bool bLoose = false;
};

Crash Ram(const Vec3d& shipVelocity, const Vec3d& rockAt, double radius, double seconds = 12.0)
{
    SiteSimulation sim(EmptySpace(shipVelocity));
    sim.TakeEvents();
    const Rock& rock = sim.AddRock(rockAt, radius);
    Crash crash;
    crash.rockMass = rock.massTonnes;
    crash.shipMass = sim.Player().massTonnes;
    int after = -1;
    for (int i = 0; i < static_cast<int>(seconds / kDt) && after != 0; ++i)
    {
        sim.StepOnce({});
        for (const SiteEvent& e : sim.TakeEvents())
        {
            if (e.kind == SiteEventKind::Collision)
            {
                ++crash.events;
                crash.speed = std::max(crash.speed, e.size);
                if (after < 0)
                {
                    after = 60;
                    crash.shipRates = sim.Player().body.bodyRatesRadPs;
                    crash.shipVelocity = sim.Player().body.velocityMps;
                    crash.rockVelocity = sim.Rocks()[0].velocityMps;
                }
            }
            if (e.kind == SiteEventKind::RockBroken) { ++crash.broken; }
        }
        after -= after > 0 ? 1 : 0;
    }
    crash.damage = 160.0 - sim.Player().hull - sim.Player().shield;
    crash.bLoose = !sim.Rocks().empty() && sim.Rocks()[0].bLoose;
    return crash;
}

bool Finite(const Vec3d& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

bool Sane(const RigidState& b)
{
    const double q = b.orientation.w * b.orientation.w + b.orientation.x * b.orientation.x + b.orientation.y * b.orientation.y
        + b.orientation.z * b.orientation.z;
    return Finite(b.positionMeters) && Finite(b.velocityMps) && Finite(b.bodyRatesRadPs) && std::abs(q - 1.0) < 1e-6
        && b.bodyRatesRadPs.Length() < 3.0;
}

// How far the surfaces are apart; negative when they overlap.
double Gap(const Craft& craft, const Vec3d& centre, double radius)
{
    const Vec3d forward = craft.body.orientation.Forward();
    const double along = std::clamp((centre - craft.body.positionMeters).Dot(forward), -craft.halfLengthMeters, craft.halfLengthMeters);
    return (centre - craft.body.positionMeters - forward * along).Length() - craft.hitRadiusMeters - radius;
}

// Kills a craft the way a weapon would.
void Kill(SiteSimulation& sim, Craft& craft) { sim.Hit(craft, 1e4, craft.body.positionMeters); }
} // namespace

SW_TEST(SiteCollisions, ACrashKeepsTheMomentum)
{
    for (const double offset : {0.0, 9.0, 16.0})
    {
        const Crash c = Ram({60.0, 0.0, 0.0}, {120.0, offset, 0.4 * offset}, 14.0);
        SW_EXPECT_TRUE(c.events >= 1);
        const Vec3d before = Vec3d{60.0, 0.0, 0.0} * c.shipMass;
        const Vec3d after = c.shipVelocity * c.shipMass + c.rockVelocity * c.rockMass;
        SW_EXPECT_NEAR((after - before).Length() / before.Length(), 0.0, 1e-9);
    }

    // Ship against ship.
    SiteSimulation sim(EmptySpace({120.0, 0.0, 0.0}));
    sim.SpawnRaider({93.0, 12.0, 3.0}, {});
    sim.TakeEvents();
    Vec3d before;
    for (int i = 0; i < 300; ++i)
    {
        // The raider flies itself, so only the step of the crash can be compared.
        before = sim.Player().body.velocityMps;
        const Vec3d raiderBefore = sim.Raiders()[0].craft.body.velocityMps;
        sim.StepOnce({});
        int hits = 0;
        for (const SiteEvent& e : sim.TakeEvents()) { hits += e.kind == SiteEventKind::Collision ? 1 : 0; }
        if (hits > 0)
        {
            SW_EXPECT_EQ(hits, 2); // one for each of them
            const double player = (sim.Player().body.velocityMps - before).Length() * 9000.0;
            const double raider = (sim.Raiders()[0].craft.body.velocityMps - raiderBefore).Length() * 1800.0;
            SW_EXPECT_NEAR(raider / player, 1.0, 0.05); // within its own engine's push in that step
            SW_EXPECT_TRUE(sim.Player().shield < 60.0 && sim.Raiders()[0].craft.shield < 25.0);
            const double mine = 160.0 - sim.Player().shield - sim.Player().hull;
            const double its = 80.0 - sim.Raiders()[0].craft.shield - sim.Raiders()[0].craft.hull;
            SW_EXPECT_TRUE(its > 3.0 * mine); // the small one comes off far worse
            return;
        }
    }
    SW_EXPECT_TRUE(false);
}

SW_TEST(SiteCollisions, SmallRocksFlyOffAndBigOnesDoNot)
{
    const Crash pebble = Ram({40.0, 0.0, 0.0}, {120.0, 0.0, 0.0}, 4.0);
    SW_EXPECT_TRUE(pebble.rockVelocity.x > 40.0);
    SW_EXPECT_TRUE(pebble.bLoose);
    SW_EXPECT_TRUE(pebble.shipVelocity.x > 32.0); // the ship ploughs on
    const Crash wall = Ram({40.0, 0.0, 0.0}, {160.0, 0.0, 0.0}, 80.0);
    SW_EXPECT_TRUE(wall.rockVelocity.Length() < 0.2);
    SW_EXPECT_FALSE(wall.bLoose);
    SW_EXPECT_NEAR(wall.shipVelocity.x, -0.35 * 40.0, 0.5);
    SW_EXPECT_NEAR(wall.damage, 22.0, 0.5);          // closing speed times .55
    SW_EXPECT_TRUE(pebble.damage < 0.2 * wall.damage);
    SW_EXPECT_TRUE(pebble.damage > 0.0);
}

SW_TEST(SiteCollisions, StruckRocksFallAndUntouchedOnesHang)
{
    SiteConfig c = Quiet();
    c.playerStart = {-9000.0, 0.0, 0.0};
    c.playerStartVelocity = {};
    SiteSimulation sim(c);
    sim.AddRock({2000.0, 0.0, 0.0}, 12.0);
    sim.AddRock({0.0, 2000.0, 0.0}, 12.0);
    sim.MutableRocks()[1].bLoose = true;
    for (int i = 0; i < 120 * 5; ++i) { sim.StepOnce({}); }
    SW_EXPECT_NEAR(sim.Rocks()[0].positionMeters.x, 2000.0, 1e-9);
    SW_EXPECT_TRUE(sim.Rocks()[1].positionMeters.y < 1000.0);
    for (int i = 0; i < 120 * 10; ++i) { sim.StepOnce({}); }
    SW_EXPECT_EQ(sim.Rocks().size(), size_t{1}); // swallowed
}

SW_TEST(SiteCollisions, OffCentreHitsTurnTheShipTheRightWay)
{
    // Drifting to the right (+Y) onto a rock beside the nose: the nose is stopped, so it swings left.
    const Crash rightNose = Ram({0.0, 15.0, 0.0}, {28.0, 60.0, 0.0}, 30.0);
    SW_EXPECT_TRUE(rightNose.shipRates.z < -0.1);
    const Crash rightTail = Ram({0.0, 15.0, 0.0}, {-28.0, 60.0, 0.0}, 30.0);
    SW_EXPECT_TRUE(rightTail.shipRates.z > 0.1);
    const Crash leftNose = Ram({0.0, -15.0, 0.0}, {28.0, -60.0, 0.0}, 30.0);
    SW_EXPECT_TRUE(leftNose.shipRates.z > 0.1);
    const Crash leftTail = Ram({0.0, -15.0, 0.0}, {-28.0, -60.0, 0.0}, 30.0);
    SW_EXPECT_TRUE(leftTail.shipRates.z < -0.1);
    // Sinking onto a rock under the nose: the nose is thrown up. Under the tail: the nose drops.
    const Crash under = Ram({0.0, 0.0, -15.0}, {28.0, 0.0, -60.0}, 30.0);
    SW_EXPECT_TRUE(under.shipRates.y > 0.1);
    const Crash underTail = Ram({0.0, 0.0, -15.0}, {-28.0, 0.0, -60.0}, 30.0);
    SW_EXPECT_TRUE(underTail.shipRates.y < -0.1);
    // Sinking onto a rock under the right wing lifts that wing: a roll to the left.
    const Crash wing = Ram({0.0, 0.0, -15.0}, {0.0, 26.0, -50.0}, 30.0);
    SW_EXPECT_TRUE(wing.shipRates.x < -0.05);
    const Crash otherWing = Ram({0.0, 0.0, -15.0}, {0.0, -26.0, -50.0}, 30.0);
    SW_EXPECT_TRUE(otherWing.shipRates.x > 0.05);
    // Dead centre: no turn worth mentioning.
    const Crash centre = Ram({0.0, 0.0, -15.0}, {0.0, 0.0, -60.0}, 30.0);
    SW_EXPECT_TRUE(centre.shipRates.Length() < 0.01);
    // Dramatic at worst, never hopeless.
    const Crash worst = Ram({0.0, 200.0, 0.0}, {32.0, 90.0, 0.0}, 60.0);
    SW_EXPECT_TRUE(worst.shipRates.Length() > 1.0 && worst.shipRates.Length() < 1.61);
}

SW_TEST(SiteCollisions, TheControlsRecoverFromASpin)
{
    SiteSimulation sim(EmptySpace({0.0, 35.0, 0.0}));
    sim.AddRock({30.0, 90.0, 5.0}, 60.0);
    double fastest = 0.0;
    for (int i = 0; i < 120 * 6; ++i)
    {
        sim.StepOnce({});
        fastest = std::max(fastest, sim.Player().body.bodyRatesRadPs.Length());
    }
    SW_EXPECT_TRUE(fastest > 0.4);
    SW_EXPECT_TRUE(sim.Player().body.bodyRatesRadPs.Length() < 1e-6);
    SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying);
}

SW_TEST(SiteCollisions, AScrapeIsFarMilderThanAHeadOnCrash)
{
    const Crash headOn = Ram({100.0, 0.0, 0.0}, {200.0, 0.0, 0.0}, 80.0);
    const Crash scrape = Ram({100.0, 0.0, 0.0}, {200.0, 12.0, -87.0}, 80.0); // along the belly
    SW_EXPECT_TRUE(headOn.damage > 50.0);
    SW_EXPECT_TRUE(scrape.events >= 1);
    SW_EXPECT_TRUE(scrape.damage > 0.0 && scrape.damage < 0.35 * headOn.damage);
    SW_EXPECT_TRUE(scrape.shipVelocity.x > 70.0 && scrape.shipVelocity.x < 99.0); // it goes on, slower
    SW_EXPECT_TRUE(std::abs(scrape.shipRates.x) > 0.01);                          // and rolls
    SW_EXPECT_TRUE(scrape.events < 6);                                            // without a storm of events
}

SW_TEST(SiteCollisions, NothingIsJumpedOverAtFullSpeed)
{
    for (int k = 0; k < 24; ++k)
    {
        // Every phase of the step, and sideways so the thin part of the hull meets a 10 m rock.
        SiteConfig c = EmptySpace({0.0, 1200.0, 0.0});
        SiteSimulation sim(c);
        sim.AddRock({5.0, 400.0 + k * 0.45, 2.0}, 10.0);
        sim.TakeEvents();
        int hits = 0;
        for (int i = 0; i < 60; ++i)
        {
            sim.StepOnce({});
            for (const SiteEvent& e : sim.TakeEvents())
            {
                hits += e.kind == SiteEventKind::Collision && e.size > 400.0 ? 1 : 0; // the swept wing meets it at an angle
            }
        }
        SW_EXPECT_TRUE(hits >= 1); // the wing first, and then perhaps the hull
        SW_EXPECT_TRUE(sim.Player().state != CraftState::Flying);
    }
    // Far faster than any engine, as in a cruise that went wrong: still a crash.
    for (int k = 0; k < 24; ++k)
    {
        SiteSimulation sim(EmptySpace({30000.0, 0.0, 0.0}));
        sim.AddRock({5000.0 + k * 11.0, 3.0, 0.0}, 10.0);
        sim.TakeEvents();
        bool hit = false;
        for (int i = 0; i < 40; ++i)
        {
            sim.StepOnce({});
            for (const SiteEvent& e : sim.TakeEvents()) { hit = hit || e.kind == SiteEventKind::Collision; }
        }
        SW_EXPECT_TRUE(hit);
    }
    // And a near miss at that speed is a miss.
    SiteSimulation miss(EmptySpace({1200.0, 0.0, 0.0}));
    miss.AddRock({600.0, 0.0, -21.0}, 10.0);
    for (int i = 0; i < 240; ++i) { miss.StepOnce({}); }
    SW_EXPECT_NEAR(miss.Player().shield, 60.0, 1e-9);
}

SW_TEST(SiteCollisions, PressingAgainstARockIsCalm)
{
    for (const double offset : {0.0, 25.0})
    {
        SiteSimulation sim(EmptySpace());
        sim.AddRock({180.0, offset, 0.0}, 100.0);
        sim.TakeEvents();
        PilotCommand push;
        push.thrust.x = 1.0;
        int events = 0;
        double worstJump = 0.0;
        double deepest = 0.0;
        double restless = 0.0;
        Vec3d previousVelocity{};
        for (int i = 0; i < 120 * 20; ++i)
        {
            sim.StepOnce(push);
            const RigidState& b = sim.Player().body;
            deepest = std::min(deepest, Gap(sim.Player(), sim.Rocks()[0].positionMeters, 100.0));
            worstJump = std::max(worstJump, (b.positionMeters - sim.PlayerPrevious().positionMeters).Length());
            if (i > 120 * 12 && offset == 0.0)
            {
                restless = std::max(restless, (b.velocityMps - previousVelocity).Length());
            }
            previousVelocity = b.velocityMps;
            for (const SiteEvent& e : sim.TakeEvents()) { events += e.kind == SiteEventKind::Collision ? 1 : 0; }
        }
        SW_EXPECT_TRUE(deepest > -0.01);      // never inside
        SW_EXPECT_TRUE(worstJump < 5.0);      // never thrown
        SW_EXPECT_TRUE(events <= 8);          // the first bounces only
        SW_EXPECT_TRUE(restless < 0.02);      // and it comes to rest
        SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying);
    }
}

SW_TEST(SiteCollisions, AHullThatFailsBlowsUpFromInsideAndThenComesApart)
{
    for (const bool bPlayer : {true, false})
    {
        SiteSimulation sim(EmptySpace({120.0, 30.0, 0.0}));
        sim.SpawnRaider({0.0, 3000.0, 0.0}, {10.0, -20.0, 5.0});
        const uint32_t id = bPlayer ? SiteSimulation::kPlayerId : sim.Raiders()[0].craft.id;
        const WreckModel model = bPlayer ? WreckModel::Kestrel : WreckModel::Raider;
        Craft& craft = bPlayer ? sim.MutablePlayer() : sim.MutableRaiders()[0].craft;
        sim.TakeEvents();
        Kill(sim, craft);
        SW_EXPECT_TRUE(craft.state == CraftState::Breaking);
        const Vec3d velocity = craft.body.velocityMps;
        const double mass = craft.massTonnes;
        const double fuse = craft.breakingSeconds;
        std::vector<double> blasts;
        double apart = -1.0;
        double tumble = 0.0;
        Quatd last = craft.body.orientation;
        for (int i = 0; i < 120 * 3 && apart < 0.0; ++i)
        {
            const double before = sim.Wreckage().empty() && (bPlayer || !sim.Raiders().empty()) ? craft.body.bodyRatesRadPs.Length() : 0.0;
            last = bPlayer || !sim.Raiders().empty() ? craft.body.orientation : last;
            SW_EXPECT_TRUE(before >= tumble - 1e-9); // faster and faster
            tumble = before;
            sim.StepOnce({});
            for (const SiteEvent& e : sim.TakeEvents())
            {
                const double t = (i + 1) * kDt;
                if (e.kind == SiteEventKind::InternalBlast && e.craftId == id)
                {
                    blasts.push_back(t);
                    SW_EXPECT_TRUE(e.size > 1.0 && e.size < 15.0);
                    SW_EXPECT_TRUE((e.velocityMps - velocity).Length() < 80.0);
                }
                if (e.kind == SiteEventKind::CraftDestroyed && e.craftId == id)
                {
                    SW_EXPECT_TRUE(apart < 0.0); // once
                    apart = t;
                }
            }
        }
        SW_EXPECT_NEAR(apart, fuse, 0.03);
        SW_EXPECT_TRUE(blasts.size() >= 5 && blasts.size() <= 25);
        for (size_t i = 2; i < blasts.size(); ++i)
        {
            SW_EXPECT_TRUE(blasts[i] - blasts[i - 1] <= blasts[i - 1] - blasts[i - 2] + 1.5 * kDt);
        }
        SW_EXPECT_TRUE(tumble > 0.2);

        // The pieces.
        const std::vector<WreckPart>& parts = WreckParts(model);
        SW_EXPECT_EQ(sim.Wreckage().size(), parts.size());
        double massNow = 0.0;
        Vec3d momentum{};
        for (size_t i = 0; i < parts.size(); ++i)
        {
            const WreckPiece& p = sim.Wreckage()[i];
            SW_EXPECT_EQ(p.part, static_cast<int32_t>(i));
            SW_EXPECT_TRUE(p.craftId == id && p.model == model);
            SW_EXPECT_NEAR(p.massTonnes, parts[i].massShare * mass, 1e-6);
            massNow += p.massTonnes;
            momentum += p.body.velocityMps * p.massTonnes;
            SW_EXPECT_TRUE((p.body.velocityMps - velocity).Length() < 110.0);
            SW_EXPECT_TRUE(p.body.bodyRatesRadPs.Length() < 1.2);
        }
        SW_EXPECT_NEAR(massNow, mass, 1e-6);
        // A tumbling ship does not turn exactly about its centre of mass, hence the few metres a second.
        SW_EXPECT_TRUE((momentum / massNow - velocity).Length() < 15.0);

        // They drift apart and are gone in the end.
        auto spread = [&sim] {
            double widest = 0.0;
            for (const WreckPiece& p : sim.Wreckage())
            {
                widest = std::max(widest, (p.body.positionMeters - sim.Wreckage()[2].body.positionMeters).Length());
            }
            return widest;
        };
        const double early = spread();
        for (int i = 0; i < 240; ++i) { sim.StepOnce({}); }
        SW_EXPECT_TRUE(spread() > early + 20.0);
        if (bPlayer) { SW_EXPECT_EQ(sim.PlayerLosses(), 1); } else { SW_EXPECT_TRUE(sim.Raiders().empty()); }
        for (int i = 0; i < 120 * 95; ++i) { sim.StepOnce({}); }
        SW_EXPECT_TRUE(sim.Wreckage().empty());
    }
}

SW_TEST(SiteCollisions, WreckPartsMatchTheModels)
{
    const char* kestrel[] = {"Nose", "Fore", "Mid", "Engines", "WingLeft", "WingRight", "TipLeft", "TipRight", "FinLeft", "FinRight"};
    const char* raider[] = {"Nose", "Body", "Drive", "ClawLeft", "ClawRight", "FinLeft", "FinRight"};
    auto check = [](const std::vector<WreckPart>& parts, const char* const* names, size_t count) {
        SW_EXPECT_EQ(parts.size(), count);
        double share = 0.0;
        for (size_t i = 0; i < count; ++i)
        {
            SW_EXPECT_EQ(std::strcmp(parts[i].name, names[i]), 0);
            share += parts[i].massShare;
            if (std::strstr(names[i], "Left")) { SW_EXPECT_TRUE(parts[i].centreMeters.y < 0.0); }
            if (std::strstr(names[i], "Right")) { SW_EXPECT_TRUE(parts[i].centreMeters.y > 0.0); }
        }
        SW_EXPECT_NEAR(share, 1.0, 1e-9);
    };
    check(WreckParts(WreckModel::Kestrel), kestrel, 10);
    check(WreckParts(WreckModel::Raider), raider, 7);
}

SW_TEST(SiteCollisions, ThePlumbDrawsAWreckOut)
{
    SiteConfig c = Quiet();
    c.playerStart = {650.0, 0.0, 0.0};
    c.playerStartVelocity = {-50.0, 0.0, 0.0};
    SiteSimulation sim(c);
    for (int i = 0; i < 120 && sim.Wreckage().empty(); ++i) { sim.StepOnce({}); }
    SW_EXPECT_EQ(sim.Wreckage().size(), size_t{10});
    SW_EXPECT_EQ(sim.PlayerLosses(), 1);
    // The nose points away from the Plumb here, the engines toward it.
    const double nose = sim.Wreckage()[0].body.velocityMps.x;
    const double engines = sim.Wreckage()[3].body.velocityMps.x;
    SW_EXPECT_TRUE(nose - engines > 120.0);
    for (int i = 0; i < 120 * 4; ++i) { sim.StepOnce({}); }
    SW_EXPECT_TRUE(sim.Wreckage().size() < 10); // and then takes it
}

SW_TEST(SiteCollisions, ABrokenRockBecomesSmallerOnes)
{
    int fewest = 99;
    int most = 0;
    for (uint32_t seed = 1; seed <= 30; ++seed)
    {
        SiteConfig c = EmptySpace({40.0, 0.0, 0.0});
        c.seed = seed;
        SiteSimulation sim(c);
        Rock& rock = sim.AddRock({130.0, 0.0, 0.0}, 14.0);
        rock.strength = 0.5; // nearly done for
        sim.AddRock({0.0, 5000.0, 0.0}, 30.0);
        const uint32_t other = sim.Rocks()[1].id;
        sim.TakeEvents();
        int broken = 0;
        for (int i = 0; i < 120 * 4 && broken == 0; ++i)
        {
            sim.StepOnce({});
            for (const SiteEvent& e : sim.TakeEvents())
            {
                if (e.kind == SiteEventKind::RockBroken)
                {
                    ++broken;
                    SW_EXPECT_NEAR(e.size, 14.0, 1e-9);
                }
            }
        }
        SW_EXPECT_EQ(broken, 1);
        SW_EXPECT_EQ(sim.Rocks()[1].id, other); // nobody else changes places
        double volume = 0.0;
        Vec3d momentum{};
        double mass = 0.0;
        int count = 0;
        for (size_t i = 0; i < sim.Rocks().size(); ++i)
        {
            const Rock& r = sim.Rocks()[i];
            if (i == 1) { continue; }
            ++count;
            volume += r.radiusMeters * r.radiusMeters * r.radiusMeters;
            mass += r.massTonnes;
            momentum += r.velocityMps * r.massTonnes;
            SW_EXPECT_TRUE(r.radiusMeters >= 2.5 && r.radiusMeters < 14.0);
            SW_EXPECT_TRUE(r.bLoose && r.strength > 0.0);
            SW_EXPECT_TRUE(r.velocityMps.Length() < 80.0);
        }
        fewest = std::min(fewest, count);
        most = std::max(most, count);
        SW_EXPECT_TRUE(volume > 0.85 * 14.0 * 14.0 * 14.0 && volume <= 14.0 * 14.0 * 14.0);
        // Together they still move like the rock that was hit.
        const Vec3d total = momentum + sim.Player().body.velocityMps * 9000.0;
        SW_EXPECT_NEAR(total.x / (40.0 * 9000.0), 1.0, 0.08);
        // A second later they are clear of each other.
        for (int i = 0; i < 120 * 2; ++i) { sim.StepOnce({}); }
        for (size_t i = 0; i < sim.Rocks().size(); ++i)
        {
            for (size_t k = 0; k < i; ++k)
            {
                const double gap = (sim.Rocks()[i].positionMeters - sim.Rocks()[k].positionMeters).Length() - sim.Rocks()[i].radiusMeters - sim.Rocks()[k].radiusMeters;
                SW_EXPECT_TRUE(gap > -0.1);
            }
        }
    }
    SW_EXPECT_TRUE(fewest == 3 && most == 6);
}

SW_TEST(SiteCollisions, RamsBreakRocksAtSpeedButNotGently)
{
    SW_EXPECT_EQ(Ram({20.0, 0.0, 0.0}, {120.0, 0.0, 0.0}, 9.0).broken, 0);
    SW_EXPECT_TRUE(Ram({200.0, 0.0, 0.0}, {300.0, 0.0, 0.0}, 9.0).broken >= 1);
    SW_EXPECT_EQ(Ram({200.0, 0.0, 0.0}, {300.0, 0.0, 0.0}, 80.0).broken, 0);
}

SW_TEST(SiteCollisions, FlyingRocksAndWreckageHurt)
{
    // A rock flung at a parked ship.
    SiteSimulation sim(EmptySpace());
    Rock& rock = sim.AddRock({0.0, 200.0, 0.0}, 8.0);
    rock.velocityMps = {0.0, -80.0, 0.0};
    sim.SpawnRaider({0.0, 0.0, 9000.0}, {});
    for (int i = 0; i < 120 * 4; ++i) { sim.StepOnce({}); }
    SW_EXPECT_TRUE(sim.Player().shield + sim.Player().hull < 150.0);
    SW_EXPECT_TRUE(sim.Player().body.velocityMps.y < -5.0); // and shoves it

    // A raider's engine block at speed does too, and a slow one does not.
    for (const double speed : {150.0, 3.0})
    {
        SiteSimulation field(EmptySpace());
        Raider& raider = field.SpawnRaider({0.0, 60.0 + speed * 1.3, 0.0}, {0.0, -speed, 0.0});
        Kill(field, raider.craft);
        field.TakeEvents();
        int wreckHits = 0;
        for (int i = 0; i < 120 * 4; ++i)
        {
            field.StepOnce({});
            for (const SiteEvent& e : field.TakeEvents())
            {
                wreckHits += e.kind == SiteEventKind::WreckHit ? 1 : 0;
                SW_EXPECT_TRUE(e.kind != SiteEventKind::WreckHit || e.size > 4.0);
            }
        }
        const double damage = 160.0 - field.Player().shield - field.Player().hull;
        if (speed > 100.0)
        {
            SW_EXPECT_TRUE(wreckHits >= 1 && wreckHits < 40);
            SW_EXPECT_TRUE(damage > 2.0);
        }
        else
        {
            SW_EXPECT_TRUE(damage < 10.0);
        }
    }
}

SW_TEST(SiteCollisions, TheAsteroidFieldIsAliveButStaysPut)
{
    SiteConfig c;
    c.maxRaiders = 0;
    c.playerStartVelocity = {};
    c.playerStart = {-9000.0, 0.0, 600.0};
    SiteSimulation sim(c);
    const std::vector<Rock> before = sim.Rocks();
    SW_EXPECT_TRUE(before.size() > 300);
    for (size_t i = 0; i < before.size(); ++i)
    {
        SW_EXPECT_TRUE(before[i].velocityMps.Length() <= 1.5 && before[i].spinRadPs.Length() <= 0.36);
        SW_EXPECT_NEAR(before[i].massTonnes / (2.6 * 4.18879 * std::pow(before[i].radiusMeters, 3.0)), 1.0, 1e-3);
        for (size_t k = 0; k < i; ++k)
        {
            SW_EXPECT_TRUE((before[i].positionMeters - before[k].positionMeters).Length() > before[i].radiusMeters + before[k].radiusMeters - 0.5);
        }
    }
    PilotCommand hold;
    hold.bBrake = true;
    for (int i = 0; i < 120 * 30; ++i) { sim.StepOnce(hold); }
    SW_EXPECT_EQ(sim.Rocks().size(), before.size());
    int turned = 0;
    for (size_t i = 0; i < before.size(); ++i)
    {
        SW_EXPECT_TRUE((sim.Rocks()[i].positionMeters - before[i].positionMeters).Length() < 60.0);
        SW_EXPECT_FALSE(sim.Rocks()[i].bLoose);
        const Quatd& a = before[i].orientation;
        const Quatd& b = sim.Rocks()[i].orientation;
        turned += std::abs(a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z) < 0.999 ? 1 : 0;
    }
    SW_EXPECT_TRUE(turned > 300);
}

SW_TEST(SiteCollisions, AWedgedShipStaysOutOfBothRocks)
{
    SiteSimulation sim(EmptySpace());
    sim.AddRock({150.0, 62.0, 0.0}, 60.0);
    sim.AddRock({150.0, -62.0, 0.0}, 60.0);
    PilotCommand push;
    push.thrust.x = 1.0;
    int events = 0;
    sim.TakeEvents();
    for (int i = 0; i < 120 * 15; ++i)
    {
        sim.StepOnce(push);
        for (const Rock& r : sim.Rocks()) { SW_EXPECT_TRUE(Gap(sim.Player(), r.positionMeters, r.radiusMeters) > -0.35); }
        SW_EXPECT_TRUE(Sane(sim.Player().body));
        SW_EXPECT_TRUE(sim.Player().body.velocityMps.Length() < 250.0);
        for (const SiteEvent& e : sim.TakeEvents()) { events += e.kind == SiteEventKind::Collision ? 1 : 0; }
    }
    SW_EXPECT_TRUE(events < 20);
}

SW_TEST(SiteCollisions, LongWildFlightsStaySane)
{
    for (uint32_t seed = 1; seed <= 5; ++seed)
    {
        SiteConfig c;
        c.seed = seed;
        c.firstRaiderSeconds = 2.0;
        c.nextRaiderSeconds = 2.0;
        c.restartSeconds = 2.0;
        // Start inside the cluster or the ring, where there is something to hit.
        c.playerStart = seed % 2 ? Vec3d{-6700.0, 1600.0, 450.0} : Vec3d{-4300.0, 300.0, 0.0};
        SiteSimulation sim(c);
        uint32_t random = seed * 7919u;
        auto next = [&random] {
            random = random * 1664525u + 1013904223u;
            return static_cast<double>(random >> 8) / 16777216.0;
        };
        PilotCommand cmd;
        int collisions = 0;
        for (int i = 0; i < 120 * 50; ++i)
        {
            if (i % 90 == 0)
            {
                cmd.thrust = {next() * 1.5 - 0.3, next() - 0.5, next() - 0.5};
                cmd.pitchUp = next() * 2.0 - 1.0;
                cmd.yawRight = next() * 2.0 - 1.0;
                cmd.rollRight = next() * 2.0 - 1.0;
                cmd.bBoost = next() > 0.7;
                cmd.bFire = next() > 0.5;
                cmd.bAssist = next() > 0.3;
                cmd.weapon = static_cast<WeaponKind>(static_cast<int>(next() * 3.99));
            }
            if (i % 400 == 200) // something to run into, now and then flung at the ship
            {
                const RigidState& b = sim.Player().body;
                const double ahead = 150.0 + b.velocityMps.Length() * 1.5;
                const Vec3d way = (b.velocityMps + b.orientation.Forward() * 20.0).Normalized();
                Rock& rock = sim.AddRock(b.positionMeters + way * ahead + Vec3d{next() - 0.5, next() - 0.5, next() - 0.5} * 30.0,
                                         3.0 + 30.0 * next() * next());
                rock.velocityMps = next() > 0.6 ? way * (-250.0 * next()) : Vec3d{};
            }
            if (i % 2400 == 1200) { Kill(sim, sim.MutablePlayer()); }
            if (i % 1700 == 900 && !sim.Raiders().empty()) { Kill(sim, sim.MutableRaiders()[0].craft); }
            sim.StepOnce(cmd);
            size_t events = 0;
            for (const SiteEvent& e : sim.TakeEvents())
            {
                SW_EXPECT_TRUE(Finite(e.positionMeters) && Finite(e.velocityMps) && std::isfinite(e.size));
                collisions += e.kind == SiteEventKind::Collision ? 1 : 0;
                ++events;
            }
            SW_EXPECT_TRUE(events < 60);
            SW_EXPECT_TRUE(Sane(sim.Player().body));
            SW_EXPECT_TRUE(sim.Player().body.velocityMps.Length() < 3500.0);
            SW_EXPECT_TRUE(sim.Rocks().size() <= 520 && sim.Wreckage().size() <= 60);
            if (i % 12 == 0)
            {
                for (const Raider& r : sim.Raiders()) { SW_EXPECT_TRUE(Sane(r.craft.body)); }
                for (const WreckPiece& p : sim.Wreckage()) { SW_EXPECT_TRUE(Sane(p.body) && p.body.velocityMps.Length() < 3100.0); }
                for (const Rock& r : sim.Rocks())
                {
                    SW_EXPECT_TRUE(Finite(r.positionMeters) && Finite(r.velocityMps) && Finite(r.spinRadPs));
                    SW_EXPECT_TRUE(r.velocityMps.Length() < 3100.0 && std::isfinite(r.orientation.w));
                }
            }
        }
        SW_EXPECT_TRUE(collisions > 4);
    }
}

SW_TEST(SiteCollisions, CheapEnoughForEveryStep)
{
    // The difference between a full field and an empty one is what the rocks cost.
    auto cost = [](int32_t ring, int32_t cluster) {
        SiteConfig c = Quiet();
        c.ringRocks = ring;
        c.clusterRocks = cluster;
        SiteSimulation sim(c);
        PilotCommand hold;
        hold.bBrake = true;
        const auto begin = std::chrono::steady_clock::now();
        for (int i = 0; i < 1200; ++i) { sim.StepOnce(hold); }
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 1200.0;
    };
    const double milliseconds = std::min(cost(260, 90), cost(260, 90)) - cost(0, 0);
    SW_EXPECT_TRUE(milliseconds < 0.3);
}

SW_TEST(SiteCollisions, WingsAreSolidToo)
{
    // The rock is well clear of the hull but right in the way of the wing.
    for (const double side : {1.0, -1.0})
    {
        for (const double speed : {40.0, 900.0})
        {
            for (const double out : {20.0, 27.0, 35.0})
            {
                SiteSimulation sim(EmptySpace({speed, 0.0, 0.0}));
                sim.AddRock({150.0, side * out, 2.0}, 7.0);
                sim.TakeEvents();
                int hits = 0;
                double turned = 0.0;
                for (int i = 0; i < static_cast<int>(300.0 / speed / kDt) + 30; ++i)
                {
                    sim.StepOnce({});
                    for (const SiteEvent& e : sim.TakeEvents())
                    {
                        if (e.kind == SiteEventKind::Collision && hits++ == 0) { turned = sim.Player().body.bodyRatesRadPs.z; }
                    }
                }
                SW_EXPECT_TRUE(hits >= 1);
                SW_EXPECT_TRUE(turned * side > 0.02); // the wing that hits is dragged back
            }
        }
    }
    // And a rock beyond the wing tip is missed.
    SiteSimulation clear(EmptySpace({40.0, 0.0, 0.0}));
    clear.AddRock({150.0, 56.0, 2.0}, 7.0);
    for (int i = 0; i < 120 * 8; ++i) { clear.StepOnce({}); }
    SW_EXPECT_NEAR(clear.Player().shield, 60.0, 1e-9);
}
