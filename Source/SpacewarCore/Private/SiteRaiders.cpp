// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Enemy ships: how they arrive, aim, shoot and get out of the way.
#include "SiteHelpers.h"

#include <algorithm>
#include <cmath>

namespace SpacewarCore
{
using namespace Site;

namespace
{
constexpr double kMissileNearMeters = 1000.0;  // closer, the turrets would have it before it is fast
constexpr double kMissileFarMeters = 2600.0;
constexpr double kMissileFacing = 0.94;        // within about 20 degrees of the nose
constexpr double kFirstMissileSeconds = 6.0;   // of fighting, so the first volley is never a missile
constexpr double kMissileLoadSeconds = 24.0;   // on Hard, until the next salvo
constexpr double kFightMeters = 3200.0;
constexpr double kLookAheadSeconds = 3.0;
constexpr double kWeaveSeconds = 5.0;
constexpr double kWeaveMps = 95.0;
constexpr double kEngineMps2 = 42.0;
constexpr double kFleeMps2 = 62.0;
constexpr double kDodgeMps2 = 90.0;
constexpr double kBreathSeconds = 1.5;         // between one raider's volley and the other one's
constexpr double kWaitMeters = 2100.0;         // where a raider stays while it is not its turn
constexpr double kRetreatCharge = 1.0;         // boost charge needed to run from a fight, so it cannot run all the time
constexpr double kRetreatRechargeSeconds = 45.0;
constexpr int32_t kRunning = -1;               // shotsLeft while it is running, in BreakAway

// Every raider has a character, from its number. It changes how it flies, never what you can see of
// it: the gun always glows first.
enum class Character : uint8_t { Bold, Careful, Sniper };

struct Manner
{
    double holdMeters;     // the distance it likes
    double sideMps;        // how fast it circles there
    int32_t shots;         // in one volley
    double shotGapSeconds;
    double spread;
    double damage;
    double shotSpeed;
    double warnSeconds;    // the glow before the first shot
    double waitSeconds;    // shortest time between getting into place and the next glow
    double waitMore;       // up to this much longer
    double breakSeconds;
};

Character CharacterOf(uint32_t id) { return static_cast<Character>((id + 1) % 3); } // the first one you meet is bold

Manner MannerOf(const Raider& raider, Difficulty difficulty)
{
    Manner m{};
    switch (CharacterOf(raider.craft.id))
    {
    case Character::Bold: m = {430.0, 75.0, 5, 0.18, 0.026, 14.0, 500.0, 0.6, 0.5, 0.9, 1.8}; break;
    case Character::Careful: m = {760.0, 95.0, 5, 0.2, 0.020, 15.0, 570.0, 0.6, 0.6, 1.0, 1.8}; break;
    case Character::Sniper: m = {1200.0, 60.0, 2, 0.5, 0.007, 30.0, 750.0, 0.9, 0.8, 1.0, 1.4}; break;
    }
    if (difficulty == Difficulty::Calm)
    {
        m.shots = std::max(2, m.shots - 1);
        m.damage *= 0.7;
        m.shotSpeed *= 0.8;
        m.spread *= 1.3;
        m.warnSeconds += 0.3;
        m.waitSeconds += 1.2;
    }
    else if (difficulty == Difficulty::Hard)
    {
        m.shots += 1;
        m.damage *= 1.4;
        m.shotSpeed *= 1.2;
        m.spread *= 0.85;
        m.waitSeconds *= 0.6;
        m.breakSeconds *= 0.8;
    }
    return m;
}

// The nearest rock big enough to hide behind. Useless when the player is flying off at speed: it
// would be left behind alone.
const Rock* CoverFor(const Vec3d& position, const RigidState& player, const std::vector<Rock>& rocks)
{
    const Rock* best = nullptr;
    double bestMeters = 1100.0;
    for (const Rock& rock : rocks)
    {
        const double distance = (rock.positionMeters - position).Length();
        const double gap = (rock.positionMeters - player.positionMeters).Length();
        if (rock.radiusMeters > 30.0 && distance < bestMeters && gap > 500.0 && gap < 1700.0
            && (rock.velocityMps - player.velocityMps).LengthSquared() < 180.0 * 180.0)
        {
            bestMeters = distance;
            best = &rock;
        }
    }
    return best;
}

bool Warning(const Raider& raider) { return raider.phase == RaiderPhase::Telegraph || raider.phase == RaiderPhase::Firing; }

// Push needed to stay clear of something solid, both where it is now and where it will pass.
// offset and velocity are of this ship relative to the other thing.
Vec3d KeepClear(const Vec3d& offset, const Vec3d& velocity, double solidMeters, double marginMeters)
{
    Vec3d push{};
    const double closing = -offset.Dot(velocity);
    const double distanceSquared = offset.LengthSquared();
    if (distanceSquared < (solidMeters + marginMeters) * (solidMeters + marginMeters))
    {
        push += offset.Normalized() * ((marginMeters - (std::sqrt(distanceSquared) - solidMeters)) * 2.0);
    }
    const double speedSquared = velocity.LengthSquared();
    if (closing > 0.0 && speedSquared > 1.0)
    {
        const double seconds = closing / speedSquared;
        const Vec3d pass = offset + velocity * seconds;
        const double clear = solidMeters + marginMeters * 0.5;
        if (seconds < kLookAheadSeconds && pass.LengthSquared() < clear * clear)
        {
            push += pass.Normalized() * ((clear - pass.Length()) * 1.5);
        }
    }
    return push;
}
} // namespace

Raider& SiteSimulation::SpawnRaider(const Vec3d& position, const Vec3d& velocity)
{
    Raider raider;
    raider.craft.id = nextId_++;
    raider.craft.hitRadiusMeters = 17.0; // the hunter is 64 m long
    raider.craft.halfLengthMeters = 20.0;
    raider.craft.massTonnes = 1800.0;
    raider.craft.hullMax = raider.craft.hull = 55.0;
    raider.craft.shieldMax = raider.craft.shield = 40.0;
    raider.craft.shieldRechargePerSecond = 2.7;
    raider.craft.handling.turnRateRadPs = 0.95;
    raider.craft.handling.turnAccelRadPs2 = 2.4;
    raider.craft.body.positionMeters = position;
    raider.craft.body.velocityMps = velocity;
    ++raidersSeen_;
    raider.missilesLeft = raidersSeen_ >= config_.raidersCarryMissilesFrom ? 3 : 0;
    raider.missileSeconds = kFirstMissileSeconds;
    raider.side = Random01() < 0.5 ? -1.0 : 1.0;
    raiders_.push_back(raider);
    raidersPrevious_.push_back(raider.craft.body);
    Emit(SiteEventKind::RaiderArrived, raider.craft.id, position);
    return raiders_.back();
}

void SiteSimulation::StepRaider(Raider& raider)
{
    const double dt = kStepSeconds;
    Craft& craft = raider.craft;
    RigidState& body = craft.body;
    const Difficulty difficulty = config_.difficulty;
    const Manner manner = MannerOf(raider, difficulty);
    const Character character = CharacterOf(craft.id);
    const bool playerAlive = player_.state == CraftState::Flying;
    const bool bPlayerGone = playerAlive && cruise_.phase == CruisePhase::On; // nothing can catch a cruising ship
    raider.phaseSeconds += dt;

    const Vec3d toPlayer = player_.body.positionMeters - body.positionMeters;
    const double distance = std::max(toPlayer.Length(), 1.0);
    const Vec3d direction = toPlayer / distance;
    Vec3d aim = direction;
    double flightSeconds = 0.0;
    // It shoots at where you were heading a moment ago, so pushing hard in a new direction really
    // throws its aim off, while a ship that only coasts is hit.
    const double lag = difficulty == Difficulty::Calm ? 0.8 : difficulty == Difficulty::Hard ? 0.25 : 0.4;
    const Vec3d push = ClampLength((player_.body.velocityMps - playerPrevious_.velocityMps) * (1.0 / dt)
                                   - config_.plumb.AccelerationAt(player_.body.positionMeters), 70.0);
    const Vec3d heading = player_.body.velocityMps - push * lag;
    SolveAim(body.positionMeters, body.velocityMps, player_.body.positionMeters, heading, manner.shotSpeed, aim, flightSeconds);

    auto enter = [&raider](RaiderPhase phase) { raider.phase = phase; raider.phaseSeconds = 0.0; };
    auto takePlace = [&] { // and wait a little, never the same time twice
        enter(RaiderPhase::Attack);
        raider.shotsLeft = 0;
        craft.fireCooldown = manner.waitSeconds + manner.waitMore * Random01();
        // A player whose hull is nearly gone gets a moment more, except on Hard. You never see it, but
        // it turns many last-second losses into last-second wins.
        if (difficulty != Difficulty::Hard && player_.hull < player_.hullMax * 0.35) { craft.fireCooldown += 1.5; }
    };
    const Vec3d nose = body.orientation.Forward();
    const double facing = nose.Dot(aim);
    if (bPlayerGone && raider.phase != RaiderPhase::Approach)
    {
        enter(RaiderPhase::Approach);
    }

    // Two of them take turns. On Calm the second one only watches until the first is gone.
    bool bMyTurn = true;
    bool bSecond = false;
    for (const Raider& other : raiders_)
    {
        if (&other == &raider) { break; }
        bSecond = bSecond || other.craft.state == CraftState::Flying;
    }
    for (const Raider& other : raiders_)
    {
        if (&other != &raider && other.craft.state == CraftState::Flying
            && (Warning(other) || (other.phase == RaiderPhase::BreakAway && other.shotsLeft != kRunning
                                   && other.phaseSeconds < (difficulty == Difficulty::Hard ? 1.0 : kBreathSeconds))))
        {
            bMyTurn = false;
        }
    }
    const bool bWatches = difficulty == Difficulty::Calm && bSecond;
    const double holdMeters = bWatches ? kWaitMeters : manner.holdMeters;

    Vec3d wanted = player_.body.velocityMps;
    Vec3d look = aim;
    const Vec3d sideways = direction.Cross(body.orientation.Up()).Normalized() * raider.side;

    // Where it is seen from the player's seat. It likes to stay in view: a fight is no fun when you
    // only look for the other one. On Hard the second raider does the opposite and goes round you.
    const Vec3d playerNose = player_.body.orientation.Forward();
    const double inView = -playerNose.Dot(direction);
    const Vec3d intoView = playerNose + direction * playerNose.Dot(direction);
    const bool bFlanks = difficulty == Difficulty::Hard && bSecond;
    Vec3d showing{};
    if (playerAlive && intoView.LengthSquared() > 1e-4)
    {
        if (bFlanks && inView > -0.3) { showing = intoView.Normalized() * -130.0; }
        else if (!bFlanks && inView < 0.8) { showing = intoView.Normalized() * 170.0; }
    }

    // Hurt, it runs: on Normal to catch its breath, though the bold ones never do, and on Hard to load
    // its shield again. Nobody can do it twice in a row.
    craft.boostCharge = std::min(1.0, craft.boostCharge + dt / kRetreatRechargeSeconds);
    const bool bHurt = difficulty == Difficulty::Hard ? craft.shield <= 0.0
        : difficulty == Difficulty::Normal && character != Character::Bold && craft.hull < craft.hullMax * 0.5;
    if (bHurt && playerAlive && !bPlayerGone && craft.boostCharge >= kRetreatCharge && !Warning(raider) && distance < 1600.0)
    {
        craft.boostCharge = 0.0;
        enter(RaiderPhase::BreakAway);
        raider.shotsLeft = kRunning;
    }

    double engineLimit = kEngineMps2;
    switch (raider.phase)
    {
    case RaiderPhase::Approach:
        if (bPlayerGone)
        {
            wanted = {}; // holds its place and watches
            look = direction;
            break;
        }
        wanted += direction * std::min(420.0, distance * 0.35);
        engineLimit = kFleeMps2;
        if (distance < std::max(1300.0, holdMeters + 250.0)) { takePlace(); }
        break;
    case RaiderPhase::Attack:
    {
        wanted += direction * std::clamp((distance - holdMeters) * 0.45, -110.0, 300.0) + sideways * manner.sideMps + showing;
        craft.fireCooldown -= dt;
        if (distance > holdMeters + 600.0) { engineLimit = kFleeMps2; }
        // A player who runs still gets a volley from far away: easy to avoid, but it is not forgotten.
        const double reachMeters = std::max(1500.0, holdMeters + 400.0) + 500.0 * std::clamp(-craft.fireCooldown - 1.0, 0.0, 2.2);
        if (playerAlive && !bWatches && bMyTurn && craft.fireCooldown <= 0.0 && facing > 0.9945 && distance < reachMeters)
        {
            bool bClear = true; // a rock in between is real cover
            for (const Rock& rock : rocks_)
            {
                const Vec3d to = rock.positionMeters - body.positionMeters;
                const double along = to.Dot(direction);
                if (along > 0.0 && along < distance && (to - direction * along).LengthSquared() < rock.radiusMeters * rock.radiusMeters) { bClear = false; break; }
            }
            if (bClear) { enter(RaiderPhase::Telegraph); }
        }
        if (distance > kFightMeters) { enter(RaiderPhase::Approach); }
        break;
    }
    case RaiderPhase::Telegraph: // the gun glows first, so the player can dodge
        wanted += sideways * 60.0;
        if (raider.phaseSeconds > manner.warnSeconds) { raider.shotsLeft = manner.shots; craft.fireCooldown = 0.0; enter(RaiderPhase::Firing); }
        break;
    case RaiderPhase::Firing:
        wanted += sideways * 60.0;
        craft.fireCooldown -= dt;
        if (craft.fireCooldown <= 0.0 && raider.shotsLeft > 0)
        {
            if (facing > 0.9976) // the nose must really point at the target, within 4 degrees
            {
                const Vec3d spread{(Random01() - 0.5) * manner.spread, (Random01() - 0.5) * manner.spread, (Random01() - 0.5) * manner.spread};
                Fire(craft, (aim + spread).Normalized(), manner.shotSpeed, manner.damage, {26.0, 0.0, -1.5});
            }
            --raider.shotsLeft;
            craft.fireCooldown = manner.shotGapSeconds;
        }
        if (raider.shotsLeft <= 0) { raider.shotsLeft = 0; raider.side = -raider.side; enter(RaiderPhase::BreakAway); }
        break;
    case RaiderPhase::BreakAway:
        if (raider.shotsLeft == kRunning)
        {
            engineLimit = kFleeMps2;
            const Rock* cover = difficulty == Difficulty::Hard ? CoverFor(body.positionMeters, player_.body, rocks_) : nullptr;
            if (cover)
            {
                // Behind the rock as seen from the player.
                const Vec3d shade = cover->positionMeters + (cover->positionMeters - player_.body.positionMeters).Normalized() * (cover->radiusMeters + 170.0);
                wanted = cover->velocityMps + ClampLength((shade - body.positionMeters) * 0.6, 260.0);
            }
            else
            {
                wanted += direction * std::clamp((distance - 1700.0) * 0.5, -230.0, 0.0) + sideways * 90.0;
            }
            // First it shows its engines; far enough away it turns round again.
            look = raider.phaseSeconds < 2.5 ? (sideways * 0.5 - direction).Normalized() : aim;
            const bool bRested = difficulty == Difficulty::Hard ? craft.shield > craft.shieldMax * 0.4 : raider.phaseSeconds > 3.5;
            if (bRested || raider.phaseSeconds > (cover ? 9.0 : 6.5) || distance > 1900.0) { takePlace(); }
            break;
        }
        // The bold one runs past you and turns round behind its own speed; the others slip sideways.
        wanted += sideways * 190.0 + body.orientation.Up() * 60.0 + showing
            + direction * (character == Character::Bold ? 120.0 : (distance - holdMeters) * 0.25);
        look = (direction * 0.3 + sideways).Normalized();
        if (raider.phaseSeconds > manner.breakSeconds) { takePlace(); }
        break;
    }

    // Corkscrew while guns can be brought to bear, so far shots miss. It flies steady only to shoot itself.
    const bool bSteady = Warning(raider) || bPlayerGone || !playerAlive;
    const bool bUnderFire = craft.secondsSinceHit < 3.0 || inView > 0.97;
    if (!bSteady && distance > 450.0 && (raider.phase == RaiderPhase::Approach || bUnderFire))
    {
        const double swing = (Seconds() + craft.id * 1.7) * (kTwoPi / kWeaveSeconds);
        const Vec3d across = direction.Cross(body.orientation.Up()).Normalized();
        wanted += (across * std::cos(swing) + across.Cross(direction) * std::sin(swing * 0.73)) * kWeaveMps;
    }

    const Vec3d gravity = config_.plumb.AccelerationAt(body.positionMeters);
    if (const double pull = gravity.Length(); pull > 20.0)
    {
        // Climb away from the Plumb, harder the stronger it pulls, but keep fighting at its edge.
        wanted += gravity.Normalized() * (-320.0 * std::clamp((pull - 20.0) / 15.0, 0.0, 1.0));
    }

    if (raider.missilesLeft > 0 && playerAlive && !bPlayerGone && !bWatches && distance < kFightMeters)
    {
        raider.missileSeconds -= dt;
        if (raider.missileSeconds <= 0.0 && !Warning(raider) && bMyTurn && distance > kMissileNearMeters && distance < kMissileFarMeters
            && nose.Dot(direction) > kMissileFacing)
        {
            // All it has in one salvo: two turrets stop one or two, but rarely three. Then dodging counts.
            // On Calm it is only two.
            for (int32_t i = std::min(raider.missilesLeft, difficulty == Difficulty::Calm ? 2 : 3); i > 0; --i)
            {
                LaunchMissile(craft, {14.0, (i - 2) * 7.0, -5.0}, kPlayerId);
            }
            raider.missilesLeft = 0;
            if (difficulty == Difficulty::Hard)
            {
                raider.missilesLeft = 3; // a second salvo, and so on, but never soon
                raider.missileSeconds = kMissileLoadSeconds;
            }
        }
    }

    // A railgun flash is easy to see. Hard sideways thrust beats the slug only from far away.
    for (const Shot& shot : shots_)
    {
        if (shot.ownerId != kPlayerId) { continue; }
        if (shot.kind == WeaponKind::Rail)
        {
            if ((body.positionMeters - shot.positionMeters).Dot(shot.velocityMps - body.velocityMps) < 0.0) { continue; } // it has gone by
            wanted += direction.Cross(body.orientation.Up()).Normalized() * (raider.side * 200.0);
            engineLimit = kDodgeMps2;
            break;
        }
        // On Hard it also sees bolts coming, a moment after they were fired, and steps aside.
        if (difficulty == Difficulty::Hard && !bSteady && shot.secondsLeft < 5.6)
        {
            const Vec3d offset = body.positionMeters - shot.positionMeters;
            const Vec3d closing = shot.velocityMps - body.velocityMps;
            const double when = offset.Dot(closing) / std::max(1.0, closing.LengthSquared());
            const Vec3d pass = offset - closing * when;
            if (when > 0.0 && when < 1.2 && pass.LengthSquared() < 45.0 * 45.0)
            {
                wanted += (pass.LengthSquared() > 1.0 ? pass.Normalized() : sideways) * 120.0;
                engineLimit = std::max(engineLimit, kFleeMps2);
                break;
            }
        }
    }

    // Everything solid near it: rocks, other ships and what is left of them.
    for (const Rock& rock : rocks_)
    {
        wanted += KeepClear(body.positionMeters - rock.positionMeters, body.velocityMps - rock.velocityMps, rock.radiusMeters, 160.0);
    }
    for (const WreckPiece& piece : wreckage_)
    {
        wanted += KeepClear(body.positionMeters - piece.body.positionMeters, body.velocityMps - piece.body.velocityMps, piece.radiusMeters, 90.0);
    }
    for (const Raider& other : raiders_)
    {
        if (&other != &raider)
        {
            wanted += KeepClear(body.positionMeters - other.craft.body.positionMeters, body.velocityMps - other.craft.body.velocityMps, 74.0, 160.0);
        }
    }
    if (player_.state != CraftState::Destroyed)
    {
        wanted += KeepClear(body.positionMeters - NearestOnSpine(player_, body.positionMeters), body.velocityMps - player_.body.velocityMps, 46.0, 220.0);
    }

    // Turn toward the look direction, limited by the same kind of turn rate the player has.
    const Vec3d local = body.orientation.Conjugate().Rotate(look);
    const double yawError = std::atan2(local.y, local.x);
    const double pitchError = std::atan2(local.z, std::hypot(local.x, local.y));
    PilotCommand turn;
    turn.yawRight = ClampUnit(yawError * 3.2);
    turn.pitchUp = ClampUnit(pitchError * 3.2);
    const HandlingSpec& h = craft.handling;
    body.bodyRatesRadPs.x = Approach(body.bodyRatesRadPs.x, ClampUnit(yawError * 1.2 - 0.0) * 0.6, h.rollAccelRadPs2 * dt);
    body.bodyRatesRadPs.y = Approach(body.bodyRatesRadPs.y, turn.pitchUp * h.turnRateRadPs, h.turnAccelRadPs2 * dt);
    body.bodyRatesRadPs.z = Approach(body.bodyRatesRadPs.z, turn.yawRight * h.turnRateRadPs, h.turnAccelRadPs2 * dt);
    IntegrateOrientation(body, dt);

    const Vec3d engine = ClampLength((wanted - body.velocityMps) * (1.0 / 1.2) - gravity, engineLimit);
    craft.lastThrust01 = Approach(craft.lastThrust01, std::min(1.0, engine.Length() / kEngineMps2), 3.0 * dt);
    body.velocityMps += (gravity + engine) * (0.5 * dt);
    body.positionMeters += body.velocityMps * dt;
    body.velocityMps += (config_.plumb.AccelerationAt(body.positionMeters) + engine) * (0.5 * dt);

    craft.secondsSinceHit += dt;
    if (craft.secondsSinceHit > craft.shieldDelaySeconds)
    {
        craft.shield = std::min(craft.shieldMax, craft.shield + craft.shieldRechargePerSecond * dt);
    }
}

} // namespace SpacewarCore
