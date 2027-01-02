// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
//
// Everything that happens around one place in space: the player's ship, hostile ships,
// weapons, asteroids, wreckage, the Plumb's gravity and the full-size planet nearby. Positions
// are true metres in a frame that orbits the planet with the site, so nothing is ever scaled.
// Runs at a fixed step and has no engine dependency.
//
// The class is split over several files: SiteSimulation.cpp (flight, turn order), SiteRaiders.cpp
// (enemy behaviour), SiteWeapons.cpp (every weapon), SiteCollisions.cpp (rocks, crashes, wrecks)
// and SiteCruise.cpp (cruise drive, planet).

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

enum class WeaponKind : uint8_t { Blaster, Beam, Rail, Missile };
constexpr int32_t kWeaponCount = 4;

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
    WeaponKind weapon = WeaponKind::Blaster;
    bool bCruise = false;        // held true while the pilot wants the cruise drive
    bool bSkipRestart = false;   // start again without watching the whole wreck
    bool bJump = false;          // held true while the pilot wants to jump to the star in front of the nose
    bool bHelmEmpty = false;     // the pilot is walking around: nobody new comes hunting
};

struct RigidState
{
    Vec3d positionMeters{};
    Vec3d velocityMps{};
    Quatd orientation = Quatd::Identity();
    Vec3d bodyRatesRadPs{}; // x roll right, y pitch up, z yaw right
};

// Breaking: hull is gone, controls are dead, blasts run through the ship. It then comes apart.
enum class CraftState : uint8_t { Flying, Breaking, Destroyed };

struct Craft
{
    uint32_t id = 0;
    RigidState body{};
    HandlingSpec handling{};
    CraftState state = CraftState::Flying;
    double hitRadiusMeters = 16.0;
    double halfLengthMeters = 34.0;  // the hull is a capsule along +X: this half length, hit radius
    double massTonnes = 9000.0;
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
    bool bBoostSpent = false;      // ran dry: needs a release or a full charge before it lights again
    double breakingSeconds = 0.0;  // counts down while Breaking
    double nextBlastSeconds = 0.0; // until the next internal blast while Breaking
};

enum class RaiderPhase : uint8_t { Approach, Attack, Telegraph, Firing, BreakAway };

struct Raider
{
    Craft craft{};
    RaiderPhase phase = RaiderPhase::Approach;
    double phaseSeconds = 0.0;
    int32_t shotsLeft = 0;
    double side = 1.0;
    double missileSeconds = 0.0; // until it may launch a missile
    int32_t missilesLeft = 0;
    bool bHurtByPlayer = false;  // otherwise its end is an accident, not a win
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
    WeaponKind kind = WeaponKind::Blaster; // Blaster or Rail
};

struct Missile
{
    uint32_t id = 0;
    uint32_t ownerId = 0;
    uint32_t targetId = 0;   // 0: unguided
    Vec3d positionMeters{};
    Vec3d previousMeters{};
    Vec3d velocityMps{};
    Vec3d pointing{1.0, 0.0, 0.0};
    double ageSeconds = 0.0;
    double secondsLeft = 0.0;
};

// The player's laser while it burns. Straight: light is not bent noticeably here.
struct BeamState
{
    bool bOn = false;
    bool bHit = false;
    uint32_t hitCraftId = 0;    // 0 with bHit set means a rock
    Vec3d fromMeters{};
    Vec3d toMeters{};
    Vec3d hitVelocityMps{};     // of whatever it burns
    bool bHitMetal = false;     // a ship or wreckage, not stone
};

// What the pilot's weapons are doing, for the crosshair, sounds and vibration.
struct ArmsState
{
    double beamHeat01 = 0.0;
    bool bBeamOverheated = false;  // locked until it has cooled
    double railCharge01 = 0.0;     // fires by itself when full
    double railReload01 = 1.0;     // 1 = ready
    int32_t missiles = 8;
    int32_t missilesMax = 8;
    double missileReload01 = 1.0;  // progress of the next missile being loaded
    double lock01 = 0.0;           // 1 = locked
    uint32_t lockId = 0;
};

// Two automatic turrets that shoot down missiles aimed at the player.
struct DefenceTurret
{
    Vec3d mountBody{};             // on the hull, in body axes
    uint32_t missileId = 0;        // what it is tracking, 0 = nothing
    double trackSeconds = 0.0;
    bool bFiring = false;
    Vec3d aimMeters{};             // where the tracers go
};

// A solid asteroid. It blocks ships and shots, can be knocked away and can break.
struct Rock
{
    uint32_t id = 0;
    Vec3d positionMeters{};
    Vec3d previousMeters{};
    Vec3d velocityMps{};
    Quatd orientation = Quatd::Identity();
    Quatd previousOrientation = Quatd::Identity();
    Vec3d spinRadPs{};             // in site axes
    double radiusMeters = 10.0;
    double massTonnes = 1.0;
    double strength = 1.0;         // damage left before it breaks
    uint32_t look = 0;             // picks the shape in the renderer
    bool bLoose = false;           // undisturbed rocks hang in their old balance; struck ones fall
};

enum class WreckModel : uint8_t { Kestrel, Raider };

// One section of a ship's model. Centre in model axes (+Y right), metres.
struct WreckPart
{
    const char* name;
    Vec3d centreMeters;
    double radiusMeters;
    double massShare;
};
SPACEWARCORE_API const std::vector<WreckPart>& WreckParts(WreckModel model);

// A piece of a destroyed ship. The body sits at the part's centre, with the ship's orientation.
struct WreckPiece
{
    uint32_t id = 0;
    uint32_t craftId = 0;
    WreckModel model = WreckModel::Raider;
    int32_t part = 0;
    RigidState body{};
    RigidState previous{};
    double radiusMeters = 5.0;
    double massTonnes = 100.0;
    double ageSeconds = 0.0;
    double secondsLeft = 90.0;
};

// A full-size world. The site orbits it, so its pull is already balanced out here.
struct PlanetSpec
{
    double radiusMeters = 6.0e6;
    Vec3d centreMeters{8.45393e6, -6.81011e6, -4.22696e6}; // fills 62 degrees of the sky from the site
    double airTopMeters = 120.0e3;     // glow and shaking begin
    double burnMeters = 75.0e3;        // the hull starts to burn
    double lossMeters = 35.0e3;        // nothing survives below this
    bool bAir = true;                  // false: nothing glows or burns, only the ground kills
};

enum class CruisePhase : uint8_t { Off, Spooling, On };

struct CruiseStatus
{
    CruisePhase phase = CruisePhase::Off;
    double spool01 = 0.0;
    double speedMps = 0.0;
    bool bMustRelease = false;  // it dropped out by itself: the pilot has to let go before using it again
};

// Jumping to another star. The simulation only handles leaving; the caller then builds the next
// system and starts a new simulation with CarryOver.
// Why the jump drive said no, for showing the pilot what is in the way.
enum class JumpRefusal : uint8_t { None, NoStar, Drifted, Plumb, Planet, Cruise };

struct JumpStatus
{
    int32_t aimed = -1;         // which of SiteConfig::jumpWays the nose points at, -1 = none
    bool bSpooling = false;
    double spool01 = 0.0;
    bool bGone = false;         // it has left: nothing here moves, shoots or hurts any more
    int32_t destination = -1;   // set when bGone
    bool bMustRelease = false;  // refused or broken off: let go before trying again
    JumpRefusal refusal = JumpRefusal::None; // the last time it refused
    uint32_t hiddenMask = 0;    // bit i: the planet stands in front of star i
};

// Chosen by the player on the pause screen.
enum class Difficulty : uint8_t { Calm, Normal, Hard };

enum class SiteEventKind : uint8_t
{
    ShotFired, ShieldHit, HullHit, CraftDestroyed, PlayerLostToPlumb, RaiderArrived, PlayerRestarted, RockHit, Collision,
    CraftBreaking,     // the hull has failed
    InternalBlast,     // one blast inside a breaking ship
    RockBroken,        // size = its radius
    WreckHit,          // a loose piece struck something
    RailFired, RailHit,
    MissileLaunched, MissileHit, MissileShotDown,
    BeamOverheated,
    DryFire,           // the missile rack is empty
    CruiseStarted, CruiseEnded, CruiseRefused,
    JumpRefused, JumpStarted,
    BurnedUp           // lost in the planet's air; CraftDestroyed follows
};

struct SiteEvent
{
    SiteEventKind kind = SiteEventKind::ShotFired;
    uint32_t craftId = 0;       // who it happened to; for launches and shots, who fired
    Vec3d positionMeters{};
    Vec3d velocityMps{};        // of the thing involved, so effects travel with it
    double size = 0.0;          // impact speed, damage or radius, depending on the kind
};

struct SiteConfig
{
    PlumbField plumb{};
    Vec3d playerStart{-9000.0, 0.0, 600.0};
    Vec3d playerStartVelocity{0.0, 150.0, 0.0};
    Quatd playerStartOrientation = Quatd::Identity();
    double firstRaiderSeconds = 40.0;   // time to learn to fly before anyone appears
    double nextRaiderSeconds = 18.0;
    double restartSeconds = 6.5;        // long enough to watch the ship come apart
    double raiderArrivalDistance = 4200.0;
    uint32_t seed = 7;
    int32_t maxRaiders = 2;
    int32_t ringRocks = 260;            // orbiting ring around the Plumb
    int32_t clusterRocks = 90;          // a field near the starting point
    PlanetSpec planet{};
    int32_t raidersCarryMissilesFrom = 2; // the first raider only has guns
    std::vector<Vec3d> jumpWays{};        // unit vectors toward the stars within reach
    Difficulty difficulty = Difficulty::Normal;
};

class SPACEWARCORE_API SiteSimulation
{
public:
    static constexpr double kStepSeconds = 1.0 / 120.0;
    static constexpr uint32_t kPlayerId = 1;
    static constexpr double kPlayerShotSpeed = 800.0;
    static constexpr double kRaiderShotSpeed = 500.0;
    static constexpr double kRailSpeed = 4000.0;
    static constexpr double kBeamRangeMeters = 2600.0;
    static constexpr double kSiteRadiusMeters = 40000.0;  // beyond this you have left the site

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
    const std::vector<Missile>& Missiles() const { return missiles_; }
    const std::vector<WreckPiece>& Wreckage() const { return wreckage_; }
    const std::vector<DefenceTurret>& Turrets() const { return turrets_; }
    const BeamState& Beam() const { return beam_; }
    const ArmsState& Arms() const { return arms_; }
    const CruiseStatus& Cruise() const { return cruise_; }
    const JumpStatus& Jump() const { return jump_; }
    Difficulty GetDifficulty() const { return config_.difficulty; }
    void SetDifficulty(Difficulty d) { config_.difficulty = d; } // takes effect at once, also in a running fight
    // Arriving from another system: keeps the ship's hull, missiles and your wins, with full shields.
    void CarryOver(const SiteSimulation& from);
    double AltitudeMeters() const;  // above the planet
    double AirHeat01() const;       // 0 in space, 1 where the ship is about to be lost
    bool PlayerCanFight() const { return player_.state == CraftState::Flying && cruise_.phase != CruisePhase::On && !jump_.bGone; }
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
    // The one the weapons, the aiming marks and the lock work on: best in front of the nose, and steady.
    const Raider* TargetRaider() const;

    // Test and tool access.
    Craft& MutablePlayer() { return player_; }
    std::vector<Raider>& MutableRaiders() { return raiders_; }
    std::vector<Rock>& MutableRocks() { return rocks_; }
    Rock& AddRock(const Vec3d& position, double radiusMeters, uint32_t look = 0);
    Raider& SpawnRaider(const Vec3d& position, const Vec3d& velocity);
    Missile& LaunchMissile(Craft& shooter, const Vec3d& muzzleBody, uint32_t targetId);
    std::vector<Missile>& MutableMissiles() { return missiles_; }
    ArmsState& MutableArms() { return arms_; }
    void Hit(Craft& craft, double damage, const Vec3d& at, double againstShield = 1.0, double againstHull = 1.0);

private:
    // SiteSimulation.cpp
    void StepPlayer(const PilotCommand& command);
    void StepBody(Craft& craft, const PilotCommand& command, const Vec3d& referenceVelocity);
    void StepArrivals(bool bHelmEmpty);
    void PickTarget();
    void CheckPlumb(Craft& craft);
    void BeginBreaking(Craft& craft);      // the hull has failed
    void Emit(SiteEventKind kind, uint32_t id, const Vec3d& at, const Vec3d& velocity = {}, double size = 0.0);
    double Random01();
    Vec3d RandomUnit();
    Craft* FindCraft(uint32_t id);

    // SiteRaiders.cpp
    void StepRaider(Raider& raider);

    // SiteWeapons.cpp
    void ResetWeapons();
    void StepPlayerWeapons(const PilotCommand& command);
    void StepShots();
    void StepMissiles();
    void StepDefences();
    void Fire(Craft& shooter, const Vec3d& direction, double speed, double damage, const Vec3d& muzzleBody, WeaponKind kind = WeaponKind::Blaster,
              double meetMeters = 1400.0);

    // SiteCollisions.cpp
    void PlaceRocks();
    void StepRocks();
    void StepWreckage();
    bool StopAtGround(RigidState& body, double clearance) const; // the planet is solid, for wrecks too
    void StepBreaking(Craft& craft, WreckModel model);  // tumbling and internal blasts, then BreakApart
    void BreakApart(Craft& craft, WreckModel model);    // sets Destroyed, adds wreckage, emits CraftDestroyed
    void ResolveCollisions();
    void DamageRock(size_t index, double damage, const Vec3d& at); // may split it; safe while looping by index

    // SiteCruise.cpp
    void StepCruise(const PilotCommand& command);       // spools, steers the speed, drops out
    void CruiseMotion(const PilotCommand& command);     // replaces StepBody while cruise is on
    void EndCruise(bool bByItself);
    void StepAtmosphere();

    // SiteJump.cpp
    void StepJump(const PilotCommand& command);         // aims, spools, leaves

    SiteConfig config_;
    Craft player_;
    RigidState playerPrevious_;
    std::vector<Raider> raiders_;
    std::vector<RigidState> raidersPrevious_;
    std::vector<Shot> shots_;
    std::vector<Missile> missiles_;
    std::vector<Rock> rocks_;
    std::vector<WreckPiece> wreckage_;
    std::vector<DefenceTurret> turrets_;
    BeamState beam_;
    ArmsState arms_;
    CruiseStatus cruise_;
    JumpStatus jump_;
    std::vector<SiteEvent> events_;
    uint64_t steps_ = 0;
    double accumulator_ = 0.0;
    double raiderTimer_ = 0.0;
    double restartTimer_ = 0.0;
    uint32_t nextId_ = 2;
    uint32_t nextShotId_ = 1;
    uint32_t nextThingId_ = 1;     // rocks, missiles and wreckage
    uint32_t randomState_ = 1;
    int32_t raidersDestroyed_ = 0;
    int32_t playerLosses_ = 0;
    int32_t gun_ = 0;
    int32_t raidersSeen_ = 0;
    uint32_t targetId_ = 0;
};

} // namespace SpacewarCore
