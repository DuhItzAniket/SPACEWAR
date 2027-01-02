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
constexpr double kMissileNearMeters = 700.0;
constexpr double kMissileFarMeters = 2600.0;
constexpr double kMissileFacing = 0.94;        // within about 20 degrees of the nose
constexpr double kFirstMissileSeconds = 6.0;   // of fighting, so the first volley is never a missile
constexpr double kFightMeters = 3200.0;
constexpr double kLookAheadSeconds = 3.0;
constexpr double kWeaveSeconds = 5.0;
constexpr double kWeaveMps = 95.0;
constexpr double kEngineMps2 = 42.0;
constexpr double kDodgeMps2 = 90.0;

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
    const bool playerAlive = player_.state == CraftState::Flying;
    const bool bPlayerGone = playerAlive && cruise_.phase == CruisePhase::On; // nothing can catch a cruising ship
    raider.phaseSeconds += dt;

    const Vec3d toPlayer = player_.body.positionMeters - body.positionMeters;
    const double distance = std::max(toPlayer.Length(), 1.0);
    const Vec3d direction = toPlayer / distance;
    Vec3d aim = direction;
    double flightSeconds = 0.0;
    SolveAim(body.positionMeters, body.velocityMps, player_.body.positionMeters, player_.body.velocityMps, kRaiderShotSpeed, aim, flightSeconds);

    auto enter = [&raider](RaiderPhase phase) { raider.phase = phase; raider.phaseSeconds = 0.0; };
    const Vec3d nose = body.orientation.Forward();
    const double facing = nose.Dot(aim);
    if (bPlayerGone && raider.phase != RaiderPhase::Approach)
    {
        enter(RaiderPhase::Approach);
    }

    Vec3d wanted = player_.body.velocityMps;
    Vec3d look = aim;
    const Vec3d sideways = direction.Cross(body.orientation.Up()).Normalized() * raider.side;
    switch (raider.phase)
    {
    case RaiderPhase::Approach:
        if (bPlayerGone)
        {
            wanted = {}; // holds its place and watches
            look = direction;
            break;
        }
        wanted += direction * std::min(380.0, distance * 0.35);
        if (distance < 1300.0) { enter(RaiderPhase::Attack); }
        break;
    case RaiderPhase::Attack:
        wanted += direction * std::clamp((distance - 620.0) * 0.45, -110.0, 220.0) + sideways * 85.0;
        if (playerAlive && raider.phaseSeconds > 2.0 && facing > 0.9945 && distance < 1500.0) { enter(RaiderPhase::Telegraph); }
        if (distance > 3200.0) { enter(RaiderPhase::Approach); }
        break;
    case RaiderPhase::Telegraph: // the gun glows for 0.6 s so the player can dodge
        wanted += sideways * 60.0;
        if (raider.phaseSeconds > 0.6) { raider.shotsLeft = 4; craft.fireCooldown = 0.0; enter(RaiderPhase::Firing); }
        break;
    case RaiderPhase::Firing:
        wanted += sideways * 60.0;
        craft.fireCooldown -= dt;
        if (craft.fireCooldown <= 0.0 && raider.shotsLeft > 0)
        {
            if (facing > 0.9976) // the nose must really point at the target, within 4 degrees
            {
                const double miss = 0.034;
                const Vec3d spread{(Random01() - 0.5) * miss, (Random01() - 0.5) * miss, (Random01() - 0.5) * miss};
                Fire(craft, (aim + spread).Normalized(), kRaiderShotSpeed, 7.0, {26.0, 0.0, -1.5});
            }
            --raider.shotsLeft;
            craft.fireCooldown = 0.2;
        }
        if (raider.shotsLeft == 0) { raider.side = -raider.side; enter(RaiderPhase::BreakAway); }
        break;
    case RaiderPhase::BreakAway:
        wanted += sideways * 190.0 + body.orientation.Up() * 60.0 + direction * ((distance - 800.0) * 0.25);
        look = (direction * 0.3 + sideways).Normalized();
        if (raider.phaseSeconds > 2.4) { enter(RaiderPhase::Attack); }
        break;
    }

    // Corkscrew while guns can be brought to bear, so far shots miss. It flies steady only to shoot itself.
    const bool bSteady = raider.phase == RaiderPhase::Telegraph || raider.phase == RaiderPhase::Firing || bPlayerGone || !playerAlive;
    const bool bUnderFire = craft.secondsSinceHit < 3.0 || player_.body.orientation.Forward().Dot(direction) < -0.97;
    if (!bSteady && distance > 450.0 && (raider.phase == RaiderPhase::Approach || bUnderFire))
    {
        const double swing = (Seconds() + craft.id * 1.7) * (kTwoPi / kWeaveSeconds);
        const Vec3d across = direction.Cross(body.orientation.Up()).Normalized();
        wanted += (across * std::cos(swing) + across.Cross(direction) * std::sin(swing * 0.73)) * kWeaveMps;
    }

    const Vec3d gravity = config_.plumb.AccelerationAt(body.positionMeters);
    if (gravity.Length() > 9.0)
    {
        wanted += gravity.Normalized() * -320.0; // climb away from the Plumb before anything else
    }

    if (raider.missilesLeft > 0 && playerAlive && !bPlayerGone && distance < kFightMeters)
    {
        raider.missileSeconds -= dt;
        const bool bBusy = raider.phase == RaiderPhase::Telegraph || raider.phase == RaiderPhase::Firing;
        if (raider.missileSeconds <= 0.0 && !bBusy && distance > kMissileNearMeters && distance < kMissileFarMeters
            && nose.Dot(direction) > kMissileFacing)
        {
            // All it has in one salvo: two turrets stop one or two, but rarely three. Then dodging counts.
            for (; raider.missilesLeft > 0; --raider.missilesLeft)
            {
                LaunchMissile(craft, {14.0, (raider.missilesLeft - 2) * 7.0, -5.0}, kPlayerId);
            }
        }
    }

    // A railgun flash is easy to see. Hard sideways thrust beats the slug only from far away.
    double engineLimit = kEngineMps2;
    for (const Shot& shot : shots_)
    {
        if (shot.kind == WeaponKind::Rail && shot.ownerId == kPlayerId)
        {
            wanted += direction.Cross(body.orientation.Up()).Normalized() * (raider.side * 200.0);
            engineLimit = kDodgeMps2;
            break;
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
