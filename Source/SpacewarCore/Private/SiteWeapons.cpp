// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Every weapon: guns, laser, railgun, missiles and the automatic turrets.
#include "SiteHelpers.h"

#include <algorithm>
#include <cmath>

namespace SpacewarCore
{
using namespace Site;

namespace
{
constexpr double kGunSteerRad = 8.0 * kPi / 180.0; // guns swivel up to 8 degrees off the nose
constexpr double kGunSteerCosine = 0.9902680687;
constexpr double kLeftBehindMeters = 30000.0;

// Gun muzzles on the Kestrel, in body axes (+Y right): two nose cannons, then six wing blasters.
const Vec3d kMuzzles[] = {
    {47.5, -3.1, -2.0}, {3.5, 23.6, 0.2}, {-9.0, -31.0, 1.0}, {-18.0, 37.0, 2.3},
    {47.5, 3.1, -2.0}, {3.5, -23.6, 0.2}, {-9.0, 31.0, 1.0}, {-18.0, -37.0, 2.3}};
const Vec3d kNoseMuzzle{47.5, 0.0, -2.0};      // laser and railgun sit between the nose cannons
const Vec3d kMissileBays[] = {{8.0, -9.0, -3.5}, {8.0, 9.0, -3.5}};
const Vec3d kTurretMounts[] = {{3.0, 0.0, 7.5}, {-18.0, 0.0, -5.5}};

constexpr double kBlasterDamage = 7.0;
constexpr double kBlasterSeconds = 0.11;

constexpr double kBeamDamagePerSecond = 50.0;
constexpr double kBeamFullPowerMeters = 1200.0; // it spreads: weaker beyond this
constexpr double kBeamFarPower = 0.4;           // what is left at the end of its range
constexpr int32_t kBeamPulseSteps = 10;         // damage lands 12 times a second
constexpr double kBeamHeatSeconds = 5.0;
constexpr double kBeamCoolSeconds = 4.5;
constexpr double kBeamReadyHeat = 0.3;

constexpr double kRailDamage = 85.0;
constexpr double kRailChargeSeconds = 1.1;
constexpr double kRailLoseSeconds = 0.3;
constexpr double kRailReloadSeconds = 1.6;
constexpr double kRailRecoilMps = 5.0;

constexpr double kLockSeconds = 0.8;
constexpr double kLockCosine = 0.90630778704; // 25 degrees
constexpr double kLockMeters = 4500.0;
constexpr double kMissileLoadSeconds = 11.0;
constexpr int32_t kMissileWaitSteps = 120;
constexpr double kMissileLifeSeconds = 14.0;
constexpr double kMissileLightSeconds = 0.35;
constexpr double kMissileFuseMeters = 12.0;
constexpr double kSeekerCosine = 0.17; // it sees 80 degrees around its nose

constexpr double kTurretMeters = 950.0;
constexpr double kTurretKillSeconds = 0.55;
constexpr double kTurretTurnSeconds = 0.5;

// A raider's shield and hull are tougher than their numbers: this much of a blow counts. The
// difficulty is applied here too, so a change is felt at once, also in a running fight.
constexpr double kRaiderShieldTakes = 0.444;
constexpr double kRaiderHullTakes = 0.55;
double BiteOf(Difficulty difficulty)
{
    return difficulty == Difficulty::Calm ? 1.5 : difficulty == Difficulty::Hard ? 0.87 : 1.0;
}

constexpr double kMissed = 2.0;

struct Warhead
{
    double damage;
    double againstShield;
    double againstHull;
    double againstRock;
};

Warhead ShotWarhead(const Shot& shot)
{
    return shot.kind == WeaponKind::Rail ? Warhead{shot.damage, 0.6 * kRaiderShieldTakes, 1.25 * kRaiderHullTakes, 3.0}
        : shot.ownerId == SiteSimulation::kPlayerId ? Warhead{shot.damage, kRaiderShieldTakes, kRaiderHullTakes, 1.0}
                                                    : Warhead{shot.damage, 1.0, 1.0, 1.0};
}

struct MissileSpec
{
    double accelMps2;
    double turnRadPs;
    double closingMps;
    double steerSlowRad; // how far off the line to the target it may push, when slow
    double steerFastRad; // and at top speed
    Warhead warhead;
};

// The raiders' missile is a cheaper, slower one. At speed it can hardly push sideways, so a hard
// boost across its path beats it, while a ship that just coasts is hit.
MissileSpec SpecOf(const Missile& missile)
{
    return missile.ownerId == SiteSimulation::kPlayerId ? MissileSpec{170.0, 1.6, 700.0, 1.4, 1.0, {48.0, 0.28 * kRaiderShieldTakes, 1.35 * kRaiderHullTakes, 3.0}}
                                                        : MissileSpec{170.0, 1.1, 660.0, 0.75, 0.12, {40.0, 0.65, 1.0, 3.0}};
}

// Small counters that only the trigger logic needs, kept together in one integer member.
struct TriggerNotes
{
    int32_t muzzle = 0;       // next blaster to fire
    bool bWasHeld = false;    // missiles need a fresh press
    int32_t beamSteps = 0;    // burning since the last pulse of damage
    int32_t missileWait = 0;  // steps until the next launch

    static TriggerNotes Unpack(int32_t v) { return {v & 7, (v & 8) != 0, (v >> 4) & 15, (v >> 8) & 255}; }
    int32_t Pack() const { return (muzzle & 7) | (bWasHeld ? 8 : 0) | ((beamSteps & 15) << 4) | ((missileWait & 255) << 8); }
};

// How far along a to b, from 0 to 1, the path first touches the ball. kMissed when it never does.
double SweepBall(const Vec3d& a, const Vec3d& b, const Vec3d& centre, double radius)
{
    const Vec3d from = a - centre;
    const Vec3d path = b - a;
    const double outside = from.LengthSquared() - radius * radius;
    if (outside <= 0.0)
    {
        return 0.0;
    }
    const double squared = path.LengthSquared();
    const double toward = from.Dot(path);
    const double inside = toward * toward - squared * outside;
    if (toward >= 0.0 || squared < 1e-18 || inside < 0.0)
    {
        return kMissed;
    }
    const double t = (-toward - std::sqrt(inside)) / squared;
    return t <= 1.0 ? t : kMissed;
}

// The same for a ship's hull. Both points are relative to the ship's centre, so its own motion counts.
double SweepHull(const Craft& craft, const Vec3d& a, const Vec3d& b)
{
    const Vec3d forward = craft.body.orientation.Forward();
    const double half = craft.halfLengthMeters;
    const double radius = craft.hitRadiusMeters;
    double first = std::min(SweepBall(a, b, forward * half, radius), SweepBall(a, b, forward * -half, radius));
    const double alongA = a.Dot(forward);
    const double alongB = b.Dot(forward);
    const double side = SweepBall(a - forward * alongA, b - forward * alongB, {}, radius);
    if (side < first && std::abs(alongA + (alongB - alongA) * side) <= half)
    {
        first = side;
    }
    return first;
}

// Wings: each spar as a row of balls is exact enough for a bolt, and cheap.
double SweepWings(const Craft& craft, const Vec3d& a, const Vec3d& b)
{
    double first = kMissed;
    for (const Spar& spar : kKestrelSpars)
    {
        for (int32_t i = 0; i <= 10; ++i)
        {
            const Vec3d at = craft.body.orientation.Rotate(spar.from + (spar.to - spar.from) * (i / 10.0));
            first = std::min(first, SweepBall(a, b, at, spar.radius + 0.6));
        }
    }
    return first;
}

struct Strike
{
    double at = kMissed;
    Craft* craft = nullptr;
    int32_t rock = -1;
    int32_t wreck = -1;
};

// The rocks inside the box that holds every flying shot or missile. Testing each shot against
// hundreds of rocks would be most of the cost of a fight.
template <typename Flying>
void FindRocksNear(const std::vector<Flying>& flying, double reachMeters, const std::vector<Rock>& rocks, std::vector<int32_t>& out)
{
    out.clear();
    if (flying.empty())
    {
        return;
    }
    Vec3d low = flying.front().positionMeters;
    Vec3d high = low;
    for (const Flying& f : flying)
    {
        const Vec3d& p = f.positionMeters;
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    for (size_t i = 0; i < rocks.size(); ++i)
    {
        const Vec3d& p = rocks[i].positionMeters;
        const double reach = rocks[i].radiusMeters + reachMeters;
        if (p.x > low.x - reach && p.x < high.x + reach && p.y > low.y - reach && p.y < high.y + reach && p.z > low.z - reach && p.z < high.z + reach)
        {
            out.push_back(static_cast<int32_t>(i));
        }
    }
}

// How far anything here can move in one step, whatever speed the ship that fired it had.
template <typename Flying>
double StepReach(const std::vector<Flying>& flying)
{
    double squared = 0.0;
    for (const Flying& f : flying)
    {
        squared = std::max(squared, f.velocityMps.LengthSquared());
    }
    return std::sqrt(squared) * SiteSimulation::kStepSeconds + 20.0;
}

// The first solid thing on a path. Everything moves during a step, so each path is taken relative
// to the thing it may strike: nothing fast can slip through.
Strike FirstStrike(const Vec3d& a, const Vec3d& b, const std::vector<Rock>& rocks, const std::vector<int32_t>& nearRocks,
                   const std::vector<WreckPiece>& wreckage)
{
    Strike strike;
    for (const int32_t i : nearRocks)
    {
        const Rock& rock = rocks[static_cast<size_t>(i)];
        const double at = SweepBall(a - rock.previousMeters, b - rock.positionMeters, {}, rock.radiusMeters);
        if (at < strike.at)
        {
            strike.at = at;
            strike.rock = i;
        }
    }
    for (size_t i = 0; i < wreckage.size(); ++i)
    {
        const WreckPiece& piece = wreckage[i];
        const double at = SweepBall(a - piece.previous.positionMeters, b - piece.body.positionMeters, {}, piece.radiusMeters);
        if (at < strike.at)
        {
            strike.at = at;
            strike.rock = -1;
            strike.wreck = static_cast<int32_t>(i);
        }
    }
    return strike;
}

void StrikeCraft(Strike& strike, Craft& craft, const Vec3d& previousPosition, const Vec3d& a, const Vec3d& b)
{
    if (craft.state == CraftState::Destroyed)
    {
        return;
    }
    double at = SweepHull(craft, a - previousPosition, b - craft.body.positionMeters);
    if (craft.id == SiteSimulation::kPlayerId && at > 1.0 && (b - craft.body.positionMeters).LengthSquared() < 80.0 * 80.0)
    {
        at = SweepWings(craft, a - previousPosition, b - craft.body.positionMeters);
    }
    if (at < strike.at)
    {
        strike = {at, &craft, -1, -1};
    }
}

void ClaimHit(std::vector<Raider>& raiders, uint32_t id)
{
    for (Raider& raider : raiders)
    {
        raider.bHurtByPlayer = raider.bHurtByPlayer || raider.craft.id == id;
    }
}

Vec3d TurnToward(const Vec3d& from, const Vec3d& to, double maxAngle)
{
    const Vec3d cross = from.Cross(to);
    const double angle = std::atan2(cross.Length(), from.Dot(to));
    if (angle <= maxAngle)
    {
        return to;
    }
    const Vec3d axis = cross.Length() > 1e-9 ? cross : from.Cross(std::abs(from.z) < 0.9 ? Vec3d{0.0, 0.0, 1.0} : Vec3d{1.0, 0.0, 0.0});
    return Quatd::FromAxisAngle(axis, maxAngle).Rotate(from).Normalized();
}

// The laser mirror follows its target inside the cone and eases back to the nose just outside it.
Vec3d BeamDirection(const Vec3d& nose, const Vec3d& toTarget)
{
    const double angle = std::atan2(nose.Cross(toTarget).Length(), nose.Dot(toTarget));
    if (angle <= kGunSteerRad)
    {
        return toTarget;
    }
    return TurnToward(nose, toTarget, std::max(0.0, kGunSteerRad - (angle - kGunSteerRad) * 2.0));
}
} // namespace

void SiteSimulation::ResetWeapons()
{
    shots_.clear();
    missiles_.clear();
    beam_ = BeamState{};
    arms_ = ArmsState{};
    gun_ = 0;
    turrets_.clear();
    for (const Vec3d& mount : kTurretMounts)
    {
        DefenceTurret turret;
        turret.mountBody = mount;
        turrets_.push_back(turret);
    }
    if (raidersDestroyed_ == 0)
    {
        raidersSeen_ = 0; // until the first win, the next raider is again the easy one
    }
}

void SiteSimulation::StepPlayerWeapons(const PilotCommand& command)
{
    const double dt = kStepSeconds;
    const Vec3d shipAt = player_.body.positionMeters;
    if (cruise_.phase == CruisePhase::On || (shipAt - config_.plumb.positionMeters).Length() > kSiteRadiusMeters)
    {
        // Whatever was left far behind is gone for good.
        auto lost = [&shipAt](const Vec3d& p) { return (p - shipAt).LengthSquared() > kLeftBehindMeters * kLeftBehindMeters; };
        std::erase_if(shots_, [&lost](const Shot& s) { return lost(s.positionMeters); });
        std::erase_if(missiles_, [&lost](const Missile& m) { return lost(m.positionMeters); });
        raidersPrevious_.resize(raiders_.size());
        for (size_t i = raiders_.size(); i-- > 0;)
        {
            if (lost(raiders_[i].craft.body.positionMeters))
            {
                raiders_.erase(raiders_.begin() + static_cast<std::ptrdiff_t>(i));
                raidersPrevious_.erase(raidersPrevious_.begin() + static_cast<std::ptrdiff_t>(i));
                raiderTimer_ = config_.nextRaiderSeconds;
                if (raidersDestroyed_ == 0) { raidersSeen_ = 0; } // running away is not a win: the next one is the easy kind again
            }
        }
    }

    TriggerNotes notes = TriggerNotes::Unpack(gun_);
    const bool bReady = PlayerCanFight();
    const bool bFire = command.bFire && bReady;
    const bool bPressed = bFire && !notes.bWasHeld;
    notes.bWasHeld = command.bFire;
    notes.missileWait = std::max(0, notes.missileWait - 1);
    player_.fireCooldown = std::max(0.0, player_.fireCooldown - dt);

    const Vec3d nose = player_.body.orientation.Forward();
    const Raider* raider = bReady ? TargetRaider() : nullptr;

    // Direction for a gun: the nose, or the lead on the target when the swivel can reach it.
    double meetMeters = 1400.0; // where the guns cross: on the raider, or far ahead
    auto gunDirection = [&](double shotSpeed) {
        Vec3d aim;
        double seconds = 0.0;
        if (raider
            && SolveAim(shipAt, player_.body.velocityMps, raider->craft.body.positionMeters, raider->craft.body.velocityMps,
                        shotSpeed, aim, seconds)
            && aim.Dot(nose) > kGunSteerCosine && seconds < 5.0)
        {
            meetMeters = std::clamp(shotSpeed * seconds, 200.0, 1400.0);
            return aim;
        }
        meetMeters = 1400.0;
        return nose;
    };

    if (bFire && command.weapon == WeaponKind::Blaster && player_.fireCooldown <= 0.0)
    {
        const Vec3d direction = gunDirection(kPlayerShotSpeed);
        Fire(player_, direction, kPlayerShotSpeed, kBlasterDamage, kMuzzles[notes.muzzle], WeaponKind::Blaster, meetMeters);
        notes.muzzle = (notes.muzzle + 1) % 8;
        player_.fireCooldown = kBlasterSeconds;
    }

    // Laser. Only the heat is handled here; StepShots finds what it strikes once everything has moved.
    const bool bBurn = bFire && command.weapon == WeaponKind::Beam && !arms_.bBeamOverheated;
    beam_ = BeamState{};
    beam_.bOn = bBurn;
    if (bBurn)
    {
        arms_.beamHeat01 = std::min(1.0, arms_.beamHeat01 + dt / kBeamHeatSeconds);
        if (arms_.beamHeat01 >= 1.0)
        {
            arms_.bBeamOverheated = true;
            Emit(SiteEventKind::BeamOverheated, kPlayerId, shipAt + player_.body.orientation.Rotate(kNoseMuzzle), player_.body.velocityMps);
        }
    }
    else
    {
        notes.beamSteps = 0;
        arms_.beamHeat01 = std::max(0.0, arms_.beamHeat01 - dt / kBeamCoolSeconds);
        if (arms_.beamHeat01 < kBeamReadyHeat)
        {
            arms_.bBeamOverheated = false;
        }
    }

    // Railgun.
    arms_.railReload01 = std::min(1.0, arms_.railReload01 + dt / kRailReloadSeconds);
    if (!bReady)
    {
        arms_.railCharge01 = 0.0;
    }
    else if (bFire && command.weapon == WeaponKind::Rail)
    {
        if (arms_.railReload01 >= 1.0)
        {
            arms_.railCharge01 += dt / kRailChargeSeconds;
        }
        if (arms_.railCharge01 >= 1.0)
        {
            const Vec3d direction = gunDirection(kRailSpeed);
            Fire(player_, direction, kRailSpeed, kRailDamage, kNoseMuzzle, WeaponKind::Rail);
            player_.body.velocityMps -= direction * kRailRecoilMps;
            arms_.railCharge01 = 0.0;
            arms_.railReload01 = 0.0;
        }
    }
    else
    {
        arms_.railCharge01 = std::max(0.0, arms_.railCharge01 - dt / kRailLoseSeconds);
    }

    // Missile lock. It starts again for a new target.
    const Vec3d toRaider = raider ? raider->craft.body.positionMeters - shipAt : Vec3d{};
    const double raiderDistance = toRaider.Length();
    if (raider && raiderDistance < kLockMeters && toRaider.Dot(nose) > kLockCosine * raiderDistance)
    {
        if (arms_.lockId != raider->craft.id)
        {
            arms_.lockId = raider->craft.id;
            arms_.lock01 = 0.0;
        }
        arms_.lock01 = std::min(1.0, arms_.lock01 + dt / kLockSeconds);
    }
    else
    {
        arms_.lock01 = raider ? std::max(0.0, arms_.lock01 - dt / kLockSeconds) : 0.0;
        if (arms_.lock01 <= 0.0)
        {
            arms_.lockId = 0;
        }
    }

    // Missiles, and the loader that brings up new ones.
    if (arms_.missiles < arms_.missilesMax)
    {
        arms_.missileReload01 += dt / kMissileLoadSeconds;
        if (arms_.missileReload01 >= 1.0)
        {
            ++arms_.missiles;
            arms_.missileReload01 = arms_.missiles < arms_.missilesMax ? 0.0 : 1.0;
        }
    }
    if (bPressed && command.weapon == WeaponKind::Missile && arms_.missiles == 0)
    {
        Emit(SiteEventKind::DryFire, kPlayerId, shipAt, player_.body.velocityMps);
    }
    if (bPressed && command.weapon == WeaponKind::Missile && arms_.missiles > 0 && notes.missileWait == 0)
    {
        if (arms_.missiles >= arms_.missilesMax)
        {
            arms_.missileReload01 = 0.0;
        }
        for (const Vec3d& bay : kMissileBays)
        {
            if (arms_.missiles > 0)
            {
                LaunchMissile(player_, bay, arms_.lock01 >= 1.0 ? arms_.lockId : 0);
                --arms_.missiles;
            }
        }
        notes.missileWait = kMissileWaitSteps;
    }
    gun_ = notes.Pack();
}

void SiteSimulation::Fire(Craft& shooter, const Vec3d& direction, double speed, double damage, const Vec3d& muzzleBody, WeaponKind kind,
                          double meetMeters)
{
    Shot shot;
    shot.id = nextShotId_++;
    shot.ownerId = shooter.id;
    const Vec3d muzzle = shooter.body.positionMeters + shooter.body.orientation.Rotate(muzzleBody);
    // Every gun converges on the same point, so wide-set wing guns still hit what the nose points at.
    const Vec3d meet = shooter.body.positionMeters + direction * meetMeters;
    shot.positionMeters = shot.previousMeters = muzzle;
    shot.velocityMps = shooter.body.velocityMps + (meet - muzzle).Normalized() * speed;
    shot.damage = damage;
    shot.secondsLeft = 6.0;
    shot.kind = kind;
    shots_.push_back(shot);
    Emit(kind == WeaponKind::Rail ? SiteEventKind::RailFired : SiteEventKind::ShotFired, shooter.id, muzzle, shooter.body.velocityMps, damage);
}

void SiteSimulation::StepShots()
{
    const double dt = kStepSeconds;
    raidersPrevious_.resize(raiders_.size());

    if (beam_.bOn && PlayerCanFight())
    {
        const RigidState& ship = player_.body;
        const Vec3d from = ship.positionMeters + ship.orientation.Rotate(kNoseMuzzle);
        Vec3d direction = ship.orientation.Forward();
        if (const Raider* raider = TargetRaider())
        {
            const Vec3d to = raider->craft.body.positionMeters - from;
            if (to.Length() < kBeamRangeMeters + raider->craft.hitRadiusMeters)
            {
                direction = BeamDirection(direction, to.Normalized());
            }
        }
        const Vec3d to = from + direction * kBeamRangeMeters;
        // Light arrives at once, so only where things are now matters.
        Strike strike;
        for (size_t i = 0; i < rocks_.size(); ++i)
        {
            const double at = SweepBall(from, to, rocks_[i].positionMeters, rocks_[i].radiusMeters);
            if (at < strike.at) { strike = {at, nullptr, static_cast<int32_t>(i), -1}; }
        }
        for (size_t i = 0; i < wreckage_.size(); ++i)
        {
            const double at = SweepBall(from, to, wreckage_[i].body.positionMeters, wreckage_[i].radiusMeters);
            if (at < strike.at) { strike = {at, nullptr, -1, static_cast<int32_t>(i)}; }
        }
        for (Raider& raider : raiders_)
        {
            StrikeCraft(strike, raider.craft, raider.craft.body.positionMeters, from, to);
        }
        beam_.fromMeters = from;
        beam_.bHit = strike.at <= 1.0;
        beam_.toMeters = from + (to - from) * std::min(strike.at, 1.0);
        beam_.hitCraftId = strike.craft ? strike.craft->id : 0;
        beam_.bHitMetal = strike.craft != nullptr || strike.wreck >= 0;
        beam_.hitVelocityMps = strike.craft ? strike.craft->body.velocityMps
            : strike.rock >= 0 ? rocks_[static_cast<size_t>(strike.rock)].velocityMps
            : strike.wreck >= 0 ? wreckage_[static_cast<size_t>(strike.wreck)].body.velocityMps
                                : Vec3d{};

        TriggerNotes notes = TriggerNotes::Unpack(gun_);
        if (beam_.bHit && ++notes.beamSteps >= kBeamPulseSteps)
        {
            const double distance = strike.at * kBeamRangeMeters;
            const double spread = std::clamp((distance - kBeamFullPowerMeters) / (kBeamRangeMeters - kBeamFullPowerMeters), 0.0, 1.0);
            const double damage = kBeamDamagePerSecond * notes.beamSteps * dt * (1.0 - spread * (1.0 - kBeamFarPower));
            notes.beamSteps = 0;
            if (strike.craft)
            {
                const double bite = BiteOf(config_.difficulty);
                Hit(*strike.craft, damage, beam_.toMeters, 1.7 * kRaiderShieldTakes * bite, 0.5 * kRaiderHullTakes * bite);
                ClaimHit(raiders_, strike.craft->id);
            }
            else if (strike.rock >= 0)
            {
                const size_t rock = static_cast<size_t>(strike.rock);
                Emit(SiteEventKind::RockHit, 0, beam_.toMeters, rocks_[rock].velocityMps, damage);
                DamageRock(rock, damage, beam_.toMeters);
            }
        }
        gun_ = notes.Pack();
    }

    std::vector<int32_t> nearRocks;
    FindRocksNear(shots_, StepReach(shots_), rocks_, nearRocks);
    for (Shot& shot : shots_)
    {
        shot.previousMeters = shot.positionMeters;
        shot.velocityMps += config_.plumb.AccelerationAt(shot.positionMeters) * dt;
        shot.positionMeters += shot.velocityMps * dt;
        shot.secondsLeft -= dt;
        if ((shot.positionMeters - config_.plumb.positionMeters).Length() < 120.0)
        {
            shot.secondsLeft = 0.0;
        }
        if (shot.secondsLeft <= 0.0)
        {
            continue;
        }
        Strike strike = FirstStrike(shot.previousMeters, shot.positionMeters, rocks_, nearRocks, wreckage_);
        if (shot.ownerId == kPlayerId)
        {
            for (size_t i = 0; i < raiders_.size(); ++i)
            {
                StrikeCraft(strike, raiders_[i].craft, raidersPrevious_[i].positionMeters, shot.previousMeters, shot.positionMeters);
            }
        }
        else
        {
            StrikeCraft(strike, player_, playerPrevious_.positionMeters, shot.previousMeters, shot.positionMeters);
        }
        if (strike.at > 1.0)
        {
            continue;
        }
        shot.secondsLeft = 0.0;
        shot.positionMeters = shot.previousMeters + (shot.positionMeters - shot.previousMeters) * strike.at;
        const Warhead warhead = ShotWarhead(shot);
        uint32_t struckId = 0;
        Vec3d struckVelocity{};
        if (strike.craft)
        {
            struckId = strike.craft->id;
            struckVelocity = strike.craft->body.velocityMps;
            const double bite = shot.ownerId == kPlayerId ? BiteOf(config_.difficulty) : 1.0;
            Hit(*strike.craft, warhead.damage, shot.positionMeters, warhead.againstShield * bite, warhead.againstHull * bite);
            if (shot.ownerId == kPlayerId) { ClaimHit(raiders_, struckId); }
        }
        else if (strike.rock >= 0)
        {
            const size_t rock = static_cast<size_t>(strike.rock);
            struckVelocity = rocks_[rock].velocityMps;
            Emit(SiteEventKind::RockHit, 0, shot.positionMeters, struckVelocity, warhead.damage);
            DamageRock(rock, warhead.damage * warhead.againstRock, shot.positionMeters);
            FindRocksNear(shots_, StepReach(shots_), rocks_, nearRocks); // it may have split
        }
        else
        {
            const WreckPiece& piece = wreckage_[static_cast<size_t>(strike.wreck)];
            struckVelocity = piece.body.velocityMps;
            Emit(SiteEventKind::WreckHit, piece.craftId, shot.positionMeters, struckVelocity, std::max(20.0, warhead.damage)); // size reads as a speed
        }
        if (shot.kind == WeaponKind::Rail)
        {
            Emit(SiteEventKind::RailHit, struckId, shot.positionMeters, struckVelocity, warhead.damage);
        }
    }
    std::erase_if(shots_, [](const Shot& s) { return s.secondsLeft <= 0.0; });
}

void SiteSimulation::StepMissiles()
{
    const double dt = kStepSeconds;
    std::vector<int32_t> nearRocks;
    FindRocksNear(missiles_, StepReach(missiles_), rocks_, nearRocks);
    for (Missile& missile : missiles_)
    {
        const MissileSpec spec = SpecOf(missile);
        missile.ageSeconds += dt;
        missile.secondsLeft -= dt;
        missile.previousMeters = missile.positionMeters;
        const Vec3d gravity = config_.plumb.AccelerationAt(missile.positionMeters);

        const Craft* target = missile.targetId != 0 ? FindCraft(missile.targetId) : nullptr;
        if (!target || target->state != CraftState::Flying || (target->id == kPlayerId && cruise_.phase == CruisePhase::On))
        {
            target = nullptr;
            missile.targetId = 0; // nothing left to follow: it flies on straight
        }

        Vec3d engine{};
        if (missile.ageSeconds > kMissileLightSeconds)
        {
            if (target)
            {
                const Vec3d reach = target->body.positionMeters - missile.positionMeters;
                const Vec3d sight = reach.Normalized();
                const Vec3d relative = missile.velocityMps - target->body.velocityMps;
                const double closing = relative.Dot(sight);
                // Push toward the target and against any sideways drift, so it flies to where they will meet.
                const Vec3d drift = relative - sight * closing;
                const Vec3d push = sight * spec.accelMps2 - drift * 2.0 - (gravity - config_.plumb.AccelerationAt(target->body.positionMeters));
                if (push.Length() > 1e-6)
                {
                    const double fast = std::clamp(closing / (0.75 * spec.closingMps), 0.0, 1.0);
                    const double steer = spec.steerSlowRad + (spec.steerFastRad - spec.steerSlowRad) * fast;
                    missile.pointing = TurnToward(missile.pointing, TurnToward(sight, push.Normalized(), steer), spec.turnRadPs * dt);
                }
                engine = missile.pointing * spec.accelMps2;
                if (closing > spec.closingMps)
                {
                    engine -= sight * std::max(0.0, engine.Dot(sight));
                }
                if (missile.pointing.Dot(sight) < kSeekerCosine)
                {
                    missile.targetId = 0; // it flew past and no longer sees its target
                }
            }
            else if (missile.ageSeconds < kMissileLightSeconds + spec.closingMps / spec.accelMps2)
            {
                engine = missile.pointing * spec.accelMps2;
            }
        }
        missile.velocityMps += (gravity + engine) * dt;
        missile.positionMeters += missile.velocityMps * dt;
        if ((missile.positionMeters - config_.plumb.positionMeters).Length() < 120.0)
        {
            missile.secondsLeft = 0.0;
        }
        if (missile.secondsLeft <= 0.0)
        {
            continue;
        }

        Strike strike = FirstStrike(missile.previousMeters, missile.positionMeters, rocks_, nearRocks, wreckage_);
        // It bursts on contact, or as soon as it starts to move away again within reach of the hull.
        auto against = [&strike, &missile](Craft& craft, const Vec3d& previousPosition) {
            StrikeCraft(strike, craft, previousPosition, missile.previousMeters, missile.positionMeters);
            const Vec3d away = missile.positionMeters - NearestOnSpine(craft, missile.positionMeters);
            if (strike.at > 1.0 && craft.state == CraftState::Flying && away.Length() < craft.hitRadiusMeters + kMissileFuseMeters
                && away.Dot(missile.velocityMps - craft.body.velocityMps) > 0.0)
            {
                strike = {1.0, &craft, -1, -1};
            }
        };
        if (missile.ownerId == kPlayerId)
        {
            for (size_t i = 0; i < raiders_.size(); ++i)
            {
                against(raiders_[i].craft, raidersPrevious_[i].positionMeters);
            }
        }
        else
        {
            against(player_, playerPrevious_.positionMeters);
        }
        if (strike.at > 1.0)
        {
            continue;
        }
        missile.secondsLeft = 0.0;
        missile.positionMeters = missile.previousMeters + (missile.positionMeters - missile.previousMeters) * strike.at;
        const Warhead& warhead = spec.warhead;
        uint32_t struckId = 0;
        Vec3d struckVelocity{};
        if (strike.craft)
        {
            struckId = strike.craft->id;
            struckVelocity = strike.craft->body.velocityMps;
            const double bite = missile.ownerId == kPlayerId ? BiteOf(config_.difficulty) : 1.0;
            Hit(*strike.craft, warhead.damage, missile.positionMeters, warhead.againstShield * bite, warhead.againstHull * bite);
            if (missile.ownerId == kPlayerId) { ClaimHit(raiders_, struckId); }
        }
        else if (strike.rock >= 0)
        {
            const size_t rock = static_cast<size_t>(strike.rock);
            struckVelocity = rocks_[rock].velocityMps;
            Emit(SiteEventKind::RockHit, 0, missile.positionMeters, struckVelocity, warhead.damage);
            DamageRock(rock, warhead.damage * warhead.againstRock, missile.positionMeters);
            FindRocksNear(missiles_, StepReach(missiles_), rocks_, nearRocks); // it may have split
        }
        else
        {
            struckVelocity = wreckage_[static_cast<size_t>(strike.wreck)].body.velocityMps;
        }
        Emit(SiteEventKind::MissileHit, struckId, missile.positionMeters, struckVelocity, warhead.damage);
    }
    std::erase_if(missiles_, [](const Missile& m) { return m.secondsLeft <= 0.0; });
}

void SiteSimulation::StepDefences()
{
    const double dt = kStepSeconds;
    if (!PlayerCanFight())
    {
        // The ship died or left during this step: everything goes quiet at once.
        beam_ = BeamState{};
        arms_.railCharge01 = 0.0;
        arms_.lock01 = 0.0;
        arms_.lockId = 0;
        for (DefenceTurret& turret : turrets_)
        {
            turret.missileId = 0;
            turret.trackSeconds = 0.0;
            turret.bFiring = false;
        }
        return;
    }
    for (DefenceTurret& turret : turrets_)
    {
        const Vec3d mount = player_.body.positionMeters + player_.body.orientation.Rotate(turret.mountBody);
        Missile* nearest = nullptr;
        double nearestMeters = kTurretMeters;
        for (Missile& missile : missiles_)
        {
            const double distance = (missile.positionMeters - mount).Length();
            if (missile.targetId != kPlayerId || missile.ownerId == kPlayerId || missile.secondsLeft <= 0.0 || distance > kTurretMeters)
            {
                continue;
            }
            if (missile.id == turret.missileId)
            {
                nearestMeters = distance; // finish the one it is already on
                nearest = &missile;
                break;
            }
            if (distance < nearestMeters)
            {
                nearestMeters = distance;
                nearest = &missile;
            }
        }
        // Below zero the turret is still swinging round after its last target.
        const uint32_t id = nearest ? nearest->id : 0;
        if (id != turret.missileId)
        {
            if (turret.missileId != 0)
            {
                turret.trackSeconds = -kTurretTurnSeconds;
            }
            turret.missileId = id;
        }
        turret.trackSeconds = nearest ? turret.trackSeconds + dt : std::min(0.0, turret.trackSeconds + dt);
        turret.bFiring = nearest && turret.trackSeconds > 0.0;
        if (!nearest)
        {
            continue;
        }
        // Lead a little, so the tracers meet the missile. They leave at about 1100 m/s.
        turret.aimMeters = nearest->positionMeters + (nearest->velocityMps - player_.body.velocityMps) * (nearestMeters / 1100.0);
        if (turret.trackSeconds >= kTurretKillSeconds)
        {
            Emit(SiteEventKind::MissileShotDown, nearest->ownerId, nearest->positionMeters, nearest->velocityMps, SpecOf(*nearest).warhead.damage);
            nearest->secondsLeft = 0.0;
            turret.missileId = 0;
            turret.trackSeconds = -kTurretTurnSeconds;
        }
    }
    std::erase_if(missiles_, [](const Missile& m) { return m.secondsLeft <= 0.0; });
}

Missile& SiteSimulation::LaunchMissile(Craft& shooter, const Vec3d& muzzleBody, uint32_t targetId)
{
    Missile missile;
    missile.id = nextThingId_++;
    missile.ownerId = shooter.id;
    missile.targetId = targetId;
    missile.positionMeters = missile.previousMeters = shooter.body.positionMeters + shooter.body.orientation.Rotate(muzzleBody);
    // Pushed out forward and a little down, so it clears the hull before the motor lights.
    missile.velocityMps = shooter.body.velocityMps + shooter.body.orientation.Rotate({30.0, 0.0, -8.0});
    missile.pointing = shooter.body.orientation.Forward();
    missile.secondsLeft = kMissileLifeSeconds;
    missiles_.push_back(missile);
    Emit(SiteEventKind::MissileLaunched, shooter.id, missile.positionMeters, missile.velocityMps, SpecOf(missile).warhead.damage);
    return missiles_.back();
}

void SiteSimulation::Hit(Craft& craft, double damage, const Vec3d& at, double againstShield, double againstHull)
{
    if (craft.state != CraftState::Flying)
    {
        if (craft.state == CraftState::Breaking)
        {
            Emit(SiteEventKind::HullHit, craft.id, at, craft.body.velocityMps, damage); // it still sparks
        }
        return;
    }
    craft.secondsSinceHit = 0.0;
    // The shield takes what it can; whatever share of the blow is left reaches the hull.
    const double offered = damage * againstShield;
    const double absorbed = std::min(craft.shield, offered);
    const double through = offered > 1e-9 ? 1.0 - absorbed / offered : 1.0;
    craft.shield -= absorbed;
    craft.hull -= damage * againstHull * through;
    Emit(through < 1e-6 ? SiteEventKind::ShieldHit : SiteEventKind::HullHit, craft.id, at, craft.body.velocityMps, damage);
    if (craft.hull <= 0.0)
    {
        BeginBreaking(craft);
    }
}

} // namespace SpacewarCore
