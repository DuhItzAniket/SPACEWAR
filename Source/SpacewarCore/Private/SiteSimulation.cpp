// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/SiteSimulation.h"

#include "SiteHelpers.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace SpacewarCore
{
using namespace Site;

Vec3d PlumbField::AccelerationAt(const Vec3d& p) const
{
    const Vec3d toward = positionMeters - p;
    const double r = std::max(toward.Length(), 50.0);
    return toward * (muM3PerS2 / (r * r * r));
}

SiteSimulation::SiteSimulation(const SiteConfig& config)
    : config_(config), randomState_(config.seed * 2654435761u + 1u)
{
    RestartPlayer();
    events_.clear();
    raiderTimer_ = config_.firstRaiderSeconds;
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
    wreckage_.clear();
    cruise_ = CruiseStatus{};
    jump_ = JumpStatus{};
    ResetWeapons();
    PlaceRocks();
    restartTimer_ = 0.0;
    targetId_ = 0;
    raiderTimer_ = raidersDestroyed_ == 0 ? config_.firstRaiderSeconds : config_.nextRaiderSeconds; // beginners get their calm minute again
    Emit(SiteEventKind::PlayerRestarted, kPlayerId, player_.body.positionMeters);
}

void SiteSimulation::StepOnce(const PilotCommand& command)
{
    ++steps_;
    playerPrevious_ = player_.body;
    if (jump_.bGone)
    {
        return; // between the stars; the caller starts the next system
    }
    StepPlayer(command);

    raidersPrevious_.resize(raiders_.size());
    for (size_t i = 0; i < raiders_.size(); ++i)
    {
        raidersPrevious_[i] = raiders_[i].craft.body;
        if (raiders_[i].craft.state == CraftState::Flying)
        {
            StepRaider(raiders_[i]);
            CheckPlumb(raiders_[i].craft);
        }
        else if (raiders_[i].craft.state == CraftState::Breaking)
        {
            StepBreaking(raiders_[i].craft, WreckModel::Raider);
        }
    }
    StepRocks();
    StepWreckage();
    ResolveCollisions();
    StepShots();
    StepMissiles();
    StepDefences();

    for (size_t i = raiders_.size(); i-- > 0;)
    {
        if (raiders_[i].craft.state == CraftState::Destroyed)
        {
            const bool bWon = raiders_[i].bHurtByPlayer;
            raiders_.erase(raiders_.begin() + static_cast<std::ptrdiff_t>(i));
            raidersPrevious_.erase(raidersPrevious_.begin() + static_cast<std::ptrdiff_t>(i));
            raidersDestroyed_ += bWon ? 1 : 0; // flying into a rock by itself is not your win
            if (raidersDestroyed_ == 0) { raidersSeen_ = 0; } // so the next one is the easy kind again
            raiderTimer_ = config_.nextRaiderSeconds;
        }
    }

    if (player_.state == CraftState::Destroyed)
    {
        restartTimer_ -= kStepSeconds;
        if (restartTimer_ <= 0.0 || (command.bSkipRestart && restartTimer_ < config_.restartSeconds - 1.5))
        {
            RestartPlayer();
        }
        return;
    }
    StepArrivals(command.bHelmEmpty);
}

void SiteSimulation::StepPlayer(const PilotCommand& command)
{
    if (player_.state != CraftState::Flying)
    {
        jump_ = JumpStatus{}; // a wreck winds nothing up
    }
    switch (player_.state)
    {
    case CraftState::Flying:
        StepCruise(command); // first, so a jump asked for in the same press finds the cruise drive off
        StepJump(command);
        if (cruise_.phase == CruisePhase::On)
        {
            CruiseMotion(command);
        }
        else
        {
            const Raider* target = command.bMatchTarget ? TargetRaider() : nullptr;
            StepBody(player_, command, target ? target->craft.body.velocityMps : Vec3d{});
        }
        PickTarget();
        StepPlayerWeapons(command);
        CheckPlumb(player_);
        if (player_.state == CraftState::Flying)
        {
            StepAtmosphere();
            // The crew patches the hull slowly while nothing is tearing at it.
            const bool bCalm = player_.secondsSinceHit > 15.0 && AltitudeMeters() > config_.planet.burnMeters
                && (player_.body.positionMeters - config_.plumb.positionMeters).Length() > config_.plumb.tideDamageRadiusMeters;
            if (bCalm && player_.state == CraftState::Flying)
            {
                player_.hull = std::min(player_.hullMax, player_.hull + kStepSeconds);
            }
        }
        break;
    case CraftState::Breaking:
        StepBreaking(player_, WreckModel::Kestrel);
        break;
    case CraftState::Destroyed:
        // The view stays with the wreck, so its frame keeps coasting, but never into the Plumb: from
        // just outside it can watch the pieces being drawn in.
        player_.body.velocityMps += config_.plumb.AccelerationAt(player_.body.positionMeters) * kStepSeconds;
        {
            const Vec3d next = player_.body.positionMeters + player_.body.velocityMps * kStepSeconds;
            if ((next - config_.plumb.positionMeters).Length() > config_.plumb.lossRadiusMeters * 0.97)
            {
                player_.body.positionMeters = next;
            }
            else
            {
                player_.body.velocityMps = {};
            }
            StopAtGround(player_.body, kViewClearanceMeters);
        }
        break;
    }
}

void SiteSimulation::CheckPlumb(Craft& craft)
{
    const double r = (craft.body.positionMeters - config_.plumb.positionMeters).Length();
    const bool bPlayer = craft.id == kPlayerId;
    if (r < config_.plumb.lossRadiusMeters)
    {
        craft.hull = 0.0;
        if (bPlayer)
        {
            Emit(SiteEventKind::PlayerLostToPlumb, kPlayerId, craft.body.positionMeters, craft.body.velocityMps);
        }
        BreakApart(craft, bPlayer ? WreckModel::Kestrel : WreckModel::Raider); // no time for a slow end here
    }
    else if (bPlayer && r < config_.plumb.tideDamageRadiusMeters)
    {
        const double depth = (config_.plumb.tideDamageRadiusMeters - r)
            / (config_.plumb.tideDamageRadiusMeters - config_.plumb.lossRadiusMeters);
        craft.hull -= (4.0 + 26.0 * depth) * kStepSeconds;
        if (craft.hull <= 0.0)
        {
            BeginBreaking(craft);
        }
    }
}

void SiteSimulation::BeginBreaking(Craft& craft)
{
    if (craft.state != CraftState::Flying)
    {
        return;
    }
    craft.hull = 0.0;
    craft.shield = 0.0;
    craft.state = CraftState::Breaking;
    craft.bBoosting = false;
    craft.breakingSeconds = craft.id == kPlayerId ? 2.0 : 1.1;
    craft.nextBlastSeconds = 0.0;
    if (craft.id == kPlayerId && cruise_.phase != CruisePhase::Off)
    {
        EndCruise(true);
    }
    Emit(SiteEventKind::CraftBreaking, craft.id, craft.body.positionMeters, craft.body.velocityMps);
}

void SiteSimulation::StepArrivals(bool bHelmEmpty)
{
    // Nobody new hunts you while you cruise, walk around the ship or have left the site.
    if (bHelmEmpty || player_.state != CraftState::Flying || cruise_.phase == CruisePhase::On
        || (player_.body.positionMeters - config_.plumb.positionMeters).Length() > kSiteRadiusMeters)
    {
        return;
    }
    // One raider at first; a second joins once the player has shown they can win.
    const int32_t wanted = std::min(config_.maxRaiders, raidersDestroyed_ > 0 && config_.difficulty != Difficulty::Calm ? 2 : 1);
    if (static_cast<int32_t>(raiders_.size()) >= wanted)
    {
        return;
    }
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
        if (!command.bBoost || craft.boostCharge >= 1.0)
        {
            craft.bBoostSpent = false;
        }
        if (command.bBoost && demand.x > 0.0 && craft.boostCharge > 0.0 && !craft.bBoostSpent)
        {
            forward = h.boostAccelMps2;
            craft.bBoosting = true;
            craft.boostCharge = std::max(0.0, craft.boostCharge - dt / h.boostSeconds);
            craft.bBoostSpent = craft.boostCharge <= 0.0;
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

const Raider* SiteSimulation::TargetRaider() const
{
    for (const Raider& raider : raiders_)
    {
        if (raider.craft.id == targetId_ && raider.craft.state == CraftState::Flying)
        {
            return &raider;
        }
    }
    return NearestRaider();
}

void SiteSimulation::PickTarget()
{
    // Whoever is in front of the nose comes first, or the one behind you would steal the aim. The
    // current target keeps a clear advantage, so the marks and the lock do not jump to and fro.
    const Vec3d nose = player_.body.orientation.Forward();
    double best = 1e30;
    uint32_t chosen = 0;
    for (const Raider& raider : raiders_)
    {
        if (raider.craft.state != CraftState::Flying)
        {
            continue;
        }
        const Vec3d to = raider.craft.body.positionMeters - player_.body.positionMeters;
        const double distance = std::max(to.Length(), 1.0);
        const double angle = std::acos(ClampUnit(to.Dot(nose) / distance));
        double score = angle < 0.45 && distance < 4500.0 ? angle * 1000.0 : 10000.0 + distance;
        if (raider.craft.id == targetId_)
        {
            score = score < 10000.0 ? score - 120.0 : 10000.0 + (score - 10000.0) * 0.7;
        }
        if (score < best)
        {
            best = score;
            chosen = raider.craft.id;
        }
    }
    targetId_ = chosen;
}

std::vector<SiteEvent> SiteSimulation::TakeEvents() { return std::exchange(events_, {}); }

void SiteSimulation::Emit(SiteEventKind kind, uint32_t id, const Vec3d& at, const Vec3d& velocity, double size)
{
    events_.push_back({kind, id, at, velocity, size});
}

Craft* SiteSimulation::FindCraft(uint32_t id)
{
    if (id == kPlayerId)
    {
        return &player_;
    }
    for (Raider& raider : raiders_)
    {
        if (raider.craft.id == id)
        {
            return &raider.craft;
        }
    }
    return nullptr;
}

Vec3d SiteSimulation::RandomUnit()
{
    const double z = Random01() * 2.0 - 1.0;
    const double angle = Random01() * kTwoPi;
    const double r = std::sqrt(std::max(0.0, 1.0 - z * z));
    return {r * std::cos(angle), r * std::sin(angle), z};
}

double SiteSimulation::Random01()
{
    randomState_ ^= randomState_ << 13;
    randomState_ ^= randomState_ >> 17;
    randomState_ ^= randomState_ << 5;
    return static_cast<double>(randomState_) / 4294967296.0;
}

} // namespace SpacewarCore
