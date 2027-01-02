// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// The cruise drive and the full-size planet it takes you around.
//
// One idea keeps cruise safe at any speed: it flies at a fixed fraction of the distance to the
// nearest big thing. Every second you cover at most a third of what is left, so you close in on
// a planet quickly but can never jump past it or through it.
#include "SiteHelpers.h"

#include <algorithm>
#include <cmath>

namespace SpacewarCore
{
using namespace Site;

namespace
{
constexpr double kSpoolSeconds = 3.0;
constexpr double kRefuseMeters = 5000.0;      // too deep in the Plumb's pull for the drive to start
constexpr double kArriveMeters = 7500.0;      // coming home ends here
constexpr double kArriveMissMeters = 3000.0;  // a course that misses by more than this is passing by, not arriving
constexpr double kExitSpeedMps = 300.0;

constexpr double kSecondsToContact = 3.0;
constexpr double kSecondsToContactLow = 9.0;  // over the air, so there is time to pull up
constexpr double kSlowFromMeters = 350.0e3;   // altitude where the extra caution begins, higher over deep air
constexpr double kMinSpeedMps = 400.0;
constexpr double kMaxSpeedMps = 3.0e6;
constexpr double kCarefulShare = 0.25;        // what braking leaves of the speed
constexpr double kSpeedUpSeconds = 0.5;
constexpr double kSlowDownSeconds = 0.2;

constexpr double kRockStandoffMeters = 30.0;  // where the ship stops if a rock blocks the way
constexpr double kWingReachMeters = 43.0;
constexpr double kRockClearance = 12.0;       // how quickly speed comes back as the course clears a rock

// The ship follows the curve of the world fully below 1.2 radii (1200 km up) and not at all
// above 1.6. A lap at 1000 km is then a true circle, while a ship on its way in from deep space
// flies dead straight until the planet already fills the view.
constexpr double kCurveFullRadii = 1.2;
constexpr double kCurveNoneRadii = 1.6;
// Nobody can set the nose exactly level by hand, and one degree off is a crash or an escape half
// a lap later. With the stick at rest a nearly level ship settles onto the horizon.
constexpr double kSettleWithinRad = 5.0 * kPi / 180.0;
constexpr double kSettlePerSecond = 0.5;

constexpr double kBurnPerSecond = 60.0;
constexpr double kWreckSpeedMps = 1500.0;     // the air stops a wreck long before the ground

double Smooth01(double x)
{
    const double t = std::clamp(x, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

// True in the step right after something got through to the hull. Damage only passes an empty
// shield, and the shield stays empty for seconds afterwards.
bool HullWasJustHit(const Craft& craft)
{
    return craft.secondsSinceHit < 0.5 * SiteSimulation::kStepSeconds && craft.shield <= 0.0;
}

// On a course into the Plumb, not merely flying past it.
bool ArrivingAtPlumb(const RigidState& body, const PlumbField& plumb)
{
    const Vec3d toward = plumb.positionMeters - body.positionMeters;
    const double distance = toward.Length();
    const double along = toward.Dot(body.orientation.Forward());
    if (distance >= kArriveMeters || along <= 0.0)
    {
        return false;
    }
    return distance * distance - along * along < kArriveMissMeters * kArriveMissMeters;
}

double PlanetSpeed(double altitude, double airTop)
{
    const double height = std::max(altitude, 0.0);
    const double from = std::max(kSlowFromMeters, airTop * 2.9);
    const double caution = Smooth01((from - height) / std::max(from - airTop, 1.0));
    return height * (1.0 / kSecondsToContact + (1.0 / kSecondsToContactLow - 1.0 / kSecondsToContact) * caution);
}

// The fastest safe speed here. Continuous in position and heading, so the ship can hold it
// exactly without jerks.
double SafeSpeed(const Craft& craft, double altitude, const SiteConfig& config, const std::vector<Rock>& rocks,
                 const std::vector<Raider>& raiders, const std::vector<WreckPiece>& wreckage)
{
    const Vec3d p = craft.body.positionMeters;
    const Vec3d forward = craft.body.orientation.Forward();
    double speed = std::min((p - config.plumb.positionMeters).Length() / kSecondsToContact,
                            PlanetSpeed(altitude, config.planet.airTopMeters));
    double blocked = kMaxSpeedMps;
    auto avoid = [&](const Vec3d& at, double radius) {
        const Vec3d to = at - p;
        const double distance = to.Length();
        const double reach = radius + craft.hitRadiusMeters;
        speed = std::min(speed, 2.0 * std::max(0.0, distance - reach - craft.halfLengthMeters) / kSecondsToContact);
        const double along = to.Dot(forward);
        if (along > 0.0)
        {
            // Something in the way overrules the minimum speed: the drive will not ram it.
            // The ship is far wider than it is tall, so the wings count sideways but not up and down.
            const double right = std::max(0.0, std::abs(to.Dot(craft.body.orientation.Right())) - kWingReachMeters);
            const double up = std::max(0.0, std::abs(to.Dot(craft.body.orientation.Up())) - craft.hitRadiusMeters);
            const double clear = std::max(0.0, std::hypot(right, up) - radius - 5.0);
            const double left = std::max(0.0, along - reach - craft.halfLengthMeters - kRockStandoffMeters);
            blocked = std::min(blocked, (left + kRockClearance * clear) / kSecondsToContact);
        }
    };
    for (const Rock& rock : rocks)
    {
        if (rock.radiusMeters > 0.0) // otherwise broken, and about to be cleared away
        {
            avoid(rock.positionMeters, rock.radiusMeters);
        }
    }
    for (const Raider& raider : raiders)
    {
        if (raider.craft.state != CraftState::Destroyed)
        {
            avoid(raider.craft.body.positionMeters, raider.craft.halfLengthMeters + raider.craft.hitRadiusMeters);
        }
    }
    for (const WreckPiece& piece : wreckage)
    {
        avoid(piece.body.positionMeters, piece.radiusMeters);
    }
    return std::min(std::clamp(speed, kMinSpeedMps, kMaxSpeedMps), blocked);
}
} // namespace

double SiteSimulation::AltitudeMeters() const
{
    return (player_.body.positionMeters - config_.planet.centreMeters).Length() - config_.planet.radiusMeters;
}

double SiteSimulation::AirHeat01() const
{
    const PlanetSpec& p = config_.planet;
    if (!p.bAir)
    {
        return 0.0;
    }
    return std::clamp((p.airTopMeters - AltitudeMeters()) / (p.airTopMeters - p.lossMeters), 0.0, 1.0);
}

void SiteSimulation::StepCruise(const PilotCommand& command)
{
    if (!command.bCruise)
    {
        if (cruise_.phase != CruisePhase::Off)
        {
            EndCruise(false);
        }
        cruise_.bMustRelease = false;
        return;
    }
    if (cruise_.bMustRelease)
    {
        return;
    }
    if (cruise_.phase == CruisePhase::On)
    {
        const bool bHome = ArrivingAtPlumb(player_.body, config_.plumb);
        if (HullWasJustHit(player_) || bHome)
        {
            EndCruise(true);
            if (bHome)
            {
                // Coming in nose first at 300 m/s would be fatal within seconds. The drive hands the
                // ship over on a circle around the Plumb instead.
                const Vec3d out = player_.body.positionMeters - config_.plumb.positionMeters;
                const Vec3d up = out.Normalized();
                Vec3d side = player_.body.orientation.Right() - up * player_.body.orientation.Right().Dot(up);
                side = side.Length() > 0.1 ? side.Normalized() : up.Cross(Vec3d{0.0, 0.0, 1.0}).Normalized();
                player_.body.velocityMps = side * std::sqrt(config_.plumb.muM3PerS2 / out.Length());
            }
        }
        return;
    }

    const RigidState& body = player_.body;
    auto refuse = [&] {
        cruise_ = CruiseStatus{};
        cruise_.bMustRelease = true;
        Emit(SiteEventKind::CruiseRefused, kPlayerId, body.positionMeters, body.velocityMps);
    };
    if ((body.positionMeters - config_.plumb.positionMeters).Length() < kRefuseMeters
        || (cruise_.phase == CruisePhase::Off && ArrivingAtPlumb(body, config_.plumb)))
    {
        refuse();
        return;
    }
    cruise_.phase = CruisePhase::Spooling;
    cruise_.spool01 = HullWasJustHit(player_) ? 0.0 : std::min(1.0, cruise_.spool01 + kStepSeconds / kSpoolSeconds);
    if (cruise_.spool01 < 1.0 - 1e-9)
    {
        return;
    }
    if (ArrivingAtPlumb(body, config_.plumb))
    {
        refuse(); // it would only drop straight out again
        return;
    }
    cruise_.spool01 = 1.0;
    cruise_.phase = CruisePhase::On;
    cruise_.speedMps = std::max(0.0, body.velocityMps.Dot(body.orientation.Forward()));
    Emit(SiteEventKind::CruiseStarted, kPlayerId, body.positionMeters, body.velocityMps);
}

void SiteSimulation::CruiseMotion(const PilotCommand& command)
{
    const double dt = kStepSeconds;
    RigidState& body = player_.body;
    const HandlingSpec& h = player_.handling;

    // The same hands on the same stick as in StepBody.
    const double turnStep = h.turnAccelRadPs2 * dt;
    body.bodyRatesRadPs.x = Approach(body.bodyRatesRadPs.x, ClampUnit(command.rollRight) * h.rollRateRadPs, h.rollAccelRadPs2 * dt);
    body.bodyRatesRadPs.y = Approach(body.bodyRatesRadPs.y, ClampUnit(command.pitchUp) * h.turnRateRadPs, turnStep);
    body.bodyRatesRadPs.z = Approach(body.bodyRatesRadPs.z, ClampUnit(command.yawRight) * h.turnRateRadPs, turnStep);
    IntegrateOrientation(body, dt);

    // Speed: ease toward what the pilot asks for, but never above what is safe here.
    const double safe = SafeSpeed(player_, AltitudeMeters(), config_, rocks_, raiders_, wreckage_);
    const double careful = command.bBrake ? 1.0 : std::max(0.0, -ClampUnit(command.thrust.x));
    const double throttle = 1.0 - (1.0 - kCarefulShare) * careful;
    const double wanted = safe * throttle;
    const double seconds = wanted > cruise_.speedMps ? kSpeedUpSeconds : kSlowDownSeconds;
    cruise_.speedMps += (wanted - cruise_.speedMps) * (1.0 - std::exp(-dt / seconds));
    cruise_.speedMps = std::min(cruise_.speedMps, safe);
    const double travel = cruise_.speedMps * dt;

    const Vec3d fromCentre = body.positionMeters - config_.planet.centreMeters;
    const double radii = fromCentre.Length() / config_.planet.radiusMeters;
    const double weight = Smooth01((kCurveNoneRadii - radii) / (kCurveNoneRadii - kCurveFullRadii));
    if (weight > 0.0)
    {
        const Vec3d up = fromCentre.Normalized();
        if (std::abs(command.pitchUp) < 0.02 && std::abs(command.yawRight) < 0.02 && std::abs(command.rollRight) < 0.02)
        {
            const Vec3d nose = body.orientation.Forward();
            const double climb = std::asin(ClampUnit(nose.Dot(up)));
            const double near01 = 1.0 - std::abs(climb) / kSettleWithinRad;
            if (near01 > 0.0)
            {
                // Turning about up x nose by a positive angle lowers the nose.
                const double angle = climb * std::min(1.0, 2.0 * near01) * weight * kSettlePerSecond * dt;
                body.orientation = (Quatd::FromAxisAngle(up.Cross(nose), angle) * body.orientation).Normalized();
            }
        }

        // Turn the ship by the arc it travels over the ground. The step itself goes along the
        // direction halfway through that turn, which keeps level flight on the circle instead of
        // creeping outward along the tangents.
        const Vec3d axis = up.Cross(body.orientation.Forward());
        const double level = axis.Length();
        if (level > 1e-9)
        {
            const double climbing = up.Dot(body.orientation.Forward());
            const double arc = std::atan2(travel * level, fromCentre.Length() + travel * climbing) * weight;
            const Quatd half = Quatd::FromAxisAngle(axis, arc * 0.5);
            body.positionMeters += half.Rotate(body.orientation.Forward()) * travel;
            body.orientation = (half * half * body.orientation).Normalized();
        }
        else
        {
            body.positionMeters += body.orientation.Forward() * travel;
        }
    }
    else
    {
        body.positionMeters += body.orientation.Forward() * travel;
    }
    body.velocityMps = body.orientation.Forward() * cruise_.speedMps;

    // What StepBody would have kept running.
    player_.bBoosting = false;
    player_.boostCharge = std::min(1.0, player_.boostCharge + dt / h.boostRechargeSeconds);
    player_.lastThrust01 = Approach(player_.lastThrust01, throttle, 3.0 * dt);
    player_.secondsSinceHit += dt;
    if (player_.secondsSinceHit > player_.shieldDelaySeconds)
    {
        player_.shield = std::min(player_.shieldMax, player_.shield + player_.shieldRechargePerSecond * dt);
    }
}

void SiteSimulation::EndCruise(bool bByItself)
{
    const bool bWasOn = cruise_.phase == CruisePhase::On;
    if (bWasOn)
    {
        player_.body.velocityMps = player_.body.orientation.Forward() * std::min(cruise_.speedMps, kExitSpeedMps);
    }
    cruise_ = CruiseStatus{};
    cruise_.bMustRelease = bByItself;
    if (bWasOn) // a spool-up that was called off never started, so there is nothing to end
    {
        Emit(SiteEventKind::CruiseEnded, kPlayerId, player_.body.positionMeters, player_.body.velocityMps);
    }
}

void SiteSimulation::StepAtmosphere()
{
    const PlanetSpec& planet = config_.planet;
    const double altitude = AltitudeMeters();
    if (altitude >= (planet.bAir ? planet.burnMeters : planet.lossMeters))
    {
        return; // higher up the air only glows and shakes, see AirHeat01
    }
    if (altitude < planet.lossMeters)
    {
        if (planet.bAir)
        {
            Emit(SiteEventKind::BurnedUp, kPlayerId, player_.body.positionMeters, player_.body.velocityMps);
        }
        if (cruise_.phase != CruisePhase::Off)
        {
            EndCruise(true);
        }
        player_.hull = 0.0;
        player_.shield = 0.0;
        player_.body.velocityMps = ClampLength(player_.body.velocityMps, kWreckSpeedMps);
        BreakApart(player_, WreckModel::Kestrel); // no time for a slow end here
        return;
    }
    const double depth = (planet.burnMeters - altitude) / (planet.burnMeters - planet.lossMeters);
    player_.hull -= kBurnPerSecond * depth * kStepSeconds;
    if (player_.hull <= 0.0)
    {
        BeginBreaking(player_);
        player_.body.velocityMps = ClampLength(player_.body.velocityMps, kWreckSpeedMps);
    }
}

} // namespace SpacewarCore
