// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
//
// Everything that happens around one place in space: the player's ship, hostile ships,
// shots and the Plumb's gravity. Positions are true metres in a frame that orbits with the
// site, so nothing is ever scaled. Runs at a fixed step and has no engine dependency.

#pragma once

#include "SpacewarCore/CoreTypes.h"

#include <cstdint>
#include <vector>

namespace SpacewarCore
{

// A tiny, enormously heavy object. Everything nearby falls toward it.
struct PlumbField
{
    Vec3d positionMeters{};
    double muM3PerS2 = 3.6e8;
    double tideDamageRadiusMeters = 1500.0;
    double lossRadiusMeters = 600.0;

    SPACEWARCORE_API Vec3d AccelerationAt(const Vec3d& p) const;
};

struct HandlingSpec
{
    double mainAccelMps2 = 35.0;
    double boostAccelMps2 = 60.0;
    double sideAccelMps2 = 18.0;
    double brakeAccelMps2 = 30.0;
    double boostSeconds = 4.0;
    double boostRechargeSeconds = 9.0;
    double assistSpeedLimitMps = 1200.0;
    double turnRateRadPs = 0.7853981633974483;  // 45 deg/s
    double turnAccelRadPs2 = 1.5707963267948966; // reaches full rate in half a second
    double rollRateRadPs = 1.5707963267948966;
    double rollAccelRadPs2 = 4.0;
};

// Body axes: +X forward, +Y right, +Z up. All commands are in [-1, 1].
struct PilotCommand
{
    Vec3d thrust{};
    double pitchUp = 0.0;
    double yawRight = 0.0;
    double rollRight = 0.0;
    bool bAssist = true;   // cancels sideways drift while thrusting; never brakes a coasting ship
    bool bBoost = false;
    bool bBrake = false;   // slow down relative to the reference velocity
    bool bMatchTarget = false;
    bool bFire = false;
};

struct RigidState
{
    Vec3d positionMeters{};
    Vec3d velocityMps{};
    Quatd orientation = Quatd::Identity();
    Vec3d bodyRatesRadPs{}; // x roll right, y pitch up, z yaw right
};

enum class CraftState : uint8_t { Flying, Destroyed };

struct Craft
{
    uint32_t id = 0;
    RigidState body{};
    HandlingSpec handling{};
    CraftState state = CraftState::Flying;
    double hitRadiusMeters = 16.0;
    double hullMax = 100.0;
    double hull = 100.0;
    double shieldMax = 60.0;
    double shield = 60.0;
    double shieldRechargePerSecond = 6.0;
    double shieldDelaySeconds = 5.0;
    double secondsSinceHit = 1e9;
    double boostCharge = 1.0;
    double fireCooldown = 0.0;
    double lastThrust01 = 0.0;   // for engine flames and sound
    bool bBoosting = false;
};

enum class RaiderPhase : uint8_t { Approach, Attack, Telegraph, Firing, BreakAway };

struct Raider
{
    Craft craft{};
    RaiderPhase phase = RaiderPhase::Approach;
    double phaseSeconds = 0.0;
    int32_t shotsLeft = 0;
    double side = 1.0;
};

struct Shot
{
    uint32_t id = 0;
    uint32_t ownerId = 0;
    Vec3d positionMeters{};
    Vec3d previousMeters{};
    Vec3d velocityMps{};
    double damage = 0.0;
    double secondsLeft = 0.0;
};

// A solid asteroid. It blocks ships and shots.
struct Rock
{
    Vec3d positionMeters{};
    double radiusMeters = 10.0;
    uint32_t look = 0; // picks the shape and spin in the renderer
};

enum class SiteEventKind : uint8_t { ShotFired, ShieldHit, HullHit, CraftDestroyed, PlayerLostToPlumb, RaiderArrived, PlayerRestarted, RockHit, Collision };

struct SiteEvent
{
    SiteEventKind kind = SiteEventKind::ShotFired;
    uint32_t craftId = 0;
    Vec3d positionMeters{};
};

struct SiteConfig
{
    PlumbField plumb{};
    Vec3d playerStart{-9000.0, 0.0, 600.0};
    Vec3d playerStartVelocity{0.0, 150.0, 0.0};
    Quatd playerStartOrientation = Quatd::Identity();
    double firstRaiderSeconds = 40.0;   // time to learn to fly before anyone appears
    double nextRaiderSeconds = 18.0;
    double restartSeconds = 3.0;
    double raiderArrivalDistance = 4200.0;
    uint32_t seed = 7;
    int32_t maxRaiders = 2;
    int32_t ringRocks = 260;            // orbiting ring around the Plumb
    int32_t clusterRocks = 90;          // a field near the starting point
};

class SPACEWARCORE_API SiteSimulation
{
public:
    static constexpr double kStepSeconds = 1.0 / 120.0;
    static constexpr uint32_t kPlayerId = 1;
    static constexpr double kPlayerShotSpeed = 800.0;
    static constexpr double kRaiderShotSpeed = 500.0;

    explicit SiteSimulation(const SiteConfig& config = {});

    // Advances by real elapsed time in fixed steps. Returns the leftover fraction of a step in
    // [0, 1) so the caller can interpolate between the previous and current states.
    double Advance(double elapsedSeconds, const PilotCommand& command);
    void StepOnce(const PilotCommand& command);
    void RestartPlayer();

    const Craft& Player() const { return player_; }
    const RigidState& PlayerPrevious() const { return playerPrevious_; }
    const std::vector<Raider>& Raiders() const { return raiders_; }
    const std::vector<RigidState>& RaidersPrevious() const { return raidersPrevious_; }
    const std::vector<Shot>& Shots() const { return shots_; }
    const std::vector<Rock>& Rocks() const { return rocks_; }
    const SiteConfig& Config() const { return config_; }
    double Seconds() const { return static_cast<double>(steps_) * kStepSeconds; }
    int32_t RaidersDestroyed() const { return raidersDestroyed_; }
    int32_t PlayerLosses() const { return playerLosses_; }
    double SecondsUntilRestart() const { return restartTimer_; }

    std::vector<SiteEvent> TakeEvents();

    // Where a coasting body will be: used for the drift line and for the aiming mark.
    std::vector<Vec3d> PredictCoast(const Vec3d& position, const Vec3d& velocity, double seconds, int32_t points) const;
    // Direction to fire so a shot meets a coasting target, allowing for gravity on both.
    bool SolveAim(const Vec3d& from, const Vec3d& fromVelocity, const Vec3d& target, const Vec3d& targetVelocity,
                  double shotSpeed, Vec3d& outDirection, double& outSeconds) const;
    const Raider* NearestRaider() const;

    // Test and tool access.
    Craft& MutablePlayer() { return player_; }
    std::vector<Raider>& MutableRaiders() { return raiders_; }
    std::vector<Rock>& MutableRocks() { return rocks_; }
    Raider& SpawnRaider(const Vec3d& position, const Vec3d& velocity);

private:
    void StepBody(Craft& craft, const PilotCommand& command, const Vec3d& referenceVelocity);
    void StepRaider(Raider& raider);
    void StepShots();
    void PlaceRocks();
    void CollideWithRocks(Craft& craft, double halfLength);
    void MarkPlayerLost();
    void Hit(Craft& craft, double damage, const Vec3d& at);
    void Fire(Craft& shooter, const Vec3d& direction, double speed, double damage, const Vec3d& muzzleBody);
    void Emit(SiteEventKind kind, uint32_t id, const Vec3d& at);
    double Random01();

    SiteConfig config_;
    Craft player_;
    RigidState playerPrevious_;
    std::vector<Raider> raiders_;
    std::vector<RigidState> raidersPrevious_;
    std::vector<Shot> shots_;
    std::vector<Rock> rocks_;
    std::vector<SiteEvent> events_;
    uint64_t steps_ = 0;
    double accumulator_ = 0.0;
    double raiderTimer_ = 0.0;
    double restartTimer_ = 0.0;
    uint32_t nextId_ = 2;
    uint32_t nextShotId_ = 1;
    uint32_t randomState_ = 1;
    int32_t raidersDestroyed_ = 0;
    int32_t playerLosses_ = 0;
    int32_t gun_ = 0;
};

} // namespace SpacewarCore
