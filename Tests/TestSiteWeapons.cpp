// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Each weapon has its own job, and none of them is unfair.

#include "TestHarness.h"
#include "SpacewarCore/SiteSimulation.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <thread>
#include <vector>

using namespace SpacewarCore;

namespace
{
constexpr double kDt = SiteSimulation::kStepSeconds;
constexpr uint32_t kSeeds[] = {1, 7, 23, 101, 4242, 90001};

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

// A machine: turns toward the nearest raider and fires when the nose is close. No dodging.
PilotCommand Autopilot(const SiteSimulation& sim)
{
    PilotCommand cmd;
    const Raider* r = sim.NearestRaider();
    KeepSafe(sim, r, cmd);
    if (!r)
    {
        return cmd;
    }
    const RigidState& b = sim.Player().body;
    const Vec3d to = r->craft.body.positionMeters - b.positionMeters;
    cmd.weapon = r->craft.shield > 2.0 ? WeaponKind::Beam : WeaponKind::Rail;
    Vec3d aim = to.Normalized();
    double t = 0.0;
    if (cmd.weapon == WeaponKind::Rail)
    {
        sim.SolveAim(b.positionMeters, b.velocityMps, r->craft.body.positionMeters, r->craft.body.velocityMps, SiteSimulation::kRailSpeed, aim, t);
    }
    const Vec3d local = b.orientation.Conjugate().Rotate(aim);
    cmd.yawRight = std::atan2(local.y, local.x) * 2.5;
    cmd.pitchUp = std::atan2(local.z, std::hypot(local.x, local.y)) * 2.5;
    cmd.bFire = local.x > 0.97 && to.Length() < SiteSimulation::kBeamRangeMeters;
    return cmd;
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

// ---------------------------------------------------------------------------------------------
// People with a pad. They see everything late, hold the stick roughly, fire in bursts, sometimes
// pick the wrong weapon and sometimes forget to dodge. The fights are tuned against these three.

struct Skill
{
    double delaySeconds;     // from seeing to doing
    double aimNoiseRad;      // how far the hand wanders off the mark
    double foresight;        // 0: steers at where things were, 1: fully allows for its own delay
    double stickSeconds;     // smoothing of the thumb
    double burstSeconds;     // mean length of a burst
    double pauseSeconds;
    double dodgeChance;      // that it reacts to the red glow
    double evadeChance;      // that it reacts well to the missile alarm
    double knowsOrder;       // chance of taking the right weapon at each choice
    double wrongWeapon;      // chance of taking any weapon at all; otherwise the blasters
    double matchChance;      // that it uses the speed match button while close
    double lostShare;        // share of the time it has lost the thread and only coasts
};

constexpr Skill kNovice{0.45, 0.090, 0.35, 0.18, 0.7, 0.9, 0.35, 0.40, 0.10, 0.25, 0.15, 0.25};
constexpr Skill kAverage{0.34, 0.055, 0.60, 0.12, 1.0, 0.6, 0.65, 0.75, 0.35, 0.15, 0.40, 0.12};
constexpr Skill kGood{0.25, 0.025, 0.85, 0.08, 1.4, 0.35, 0.90, 0.95, 0.75, 0.05, 0.60, 0.04};

class HumanPilot
{
public:
    // only: the one weapon it uses, or -1 to choose like a person.
    HumanPilot(const Skill& skill, uint32_t seed, int only = -1) : skill_(skill), random_(seed * 747796405u + 12345u), only_(only)
    {
        Next();
        Next();
        weapon_ = only < 0 ? WeaponKind::Blaster : static_cast<WeaponKind>(only);
    }

    PilotCommand Fly(const SiteSimulation& sim)
    {
        const RigidState& b = sim.Player().body;
        Look(sim);
        const size_t late = std::min(seen_.size() - 1, static_cast<size_t>(skill_.delaySeconds / kDt));
        const Seen& then = seen_[seen_.size() - 1 - late];
        const Seen& before = seen_[seen_.size() - 1 - std::min(seen_.size() - 1, late + 18)];
        Wander();

        PilotCommand cmd;
        cmd.weapon = weapon_;
        Vec3d goal{};
        bool bAiming = false;
        double thrust = 0.0;
        double side = 0.0;
        if (then.id != 0)
        {
            bAiming = true;
            goal = then.mark;
            if (before.id == then.id)
            {
                goal = (goal + (then.mark - before.mark) * (skill_.delaySeconds * skill_.foresight / (18 * kDt))).Normalized();
            }
            if (then.distance > 1100.0) { thrust = 1.0; }
            else if (then.distance < 380.0) { thrust = -0.6; }
            else
            {
                cmd.bMatchTarget = bMatch_;
                thrust = bMatch_ ? 0.0 : cruise_;
            }
            Choose(then, sim);
        }

        // The red glow: slide out of the way, if it is noticed.
        if (then.warnId != 0 && then.warnId != warned_ && dodge_ <= 0.0 && Next() < skill_.dodgeChance)
        {
            dodge_ = 1.5 + Next() * 0.6;
            dodgeSide_ = Next() < 0.5 ? -1.0 : 1.0;
        }
        warned_ = then.warnId;
        if (dodge_ > 0.0)
        {
            dodge_ -= kDt;
            side = dodgeSide_;
            cmd.bMatchTarget = false;
        }

        // The missile alarm: turn across its path and boost, or just keep shooting.
        if (then.bAlarm && !bAlarmed_) { evade_ = Next() < skill_.evadeChance ? 4.5 : 0.0; }
        bAlarmed_ = then.bAlarm;
        if (!then.bAlarm) { evade_ = std::min(evade_, 0.3); }
        const Vec3d nose = b.orientation.Forward();
        if (evade_ > 0.0)
        {
            evade_ -= kDt;
            const Vec3d across = nose - then.missile * nose.Dot(then.missile);
            goal = across.Length() > 0.05 ? across.Normalized() : b.orientation.Right();
            thrust = 1.0;
            cmd.bBoost = true;
            cmd.bMatchTarget = false;
            bAiming = false;
        }

        // Nobody flies into the Plumb or a big rock on purpose.
        const Vec3d out = b.positionMeters - sim.Config().plumb.positionMeters;
        const Vec3d soon = out + b.velocityMps * 10.0;
        bFlee_ = bFlee_ ? out.Length() < 7000.0 || soon.Length() < 5000.0 : out.Length() < 5500.0 && soon.Length() < 4200.0;
        if (bFlee_ && evade_ <= 0.0)
        {
            goal = (out.Normalized() * 1.2 + b.velocityMps.Normalized()).Normalized();
            thrust = 1.0;
            cmd.bBoost = out.Length() < 4000.0;
            cmd.bMatchTarget = false;
            bAiming = false;
        }
        for (const Rock& rock : sim.Rocks())
        {
            const Vec3d to = rock.positionMeters - b.positionMeters;
            const Vec3d closing = b.velocityMps - rock.velocityMps;
            const double speed = std::max(1.0, closing.LengthSquared());
            const double when = to.Dot(closing) / speed;
            if (when <= 0.0 || when > 4.0) { continue; }
            const Vec3d pass = closing * when - to; // where it goes by, seen from the rock
            if (pass.Length() < rock.radiusMeters + 70.0)
            {
                const Vec3d away = pass.Normalized();
                goal = (away + nose * 0.3).Normalized();
                side = away.Dot(b.orientation.Right()) > 0.0 ? 1.0 : -1.0;
                thrust = nose.Dot(away) > 0.1 ? 1.0 : nose.Dot(closing) > 0.0 ? -1.0 : 0.0;
                cmd.bMatchTarget = false;
                bAiming = false;
                break;
            }
        }

        // Now and then it loses the thread: looks at a screen, hunts for a button.
        lost_ -= kDt;
        if (lost_ <= 0.0)
        {
            bLost_ = !bLost_ && skill_.lostShare > 0.0;
            lost_ = (0.5 + Next()) * (bLost_ ? 2.0 : 2.0 * (1.0 - skill_.lostShare) / std::max(0.001, skill_.lostShare));
        }
        if (bLost_ && bAiming)
        {
            goal = {};
            stick_[0] *= 1.0 - kDt / skill_.stickSeconds;
            stick_[1] *= 1.0 - kDt / skill_.stickSeconds;
            cmd.bMatchTarget = false;
        }

        if (goal.LengthSquared() > 0.1)
        {
            const size_t own = std::min(seen_.size() - 1, static_cast<size_t>(skill_.delaySeconds * (1.0 - skill_.foresight) / kDt));
            const Vec3d local = seen_[seen_.size() - 1 - own].orientation.Conjugate().Rotate(goal);
            const double yaw = std::atan2(local.y, local.x) + (bAiming ? wander_[0] : 0.0);
            const double pitch = std::atan2(local.z, std::hypot(local.x, local.y)) + (bAiming ? wander_[1] : 0.0);
            auto thumb = [](double v) { return std::abs(v) < 0.02 ? 0.0 : std::clamp(v * 2.2, -1.0, 1.0); };
            stick_[0] += (thumb(yaw) - stick_[0]) * (kDt / skill_.stickSeconds);
            stick_[1] += (thumb(pitch) - stick_[1]) * (kDt / skill_.stickSeconds);
        }
        cmd.yawRight = stick_[0];
        cmd.pitchUp = stick_[1];
        cmd.thrust = {thrust, side, 0.0}; // the left stick has no up and down

        // The trigger.
        const double off = then.id != 0 ? std::acos(std::clamp(then.orientation.Forward().Dot(then.mark), -1.0, 1.0)) : 9.0;
        burst_ -= kDt;
        if (burst_ <= 0.0)
        {
            bBurst_ = !bBurst_;
            burst_ = (bBurst_ ? skill_.burstSeconds : skill_.pauseSeconds) * (0.5 + Next());
        }
        switch (weapon_)
        {
        case WeaponKind::Blaster: cmd.bFire = bBurst_ && off < 0.17 && then.distance < 2200.0; break;
        case WeaponKind::Beam: cmd.bFire = bBurst_ && off < 0.14 && then.distance < 2500.0; break;
        case WeaponKind::Rail: cmd.bFire = off < 0.30 && then.distance < 3500.0; break;
        case WeaponKind::Missile: cmd.bFire = bBurst_ && then.bLocked && then.distance < 3000.0; break;
        }
        cmd.bFire = cmd.bFire && !(bLost_ && bAiming);
        return cmd;
    }

private:
    struct Seen
    {
        uint32_t id = 0;
        Vec3d mark{};
        double distance = 0.0;
        double shield = 0.0;
        uint32_t warnId = 0;
        bool bAlarm = false;
        bool bLocked = false;
        Vec3d missile{};
        Quatd orientation = Quatd::Identity();
    };

    double Next()
    {
        random_ = random_ * 1664525u + 1013904223u;
        return static_cast<double>(random_ >> 8) / 16777216.0;
    }

    void Look(const SiteSimulation& sim)
    {
        const RigidState& b = sim.Player().body;
        Seen now;
        now.orientation = b.orientation;
        if (const Raider* r = sim.TargetRaider())
        {
            now.id = r->craft.id;
            const Vec3d to = r->craft.body.positionMeters - b.positionMeters;
            now.distance = to.Length();
            now.mark = to.Normalized();
            now.shield = r->craft.shield;
            double seconds = 0.0;
            if (weapon_ == WeaponKind::Blaster || weapon_ == WeaponKind::Rail)
            {
                sim.SolveAim(b.positionMeters, b.velocityMps, r->craft.body.positionMeters, r->craft.body.velocityMps,
                             weapon_ == WeaponKind::Rail ? SiteSimulation::kRailSpeed : SiteSimulation::kPlayerShotSpeed, now.mark, seconds);
            }
        }
        for (const Raider& r : sim.Raiders())
        {
            if (r.phase == RaiderPhase::Telegraph && r.craft.state == CraftState::Flying) { now.warnId = r.craft.id; }
        }
        double nearest = 1e9;
        for (const Missile& m : sim.Missiles())
        {
            const Vec3d to = m.positionMeters - b.positionMeters;
            if (m.targetId == SiteSimulation::kPlayerId && to.Length() < nearest)
            {
                nearest = to.Length();
                now.bAlarm = true;
                now.missile = to.Normalized();
            }
        }
        now.bLocked = sim.Arms().lock01 >= 1.0;
        if (seen_.size() > 120) { seen_.erase(seen_.begin(), seen_.begin() + 60); }
        seen_.push_back(now);
    }

    // The hand drifts slowly around the mark instead of trembling.
    void Wander()
    {
        for (double& w : wander_)
        {
            constexpr double kSeconds = 0.9;
            w += -w * (kDt / kSeconds) + skill_.aimNoiseRad * std::sqrt(24.0 * kDt / kSeconds) * (Next() - 0.5);
        }
    }

    // A weapon is picked every few seconds, not at the best moment.
    void Choose(const Seen& then, const SiteSimulation& sim)
    {
        choice_ -= kDt;
        if (only_ >= 0 && choice_ <= 0.0)
        {
            choice_ = 3.0 + Next() * 4.0;
            bMatch_ = Next() < skill_.matchChance;
        }
        if (only_ >= 0) // missiles run out, and nobody sits and waits for new ones
        {
            weapon_ = only_ == 3 && sim.Arms().missiles == 0 ? WeaponKind::Blaster : weapon_;
            weapon_ = only_ == 3 && sim.Arms().missiles >= 2 ? WeaponKind::Missile : weapon_;
            return;
        }
        const bool bUseless = (weapon_ == WeaponKind::Beam && sim.Arms().bBeamOverheated) || (weapon_ == WeaponKind::Missile && sim.Arms().missiles == 0);
        if (bUseless) { choice_ = std::min(choice_, skill_.delaySeconds); }
        if (choice_ > 0.0 || sim.Arms().railCharge01 > 0.3) { return; }
        choice_ = 3.0 + Next() * 4.0;
        bMatch_ = Next() < skill_.matchChance;
        cruise_ = Next() < 0.5 ? 0.0 : 0.5;
        const double roll = Next();
        if (roll < skill_.knowsOrder)
        {
            weapon_ = then.shield > 5.0 ? (bUseless ? WeaponKind::Blaster : WeaponKind::Beam)
                : sim.Arms().missiles >= 2 && Next() < 0.5 ? WeaponKind::Missile : WeaponKind::Rail;
        }
        else if (roll < skill_.knowsOrder + skill_.wrongWeapon) { weapon_ = static_cast<WeaponKind>(static_cast<int>(Next() * 4.0) & 3); }
        else { weapon_ = WeaponKind::Blaster; }
    }

    Skill skill_;
    uint32_t random_;
    int only_;
    std::vector<Seen> seen_;
    WeaponKind weapon_ = WeaponKind::Blaster;
    double wander_[2] = {};
    double stick_[2] = {};
    double choice_ = 5.0;
    double cruise_ = 0.5;
    double burst_ = 0.0;
    double dodge_ = 0.0;
    double dodgeSide_ = 1.0;
    double evade_ = 0.0;
    uint32_t warned_ = 0;
    double lost_ = 4.0;
    bool bLost_ = false;
    bool bBurst_ = false;
    bool bAlarmed_ = false;
    bool bFlee_ = false;
    bool bMatch_ = false;
};

constexpr int32_t kBoutRocks = 20; // some are in the way, and the tests stay quick

// One fight, or many added together.
struct Bout
{
    int fights = 0;
    int wins = 0;
    int losses = 0;
    double seconds = 0.0;         // of fighting: from the first time one is within 1500 m
    double firstHitSeconds = 0.0; // sums over the fights that had one
    int firstHits = 0;
    double killSeconds = 0.0;     // per raider: from within 1500 m to its end
    int kills = 0;
    int hitsTaken = 0;
    int nearMisses = 0;
    double frontSeconds = 0.0;    // the nearest raider within 60 degrees of the nose
    double longestQuiet = 0.0;
    double quietSum = 0.0;        // of each fight's longest
    int quietOver8 = 0;
    int missilesAtPlayer = 0;
    int missilesHit = 0;
    int missilesStopped = 0;
    double lostPerFight = 0.0;    // shield and hull points the player lost
    double damage[4] = {};        // dealt, by weapon
    int fired[4] = {};
    int landed[4] = {};
    std::vector<double> killTimes{};

    void Add(const Bout& o)
    {
        fights += o.fights; wins += o.wins; losses += o.losses; seconds += o.seconds;
        firstHitSeconds += o.firstHitSeconds; firstHits += o.firstHits; killSeconds += o.killSeconds; kills += o.kills;
        hitsTaken += o.hitsTaken; nearMisses += o.nearMisses; frontSeconds += o.frontSeconds;
        longestQuiet = std::max(longestQuiet, o.longestQuiet); quietSum += o.longestQuiet; quietOver8 += o.longestQuiet > 8.0;
        missilesAtPlayer += o.missilesAtPlayer; missilesHit += o.missilesHit; missilesStopped += o.missilesStopped;
        lostPerFight += o.lostPerFight;
        for (int i = 0; i < 4; ++i) { damage[i] += o.damage[i]; fired[i] += o.fired[i]; landed[i] += o.landed[i]; }
        killTimes.insert(killTimes.end(), o.killTimes.begin(), o.killTimes.end());
    }
    double WinShare() const { return static_cast<double>(wins) / std::max(1, fights); }
    double KillSeconds() const { return killSeconds / std::max(1, kills); }
    double HitsPerMinute() const { return hitsTaken * 60.0 / std::max(1.0, seconds); }
    double FrontShare() const { return frontSeconds / std::max(1.0, seconds); }
};

// character: 0, 1 or 2, which kind of raider comes first. apart: seconds between two arrivals.
Bout PlayBout(const Skill& skill, Difficulty difficulty, uint32_t seed, int raiders, uint32_t character, bool bMissiles,
              double apart = 18.0, int only = -1, double limitSeconds = 180.0)
{
    SiteConfig c;
    c.seed = seed;
    c.difficulty = difficulty;
    c.maxRaiders = 0; // they are sent in by hand, so every kind can be met first
    c.ringRocks = 0;
    c.clusterRocks = kBoutRocks;
    c.raidersCarryMissilesFrom = bMissiles ? 1 : 1000;
    SiteSimulation sim(c);
    HumanPilot pilot(skill, seed * 31u + character * 7u + 5u, only);
    for (uint32_t i = 0; i < character; ++i) { sim.SpawnRaider({}, {}); }
    sim.MutableRaiders().clear();
    sim.StepOnce({});
    sim.TakeEvents();

    uint32_t random = seed * 2891336453u + 77u;
    auto next = [&random] { random = random * 1664525u + 1013904223u; return static_cast<double>(random >> 8) / 16777216.0; };
    Bout bout;
    bout.fights = 1;
    double met = -1.0;
    double lastAction = 0.0;
    int sent = 0;
    struct Foe { uint32_t id; double met; };
    std::vector<Foe> foes;
    std::vector<uint32_t> passed;
    for (int i = 0; i < static_cast<int>(limitSeconds / kDt); ++i)
    {
        const double now = i * kDt;
        if (sent < raiders && now >= 2.0 + sent * apart)
        {
            const RigidState& b = sim.Player().body;
            const Vec3d way = (b.orientation.Forward() + b.orientation.Right() * (next() * 1.2 - 0.6) + b.orientation.Up() * (next() * 0.6 - 0.2)).Normalized();
            foes.push_back({sim.SpawnRaider(b.positionMeters + way * 4200.0, b.velocityMps).craft.id, -1.0});
            ++sent;
        }
        const double before = sim.Player().shield + sim.Player().hull;
        const PilotCommand cmd = pilot.Fly(sim);
        sim.StepOnce(cmd);
        bout.lostPerFight += std::max(0.0, before - sim.Player().shield - sim.Player().hull);

        const Vec3d me = sim.Player().body.positionMeters;
        const Raider* nearest = sim.NearestRaider();
        bool bAction = false;
        for (const Raider& r : sim.Raiders())
        {
            const double distance = (r.craft.body.positionMeters - me).Length();
            for (Foe& f : foes) { if (f.id == r.craft.id && f.met < 0.0 && distance < 1500.0) { f.met = now; } }
            bAction = bAction || distance < 300.0 || r.phase == RaiderPhase::Telegraph || r.phase == RaiderPhase::Firing;
        }
        if (nearest && met < 0.0 && (nearest->craft.body.positionMeters - me).Length() < 1500.0) { met = lastAction = now; }
        if (nearest && met >= 0.0)
        {
            bout.seconds += kDt;
            const Vec3d to = (nearest->craft.body.positionMeters - me).Normalized();
            bout.frontSeconds += to.Dot(sim.Player().body.orientation.Forward()) > 0.5 ? kDt : 0.0;
        }
        for (const Shot& s : sim.Shots())
        {
            if (s.ownerId != SiteSimulation::kPlayerId && (s.positionMeters - me).LengthSquared() < 90.0 * 90.0
                && std::find(passed.begin(), passed.end(), s.id) == passed.end()) { passed.push_back(s.id); }
        }
        const std::vector<SiteEvent> events = sim.TakeEvents();
        for (size_t k = 0; k < events.size(); ++k)
        {
            const SiteEvent& e = events[k];
            const bool bMine = e.craftId == SiteSimulation::kPlayerId;
            switch (e.kind)
            {
            case SiteEventKind::ShieldHit:
            case SiteEventKind::HullHit:
                bAction = true;
                if (bMine) { ++bout.hitsTaken; break; }
                {
                    const SiteEventKind then = k + 1 < events.size() ? events[k + 1].kind : SiteEventKind::ShotFired;
                    const SiteEventKind after = k + 2 < events.size() ? events[k + 2].kind : SiteEventKind::ShotFired;
                    const int kind = then == SiteEventKind::RailHit || after == SiteEventKind::RailHit ? 2
                        : then == SiteEventKind::MissileHit || after == SiteEventKind::MissileHit ? 3 : sim.Beam().bHit ? 1 : 0;
                    bout.damage[kind] += e.size;
                    ++bout.landed[kind];
                    if (bout.firstHits == 0 && met >= 0.0) { bout.firstHits = 1; bout.firstHitSeconds = now - met; }
                }
                break;
            case SiteEventKind::CraftBreaking:
                bAction = true;
                for (const Foe& f : foes)
                {
                    if (f.id == e.craftId && f.met >= 0.0)
                    {
                        ++bout.kills;
                        bout.killSeconds += now - f.met;
                        bout.killTimes.push_back(now - f.met);
                    }
                }
                break;
            case SiteEventKind::ShotFired: if (bMine) { ++bout.fired[0]; } else { bAction = true; } break;
            case SiteEventKind::RailFired: ++bout.fired[2]; break;
            case SiteEventKind::MissileLaunched: if (bMine) { ++bout.fired[3]; } else { bAction = true; ++bout.missilesAtPlayer; } break;
            case SiteEventKind::MissileHit: bAction = true; bout.missilesHit += bMine; break;
            case SiteEventKind::MissileShotDown: bAction = true; ++bout.missilesStopped; break;
            default: break;
            }
        }
        bool bClose = false; // quiet only counts while somebody has arrived
        for (const Foe& f : foes) { for (const Raider& r : sim.Raiders()) { bClose = bClose || (f.id == r.craft.id && f.met >= 0.0 && r.craft.state == CraftState::Flying); } }
        if (bAction || !bClose) { lastAction = now; }
        bout.longestQuiet = std::max(bout.longestQuiet, now - lastAction);
        if (sim.PlayerLosses() > 0 || sim.Player().state != CraftState::Flying) { bout.losses = 1; break; }
        if (sent == raiders && sim.Raiders().empty()) { bout.wins = 1; break; }
    }
    bout.nearMisses = std::max(0, static_cast<int>(passed.size()) - bout.hitsTaken);
    return bout;
}

struct Plan
{
    Skill skill;
    Difficulty difficulty;
    int fights;      // a multiple of three, so every kind of raider is met equally often
    int raiders;
    int only;
    bool bMissiles = false; // otherwise every other raider has them
};

// Every fight is a world of its own, so several can run at once and still give the same result.
std::vector<Bout> PlayAll(const std::vector<Plan>& plans)
{
    std::vector<std::vector<Bout>> each(plans.size());
    std::vector<std::thread> threads;
    for (size_t p = 0; p < plans.size(); ++p) { each[p].resize(static_cast<size_t>(plans[p].fights)); }
    constexpr int kThreads = 6;
    for (int t = 0; t < kThreads; ++t)
    {
        threads.emplace_back([&each, &plans, t] {
            int job = 0;
            for (size_t p = 0; p < plans.size(); ++p)
            {
                const Plan& plan = plans[p];
                for (int i = 0; i < plan.fights; ++i, ++job)
                {
                    if (job % kThreads != t) { continue; }
                    const uint32_t seed = 4000u + static_cast<uint32_t>(i / 3) * 53u;
                    each[p][static_cast<size_t>(i)] = PlayBout(plan.skill, plan.difficulty, seed, plan.raiders, static_cast<uint32_t>(i % 3),
                                                               plan.bMissiles || plan.raiders > 1 || (i / 3) % 2 == 1, 18.0, plan.only);
                }
            }
        });
    }
    for (std::thread& thread : threads) { thread.join(); }
    std::vector<Bout> sums(plans.size());
    for (size_t p = 0; p < plans.size(); ++p)
    {
        for (const Bout& b : each[p]) { sums[p].Add(b); }
    }
    return sums;
}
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

SW_TEST(SiteWeapons, AllEightGunsMeetOnTheTarget)
{
    for (const double away : {280.0, 430.0, 620.0, 1100.0})
    {
        SiteSimulation sim(OpenSpace());
        Raider& raider = sim.SpawnRaider({away, 0.0, 0.0}, {});
        raider.craft.shieldMax = raider.craft.shield = raider.craft.hullMax = raider.craft.hull = 1e6;
        int shots = 0;
        int hits = 0;
        for (int i = 0; i < 480; ++i)
        {
            Hold(sim, {away, 0.0, 0.0});
            sim.MutablePlayer().body.positionMeters = {};
            sim.MutablePlayer().body.velocityMps = {};
            sim.StepOnce(i < 240 ? Trigger(WeaponKind::Blaster) : PilotCommand{});
            const std::vector<SiteEvent> events = sim.TakeEvents();
            shots += Count(events, SiteEventKind::ShotFired, SiteSimulation::kPlayerId);
            hits += Count(events, SiteEventKind::ShieldHit, raider.craft.id) + Count(events, SiteEventKind::HullHit, raider.craft.id);
        }
        SW_EXPECT_TRUE(shots >= 16);
        SW_EXPECT_EQ(hits, shots);
    }
}

SW_TEST(SiteWeapons, ARaiderStillFightsNearAStrongPlumb)
{
    int volleys = 0;
    for (const uint64_t seed : {11ull, 12ull, 13ull, 14ull})
    {
        SiteConfig c;
        c.seed = static_cast<uint32_t>(seed);
        c.maxRaiders = 1;
        c.ringRocks = c.clusterRocks = 0;
        c.plumb.muM3PerS2 *= 1.6;
        c.plumb.tideDamageRadiusMeters *= std::sqrt(1.6);
        c.plumb.lossRadiusMeters *= std::sqrt(1.6);
        SiteSimulation sim(c);
        const Vec3d at{-4600.0, 0.0, 0.0};
        sim.MutablePlayer().body.positionMeters = at;
        sim.MutablePlayer().body.velocityMps = Vec3d{0.0, 1.0, 0.0} * std::sqrt(c.plumb.muM3PerS2 / 4600.0);
        sim.SpawnRaider(at * 1.5, sim.Player().body.velocityMps);
        RaiderPhase before = RaiderPhase::Approach;
        for (int i = 0; i < 120 * 90; ++i)
        {
            sim.MutablePlayer().hull = 100.0;
            sim.StepOnce({});
            if (sim.Raiders().empty()) { break; }
            const RaiderPhase now = sim.Raiders()[0].phase;
            volleys += now == RaiderPhase::Telegraph && before != now ? 1 : 0;
            before = now;
        }
    }
    SW_EXPECT_TRUE(volleys >= 16); // it used to hover out of reach and stare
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
    std::vector<SiteEvent> events = Run(sim, 4.9, fire);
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
    const double onShield = burn(1000.0, 800.0, pulses);
    SW_EXPECT_NEAR(onShield, 37.7, 1.0); // a fresh shield of 40 is gone in about a second
    SW_EXPECT_EQ(pulses, 12);
    const double onHull = burn(0.0, 800.0, pulses);
    SW_EXPECT_NEAR(onHull, 13.8, 0.5);
    const double far = burn(1000.0, 2500.0, pulses);
    SW_EXPECT_TRUE(far > onShield * 0.35 && far < onShield * 0.6); // weaker when it has spread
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

SW_TEST(SiteWeapons, RailgunFinishesANakedHullInOneHitAndAFreshShipInThree)
{
    for (const double shield : {0.0, 40.0})
    {
        SiteSimulation sim(OpenSpace());
        Craft& target = sim.SpawnRaider({}, {}).craft;
        target.shield = target.shieldMax = shield;
        int hits = 0;
        for (int i = 0; i < 120 * 10 && !sim.Raiders().empty(); ++i)
        {
            if (sim.Raiders()[0].craft.state != CraftState::Flying) { break; }
            Hold(sim, {1800.0, 60.0, 0.0});
            sim.StepOnce(Trigger(WeaponKind::Rail));
            hits += Count(sim.TakeEvents(), SiteEventKind::RailHit);
        }
        SW_EXPECT_EQ(hits, shield > 0.0 ? 3 : 1);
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
    SW_EXPECT_TRUE(fastest > 500.0 && fastest < 900.0);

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
            SW_EXPECT_TRUE(sim.Player().shield > 30.0); // about 26 of the shield's 60 each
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
        c.difficulty = seed % 2 ? Difficulty::Normal : Difficulty::Hard;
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

SW_TEST(SiteWeapons, EveryWeaponWinsAndTheRightOrderIsFaster)
{
    std::vector<Plan> plans;
    for (int only = 0; only < 4; ++only) { plans.push_back({kAverage, Difficulty::Normal, 9, 1, only}); }
    Skill knows = kGood;
    knows.knowsOrder = 1.0;
    plans.push_back({knows, Difficulty::Normal, 9, 1, -1});
    plans.push_back({kGood, Difficulty::Normal, 9, 1, 0});
    const std::vector<Bout> all = PlayAll(plans);
    for (int only = 0; only < 4; ++only)
    {
        SW_EXPECT_TRUE(all[static_cast<size_t>(only)].wins >= 6);
        SW_EXPECT_TRUE(all[static_cast<size_t>(only)].KillSeconds() < 50.0);
    }
    SW_EXPECT_TRUE(all[4].KillSeconds() < all[5].KillSeconds() * 0.75);
}

SW_TEST(SiteWeapons, EachDifficultyKeepsItsPromise)
{
    const std::vector<Bout> all = PlayAll({{kNovice, Difficulty::Calm, 12, 1, -1},
                                           {kNovice, Difficulty::Normal, 24, 1, -1},
                                           {kAverage, Difficulty::Normal, 18, 1, -1},
                                           {kAverage, Difficulty::Normal, 18, 2, -1},
                                           {kAverage, Difficulty::Hard, 24, 1, -1}});
    const Bout& calm = all[0];
    const Bout& beginner = all[1];
    const Bout& normal = all[2];
    const Bout& pair = all[3];
    const Bout& hard = all[4];
    // Measured over hundreds of fights: 100, 60, 95, 70 and 45 percent. These are few, so the limits are wide.
    SW_EXPECT_TRUE(calm.WinShare() > 0.8);
    SW_EXPECT_TRUE(beginner.WinShare() > 0.3 && beginner.WinShare() < 0.9);
    SW_EXPECT_TRUE(normal.WinShare() > 0.7);
    SW_EXPECT_TRUE(pair.WinShare() > 0.35);
    SW_EXPECT_TRUE(hard.WinShare() > 0.12 && hard.WinShare() < 0.8);
    SW_EXPECT_TRUE(calm.HitsPerMinute() < beginner.HitsPerMinute() && normal.HitsPerMinute() < hard.HitsPerMinute());

    SW_EXPECT_TRUE(normal.KillSeconds() > 15.0 && normal.KillSeconds() < 42.0);
    for (const Bout* b : {&beginner, &normal, &pair, &hard})
    {
        SW_EXPECT_TRUE(b->FrontShare() > 0.42);         // mostly where you can find it
        SW_EXPECT_TRUE(b->quietOver8 * 5 <= b->fights); // and something is always going on
        SW_EXPECT_TRUE(b->quietSum / b->fights < 7.0);
    }
}

SW_TEST(SiteWeapons, DodgingPaysOff)
{
    // The same pilot, asleep at the warnings and wide awake.
    Skill asleep = kAverage;
    asleep.dodgeChance = asleep.evadeChance = 0.0;
    Skill awake = kAverage;
    awake.dodgeChance = awake.evadeChance = 1.0;
    const std::vector<Bout> all = PlayAll({{asleep, Difficulty::Normal, 18, 1, -1, true}, {awake, Difficulty::Normal, 18, 1, -1, true}});
    SW_EXPECT_TRUE(all[1].HitsPerMinute() < all[0].HitsPerMinute() * 0.85);
    SW_EXPECT_TRUE(all[1].lostPerFight < all[0].lostPerFight * 0.85);
    SW_EXPECT_TRUE(all[0].missilesHit * 10 >= all[0].missilesAtPlayer);  // the salvo is a real threat
    SW_EXPECT_TRUE(all[1].missilesHit * 12 <= all[1].missilesAtPlayer);  // but an alert pilot beats it
}

SW_TEST(SiteWeapons, EveryVolleyIsAnnouncedAndTwoRaidersTakeTurns)
{
    for (const Difficulty difficulty : {Difficulty::Calm, Difficulty::Normal, Difficulty::Hard})
    {
        for (const uint32_t seed : {1u, 7u, 101u, 4242u})
        {
            SiteConfig c = OpenSpace();
            c.seed = seed;
            c.difficulty = difficulty;
            SiteSimulation sim(c);
            const uint32_t first = sim.SpawnRaider({2500.0, 300.0, 0.0}, {}).craft.id;
            sim.SpawnRaider({2500.0, -900.0, 200.0}, {});
            double glow[2] = {};
            double before[2] = {}; // the last shot of a volley ends the glow in the same step
            int shots = 0;
            int secondShots = 0;
            for (int i = 0; i < 120 * 40; ++i)
            {
                sim.MutablePlayer().hull = 100.0;
                sim.StepOnce({});
                int warning = 0;
                for (size_t k = 0; k < sim.Raiders().size(); ++k)
                {
                    const Raider& r = sim.Raiders()[k];
                    const bool bGlows = r.phase == RaiderPhase::Telegraph || r.phase == RaiderPhase::Firing;
                    before[k] = glow[k];
                    glow[k] = bGlows ? glow[k] + kDt : 0.0;
                    warning += bGlows;
                }
                SW_EXPECT_TRUE(warning <= 1);
                for (const SiteEvent& e : sim.TakeEvents())
                {
                    if (e.kind != SiteEventKind::ShotFired) { continue; }
                    ++shots;
                    secondShots += e.craftId != first;
                    SW_EXPECT_TRUE(before[e.craftId == first ? 0 : 1] > (difficulty == Difficulty::Calm ? 0.88 : 0.58));
                }
            }
            SW_EXPECT_TRUE(shots >= 12);
            SW_EXPECT_TRUE(difficulty == Difficulty::Calm ? secondShots == 0 : secondShots >= 8);
        }
    }
}

SW_TEST(SiteWeapons, CalmThrowsTwoMissilesAndHardLoadsAgain)
{
    int thrown[3] = {};
    for (const Difficulty difficulty : {Difficulty::Calm, Difficulty::Normal, Difficulty::Hard})
    {
        for (const uint32_t seed : {1u, 7u, 101u, 4242u})
        {
            SiteConfig c = OpenSpace();
            c.seed = seed;
            c.raidersCarryMissilesFrom = 1;
            SiteSimulation sim(c);
            sim.SpawnRaider({3000.0, 400.0, 0.0}, {});
            sim.SetDifficulty(difficulty); // felt at once, also by a raider that is already here
            double last = -100.0;
            int salvo = 0;
            for (int i = 0; i < 120 * 70; ++i)
            {
                // It likes to be close; the player's flight keeps opening the distance.
                sim.MutablePlayer().hull = 100.0;
                if (i % 2400 == 1200) { sim.MutableRaiders()[0].craft.body.positionMeters = sim.Player().body.positionMeters + Vec3d{2000.0, 200.0, 0.0}; }
                sim.StepOnce({});
                for (const SiteEvent& e : sim.TakeEvents())
                {
                    if (e.kind != SiteEventKind::MissileLaunched) { continue; }
                    SW_EXPECT_TRUE(sim.Seconds() == last || sim.Seconds() > last + 20.0);
                    salvo = sim.Seconds() == last ? salvo + 1 : 1;
                    last = sim.Seconds();
                    SW_EXPECT_TRUE(salvo <= (difficulty == Difficulty::Calm ? 2 : 3));
                    ++thrown[static_cast<int>(difficulty)];
                }
            }
        }
    }
    SW_EXPECT_TRUE(thrown[0] > 0 && thrown[0] <= 8);
    SW_EXPECT_TRUE(thrown[1] > thrown[0] && thrown[1] <= 12);
    SW_EXPECT_TRUE(thrown[2] > thrown[1]);
}

SW_TEST(SiteWeapons, DifficultyIsFeltInARunningFight)
{
    auto hull = [](Difficulty now) {
        SiteSimulation sim(OpenSpace());
        sim.SpawnRaider({}, {}).craft.shield = 0.0;
        sim.MutableRaiders()[0].craft.hull = sim.MutableRaiders()[0].craft.hullMax = 1000.0;
        sim.SetDifficulty(now);
        for (int i = 0; i < 240; ++i) { Hold(sim, {600.0, 0.0, 0.0}); sim.StepOnce(Trigger(WeaponKind::Blaster)); }
        return 1000.0 - sim.Raiders()[0].craft.hull;
    };
    const double normal = hull(Difficulty::Normal);
    SW_EXPECT_TRUE(normal > 20.0);
    SW_EXPECT_NEAR(hull(Difficulty::Calm) / normal, 1.5, 0.08);
    SW_EXPECT_NEAR(hull(Difficulty::Hard) / normal, 0.87, 0.05);
}

SW_TEST(SiteWeapons, AHurtRaiderRunsAndOnHardHidesBehindARock)
{
    for (const Difficulty difficulty : {Difficulty::Calm, Difficulty::Normal, Difficulty::Hard})
    {
        SiteConfig c = OpenSpace();
        c.difficulty = difficulty;
        SiteSimulation sim(c);
        sim.SpawnRaider({}, {}); // only for its number: the next one is the careful kind
        sim.MutableRaiders().clear();
        sim.SpawnRaider({1000.0, 0.0, 0.0}, {});
        sim.AddRock({1200.0, 450.0, 0.0}, 80.0);
        Run(sim, 0.5);
        Craft& craft = sim.MutableRaiders()[0].craft;
        craft.shield = 0.0;
        craft.hull = 20.0;
        double farthest = 0.0;
        double hidden = 0.0;
        int shots = 0;
        for (int i = 0; i < 120 * 9; ++i)
        {
            sim.MutableRaiders()[0].craft.secondsSinceHit = 0.0; // somebody keeps scratching it
            sim.StepOnce({});
            const Vec3d at = sim.Raiders()[0].craft.body.positionMeters - sim.Player().body.positionMeters;
            farthest = std::max(farthest, at.Length());
            const Vec3d rock = sim.Rocks()[0].positionMeters - sim.Player().body.positionMeters;
            const double along = rock.Dot(at.Normalized());
            hidden += along < at.Length() && (rock - at.Normalized() * along).Length() < 80.0 ? kDt : 0.0;
            shots += Count(sim.TakeEvents(), SiteEventKind::ShotFired);
        }
        SW_EXPECT_TRUE(difficulty == Difficulty::Calm ? shots > 0 : shots == 0 || farthest > 1200.0);
        if (difficulty == Difficulty::Normal) { SW_EXPECT_TRUE(farthest > 1200.0); }
        if (difficulty == Difficulty::Hard) { SW_EXPECT_TRUE(hidden > 1.0); }
    }
}

SW_TEST(SiteWeapons, APassivePlayerHasAMinuteButNotForever)
{
    for (const uint32_t seed : {1u, 4242u})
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
        for (int i = 0; i < 120 * 35; ++i)
        {
            if (i % 45 == 0)
            {
                // Half the time it chases, so the weapons really meet something.
                cmd = next() < 0.5 ? Autopilot(sim) : PilotCommand{};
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
