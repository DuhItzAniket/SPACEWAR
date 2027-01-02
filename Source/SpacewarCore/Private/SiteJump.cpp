// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Leaving for another star, and arriving there with the ship as it was.
#include "SiteHelpers.h"

#include <algorithm>
#include <cmath>

namespace SpacewarCore
{
using namespace Site;

namespace
{
constexpr double kSpoolSeconds = 5.0;
constexpr double kNearPlumbMeters = 5000.0;    // too deep in its pull, as for the cruise drive
constexpr double kClearOfAirMeters = 200.0e3;
constexpr double kAimCosine = 0.98768834059513777;   // 9 degrees
constexpr double kDriftCosine = 0.97814760073380569; // 12 degrees
constexpr int32_t kDriftSteps = 60;            // half a second off the star breaks it off

// While the drive winds up it has to remember its star and for how long the nose has been off it.
// Both are kept in JumpStatus::destination as a number below -1, which everyone else reads as "none".
int32_t Remember(int32_t star, int32_t driftSteps) { return -2 - (star * (kDriftSteps + 2) + driftSteps); }
int32_t StarOf(int32_t note) { return (-2 - note) / (kDriftSteps + 2); }
int32_t DriftOf(int32_t note) { return (-2 - note) % (kDriftSteps + 2); }

// True when the planet stands between the ship and a star in this direction.
bool PlanetHides(const Vec3d& from, const Vec3d& direction, const PlanetSpec& planet)
{
    const Vec3d to = planet.centreMeters - from;
    const double along = to.Dot(direction);
    return along > 0.0 && to.LengthSquared() - along * along < planet.radiusMeters * planet.radiusMeters;
}
} // namespace

void SiteSimulation::StepJump(const PilotCommand& command)
{
    const RigidState& body = player_.body;
    const Vec3d nose = body.orientation.Forward();
    const int32_t stars = static_cast<int32_t>(config_.jumpWays.size());
    auto lineUp = [&](int32_t star) {
        const Vec3d way = config_.jumpWays[static_cast<size_t>(star)].Normalized();
        return PlanetHides(body.positionMeters, way, config_.planet) ? -1.0 : nose.Dot(way);
    };

    jump_.aimed = -1;
    jump_.hiddenMask = 0;
    double best = kAimCosine;
    for (int32_t i = 0; i < stars; ++i)
    {
        const double inLine = lineUp(i);
        if (PlanetHides(body.positionMeters, config_.jumpWays[static_cast<size_t>(i)].Normalized(), config_.planet))
        {
            jump_.hiddenMask |= 1u << i;
        }
        if (inLine >= best)
        {
            best = inLine;
            jump_.aimed = i;
        }
    }

    auto stop = [this](bool bWait) {
        jump_.bSpooling = false;
        jump_.spool01 = 0.0;
        jump_.destination = -1;
        jump_.bMustRelease = bWait;
    };
    if (!command.bJump)
    {
        stop(false); // changing your mind is always free
        return;
    }
    if (jump_.bMustRelease)
    {
        return;
    }

    JumpRefusal why = JumpRefusal::None;
    if ((body.positionMeters - config_.plumb.positionMeters).Length() <= kNearPlumbMeters) { why = JumpRefusal::Plumb; }
    else if (AltitudeMeters() <= config_.planet.airTopMeters + kClearOfAirMeters) { why = JumpRefusal::Planet; }
    else if (cruise_.phase != CruisePhase::Off) { why = JumpRefusal::Cruise; }
    int32_t star = jump_.aimed;
    int32_t drift = 0;
    if (jump_.bSpooling)
    {
        star = StarOf(jump_.destination);
        drift = lineUp(star) < kDriftCosine ? DriftOf(jump_.destination) + 1 : 0;
    }
    if (why == JumpRefusal::None)
    {
        why = star < 0 ? JumpRefusal::NoStar : drift > kDriftSteps ? JumpRefusal::Drifted : JumpRefusal::None;
    }
    if (why != JumpRefusal::None)
    {
        stop(true);
        jump_.refusal = why;
        Emit(SiteEventKind::JumpRefused, kPlayerId, body.positionMeters, body.velocityMps);
        return;
    }

    // A hit that got through to the hull last step: the shield is empty then, and stays so for seconds.
    const bool bHullHit = player_.secondsSinceHit < 0.5 * kStepSeconds && player_.shield <= 0.0;
    jump_.bSpooling = true;
    jump_.aimed = star; // the drive holds its star, even while the nose slips a little
    jump_.destination = Remember(star, drift);
    jump_.spool01 = bHullHit ? 0.0 : std::min(1.0, jump_.spool01 + kStepSeconds / kSpoolSeconds);
    if (jump_.spool01 < 1.0 - 1e-9)
    {
        return;
    }
    if (drift > 0)
    {
        return; // wound up, but the nose has slipped off the star
    }

    jump_.bSpooling = false;
    jump_.spool01 = 1.0;
    jump_.bGone = true;
    jump_.aimed = star;
    jump_.destination = star;
    player_.bBoosting = false;
    // Nothing comes along, and nothing is left hanging in the air of the last picture.
    shots_.clear();
    missiles_.clear();
    raiders_.clear();
    raidersPrevious_.clear();
    beam_ = BeamState{};
    for (DefenceTurret& turret : turrets_)
    {
        turret.missileId = 0;
        turret.trackSeconds = 0.0;
        turret.bFiring = false;
    }
    arms_.lock01 = 0.0;
    arms_.lockId = 0;
    arms_.railCharge01 = 0.0;
    targetId_ = 0;
    raiderTimer_ = config_.firstRaiderSeconds; // nobody may arrive in the rest of this step
    Emit(SiteEventKind::JumpStarted, kPlayerId, body.positionMeters, body.velocityMps);
}

void SiteSimulation::CarryOver(const SiteSimulation& from)
{
    // The ship that left: its damage and its missiles, but rested shields, guns and turbo.
    player_.hull = std::clamp(from.player_.hull, 1.0, player_.hullMax);
    player_.shield = player_.shieldMax;
    player_.boostCharge = 1.0;
    player_.bBoostSpent = false;
    player_.secondsSinceHit = 1e9;

    raiders_.clear();
    raidersPrevious_.clear();
    wreckage_.clear();
    targetId_ = 0;

    config_.difficulty = from.config_.difficulty;
    raidersDestroyed_ = from.raidersDestroyed_;
    playerLosses_ = from.playerLosses_;
    ResetWeapons();
    arms_.missiles = std::clamp(from.arms_.missiles, 0, arms_.missilesMax);
    arms_.missileReload01 = from.arms_.missileReload01;
    raidersSeen_ = raidersDestroyed_ > 0 ? from.raidersSeen_ : 0; // whoever comes next knows what you can do, once you have won
    raiderTimer_ = config_.firstRaiderSeconds;

    // Numbers go on counting, so nothing here is mistaken for something left behind.
    nextId_ = std::max(nextId_, from.nextId_);
    nextShotId_ = std::max(nextShotId_, from.nextShotId_);
    nextThingId_ = std::max(nextThingId_, from.nextThingId_);
}

} // namespace SpacewarCore
