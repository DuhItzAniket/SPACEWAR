// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/SiteSimulation.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace SpacewarCore
{
namespace
{

Vec3d ClampLength(const Vec3d& v, double maxLength)
{
    const double length = v.Length();
    return length > maxLength && length > 1e-12 ? v * (maxLength / length) : v;
}

double Approach(double current, double target, double maxChange)
{
    return current + std::clamp(target - current, -maxChange, maxChange);
}

double ClampUnit(double v) { return std::clamp(v, -1.0, 1.0); }

// Body rates are (roll right, pitch up, yaw right). With +Y right and +Z up, a positive turn
// about +X lifts the right wing and a positive turn about +Y drops the nose, hence the signs.
void IntegrateOrientation(RigidState& body, double dt)
{
    const Vec3d omega{-body.bodyRatesRadPs.x, -body.bodyRatesRadPs.y, body.bodyRatesRadPs.z};
    const double rate = omega.Length();
    if (rate > 1e-12)
    {
        body.orientation = (body.orientation * Quatd::FromAxisAngle(omega, rate * dt)).Normalized();
    }
}

double DistanceToHull(const Craft& craft, double halfLength, const Vec3d& point)
{
    const Vec3d forward = craft.body.orientation.Forward();
    const Vec3d offset = point - craft.body.positionMeters;
    const double along = std::clamp(offset.Dot(forward), -halfLength, halfLength);
    return (offset - forward * along).Length();
}

constexpr double kPlayerHalfLength = 34.0;
constexpr double kRaiderHalfLength = 20.0;
constexpr double kGunSteerCosine = 0.9902680687; // guns swivel up to 8 degrees off the nose

// Gun muzzles on the Kestrel, in body axes (+Y right): two nose cannons, then six wing blasters.
const Vec3d kMuzzles[] = {
    {47.5, -3.1, -2.0}, {3.5, 23.6, 0.2}, {-9.0, -31.0, 1.0}, {-18.0, 37.0, 2.3},
    {47.5, 3.1, -2.0}, {3.5, -23.6, 0.2}, {-9.0, 31.0, 1.0}, {-18.0, -37.0, 2.3}};

} // namespace

Vec3d PlumbField::AccelerationAt(const Vec3d& p) const
{
    const Vec3d toward = positionMeters - p;
    const double r = std::max(toward.Length(), 50.0);
    return toward * (muM3PerS2 / (r * r * r));
}

SiteSimulation::SiteSimulation(const SiteConfig& config)
    : config_(config), randomState_(config.seed * 2654435761u + 1u)
{
    PlaceRocks();
    RestartPlayer();
    events_.clear();
    raiderTimer_ = config_.firstRaiderSeconds;
}

void SiteSimulation::PlaceRocks()
{
    rocks_.clear();
    const Vec3d centre = config_.plumb.positionMeters;
    for (int32_t i = 0; i < config_.ringRocks; ++i)
    {
        const double angle = Random01() * kTwoPi;
        const double distance = 3300.0 + 2100.0 * std::sqrt(Random01());
        const double big = Random01();
        Rock rock;
        rock.positionMeters = centre + Vec3d{std::cos(angle) * distance, std::sin(angle) * distance, (Random01() - 0.5) * 260.0};
        rock.radiusMeters = 9.0 + 75.0 * big * big * big * big;
        rock.look = static_cast<uint32_t>(Random01() * 65535.0);
        rocks_.push_back(rock);
    }
    for (int32_t i = 0; i < config_.clusterRocks; ++i)
    {
        const Vec3d spread{(Random01() - 0.5) * 2600.0, (Random01() - 0.5) * 2600.0, (Random01() - 0.5) * 900.0};
        const double big = Random01();
        Rock rock;
        rock.positionMeters = config_.playerStart + Vec3d{2300.0, 2100.0, -150.0} + spread;
        rock.radiusMeters = 7.0 + 110.0 * big * big * big * big * big;
        rock.look = static_cast<uint32_t>(Random01() * 65535.0);
        if ((rock.positionMeters - config_.playerStart).Length() > rock.radiusMeters + 500.0)
        {
            rocks_.push_back(rock);
        }
    }
}

void SiteSimulation::MarkPlayerLost()
{
    ++playerLosses_;
    restartTimer_ = config_.restartSeconds;
}

void SiteSimulation::CollideWithRocks(Craft& craft, double halfLength)
{
    for (const Rock& rock : rocks_)
    {
        const double reach = rock.radiusMeters + craft.hitRadiusMeters;
        const Vec3d offset = craft.body.positionMeters - rock.positionMeters;
        if (offset.LengthSquared() > (reach + halfLength) * (reach + halfLength)
            || DistanceToHull(craft, halfLength, rock.positionMeters) >= reach)
        {
            continue;
        }
        const Vec3d forward = craft.body.orientation.Forward();
        const double along = std::clamp(-offset.Dot(forward), -halfLength, halfLength);
        const Vec3d contact = craft.body.positionMeters + forward * along;
        const Vec3d normal = (contact - rock.positionMeters).Normalized();
        craft.body.positionMeters += normal * (reach - (contact - rock.positionMeters).Length() + 0.01);
        const double into = -craft.body.velocityMps.Dot(normal);
        if (into > 0.0)
        {
            craft.body.velocityMps += normal * (into * 1.35);
            if (into > 4.0)
            {
                Emit(SiteEventKind::Collision, craft.id, contact);
                Hit(craft, into * 0.55, contact);
            }
        }
    }
}

void SiteSimulation::RestartPlayer()
{
    player_ = Craft{};
    player_.id = kPlayerId;
    player_.hitRadiusMeters = 9.0;
    player_.body.positionMeters = config_.playerStart;
    player_.body.velocityMps = config_.playerStartVelocity;
    player_.body.orientation = config_.playerStartOrientation;
    playerPrevious_ = player_.body;
    raiders_.clear();
    raidersPrevious_.clear();
    shots_.clear();
    restartTimer_ = 0.0;
    raiderTimer_ = config_.nextRaiderSeconds;
    Emit(SiteEventKind::PlayerRestarted, kPlayerId, player_.body.positionMeters);
}

double SiteSimulation::Advance(double elapsedSeconds, const PilotCommand& command)
{
    // A long hitch slows time down instead of taking one huge, unsafe step.
    accumulator_ += std::clamp(elapsedSeconds, 0.0, 0.25);
    while (accumulator_ >= kStepSeconds)
    {
        StepOnce(command);
        accumulator_ -= kStepSeconds;
    }
    return accumulator_ / kStepSeconds;
}

void SiteSimulation::StepOnce(const PilotCommand& command)
{
    ++steps_;
    playerPrevious_ = player_.body;

    if (player_.state == CraftState::Flying)
    {
        const Raider* target = command.bMatchTarget ? NearestRaider() : nullptr;
        StepBody(player_, command, target ? target->craft.body.velocityMps : Vec3d{});

        player_.fireCooldown -= kStepSeconds;
        if (command.bFire && player_.fireCooldown <= 0.0)
        {
            Vec3d direction = player_.body.orientation.Forward();
            if (const Raider* raider = NearestRaider())
            {
                Vec3d aim;
                double seconds = 0.0;
                if (SolveAim(player_.body.positionMeters, player_.body.velocityMps, raider->craft.body.positionMeters,
                             raider->craft.body.velocityMps, kPlayerShotSpeed, aim, seconds)
                    && aim.Dot(direction) > kGunSteerCosine && seconds < 5.0)
                {
                    direction = aim;
                }
            }
            Fire(player_, direction, kPlayerShotSpeed, 7.0, kMuzzles[gun_ % 8]);
            ++gun_;
            player_.fireCooldown = 0.11;
        }

        const double r = (player_.body.positionMeters - config_.plumb.positionMeters).Length();
        if (r < config_.plumb.lossRadiusMeters)
        {
            player_.hull = 0.0;
            player_.state = CraftState::Destroyed;
            Emit(SiteEventKind::PlayerLostToPlumb, kPlayerId, player_.body.positionMeters);
        }
        else if (r < config_.plumb.tideDamageRadiusMeters)
        {
            const double depth = (config_.plumb.tideDamageRadiusMeters - r)
                / (config_.plumb.tideDamageRadiusMeters - config_.plumb.lossRadiusMeters);
            player_.hull -= (4.0 + 26.0 * depth) * kStepSeconds;
            if (player_.hull <= 0.0)
            {
                player_.hull = 0.0;
                player_.state = CraftState::Destroyed;
                Emit(SiteEventKind::CraftDestroyed, kPlayerId, player_.body.positionMeters);
            }
        }
        if (player_.state == CraftState::Flying)
        {
            CollideWithRocks(player_, kPlayerHalfLength);
        }
        if (player_.state == CraftState::Destroyed)
        {
            MarkPlayerLost();
        }
    }

    raidersPrevious_.resize(raiders_.size());
    for (size_t i = 0; i < raiders_.size(); ++i)
    {
        raidersPrevious_[i] = raiders_[i].craft.body;
        StepRaider(raiders_[i]);
    }

    StepShots();

    for (size_t i = raiders_.size(); i-- > 0;)
    {
        if (raiders_[i].craft.state == CraftState::Destroyed)
        {
            raiders_.erase(raiders_.begin() + static_cast<std::ptrdiff_t>(i));
            raidersPrevious_.erase(raidersPrevious_.begin() + static_cast<std::ptrdiff_t>(i));
            ++raidersDestroyed_;
            raiderTimer_ = config_.nextRaiderSeconds;
        }
    }

    if (player_.state == CraftState::Destroyed)
    {
        restartTimer_ -= kStepSeconds;
        if (restartTimer_ <= 0.0)
        {
            RestartPlayer();
        }
        return;
    }

    // One raider at first; a second joins once the player has shown they can win.
    const int32_t wanted = std::min(config_.maxRaiders, raidersDestroyed_ > 0 ? 2 : 1);
    if (static_cast<int32_t>(raiders_.size()) < wanted)
    {
        raiderTimer_ -= kStepSeconds;
        if (raiderTimer_ <= 0.0)
        {
            const Vec3d p = player_.body.positionMeters;
            const Vec3d outward = (p - config_.plumb.positionMeters).Normalized();
            Vec3d direction = player_.body.orientation.Forward() + player_.body.orientation.Right() * (Random01() * 1.2 - 0.6)
                + player_.body.orientation.Up() * (Random01() * 0.6 - 0.2);
            direction = direction.Normalized();
            if (direction.Dot(outward) < -0.3)
            {
                direction = (direction + outward * 1.3).Normalized(); // never arrive through the Plumb
            }
            SpawnRaider(p + direction * config_.raiderArrivalDistance, player_.body.velocityMps);
            raiderTimer_ = config_.nextRaiderSeconds;
        }
    }
}

void SiteSimulation::StepBody(Craft& craft, const PilotCommand& command, const Vec3d& referenceVelocity)
{
    const double dt = kStepSeconds;
    RigidState& body = craft.body;
    const HandlingSpec& h = craft.handling;

    const double turnStep = h.turnAccelRadPs2 * dt;
    body.bodyRatesRadPs.x = Approach(body.bodyRatesRadPs.x, ClampUnit(command.rollRight) * h.rollRateRadPs, h.rollAccelRadPs2 * dt);
    body.bodyRatesRadPs.y = Approach(body.bodyRatesRadPs.y, ClampUnit(command.pitchUp) * h.turnRateRadPs, turnStep);
    body.bodyRatesRadPs.z = Approach(body.bodyRatesRadPs.z, ClampUnit(command.yawRight) * h.turnRateRadPs, turnStep);
    IntegrateOrientation(body, dt);

    const Vec3d gravity = config_.plumb.AccelerationAt(body.positionMeters);
    const Vec3d relative = body.velocityMps - referenceVelocity;
    Vec3d engine{};
    double flame = 0.0;
    craft.bBoosting = false;

    if (command.bBrake || command.bMatchTarget)
    {
        // Settle onto the reference velocity, holding against gravity when the engines can.
        engine = ClampLength(relative * (-1.0 / 0.6) - gravity, h.brakeAccelMps2);
        flame = 0.7 * std::max(0.0, engine.Dot(body.orientation.Forward())) / h.mainAccelMps2; // braking uses the small thrusters
    }
    else
    {
        const Vec3d demand{ClampUnit(command.thrust.x), ClampUnit(command.thrust.y), ClampUnit(command.thrust.z)};
        double forward = demand.x >= 0.0 ? h.mainAccelMps2 : h.brakeAccelMps2;
        if (command.bBoost && demand.x > 0.0 && craft.boostCharge > 0.0)
        {
            forward = h.boostAccelMps2;
            craft.bBoosting = true;
            craft.boostCharge = std::max(0.0, craft.boostCharge - dt / h.boostSeconds);
        }
        engine = body.orientation.Rotate({demand.x * forward, demand.y * h.sideAccelMps2, demand.z * h.sideAccelMps2});
        const double demandLength = engine.Length();
        if (command.bAssist && demandLength > 0.5)
        {
            const Vec3d along = engine / demandLength;
            const Vec3d drift = relative - along * relative.Dot(along);
            engine += ClampLength(drift * (-1.0 / 0.8), h.sideAccelMps2);
            const double speed = relative.Length();
            if (speed > h.assistSpeedLimitMps)
            {
                const Vec3d heading = relative / speed;
                engine = engine - heading * std::max(0.0, engine.Dot(heading));
            }
        }
        flame = std::max(0.0, demand.x) * (craft.bBoosting ? 1.0 : 0.7);
    }
    if (!craft.bBoosting)
    {
        craft.boostCharge = std::min(1.0, craft.boostCharge + dt / h.boostRechargeSeconds);
    }
    craft.lastThrust01 = Approach(craft.lastThrust01, flame, 3.0 * dt);

    // Kick, drift, kick: keeps coasting orbits closed over long times.
    body.velocityMps += (gravity + engine) * (0.5 * dt);
    body.positionMeters += body.velocityMps * dt;
    body.velocityMps += (config_.plumb.AccelerationAt(body.positionMeters) + engine) * (0.5 * dt);

    craft.secondsSinceHit += dt;
    if (craft.secondsSinceHit > craft.shieldDelaySeconds)
    {
        craft.shield = std::min(craft.shieldMax, craft.shield + craft.shieldRechargePerSecond * dt);
    }
}

Raider& SiteSimulation::SpawnRaider(const Vec3d& position, const Vec3d& velocity)
{
    Raider raider;
    raider.craft.id = nextId_++;
    raider.craft.hitRadiusMeters = 17.0; // the hunter is 64 m long
    raider.craft.hullMax = raider.craft.hull = 55.0;
    raider.craft.shieldMax = raider.craft.shield = 25.0;
    raider.craft.handling.turnRateRadPs = 0.95;
    raider.craft.handling.turnAccelRadPs2 = 2.4;
    raider.craft.body.positionMeters = position;
    raider.craft.body.velocityMps = velocity;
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

    Vec3d wanted = player_.body.velocityMps;
    Vec3d look = aim;
    const Vec3d sideways = direction.Cross(body.orientation.Up()).Normalized() * raider.side;
    switch (raider.phase)
    {
    case RaiderPhase::Approach:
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

    const Vec3d gravity = config_.plumb.AccelerationAt(body.positionMeters);
    if (gravity.Length() > 9.0)
    {
        wanted += gravity.Normalized() * -320.0; // climb away from the Plumb before anything else
    }

    for (const Rock& rock : rocks_)
    {
        const Vec3d away = body.positionMeters - rock.positionMeters;
        const double gap = away.Length() - rock.radiusMeters;
        if (gap < 160.0)
        {
            wanted += away.Normalized() * ((160.0 - gap) * 2.0);
        }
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

    const Vec3d engine = ClampLength((wanted - body.velocityMps) * (1.0 / 1.2) - gravity, 42.0);
    craft.lastThrust01 = Approach(craft.lastThrust01, std::min(1.0, engine.Length() / 42.0), 3.0 * dt);
    body.velocityMps += (gravity + engine) * (0.5 * dt);
    body.positionMeters += body.velocityMps * dt;
    body.velocityMps += (config_.plumb.AccelerationAt(body.positionMeters) + engine) * (0.5 * dt);

    CollideWithRocks(craft, kRaiderHalfLength);
    craft.secondsSinceHit += dt;
    if (craft.secondsSinceHit > craft.shieldDelaySeconds)
    {
        craft.shield = std::min(craft.shieldMax, craft.shield + craft.shieldRechargePerSecond * dt);
    }
    if (craft.state == CraftState::Flying && (body.positionMeters - config_.plumb.positionMeters).Length() < config_.plumb.lossRadiusMeters)
    {
        craft.state = CraftState::Destroyed;
        Emit(SiteEventKind::CraftDestroyed, craft.id, body.positionMeters);
    }
}

void SiteSimulation::Fire(Craft& shooter, const Vec3d& direction, double speed, double damage, const Vec3d& muzzleBody)
{
    Shot shot;
    shot.id = nextShotId_++;
    shot.ownerId = shooter.id;
    const Vec3d muzzle = shooter.body.positionMeters + shooter.body.orientation.Rotate(muzzleBody);
    // Every gun converges on the same far point, so wide-set wing guns still hit what the nose points at.
    const Vec3d meet = shooter.body.positionMeters + direction * 1400.0;
    shot.positionMeters = shot.previousMeters = muzzle;
    shot.velocityMps = shooter.body.velocityMps + (meet - muzzle).Normalized() * speed;
    shot.damage = damage;
    shot.secondsLeft = 6.0;
    shots_.push_back(shot);
    Emit(SiteEventKind::ShotFired, shooter.id, muzzle);
}

void SiteSimulation::StepShots()
{
    const double dt = kStepSeconds;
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
        for (const Rock& rock : rocks_)
        {
            if ((shot.positionMeters - rock.positionMeters).LengthSquared() < rock.radiusMeters * rock.radiusMeters)
            {
                shot.secondsLeft = 0.0;
                Emit(SiteEventKind::RockHit, 0, shot.positionMeters);
                break;
            }
        }
        if (shot.secondsLeft <= 0.0)
        {
            continue;
        }
        if (shot.ownerId == kPlayerId)
        {
            for (Raider& raider : raiders_)
            {
                if (raider.craft.state == CraftState::Flying
                    && DistanceToHull(raider.craft, kRaiderHalfLength, shot.positionMeters) < raider.craft.hitRadiusMeters)
                {
                    Hit(raider.craft, shot.damage, shot.positionMeters);
                    shot.secondsLeft = 0.0;
                    break;
                }
            }
        }
        else if (player_.state == CraftState::Flying
                 && DistanceToHull(player_, kPlayerHalfLength, shot.positionMeters) < player_.hitRadiusMeters)
        {
            Hit(player_, shot.damage, shot.positionMeters);
            shot.secondsLeft = 0.0;
            if (player_.state == CraftState::Destroyed)
            {
                MarkPlayerLost();
            }
        }
    }
    std::erase_if(shots_, [](const Shot& s) { return s.secondsLeft <= 0.0; });
}

void SiteSimulation::Hit(Craft& craft, double damage, const Vec3d& at)
{
    craft.secondsSinceHit = 0.0;
    const double absorbed = std::min(craft.shield, damage);
    craft.shield -= absorbed;
    craft.hull -= damage - absorbed;
    Emit(absorbed >= damage ? SiteEventKind::ShieldHit : SiteEventKind::HullHit, craft.id, at);
    if (craft.hull <= 0.0)
    {
        craft.hull = 0.0;
        craft.state = CraftState::Destroyed;
        Emit(SiteEventKind::CraftDestroyed, craft.id, craft.body.positionMeters);
    }
}

std::vector<Vec3d> SiteSimulation::PredictCoast(const Vec3d& position, const Vec3d& velocity, double seconds, int32_t points) const
{
    std::vector<Vec3d> path;
    path.reserve(static_cast<size_t>(std::max(points, 0)));
    Vec3d p = position;
    Vec3d v = velocity;
    constexpr int32_t kSubSteps = 6;
    const double dt = seconds / (static_cast<double>(std::max(points, 1)) * kSubSteps);
    for (int32_t i = 0; i < points; ++i)
    {
        for (int32_t s = 0; s < kSubSteps; ++s)
        {
            v += config_.plumb.AccelerationAt(p) * (0.5 * dt);
            p += v * dt;
            v += config_.plumb.AccelerationAt(p) * (0.5 * dt);
        }
        path.push_back(p);
        if ((p - config_.plumb.positionMeters).Length() < config_.plumb.lossRadiusMeters)
        {
            break;
        }
    }
    return path;
}

bool SiteSimulation::SolveAim(const Vec3d& from, const Vec3d& fromVelocity, const Vec3d& target, const Vec3d& targetVelocity,
                              double shotSpeed, Vec3d& outDirection, double& outSeconds) const
{
    double t = (target - from).Length() / shotSpeed;
    const Vec3d targetGravity = config_.plumb.AccelerationAt(target);
    const Vec3d shotGravity = config_.plumb.AccelerationAt((from + target) * 0.5);
    for (int32_t i = 0; i < 16; ++i)
    {
        const Vec3d reach = target - from + (targetVelocity - fromVelocity) * t + (targetGravity - shotGravity) * (0.5 * t * t);
        const double next = reach.Length() / shotSpeed;
        outDirection = reach.Normalized();
        if (std::abs(next - t) < 1e-4)
        {
            outSeconds = next;
            return true;
        }
        t = next;
        if (t > 30.0)
        {
            break;
        }
    }
    outSeconds = t;
    return false;
}

const Raider* SiteSimulation::NearestRaider() const
{
    const Raider* best = nullptr;
    double bestDistance = 1e30;
    for (const Raider& raider : raiders_)
    {
        const double d = (raider.craft.body.positionMeters - player_.body.positionMeters).LengthSquared();
        if (raider.craft.state == CraftState::Flying && d < bestDistance)
        {
            bestDistance = d;
            best = &raider;
        }
    }
    return best;
}

std::vector<SiteEvent> SiteSimulation::TakeEvents() { return std::exchange(events_, {}); }

void SiteSimulation::Emit(SiteEventKind kind, uint32_t id, const Vec3d& at) { events_.push_back({kind, id, at}); }

double SiteSimulation::Random01()
{
    randomState_ ^= randomState_ << 13;
    randomState_ ^= randomState_ >> 17;
    randomState_ ^= randomState_ << 5;
    return static_cast<double>(randomState_) / 4294967296.0;
}

} // namespace SpacewarCore
