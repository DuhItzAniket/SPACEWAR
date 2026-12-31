// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/CombatSystem.h"

#include <algorithm>
#include <cmath>

namespace SpacewarCore
{
namespace
{

double ClampD(double v, double lo, double hi)
{
    return std::max(lo, std::min(hi, v));
}

// Minimum distance squared from point P to segment AB.
double DistanceSqPointToSegment(const Vec3d& a, const Vec3d& b, const Vec3d& p)
{
    const Vec3d ab = b - a;
    const double abLenSq = ab.LengthSquared();
    if (abLenSq <= 1e-12)
    {
        return (p - a).LengthSquared();
    }
    const double t = ClampD((p - a).Dot(ab) / abLenSq, 0.0, 1.0);
    const Vec3d closest = a + ab * t;
    return (p - closest).LengthSquared();
}

ShipComponentType SelectSubsystemFromQuadrant(ShieldQuadrant q, bool bSevere)
{
    if (bSevere)
    {
        return ShipComponentType::Reactor;
    }
    switch (q)
    {
    case ShieldQuadrant::Fore:      return ShipComponentType::Sensors;
    case ShieldQuadrant::Aft:       return ShipComponentType::MainDrive;
    case ShieldQuadrant::Port:      return ShipComponentType::ShieldGenerator;
    case ShieldQuadrant::Starboard: return ShipComponentType::ManeuveringRCS;
    }
    return ShipComponentType::HullPlating;
}

} // namespace

ShieldQuadrant DirectionalShields::ClassifyLocalDirection(const Vec3d& localIncomingFrom)
{
    const Vec3d d = localIncomingFrom.Normalized();
    if (std::fabs(d.x) >= std::fabs(d.y))
    {
        return (d.x >= 0.0) ? ShieldQuadrant::Fore : ShieldQuadrant::Aft;
    }
    return (d.y >= 0.0) ? ShieldQuadrant::Starboard : ShieldQuadrant::Port;
}

void DirectionalShields::Recharge(double regenRatePerSec, double dtSeconds)
{
    if (dtSeconds <= 0.0) return;
    for (double& q : quadrantCharge)
    {
        if (regenRatePerSec > 0.0)
        {
            q = ClampD(q + regenRatePerSec * dtSeconds, 0.0, 1.0);
        }
        else
        {
            q = ClampD(q - 0.015 * dtSeconds, 0.0, 1.0);
        }
    }
}

WeaponMount CombatSimulator::MakeDefaultMount(WeaponType type)
{
    WeaponMount m;
    switch (type)
    {
    case WeaponType::KineticRailgun:
        m.spec.type = WeaponType::KineticRailgun;
        m.spec.name = "M-44 Kinetic Railgun";
        m.spec.muzzleSpeedMps = 2200.0;
        m.spec.damage = 28.0;
        m.spec.shieldPenetrationRatio = 0.35;
        m.spec.cooldownSec = 0.50;
        m.spec.heatPerShotJoules = 42000.0;
        m.spec.powerDrawKw = 5.0;
        m.spec.maxLifetimeSec = 6.0;
        m.spec.bUsesAmmo = true;
        m.ammoRemaining = 120;
        break;
    case WeaponType::PulseLaser:
        m.spec.type = WeaponType::PulseLaser;
        m.spec.name = "Helios Pulse Emitter";
        m.spec.muzzleSpeedMps = 5500.0;
        m.spec.damage = 18.0;
        m.spec.shieldPenetrationRatio = 0.12;
        m.spec.cooldownSec = 0.30;
        m.spec.heatPerShotJoules = 68000.0;
        m.spec.powerDrawKw = 8.0;
        m.spec.maxLifetimeSec = 2.5;
        m.spec.bUsesAmmo = false;
        m.ammoRemaining = 0;
        break;
    case WeaponType::GuidedTorpedo:
        m.spec.type = WeaponType::GuidedTorpedo;
        m.spec.name = "Lancer Micro-Torpedo";
        m.spec.muzzleSpeedMps = 650.0;
        m.spec.damage = 65.0;
        m.spec.shieldPenetrationRatio = 0.45;
        m.spec.cooldownSec = 3.0;
        m.spec.heatPerShotJoules = 25000.0;
        m.spec.powerDrawKw = 2.0;
        m.spec.maxLifetimeSec = 14.0;
        m.spec.torpedoFuelSec = 10.0;
        m.spec.torpedoTurnAccelMps2 = 160.0;
        m.spec.bUsesAmmo = true;
        m.ammoRemaining = 8;
        break;
    }
    return m;
}

void CombatSimulator::EquipDefaultPlayerWeapons(CombatVessel& vessel)
{
    vessel.weapons.clear();
    vessel.weapons.push_back(MakeDefaultMount(WeaponType::KineticRailgun));
    vessel.weapons.push_back(MakeDefaultMount(WeaponType::PulseLaser));
    vessel.weapons.push_back(MakeDefaultMount(WeaponType::GuidedTorpedo));
}

void CombatSimulator::EquipDefaultRaiderWeapons(CombatVessel& vessel)
{
    vessel.weapons.clear();
    vessel.weapons.push_back(MakeDefaultMount(WeaponType::KineticRailgun));
    vessel.weapons.push_back(MakeDefaultMount(WeaponType::PulseLaser));
}

Vec3d CombatSimulator::ComputeLeadPoint(
    const SystemCoordMeters& shooterPos,
    const Vec3d& shooterVel,
    const SystemCoordMeters& targetPos,
    const Vec3d& targetVel,
    double projectileSpeedMps)
{
    const Vec3d relPos = targetPos.value - shooterPos.value;
    const Vec3d relVel = targetVel - shooterVel;
    const double speed = std::max(1.0, projectileSpeedMps);

    // Quadratic intercept solution: |relPos + relVel * t|^2 = (speed * t)^2
    const double a = relVel.LengthSquared() - speed * speed;
    const double b = 2.0 * relPos.Dot(relVel);
    const double c = relPos.LengthSquared();

    double t = 0.0;
    if (std::fabs(a) < 1e-6)
    {
        if (std::fabs(b) > 1e-6)
        {
            t = std::max(0.0, -c / b);
        }
    }
    else
    {
        const double disc = b * b - 4.0 * a * c;
        if (disc >= 0.0)
        {
            const double sq = std::sqrt(disc);
            const double t1 = (-b - sq) / (2.0 * a);
            const double t2 = (-b + sq) / (2.0 * a);
            const double posT1 = (t1 > 0.0) ? t1 : 1e30;
            const double posT2 = (t2 > 0.0) ? t2 : 1e30;
            const double best = std::min(posT1, posT2);
            if (best < 1e29)
            {
                t = best;
            }
        }
    }

    if (t <= 0.0)
    {
        t = relPos.Length() / speed;
    }
    return targetPos.value + targetVel * t;
}

bool CombatSimulator::FireWeapon(
    CombatVessel& vessel,
    size_t weaponIndex,
    const Vec3d& aimDirectionWorld,
    const EntityUID& targetUid,
    uint64_t& ioNextProjectileId,
    std::vector<ProjectileEntity>& outProjectiles,
    std::vector<CombatEvent>* outEvents)
{
    if (vessel.status != VesselStatus::Active || weaponIndex >= vessel.weapons.size())
    {
        return false;
    }

    WeaponMount& mount = vessel.weapons[weaponIndex];
    if (!mount.bEnabled || mount.cooldownRemainingSec > 0.0)
    {
        return false;
    }
    if (mount.spec.bUsesAmmo && mount.ammoRemaining <= 0)
    {
        return false;
    }

    const ShipComponent* weaponComp = vessel.systems.FindByType(ShipComponentType::WeaponArray);
    if (!weaponComp || weaponComp->bIsolated || !weaponComp->bPowered || weaponComp->health <= 0.05)
    {
        return false;
    }

    const Vec3d aimDir = aimDirectionWorld.Normalized();
    if (aimDir.LengthSquared() < 0.5)
    {
        return false;
    }

    mount.cooldownRemainingSec = mount.spec.cooldownSec;
    if (mount.spec.bUsesAmmo)
    {
        --mount.ammoRemaining;
    }

    // Inject weapon thermal load directly into hull temperature model.
    const double deltaTempK = mount.spec.heatPerShotJoules / 48000.0;
    vessel.systems.SetHullTemperatureK(vessel.systems.GetTelemetry().hullTemperatureK + deltaTempK);
    vessel.flight.generatedHeatJoules += mount.spec.heatPerShotJoules;

    ProjectileEntity proj;
    proj.id = ioNextProjectileId++;
    proj.ownerShipId = vessel.uid;
    proj.weaponType = mount.spec.type;
    proj.position = {{
        vessel.flight.position.value.x + aimDir.x * (vessel.boundingRadiusMeters + 6.0),
        vessel.flight.position.value.y + aimDir.y * (vessel.boundingRadiusMeters + 6.0),
        vessel.flight.position.value.z + aimDir.z * (vessel.boundingRadiusMeters + 6.0)
    }};
    // True Newtonian velocity inheritance: projectile departs relative to firing ship.
    proj.velocityMps = vessel.flight.velocityMps + aimDir * mount.spec.muzzleSpeedMps;
    proj.targetShipId = targetUid;
    proj.fuelRemainingSec = mount.spec.torpedoFuelSec;
    proj.turnAccelMps2 = mount.spec.torpedoTurnAccelMps2;
    proj.damage = mount.spec.damage;
    proj.shieldPenetrationRatio = mount.spec.shieldPenetrationRatio;
    proj.lifetimeRemainingSec = mount.spec.maxLifetimeSec;
    proj.bActive = true;
    outProjectiles.push_back(proj);

    if (outEvents)
    {
        CombatEvent ev;
        ev.kind = CombatEventKind::WeaponFired;
        ev.sourceUid = vessel.uid;
        ev.targetUid = targetUid;
        ev.value = mount.spec.damage;
        ev.note = mount.spec.name;
        outEvents->push_back(std::move(ev));
    }
    return true;
}

void CombatSimulator::ApplyHit(
    CombatVessel& targetVessel,
    const EntityUID& sourceUid,
    const Vec3d& incomingFromWorldDir,
    double rawDamage,
    double shieldPenetrationRatio,
    int32_t forcedComponentTypeOrNegOne,
    std::vector<CombatEvent>* outEvents)
{
    if (rawDamage <= 0.0 || targetVessel.status == VesselStatus::Destroyed)
    {
        return;
    }

    const Vec3d localFrom = targetVessel.flight.orientation.Conjugate().Rotate(incomingFromWorldDir);
    const ShieldQuadrant q = DirectionalShields::ClassifyLocalDirection(localFrom);
    const size_t qIdx = static_cast<size_t>(q);

    const double penFrac = ClampD(shieldPenetrationRatio, 0.0, 1.0);
    const double shieldableDmg = rawDamage * (1.0 - penFrac);
    const double penetratingDmg = rawDamage * penFrac;

    const double availableShieldDmg = targetVessel.shields.quadrantCharge[qIdx] * targetVessel.shields.maxAbsorptionPerQuadrant;
    const double absorbed = std::min(availableShieldDmg, shieldableDmg);
    const double overflow = shieldableDmg - absorbed;

    if (absorbed > 0.0)
    {
        targetVessel.shields.quadrantCharge[qIdx] = ClampD(
            (availableShieldDmg - absorbed) / std::max(1.0, targetVessel.shields.maxAbsorptionPerQuadrant),
            0.0, 1.0);
        if (outEvents)
        {
            outEvents->push_back({CombatEventKind::ShieldAbsorbed, sourceUid, targetVessel.uid, q, ShipComponentType::ShieldGenerator, absorbed, "Shield absorbed impact"});
        }
    }

    const double totalHullDmg = penetratingDmg + overflow;
    if (totalHullDmg > 0.0)
    {
        const double hullLoss = totalHullDmg / 220.0;
        if (ShipComponent* hull = targetVessel.systems.FindByType(ShipComponentType::HullPlating))
        {
            targetVessel.systems.ApplyDamage(hull->id, hullLoss);
        }

        if (outEvents)
        {
            outEvents->push_back({CombatEventKind::HullHit, sourceUid, targetVessel.uid, q, ShipComponentType::HullPlating, totalHullDmg, "Hull impact"});
        }

        // Route a fraction of penetrating/overflow energy to a physical subsystem.
        const ShipComponentType targetType = (forcedComponentTypeOrNegOne >= 0)
            ? static_cast<ShipComponentType>(forcedComponentTypeOrNegOne)
            : SelectSubsystemFromQuadrant(q, totalHullDmg > 45.0);

        if (ShipComponent* sub = targetVessel.systems.FindByType(targetType))
        {
            const double subLoss = (targetType == ShipComponentType::HullPlating) ? (hullLoss * 0.5) : (totalHullDmg / 95.0);
            targetVessel.systems.ApplyDamage(sub->id, subLoss);
            if (outEvents)
            {
                outEvents->push_back({CombatEventKind::ComponentDamaged, sourceUid, targetVessel.uid, q, targetType, subLoss, sub->displayName});
            }
        }
    }

    const double hullIntegrity = targetVessel.systems.GetHullIntegrity();
    const ShipComponent* reactor = targetVessel.systems.FindByType(ShipComponentType::Reactor);
    const ShipComponent* drive = targetVessel.systems.FindByType(ShipComponentType::MainDrive);
    if (hullIntegrity <= 0.001 || (reactor && reactor->health <= 0.001))
    {
        if (targetVessel.status != VesselStatus::Destroyed)
        {
            targetVessel.status = VesselStatus::Destroyed;
            if (outEvents)
            {
                outEvents->push_back({CombatEventKind::VesselDestroyed, sourceUid, targetVessel.uid, q, ShipComponentType::Reactor, 0.0, targetVessel.callsign});
            }
        }
    }
    else if (hullIntegrity < 0.20 || (drive && drive->health <= 0.05))
    {
        if (targetVessel.status == VesselStatus::Active)
        {
            targetVessel.status = VesselStatus::Incapacitated;
            if (outEvents)
            {
                outEvents->push_back({CombatEventKind::VesselIncapacitated, sourceUid, targetVessel.uid, q, ShipComponentType::MainDrive, hullIntegrity, targetVessel.callsign});
            }
        }
    }
}

FlightInput CombatSimulator::ComputeEnemyAIInput(
    const CombatVessel& enemy,
    const CombatVessel& player,
    size_t& outDesiredWeaponIndex,
    Vec3d& outAimDirWorld,
    bool& outShouldFire)
{
    FlightInput cmd;
    cmd.bFlightAssistEnabled = true;
    outDesiredWeaponIndex = 0;
    outShouldFire = false;

    const Vec3d toPlayer = player.flight.position.value - enemy.flight.position.value;
    const double dist = toPlayer.Length();
    const Vec3d dirToPlayer = (dist > 1e-3) ? (toPlayer / dist) : Vec3d{1.0, 0.0, 0.0};

    outAimDirWorld = dirToPlayer;

    if (enemy.status != VesselStatus::Active || player.status == VesselStatus::Destroyed || enemy.weapons.empty())
    {
        return cmd;
    }

    // Choose weapon based on range & thermal discipline.
    if (dist < 1400.0 && enemy.weapons.size() > 1 && enemy.systems.GetTelemetry().hullTemperatureK < 620.0)
    {
        outDesiredWeaponIndex = 1;
    }
    else
    {
        outDesiredWeaponIndex = 0;
    }

    const WeaponMount& w = enemy.weapons[outDesiredWeaponIndex];
    const Vec3d leadPt = ComputeLeadPoint(
        enemy.flight.position, enemy.flight.velocityMps,
        player.flight.position, player.flight.velocityMps,
        w.spec.muzzleSpeedMps);
    outAimDirWorld = (leadPt - enemy.flight.position.value).Normalized();

    // Maintain tactical orbit range [600m..1800m] with lateral strafe.
    const Vec3d localToPlayer = enemy.flight.orientation.Conjugate().Rotate(dirToPlayer);
    double fwd = 0.0;
    if (dist > 1500.0) fwd = 0.8;
    else if (dist < 600.0) fwd = -0.6;
    cmd.linearThrottle = {fwd, (localToPlayer.y >= 0.0 ? -0.35 : 0.35), 0.0};

    // Pitch/yaw smoothly toward lead vector in local ship frame.
    const Vec3d localAim = enemy.flight.orientation.Conjugate().Rotate(outAimDirWorld);
    cmd.angularInput = {
        0.0,
        ClampD(-localAim.z * 2.5, -1.0, 1.0),
        ClampD(localAim.y * 2.5, -1.0, 1.0)
    };

    const bool heatOk = (enemy.systems.GetTelemetry().hullTemperatureK < enemy.systems.GetTelemetry().overheatThresholdK);
    const bool ready = (w.cooldownRemainingSec <= 0.0) && (!w.spec.bUsesAmmo || w.ammoRemaining > 0);
    const bool inRange = (dist < 6500.0);
    outShouldFire = heatOk && ready && inRange;
    return cmd;
}

void CombatSimulator::Step(
    std::vector<CombatVessel>& vessels,
    std::vector<ProjectileEntity>& projectiles,
    const std::vector<GravitySource>& gravitySources,
    double dtSeconds,
    std::vector<CombatEvent>* outEvents)
{
    if (dtSeconds <= 0.0) return;

    // 1. Update weapon cooldowns, ship systems, shields, and vessel flight physics.
    for (auto& v : vessels)
    {
        for (auto& w : v.weapons)
        {
            w.cooldownRemainingSec = std::max(0.0, w.cooldownRemainingSec - dtSeconds);
        }
        if (v.status == VesselStatus::Destroyed) continue;
        v.systems.Update(dtSeconds, 0.0);
        v.shields.Recharge(v.systems.GetShieldRegenRate(), dtSeconds);
    }

    // 2. Advance projectiles with optional torpedo homing & swept-segment hit checks.
    for (auto& p : projectiles)
    {
        if (!p.bActive) continue;
        p.lifetimeRemainingSec -= dtSeconds;
        if (p.lifetimeRemainingSec <= 0.0)
        {
            p.bActive = false;
            continue;
        }

        if (p.weaponType == WeaponType::GuidedTorpedo && p.fuelRemainingSec > 0.0 && p.targetShipId.localEntityId != 0)
        {
            for (const auto& cand : vessels)
            {
                if (cand.uid == p.targetShipId && cand.status != VesselStatus::Destroyed)
                {
                    const Vec3d toTgt = (cand.flight.position.value - p.position.value).Normalized();
                    p.velocityMps += toTgt * (p.turnAccelMps2 * dtSeconds);
                    p.fuelRemainingSec = std::max(0.0, p.fuelRemainingSec - dtSeconds);
                    break;
                }
            }
        }

        const Vec3d prevPos = p.position.value;
        const Vec3d nextPos = prevPos + p.velocityMps * dtSeconds;
        p.position.value = nextPos;

        for (auto& target : vessels)
        {
            if (target.status == VesselStatus::Destroyed || target.uid == p.ownerShipId)
            {
                continue;
            }
            const double distSq = DistanceSqPointToSegment(prevPos, nextPos, target.flight.position.value);
            const double r = target.boundingRadiusMeters;
            if (distSq <= r * r)
            {
                const Vec3d incomingFrom = (prevPos - target.flight.position.value).Normalized();
                ApplyHit(target, p.ownerShipId, incomingFrom, p.damage, p.shieldPenetrationRatio, -1, outEvents);
                p.bActive = false;
                break;
            }
        }
    }

    // Remove expired/impacted projectiles.
    projectiles.erase(
        std::remove_if(projectiles.begin(), projectiles.end(), [](const ProjectileEntity& p) { return !p.bActive; }),
        projectiles.end());

    // Ensure gravitySources isn't unused warning if caller steps vessels separately.
    (void)gravitySources;
}

} // namespace SpacewarCore
