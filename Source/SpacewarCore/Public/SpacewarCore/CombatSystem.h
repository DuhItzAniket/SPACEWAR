// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/CoreTypes.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarCore/ShipSystems.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SpacewarCore
{

enum class WeaponType : uint32_t
{
    KineticRailgun = 0,
    PulseLaser = 1,
    GuidedTorpedo = 2
};

enum class ShieldQuadrant : uint32_t
{
    Fore = 0,
    Aft = 1,
    Port = 2,
    Starboard = 3
};

enum class VesselStatus : uint32_t
{
    Active = 0,
    Incapacitated = 1,
    Destroyed = 2
};

struct WeaponSpec
{
    WeaponType type = WeaponType::KineticRailgun;
    std::string name;
    double muzzleSpeedMps = 1800.0;
    double damage = 24.0;
    double shieldPenetrationRatio = 0.25; // Fraction bypassing shields into hull/components
    double cooldownSec = 0.45;
    double heatPerShotJoules = 65000.0;
    double powerDrawKw = 4.0;
    double maxLifetimeSec = 8.0;
    double torpedoFuelSec = 0.0;
    double torpedoTurnAccelMps2 = 0.0;
    bool bUsesAmmo = true;
};

struct WeaponMount
{
    WeaponSpec spec{};
    double cooldownRemainingSec = 0.0;
    int32_t ammoRemaining = 120;
    bool bEnabled = true;
};

struct SPACEWARCORE_API DirectionalShields
{
    double quadrantCharge[4] = {1.0, 1.0, 1.0, 1.0}; // Fore, Aft, Port, Starboard in [0..1]
    double maxAbsorptionPerQuadrant = 120.0;          // Effective damage capacity per full quadrant

    double GetAverageCharge() const
    {
        return 0.25 * (quadrantCharge[0] + quadrantCharge[1] + quadrantCharge[2] + quadrantCharge[3]);
    }

    static ShieldQuadrant ClassifyLocalDirection(const Vec3d& localIncomingFrom);
    void Recharge(double regenRatePerSec, double dtSeconds);
};

struct ProjectileEntity
{
    uint64_t id = 0;
    EntityUID ownerShipId{};
    WeaponType weaponType = WeaponType::KineticRailgun;
    SystemCoordMeters position{};
    Vec3d velocityMps{};
    EntityUID targetShipId{};
    double fuelRemainingSec = 0.0;
    double turnAccelMps2 = 0.0;
    double damage = 20.0;
    double shieldPenetrationRatio = 0.2;
    double lifetimeRemainingSec = 6.0;
    bool bActive = true;
};

struct CombatVessel
{
    EntityUID uid{};
    std::string callsign;
    bool bIsPlayer = false;
    double boundingRadiusMeters = 28.0;
    FlightState flight{};
    FlightConfig flightConfig{};
    ShipSystemsManager systems{};
    DirectionalShields shields{};
    std::vector<WeaponMount> weapons;
    VesselStatus status = VesselStatus::Active;
    double aiFireCooldownBiasSec = 0.0;
};

enum class CombatEventKind : uint32_t
{
    WeaponFired = 0,
    ShieldAbsorbed = 1,
    HullHit = 2,
    ComponentDamaged = 3,
    VesselIncapacitated = 4,
    VesselDestroyed = 5
};

struct CombatEvent
{
    CombatEventKind kind = CombatEventKind::HullHit;
    EntityUID sourceUid{};
    EntityUID targetUid{};
    ShieldQuadrant quadrant = ShieldQuadrant::Fore;
    ShipComponentType damagedComponent = ShipComponentType::HullPlating;
    double value = 0.0;
    std::string note;
};

// Tactical 6-DOF combat simulation (Phase 4).
// Integrates velocity-inheriting projectiles, swept-segment hit detection,
// directional shields, subsystem damage consequences, thermal load, and enemy AI.
class SPACEWARCORE_API CombatSimulator
{
public:
    static WeaponMount MakeDefaultMount(WeaponType type);
    static void EquipDefaultPlayerWeapons(CombatVessel& vessel);
    static void EquipDefaultRaiderWeapons(CombatVessel& vessel);

    // Analytic first-order intercept lead point for moving shooter and target.
    static Vec3d ComputeLeadPoint(
        const SystemCoordMeters& shooterPos,
        const Vec3d& shooterVel,
        const SystemCoordMeters& targetPos,
        const Vec3d& targetVel,
        double projectileSpeedMps);

    // Fires a mounted weapon, enforcing cooldown, ammo, power, and injecting heat into ship systems.
    static bool FireWeapon(
        CombatVessel& vessel,
        size_t weaponIndex,
        const Vec3d& aimDirectionWorld,
        const EntityUID& targetUid,
        uint64_t& ioNextProjectileId,
        std::vector<ProjectileEntity>& outProjectiles,
        std::vector<CombatEvent>* outEvents = nullptr);

    // Applies directional shield absorption and routes penetrating damage into hull/components.
    static void ApplyHit(
        CombatVessel& targetVessel,
        const EntityUID& sourceUid,
        const Vec3d& incomingFromWorldDir,
        double rawDamage,
        double shieldPenetrationRatio,
        int32_t forcedComponentTypeOrNegOne,
        std::vector<CombatEvent>* outEvents = nullptr);

    // Tactical range-keeping AI returning 6-DOF FlightInput plus weapon fire intent.
    static FlightInput ComputeEnemyAIInput(
        const CombatVessel& enemy,
        const CombatVessel& player,
        size_t& outDesiredWeaponIndex,
        Vec3d& outAimDirWorld,
        bool& outShouldFire);

    // Steps projectile motion (with homing torpedoes), swept collisions, vessel flight,
    // shields, thermal/power systems, and operational status.
    static void Step(
        std::vector<CombatVessel>& vessels,
        std::vector<ProjectileEntity>& projectiles,
        const std::vector<GravitySource>& gravitySources,
        double dtSeconds,
        std::vector<CombatEvent>* outEvents = nullptr);
};

} // namespace SpacewarCore
