// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Each weapon has its own job, and none of them is unfair.

#include "TestHarness.h"
#include "SpacewarCore/SiteSimulation.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

using namespace SpacewarCore;

namespace
{
constexpr double kDt = SiteSimulation::kStepSeconds;
constexpr uint32_t kSeeds[] = {1, 7, 23, 101, 4242, 90001};

enum class Plan { Passive, Blaster, Beam, Rail, Missile, RightOrder };

// Flies like a careful person: keeps a fighting distance, stays out of the Plumb's pull and away
// from rocks. The turning is left to the caller.
void KeepSafe(const SiteSimulation& sim, const Raider* raider, PilotCommand& cmd)
{
    const RigidState& b = sim.Player().body;
    Vec3d wanted{};
    if (raider)
    {
        const Vec3d to = raider->craft.body.positionMeters - b.positionMeters;
        wanted = raider->craft.body.velocityMps * 0.5 + to.Normalized() * std::clamp((to.Length() - 900.0) * 0.1, -60.0, 120.0);
    }
    const Vec3d out = b.positionMeters - sim.Config().plumb.positionMeters;
    wanted += out.Normalized() * std::max(0.0, 7500.0 - out.Length()) * 0.15;
    for (const Rock& rock : sim.Rocks())
    {
        const Vec3d away = b.positionMeters - rock.positionMeters;
        const double gap = away.Length() - rock.radiusMeters;
        if (gap < 350.0) { wanted += away.Normalized() * ((350.0 - gap) * 0.5); }
    }
    const Vec3d push = b.orientation.Conjugate().Rotate(wanted - b.velocityMps) * 0.05;
    cmd.thrust = push;
    cmd.bAssist = false;
}

// A scripted pilot: turns toward the nearest raider and fires when the nose is close. No dodging.
PilotCommand Autopilot(const SiteSimulation& sim, Plan plan, int step)
{
    PilotCommand cmd;
    const Raider* r = sim.NearestRaider();
    if (plan == Plan::Passive)
    {
        return cmd;
    }
    KeepSafe(sim, r, cmd);
    if (!r)
    {
        return cmd;
    }
    const RigidState& b = sim.Player().body;
    const Vec3d to = r->craft.body.positionMeters - b.positionMeters;
    const double distance = to.Length();
    cmd.weapon = plan == Plan::Beam ? WeaponKind::Beam : plan == Plan::Rail ? WeaponKind::Rail
        : plan == Plan::Missile ? WeaponKind::Missile : WeaponKind::Blaster;
    if (plan == Plan::RightOrder)
    {
        cmd.weapon = r->craft.shield > 2.0 ? WeaponKind::Beam : WeaponKind::Rail;
    }
    Vec3d aim = to.Normalized();
    double t = 0.0;
    if (cmd.weapon == WeaponKind::Blaster || cmd.weapon == WeaponKind::Rail)
    {
        sim.SolveAim(b.positionMeters, b.velocityMps, r->craft.body.positionMeters, r->craft.body.velocityMps,
                     cmd.weapon == WeaponKind::Rail ? SiteSimulation::kRailSpeed : SiteSimulation::kPlayerShotSpeed, aim, t);
    }
    const Vec3d local = b.orientation.Conjugate().Rotate(aim);
    cmd.yawRight = std::atan2(local.y, local.x) * 2.5;
    cmd.pitchUp = std::atan2(local.z, std::hypot(local.x, local.y)) * 2.5;
    switch (cmd.weapon)
    {
    case WeaponKind::Blaster: cmd.bFire = local.x > 0.985 && t < 3.0; break;
    case WeaponKind::Beam: cmd.bFire = local.x > 0.985 && distance < SiteSimulation::kBeamRangeMeters; break;
    case WeaponKind::Rail: cmd.bFire = local.x > 0.97 && distance < 5000.0; break;
    case WeaponKind::Missile: cmd.bFire = sim.Arms().lock01 >= 1.0 && distance < 3000.0 && sim.Missiles().size() < 4 && step % 10 == 0; break;
    }
    return cmd;
}

struct Duel
{
    double seconds = -1.0;      // from the first raider's arrival to its end
    double closeSeconds = -1.0; // the same from the first time it was within laser range
    double totalSeconds = 0.0;  // until the last one
    int kills = 0;
    int losses = 0;
    double hullLeft = 0.0;
};

Duel Fight(uint32_t seed, Plan plan, int kills, double limitSeconds, int missilesFrom = 2)
{
    SiteConfig c;
    c.seed = seed;
    c.firstRaiderSeconds = 8.0;
    c.ringRocks = 60; // the ring is far from these fights; a thinner one keeps the test quick
    c.raidersCarryMissilesFrom = missilesFrom;
    SiteSimulation sim(c);
    Duel duel;
    double arrived = -1.0;
    double close = -1.0;
    for (int i = 0; i < static_cast<int>(limitSeconds / kDt); ++i)
    {
        sim.StepOnce(Autopilot(sim, plan, i));
        sim.TakeEvents();
        const Raider* r = sim.NearestRaider();
        if (r && arrived < 0.0) { arrived = sim.Seconds(); }
        if (r && close < 0.0 && (r->craft.body.positionMeters - sim.Player().body.positionMeters).Length() < SiteSimulation::kBeamRangeMeters) { close = sim.Seconds(); }
        duel.hullLeft = sim.Player().hull;
        if (sim.RaidersDestroyed() == 1 && duel.seconds < 0.0)
        {
            duel.seconds = sim.Seconds() - arrived;
            duel.closeSeconds = sim.Seconds() - close;
        }
        if (sim.RaidersDestroyed() >= kills || sim.PlayerLosses() > 0) { break; }
    }
    duel.kills = sim.RaidersDestroyed();
    duel.losses = sim.PlayerLosses();
    duel.totalSeconds = sim.Seconds() - arrived;
    return duel;
}

SiteConfig OpenSpace()
{
    SiteConfig c;
    c.maxRaiders = 0;
    c.ringRocks = 0;
    c.clusterRocks = 0;
    c.plumb.positionMeters = {1e12, 0.0, 0.0};
    c.playerStart = {};
    c.playerStartVelocity = {};
    return c;
}

int Count(const std::vector<SiteEvent>& events, SiteEventKind kind, int64_t craftId = -1)
{
    return static_cast<int>(std::count_if(events.begin(), events.end(), [kind, craftId](const SiteEvent& e) {
        return e.kind == kind && (craftId < 0 || e.craftId == static_cast<uint32_t>(craftId));
    }));
}

// Steps and returns everything that happened.
std::vector<SiteEvent> Run(SiteSimulation& sim, double seconds, const PilotCommand& cmd = {})
{
    std::vector<SiteEvent> all = sim.TakeEvents();
    for (int i = 0; i < static_cast<int>(std::lround(seconds / kDt)); ++i)
    {
        sim.StepOnce(cmd);
        const std::vector<SiteEvent> some = sim.TakeEvents();
        all.insert(all.end(), some.begin(), some.end());
    }
    return all;
}

PilotCommand Trigger(WeaponKind weapon)
{
    PilotCommand cmd;
    cmd.weapon = weapon;
    cmd.bFire = true;
    return cmd;
}

// A target that stays put: keeping it the same every step takes its own steering out of the test.
void Hold(SiteSimulation& sim, const Vec3d& at, const Vec3d& velocity = {})
{
    for (Raider& r : sim.MutableRaiders())
    {
        r.craft.body.positionMeters = at;
        r.craft.body.velocityMps = velocity;
        r.craft.body.orientation = Quatd::Identity();
        r.phase = RaiderPhase::Approach;
    }
}

// A launcher that is not part of the fight, with its nose on the player.
Missile& EnemyMissile(SiteSimulation& sim, const Vec3d& from, const Vec3d& sideways = {})
{
    Craft shooter;
    shooter.id = 999;
    shooter.body.positionMeters = from;
    const Vec3d to = (sim.Player().body.positionMeters - from).Normalized();
    const Vec3d axis = Vec3d{1.0, 0.0, 0.0}.Cross(to);
    shooter.body.orientation = Quatd::FromAxisAngle(axis, std::atan2(axis.Length(), to.x));
    shooter.body.velocityMps = sim.Player().body.velocityMps + shooter.body.orientation.Rotate(sideways);
    return sim.LaunchMissile(shooter, {14.0, 0.0, -5.0}, SiteSimulation::kPlayerId);
}

// The turrets are only meant to be read; taking them away shows what the missile does by itself.
void RemoveTurrets(SiteSimulation& sim) { const_cast<std::vector<DefenceTurret>&>(sim.Turrets()).clear(); }

bool Finite(const Vec3d& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
} // namespace

SW_TEST(SiteWeapons, StartsReady)
{
    SiteSimulation sim;
    SW_EXPECT_TRUE(sim.Player().state == CraftState::Flying);
    SW_EXPECT_EQ(sim.Arms().missiles, 8);
    SW_EXPECT_NEAR(sim.Arms().railReload01, 1.0, 1e-9);
    SW_EXPECT_EQ(sim.Turrets().size(), size_t{2});
    SW_EXPECT_FALSE(sim.Beam().bOn);
}

SW_TEST(SiteWeapons, BlastersKeepTheirRhythmAndNeverTunnel)
{
    SiteSimulation sim(OpenSpace());
    const std::vector<SiteEvent> events = Run(sim, 5.0, Trigger(WeaponKind::Blaster));
    const int shots = Count(events, SiteEventKind::ShotFired, SiteSimulation::kPlayerId);
    SW_EXPECT_TRUE(shots >= 42 && shots <= 46); // nine a second

    // A head-on pass at 6 km/s: 50 m each step, so only a swept test can hit anything.
    SiteConfig c = OpenSpace();
    c.playerStartVelocity = {6000.0, 0.0, 0.0};
    SiteSimulation fast(c);
    fast.AddRock({9000.0, 0.0, 0.0}, 14.0);
    PilotCommand tap = Trigger(WeaponKind::Rail);
    std::vector<SiteEvent> seen;
    for (int i = 0; i < 120 && Count(seen, SiteEventKind::RailHit) == 0; ++i)
    {
        fast.MutablePlayer().body.positionMeters = {};
        fast.MutableArms().railCharge01 = 1.0;
        fast.StepOnce(tap);
        tap.bFire = false;
        const std::vector<SiteEvent> some = fast.TakeEvents();
        seen.insert(seen.end(), some.begin(), some.end());
    }
    SW_EXPECT_EQ(Count(seen, SiteEventKind::RailFired), 1);
    SW_EXPECT_EQ(Count(seen, SiteEventKind::RailHit, 0), 1);
    SW_EXPECT_EQ(Count(seen, SiteEventKind::RockHit), 1);
    for (const SiteEvent& e : seen)
    {
        if (e.kind == SiteEventKind::RailHit) { SW_EXPECT_NEAR((e.positionMeters - Vec3d{9000.0, 0.0, 0.0}).Length(), 14.0, 1.0); }
    }
}

SW_TEST(SiteWeapons, ShotsHitTheWholeLengthOfAHullAndNothingElse)
{
    for (const double along : {-36.0, 0.0, 36.0, 42.0})
    {
        SiteSimulation sim(OpenSpace());
        sim.SpawnRaider({2e4, 0.0, 0.0}, {});
        // The shot crosses in front of, through, or just past the capsule's rounded end at 37 m.
        const Vec3d ship{800.0, 0.0, 0.0};
        PilotCommand fire = Trigger(WeaponKind::Rail);
        sim.MutableArms().railCharge01 = 1.0;
        sim.MutablePlayer().body.positionMeters = {ship.x + along, -900.0, 2.0};
        sim.MutablePlayer().body.orientation = Quatd::FromAxisAngle({0.0, 0.0, 1.0}, kPi * 0.5);
        int hits = 0;
        for (int i = 0; i < 60; ++i)
        {
            Hold(sim, i == 0 ? Vec3d{2e4, 0.0, 0.0} : ship); // appears after the shot, so the gun does not swivel to it
            sim.StepOnce(fire);
            fire.bFire = false;
            hits += Count(sim.TakeEvents(), SiteEventKind::RailHit);
        }
        SW_EXPECT_EQ(hits, along < 40.0 ? 1 : 0);
    }
}

SW_TEST(SiteWeapons, LaserIsStraightAndStopsAtTheFirstSolidThing)
{
    SiteSimulation sim(OpenSpace());
    PilotCommand fire = Trigger(WeaponKind::Beam);
    sim.StepOnce(fire);
    SW_EXPECT_TRUE(sim.Beam().bOn && !sim.Beam().bHit);
    SW_EXPECT_NEAR((sim.Beam().toMeters - sim.Beam().fromMeters).Length(), SiteSimulation::kBeamRangeMeters, 1e-6);
    SW_EXPECT_NEAR(sim.Beam().fromMeters.x, 47.5, 1e-6);

    // Swivels onto a raider a few degrees off the nose, without lead.
    const Raider& raider = sim.SpawnRaider({}, {});
    const uint32_t id = raider.craft.id;
    const Vec3d at{1500.0, 130.0, 60.0};
    Hold(sim, at, {0.0, 200.0, 0.0});
    sim.StepOnce(fire);
    SW_EXPECT_TRUE(sim.Beam().bHit);
    SW_EXPECT_EQ(sim.Beam().hitCraftId, id);
    const Vec3d line = (sim.Beam().toMeters - sim.Beam().fromMeters).Normalized();
    const Vec3d now = (sim.Raiders()[0].craft.body.positionMeters - sim.Beam().fromMeters).Normalized();
    SW_EXPECT_TRUE(line.Dot(now) > 1.0 - 1e-9);

    // A rock in the way shields it.
    sim.AddRock({700.0, 60.0, 25.0}, 60.0);
    Hold(sim, at);
    sim.StepOnce(fire);
    SW_EXPECT_TRUE(sim.Beam().bHit);
    SW_EXPECT_EQ(sim.Beam().hitCraftId, uint32_t{0});
    SW_EXPECT_TRUE(sim.Beam().toMeters.x < 710.0);

    // Far outside the swivel it points where the nose points.
    Hold(sim, {900.0, 900.0, 0.0});
    sim.MutableRocks().clear();
    sim.StepOnce(fire);
    SW_EXPECT_FALSE(sim.Beam().bHit);
    SW_EXPECT_NEAR(sim.Beam().toMeters.y, 0.0, 1e-6);
    fire.bFire = false;
    sim.StepOnce(fire);
    SW_EXPECT_FALSE(sim.Beam().bOn);
}

SW_TEST(SiteWeapons, LaserOverheatsLocksAndComesBack)
{
    SiteSimulation sim(OpenSpace());
    const PilotCommand fire = Trigger(WeaponKind::Beam);
    std::vector<SiteEvent> events = Run(sim, 3.4, fire);
    SW_EXPECT_EQ(Count(events, SiteEventKind::BeamOverheated), 0);
    SW_EXPECT_TRUE(sim.Beam().bOn);
    events = Run(sim, 0.2, fire);
    SW_EXPECT_EQ(Count(events, SiteEventKind::BeamOverheated), 1);
    SW_EXPECT_TRUE(sim.Arms().bBeamOverheated && !sim.Beam().bOn);
    Run(sim, 2.8, fire); // holding the trigger does not help
    SW_EXPECT_FALSE(sim.Beam().bOn);
    Run(sim, 0.5, fire);
    SW_EXPECT_TRUE(sim.Beam().bOn);
    Run(sim, 5.0);
    SW_EXPECT_NEAR(sim.Arms().beamHeat01, 0.0, 1e-9);
}

SW_TEST(SiteWeapons, LaserBurnsShieldsFasterThanHulls)
{
    auto burn = [](double shield, double distance, int& pulses) {
        SiteSimulation sim(OpenSpace());
        Craft& target = sim.SpawnRaider({}, {}).craft;
        target.shield = target.shieldMax = shield;
        target.hull = target.hullMax = 1000.0;
        for (int i = 0; i < 120; ++i)
        {
            Hold(sim, {distance, 0.0, 0.0});
            sim.StepOnce(Trigger(WeaponKind::Beam));
        }
        const std::vector<SiteEvent> events = sim.TakeEvents();
        pulses = Count(events, SiteEventKind::ShieldHit) + Count(events, SiteEventKind::HullHit);
        const Craft& after = sim.Raiders()[0].craft;
        return (shield - after.shield) + (1000.0 - after.hull);
    };
    int pulses = 0;
    SW_EXPECT_NEAR(burn(1000.0, 800.0, pulses), 75.0 * 1.7, 1.0);
    SW_EXPECT_EQ(pulses, 12);
    SW_EXPECT_NEAR(burn(0.0, 800.0, pulses), 75.0 * 0.5, 1.0);
    const double far = burn(1000.0, 2500.0, pulses);
    SW_EXPECT_TRUE(far > 75.0 * 1.7 * 0.35 && far < 75.0 * 1.7 * 0.6); // weaker when it has spread
    SW_EXPECT_NEAR(burn(1000.0, 2700.0, pulses), 0.0, 1e-9);           // out of reach
}

SW_TEST(SiteWeapons, RailgunChargesFiresByItselfAndKicks)
{
    SiteSimulation sim(OpenSpace());
    const PilotCommand fire = Trigger(WeaponKind::Rail);
    std::vector<SiteEvent> events = Run(sim, 0.9, fire);
    SW_EXPECT_EQ(Count(events, SiteEventKind::RailFired), 0);
    SW_EXPECT_TRUE(sim.Arms().railCharge01 > 0.75);
    Run(sim, 0.35); // letting go wastes the charge
    SW_EXPECT_NEAR(sim.Arms().railCharge01, 0.0, 1e-9);
    events = Run(sim, 1.15, fire);
    SW_EXPECT_EQ(Count(events, SiteEventKind::RailFired, SiteSimulation::kPlayerId), 1);
    SW_EXPECT_EQ(Count(events, SiteEventKind::ShotFired), 0);
    SW_EXPECT_NEAR(sim.Player().body.velocityMps.x, -5.0, 0.01);
    SW_EXPECT_TRUE(sim.Arms().railReload01 < 0.1);
    events = Run(sim, 2.7, fire); // held, it goes on by itself
    SW_EXPECT_EQ(Count(events, SiteEventKind::RailFired), 1);
}

SW_TEST(SiteWeapons, RailgunFinishesANakedHullInOneHitAndAFreshShipInTwo)
{
    for (const double shield : {0.0, 40.0})
    {
        SiteSimulation sim(OpenSpace());
        Craft& target = sim.SpawnRaider({}, {}).craft;
        target.shield = target.shieldMax = shield;
        int hits = 0;
        for (int i = 0; i < 120 * 6 && !sim.Raiders().empty(); ++i)
        {
            if (sim.Raiders()[0].craft.state != CraftState::Flying) { break; }
            Hold(sim, {1800.0, 60.0, 0.0});
            sim.StepOnce(Trigger(WeaponKind::Rail));
            hits += Count(sim.TakeEvents(), SiteEventKind::RailHit);
        }
        SW_EXPECT_EQ(hits, shield > 0.0 ? 2 : 1);
    }
}

SW_TEST(SiteWeapons, MissilesNeedAFreshPressAndRunOut)
{
    SiteSimulation sim(OpenSpace());
    const PilotCommand hold = Trigger(WeaponKind::Missile);
    std::vector<SiteEvent> events = Run(sim, 3.0, hold);
    SW_EXPECT_EQ(Count(events, SiteEventKind::MissileLaunched, SiteSimulation::kPlayerId), 2); // one pair, however long it is held
    SW_EXPECT_EQ(sim.Arms().missiles, 6);

    // Hammering the button gives one pair a second and then nothing.
    int launched = 0;
    for (int i = 0; i < 120 * 4; ++i)
    {
        PilotCommand cmd = hold;
        cmd.bFire = i % 12 < 6;
        sim.StepOnce(cmd);
        launched += Count(sim.TakeEvents(), SiteEventKind::MissileLaunched);
    }
    SW_EXPECT_EQ(launched, 6);
    SW_EXPECT_EQ(sim.Arms().missiles, 0);

    sim.MutableArms().missiles = 1; // the last one goes alone
    sim.StepOnce({});
    sim.TakeEvents();
    sim.StepOnce(hold);
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::MissileLaunched), 1);

    // Another weapon's held trigger does not launch when the pilot switches over.
    sim.MutableArms().missiles = 8;
    Run(sim, 2.0, Trigger(WeaponKind::Blaster));
    SW_EXPECT_EQ(Count(Run(sim, 0.5, hold), SiteEventKind::MissileLaunched), 0);
}

SW_TEST(SiteWeapons, MissilesAreLoadedOneByOne)
{
    SiteSimulation sim(OpenSpace());
    Run(sim, 20.0);
    SW_EXPECT_EQ(sim.Arms().missiles, 8);
    SW_EXPECT_NEAR(sim.Arms().missileReload01, 1.0, 1e-9);
    sim.StepOnce(Trigger(WeaponKind::Missile));
    SW_EXPECT_EQ(sim.Arms().missiles, 6);
    Run(sim, 10.8);
    SW_EXPECT_EQ(sim.Arms().missiles, 6);
    Run(sim, 0.4);
    SW_EXPECT_EQ(sim.Arms().missiles, 7);
    Run(sim, 11.1);
    SW_EXPECT_EQ(sim.Arms().missiles, 8);
    Run(sim, 30.0);
    SW_EXPECT_EQ(sim.Arms().missiles, 8);
}

SW_TEST(SiteWeapons, LockBuildsInFrontFadesBehindAndStartsAgainForANewTarget)
{
    SiteSimulation sim(OpenSpace());
    const uint32_t id = sim.SpawnRaider({}, {}).craft.id;
    auto steps = [&sim](double seconds, const Vec3d& at) {
        for (int i = 0; i < static_cast<int>(seconds / kDt); ++i) { Hold(sim, at); sim.StepOnce({}); }
    };
    steps(0.7, {3000.0, 1000.0, 0.0});
    SW_EXPECT_TRUE(sim.Arms().lock01 > 0.8 && sim.Arms().lock01 < 1.0);
    steps(0.2, {3000.0, 1000.0, 0.0});
    SW_EXPECT_NEAR(sim.Arms().lock01, 1.0, 1e-9);
    SW_EXPECT_EQ(sim.Arms().lockId, id);
    steps(0.9, {1000.0, 1000.0, 0.0}); // 45 degrees off
    SW_EXPECT_NEAR(sim.Arms().lock01, 0.0, 1e-9);
    SW_EXPECT_EQ(sim.Arms().lockId, uint32_t{0});
    steps(1.5, {4800.0, 0.0, 0.0}); // too far
    SW_EXPECT_NEAR(sim.Arms().lock01, 0.0, 1e-9);
}

SW_TEST(SiteWeapons, LockedMissilesFindTheirTargetAndUnlockedOnesFlyStraight)
{
    int launched = 0;
    int hits = 0;
    double slowest = 0.0;
    double fastest = 0.0;
    for (const uint32_t seed : kSeeds)
    {
        SiteConfig c = OpenSpace();
        c.seed = seed;
        SiteSimulation sim(c);
        const double angle = static_cast<double>(seed % 7) * 0.9;
        Raider& r = sim.SpawnRaider({2600.0, 500.0 * std::cos(angle), 500.0 * std::sin(angle)}, {0.0, 120.0 * std::sin(angle), 90.0});
        r.craft.hull = r.craft.hullMax = 5000.0;
        PilotCommand cmd;
        cmd.weapon = WeaponKind::Missile;
        for (int i = 0; i < 120 * 12; ++i)
        {
            cmd.bFire = sim.Arms().lock01 >= 1.0 && launched < 2;
            sim.StepOnce(cmd);
            for (const SiteEvent& e : sim.TakeEvents())
            {
                launched += e.kind == SiteEventKind::MissileLaunched && e.craftId == SiteSimulation::kPlayerId;
                hits += e.kind == SiteEventKind::MissileHit && e.craftId != 0;
            }
            for (const Missile& m : sim.Missiles())
            {
                if (m.ageSeconds > 0.4) { fastest = std::max(fastest, (m.velocityMps - sim.Raiders()[0].craft.body.velocityMps).Length()); }
                else { slowest = std::max(slowest, (m.velocityMps - sim.Player().body.velocityMps).Length()); }
            }
        }
        launched = 0;
    }
    SW_EXPECT_TRUE(hits >= 11);                       // of twelve, against a ship that weaves
    SW_EXPECT_TRUE(slowest < 40.0);                   // they leave gently
    SW_EXPECT_TRUE(fastest > 500.0 && fastest < 780.0);

    SiteSimulation sim(OpenSpace());
    sim.StepOnce(Trigger(WeaponKind::Missile));
    Run(sim, 13.0);
    SW_EXPECT_EQ(sim.Missiles().size(), size_t{2});
    for (const Missile& m : sim.Missiles())
    {
        SW_EXPECT_TRUE(m.positionMeters.x > 6000.0 && std::abs(m.positionMeters.y) < 20.0);
    }
    Run(sim, 2.0);
    SW_EXPECT_TRUE(sim.Missiles().empty()); // they do not fly for ever
}

SW_TEST(SiteWeapons, MissilesBreakHullsButShieldsSoakThemUp)
{
    auto volley = [](double shield) {
        SiteSimulation sim(OpenSpace());
        Craft& target = sim.SpawnRaider({}, {}).craft;
        target.shield = target.shieldMax = shield;
        PilotCommand cmd;
        cmd.weapon = WeaponKind::Missile;
        bool bDead = false;
        int launched = 0;
        for (int i = 0; i < 120 * 8 && !bDead; ++i)
        {
            Hold(sim, {1500.0, 100.0, 0.0});
            cmd.bFire = sim.Arms().lock01 >= 1.0 && launched == 0;
            sim.StepOnce(cmd);
            launched += Count(sim.TakeEvents(), SiteEventKind::MissileLaunched, SiteSimulation::kPlayerId);
            bDead = sim.Raiders().empty() || sim.Raiders()[0].craft.state != CraftState::Flying;
        }
        return bDead;
    };
    SW_EXPECT_TRUE(volley(0.0));
    SW_EXPECT_FALSE(volley(40.0));
}

SW_TEST(SiteWeapons, RocksAndHardTurnsBeatEnemyMissiles)
{
    // 0: coasts, 1: full boost across its path, 2: stays behind a rock.
    auto hits = [](int plan) {
        int struck = 0;
        for (int k = 0; k < 24; ++k)
        {
            SiteSimulation sim(OpenSpace());
            RemoveTurrets(sim);
            const double angle = k * kTwoPi / 24.0;
            const double distance = k % 2 ? 1600.0 : 2400.0;
            const Vec3d from{0.0, distance * std::cos(angle), distance * std::sin(angle)};
            EnemyMissile(sim, from, {0.0, (k % 3) * 80.0, 0.0});
            if (plan == 2) { sim.AddRock(from * (200.0 / distance), 90.0); }
            for (int i = 0; i < 120 * 15; ++i)
            {
                PilotCommand cmd;
                cmd.thrust.x = plan == 1 ? 1.0 : 0.0;
                cmd.bBoost = plan == 1;
                sim.StepOnce(cmd);
                for (const SiteEvent& e : sim.TakeEvents()) { struck += e.kind == SiteEventKind::MissileHit && e.craftId == SiteSimulation::kPlayerId; }
            }
            SW_EXPECT_TRUE(sim.Missiles().empty());
            SW_EXPECT_TRUE(sim.Player().shield > 40.0); // about 18 of the shield's 60 each
        }
        return struck;
    };
    SW_EXPECT_TRUE(hits(0) >= 19);
    SW_EXPECT_TRUE(hits(1) <= 10);
    SW_EXPECT_EQ(hits(2), 0);
}

SW_TEST(SiteWeapons, TurretsStopOneUsuallyTwoButNotThree)
{
    double through[4] = {};
    int down = 0;
    constexpr int kRuns = 18;
    for (int count = 1; count <= 3; ++count)
    {
        for (int k = 0; k < kRuns; ++k)
        {
            SiteConfig c = OpenSpace();
            c.playerStartVelocity = {120.0, 0.0, 0.0};
            SiteSimulation sim(c);
            for (int m = 0; m < count; ++m)
            {
                const double angle = k * 0.7 + m * 0.4;
                const double distance = 1200.0 + 150.0 * (k % 6);
                EnemyMissile(sim, {distance * std::cos(angle), distance * std::sin(angle), 120.0 * m});
            }
            const std::vector<SiteEvent> events = Run(sim, 15.0);
            through[count] += Count(events, SiteEventKind::MissileHit, SiteSimulation::kPlayerId) > 0 ? 1.0 / kRuns : 0.0;
            down += count == 1 ? Count(events, SiteEventKind::MissileShotDown) : 0;
            for (const DefenceTurret& t : sim.Turrets()) { SW_EXPECT_TRUE(!t.bFiring && t.missileId == 0); }
        }
    }
    SW_EXPECT_TRUE(down >= kRuns - 2); // now and then one simply misses
    SW_EXPECT_NEAR(through[1], 0.0, 1e-9);
    SW_EXPECT_TRUE(through[2] < 0.35);
    SW_EXPECT_TRUE(through[3] > 0.6);
}

SW_TEST(SiteWeapons, TurretsPointTheirTracersAtTheMissileAndLeaveYourOwnAlone)
{
    SiteSimulation sim(OpenSpace());
    EnemyMissile(sim, {0.0, 1500.0, 0.0});
    bool bFired = false;
    for (int i = 0; i < 120 * 6 && !sim.Missiles().empty(); ++i)
    {
        sim.StepOnce({});
        for (const DefenceTurret& t : sim.Turrets())
        {
            if (!t.bFiring || sim.Missiles().empty()) { continue; }
            bFired = true;
            SW_EXPECT_EQ(t.missileId, sim.Missiles()[0].id);
            SW_EXPECT_TRUE(t.aimMeters.Normalized().Dot(sim.Missiles()[0].positionMeters.Normalized()) > 0.95);
            SW_EXPECT_TRUE(sim.Missiles()[0].positionMeters.Length() < 1000.0);
        }
    }
    SW_EXPECT_TRUE(bFired);
    sim.StepOnce(Trigger(WeaponKind::Missile));
    Run(sim, 3.0);
    SW_EXPECT_EQ(sim.Missiles().size(), size_t{2});
}

SW_TEST(SiteWeapons, OnlyLaterRaidersCarryMissilesAndTheyUseThemSparingly)
{
    SiteSimulation sim(OpenSpace());
    SW_EXPECT_EQ(sim.SpawnRaider({5000.0, 0.0, 0.0}, {}).missilesLeft, 0);
    SW_EXPECT_EQ(sim.SpawnRaider({0.0, 5000.0, 0.0}, {}).missilesLeft, 3);

    int launches = 0;
    for (const uint32_t seed : kSeeds)
    {
        SiteConfig c = OpenSpace();
        c.seed = seed;
        c.raidersCarryMissilesFrom = 1;
        SiteSimulation fight(c);
        fight.SpawnRaider({3000.0, 400.0, 0.0}, {});
        double last = -1.0;
        int mine = 0;
        for (int i = 0; i < 120 * 90; ++i)
        {
            fight.MutablePlayer().hull = 100.0;
            fight.StepOnce({});
            for (const SiteEvent& e : fight.TakeEvents())
            {
                if (e.kind != SiteEventKind::MissileLaunched) { continue; }
                const Raider& r = fight.Raiders()[0];
                const double distance = (r.craft.body.positionMeters - fight.Player().body.positionMeters).Length();
                SW_EXPECT_TRUE(r.phase != RaiderPhase::Telegraph && r.phase != RaiderPhase::Firing);
                SW_EXPECT_TRUE(distance > 690.0 && distance < 2610.0);
                SW_EXPECT_TRUE(last < 0.0 ? fight.Seconds() >= 6.0 : fight.Seconds() == last); // all three at once
                last = fight.Seconds();
                ++mine;
            }
        }
        SW_EXPECT_TRUE(mine <= 3);
        launches += mine;
    }
    SW_EXPECT_TRUE(launches >= 12);
}

SW_TEST(SiteWeapons, EverythingGoesQuietWhenTheShipIsLost)
{
    SiteSimulation sim(OpenSpace());
    sim.SpawnRaider({}, {});
    for (const WeaponKind weapon : {WeaponKind::Beam, WeaponKind::Rail})
    {
        for (int i = 0; i < 100; ++i) { Hold(sim, {1500.0, 0.0, 0.0}); sim.StepOnce(Trigger(weapon)); }
    }
    SW_EXPECT_TRUE(sim.Arms().railCharge01 > 0.5 && sim.Arms().lock01 > 0.9);
    EnemyMissile(sim, {0.0, 500.0, 0.0});
    sim.TakeEvents();
    sim.Hit(sim.MutablePlayer(), 1000.0, {});
    SW_EXPECT_TRUE(sim.Player().state == CraftState::Breaking);
    SW_EXPECT_FALSE(sim.PlayerCanFight());
    for (int i = 0; i < 120; ++i)
    {
        sim.StepOnce(Trigger(WeaponKind::Beam));
        SW_EXPECT_TRUE(!sim.Beam().bOn && sim.Arms().railCharge01 <= 0.0 && sim.Arms().lock01 <= 0.0);
        for (const DefenceTurret& t : sim.Turrets()) { SW_EXPECT_FALSE(t.bFiring); }
    }
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::ShotFired, SiteSimulation::kPlayerId), 0);
}

SW_TEST(SiteWeapons, LeavingTheSiteLeavesTheFightBehind)
{
    SiteConfig c; // the Plumb in its real place
    c.ringRocks = c.clusterRocks = c.maxRaiders = 0;
    SiteSimulation sim(c);
    sim.SpawnRaider({-9000.0, 2000.0, 600.0}, {});
    sim.SpawnRaider({-60000.0, 0.0, 0.0}, {});
    Run(sim, 0.5, Trigger(WeaponKind::Blaster));
    sim.MutablePlayer().body.positionMeters = {-52000.0, 0.0, 0.0};
    sim.TakeEvents();
    sim.StepOnce({});
    SW_EXPECT_EQ(sim.Raiders().size(), size_t{1}); // the one near the player stays
    SW_EXPECT_EQ(sim.RaidersPrevious().size(), size_t{1});
    SW_EXPECT_TRUE(sim.Shots().empty());
    SW_EXPECT_EQ(sim.RaidersDestroyed(), 0);
    SW_EXPECT_EQ(Count(sim.TakeEvents(), SiteEventKind::CraftDestroyed), 0);
}

SW_TEST(SiteWeapons, CruisingSilencesTheWeaponsAndOutrunsTheFight)
{
    SiteConfig c;
    c.ringRocks = c.clusterRocks = c.maxRaiders = 0;
    SiteSimulation sim(c);
    sim.SpawnRaider({-9000.0, 2000.0, 600.0}, {});
    PilotCommand cmd = Trigger(WeaponKind::Beam);
    cmd.thrust.x = 1.0;
    cmd.bCruise = true;
    sim.MutablePlayer().body.orientation = Quatd::FromAxisAngle({0.0, 0.0, 1.0}, kPi); // away from the Plumb
    for (int i = 0; i < 120 * 30; ++i)
    {
        sim.StepOnce(cmd);
        if (sim.Cruise().phase != CruisePhase::On) { continue; }
        SW_EXPECT_TRUE(!sim.Beam().bOn && sim.Arms().lock01 <= 0.0);
        const double left = sim.Raiders().empty() ? 0.0 : (sim.Raiders()[0].craft.body.positionMeters - sim.Player().body.positionMeters).Length();
        SW_EXPECT_TRUE(left < 31000.0 + sim.Cruise().speedMps * kDt);
        if (sim.Raiders().empty()) { break; }
        SW_EXPECT_TRUE(sim.Raiders()[0].craft.body.velocityMps.Length() < 1200.0); // it does not give chase
    }
    SW_EXPECT_TRUE(sim.Cruise().phase != CruisePhase::On || sim.Raiders().empty());
    SW_EXPECT_EQ(sim.RaidersDestroyed(), 0);
}

SW_TEST(SiteWeapons, RaidersDoNotRamYouOrFlyIntoMovingRocks)
{
    for (const uint32_t seed : kSeeds)
    {
        SiteConfig c = OpenSpace();
        c.seed = seed;
        SiteSimulation sim(c);
        sim.SpawnRaider({3000.0, 300.0, 0.0}, {});
        sim.SpawnRaider({3000.0, -700.0, 200.0}, {});
        for (int i = 0; i < 6; ++i) { sim.AddRock({500.0 * i - 1200.0, 900.0, 60.0 * i}, 40.0); }
        int bumps = 0;
        double nearest = 1e9;
        for (int i = 0; i < 120 * 90; ++i)
        {
            for (Rock& rock : sim.MutableRocks())
            {
                rock.velocityMps = {0.0, -20.0, 0.0};
                rock.previousMeters = rock.positionMeters;
            }
            sim.MutablePlayer().hull = 100.0;
            sim.StepOnce({});
            for (const SiteEvent& e : sim.TakeEvents()) { bumps += e.kind == SiteEventKind::Collision && e.craftId != SiteSimulation::kPlayerId; }
            for (const Raider& r : sim.Raiders())
            {
                // Between centre lines, sampled along the raider.
                for (const double along : {-20.0, 0.0, 20.0})
                {
                    const Vec3d p = r.craft.body.positionMeters + r.craft.body.orientation.Forward() * along - sim.Player().body.positionMeters;
                    const double on = std::clamp(p.Dot(sim.Player().body.orientation.Forward()), -34.0, 34.0);
                    nearest = std::min(nearest, (p - sim.Player().body.orientation.Forward() * on).Length() - 26.0);
                }
            }
        }
        SW_EXPECT_EQ(bumps, 0);
        SW_EXPECT_TRUE(nearest > 25.0); // hull to hull
    }
}

SW_TEST(SiteWeapons, EveryWeaponWinsTheRightOrderIsFasterAndMissileRaidersCanBeBeaten)
{
    double mean[6] = {};
    for (const Plan plan : {Plan::Blaster, Plan::Beam, Plan::Rail, Plan::Missile, Plan::RightOrder})
    {
        const int kills = plan == Plan::Blaster || plan == Plan::RightOrder ? 2 : 1; // the second one brings missiles
        int wins = 0;
        for (const uint32_t seed : kSeeds)
        {
            const Duel duel = Fight(seed, plan, kills, 200.0);
            SW_EXPECT_TRUE(duel.kills >= 1);
            wins += duel.kills >= kills && duel.losses == 0;
            if (plan == Plan::Blaster) { SW_EXPECT_TRUE(duel.seconds > 12.0 && duel.seconds < 30.0); }
            mean[static_cast<int>(plan)] += duel.closeSeconds / 6.0;
        }
        SW_EXPECT_TRUE(wins >= (kills == 2 ? 4 : 6));
    }
    SW_EXPECT_TRUE(mean[static_cast<int>(Plan::RightOrder)] < mean[static_cast<int>(Plan::Blaster)] * 0.65);
}

SW_TEST(SiteWeapons, APassivePlayerHasAMinuteButNotForever)
{
    for (const uint32_t seed : {1u, 101u, 4242u})
    {
        SiteConfig c;
        c.seed = seed;
        SiteSimulation sim(c);
        while (sim.Seconds() < 400.0 && sim.PlayerLosses() == 0) { sim.StepOnce({}); sim.TakeEvents(); }
        SW_EXPECT_TRUE(sim.Seconds() > 60.0 && sim.Seconds() < 400.0);
    }
}

SW_TEST(SiteWeapons, NothingEverBlowsUpNumerically)
{
    for (const uint32_t seed : kSeeds)
    {
        SiteConfig c;
        c.seed = seed;
        c.firstRaiderSeconds = 3.0;
        c.nextRaiderSeconds = 4.0;
        c.raidersCarryMissilesFrom = 1;
        SiteSimulation sim(c);
        uint32_t random = seed * 747796405u + 1u;
        auto next = [&random] { random = random * 1664525u + 1013904223u; return static_cast<double>(random >> 8) / 16777216.0; };
        PilotCommand cmd;
        for (int i = 0; i < 120 * 50; ++i)
        {
            if (i % 45 == 0)
            {
                // Half the time it chases, so the weapons really meet something.
                cmd = next() < 0.5 ? Autopilot(sim, Plan::RightOrder, i) : PilotCommand{};
                cmd.thrust = {next() * 2.0 - 0.7, next() - 0.5, next() - 0.5};
                cmd.rollRight = next() - 0.5;
                cmd.bBoost = next() < 0.3;
                cmd.bBrake = next() < 0.2;
                cmd.bMatchTarget = next() < 0.1;
                cmd.bFire = next() < 0.7;
                cmd.weapon = static_cast<WeaponKind>(static_cast<int>(next() * 4.0));
                cmd.bCruise = next() < 0.05;
                cmd.bSkipRestart = next() < 0.2;
            }
            sim.StepOnce(cmd);
            for (const SiteEvent& e : sim.TakeEvents()) { SW_EXPECT_TRUE(Finite(e.positionMeters) && Finite(e.velocityMps) && std::isfinite(e.size)); }
            SW_EXPECT_TRUE(sim.Shots().size() < 120 && sim.Missiles().size() < 20 && sim.Raiders().size() <= 2);
            SW_EXPECT_EQ(sim.Raiders().size(), sim.RaidersPrevious().size());
            for (const Shot& s : sim.Shots()) { SW_EXPECT_TRUE(Finite(s.positionMeters) && Finite(s.velocityMps)); }
            for (const Missile& m : sim.Missiles())
            {
                SW_EXPECT_TRUE(Finite(m.positionMeters) && std::abs(m.pointing.Length() - 1.0) < 1e-6);
                SW_EXPECT_TRUE(m.velocityMps.Length() < 20000.0);
            }
            for (const Raider& r : sim.Raiders())
            {
                SW_EXPECT_TRUE(Finite(r.craft.body.positionMeters) && r.craft.body.velocityMps.Length() < 4000.0);
                SW_EXPECT_TRUE(r.craft.shield >= 0.0 && r.craft.hull >= 0.0);
            }
            const ArmsState& arms = sim.Arms();
            for (const double v : {arms.beamHeat01, arms.railCharge01, arms.railReload01, arms.missileReload01, arms.lock01})
            {
                SW_EXPECT_TRUE(v >= 0.0 && v <= 1.0 + 1e-9);
            }
            SW_EXPECT_TRUE(arms.missiles >= 0 && arms.missiles <= arms.missilesMax);
            SW_EXPECT_TRUE(Finite(sim.Beam().toMeters));
        }
    }
}
