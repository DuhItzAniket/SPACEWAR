// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/CombatSystem.h"

using namespace SpacewarCore;

SW_TEST(Combat, LeadPointAndVelocityInheritance)
{
    const SystemCoordMeters shooterPos{{0.0, 0.0, 0.0}};
    const Vec3d shooterVel{100.0, 0.0, 0.0};
    const SystemCoordMeters targetPos{{1000.0, 0.0, 0.0}};
    const Vec3d targetVel{0.0, 200.0, 0.0};
    const double projSpeed = 1000.0;

    const Vec3d lead = CombatSimulator::ComputeLeadPoint(shooterPos, shooterVel, targetPos, targetVel, projSpeed);
    SW_EXPECT_TRUE(lead.y > 150.0); // Target moves +Y, lead point must lead in +Y.

    CombatVessel shooter;
    shooter.uid = {kDebugUniverseSeed, kCurrentGenerationVersion, EntityKind::Ship, 1, 1, 1, 1};
    shooter.flight.position = shooterPos;
    shooter.flight.velocityMps = shooterVel;
    CombatSimulator::EquipDefaultPlayerWeapons(shooter);

    const double tempBefore = shooter.systems.GetTelemetry().hullTemperatureK;
    uint64_t nextProjId = 1;
    std::vector<ProjectileEntity> projectiles;
    EntityUID noTarget{};
    SW_EXPECT_TRUE(CombatSimulator::FireWeapon(shooter, 0, {1.0, 0.0, 0.0}, noTarget, nextProjId, projectiles));
    SW_EXPECT_EQ(projectiles.size(), static_cast<size_t>(1));

    // Projectile inherits firing ship velocity (+100 m/s in +X).
    SW_EXPECT_NEAR(projectiles[0].velocityMps.x, 2200.0 + 100.0, 1e-6);
    // Firing injects thermal load.
    SW_EXPECT_TRUE(shooter.systems.GetTelemetry().hullTemperatureK > tempBefore);
    // Weapon cooldown enforced.
    SW_EXPECT_FALSE(CombatSimulator::FireWeapon(shooter, 0, {1.0, 0.0, 0.0}, noTarget, nextProjId, projectiles));
}

SW_TEST(Combat, DirectionalShieldsAndComponentDamageConsequences)
{
    CombatVessel target;
    target.uid = {kDebugUniverseSeed, kCurrentGenerationVersion, EntityKind::Ship, 1, 1, 1, 2};
    target.callsign = "MV Kestrel-7";
    target.flight.orientation = Quatd::Identity();
    EntityUID attacker{kDebugUniverseSeed, kCurrentGenerationVersion, EntityKind::Ship, 1, 1, 1, 9};

    std::vector<CombatEvent> events;
    // Hit from Aft (-X) absorbs into Aft quadrant ONLY, Fore stays 100%.
    CombatSimulator::ApplyHit(target, attacker, {-1.0, 0.0, 0.0}, 80.0, 0.35, -1, &events);
    SW_EXPECT_TRUE(target.shields.quadrantCharge[static_cast<size_t>(ShieldQuadrant::Aft)] < 1.0);
    SW_EXPECT_NEAR(target.shields.quadrantCharge[static_cast<size_t>(ShieldQuadrant::Fore)], 1.0, 1e-9);
    // Penetrating Aft hit damages MainDrive and reduces flight thrust efficiency.
    SW_EXPECT_TRUE(target.systems.GetMainDriveEfficiency() < 0.90);
    SW_EXPECT_TRUE(target.systems.GetHullIntegrity() < 1.0);
}

SW_TEST(Combat, EnemyAIEngagementAndIncapacitation)
{
    CombatVessel player;
    player.uid = {kDebugUniverseSeed, kCurrentGenerationVersion, EntityKind::Ship, 1, 1, 1, 10};
    player.bIsPlayer = true;
    player.flight.position = {{0.0, 0.0, 0.0}};
    CombatSimulator::EquipDefaultPlayerWeapons(player);

    CombatVessel raider;
    raider.uid = {kDebugUniverseSeed, kCurrentGenerationVersion, EntityKind::Ship, 1, 1, 1, 20};
    raider.callsign = "Corsair-1";
    raider.flight.position = {{1200.0, 0.0, 0.0}};
    raider.flight.orientation = Quatd::FromAxisAngle({0.0, 0.0, 1.0}, kPi);
    CombatSimulator::EquipDefaultRaiderWeapons(raider);

    size_t weaponIdx = 0;
    Vec3d aimDir;
    bool shouldFire = false;
    const FlightInput aiCmd = CombatSimulator::ComputeEnemyAIInput(raider, player, weaponIdx, aimDir, shouldFire);
    SW_EXPECT_TRUE(shouldFire);
    SW_EXPECT_TRUE(aimDir.x < -0.9);
    SW_EXPECT_TRUE(aiCmd.linearThrottle.Length() > 0.0);

    // Swept projectile collision & destruction progression.
    std::vector<CombatVessel> vessels{player, raider};
    std::vector<ProjectileEntity> projectiles;
    std::vector<CombatEvent> events;
    uint64_t nextProj = 1;
    for (int i = 0; i < 12; ++i)
    {
        CombatSimulator::ApplyHit(vessels[1], vessels[0].uid, {-1.0, 0.0, 0.0}, 60.0, 0.50, -1, &events);
    }
    SW_EXPECT_TRUE(vessels[1].status == VesselStatus::Destroyed || vessels[1].status == VesselStatus::Incapacitated);

    // Also verify swept-segment step destroys an active projectile colliding with target.
    vessels[1].status = VesselStatus::Active;
    vessels[1].systems.InitializeDefaultKestrel7();
    ProjectileEntity p;
    p.id = nextProj++;
    p.ownerShipId = vessels[0].uid;
    p.weaponType = WeaponType::KineticRailgun;
    p.position = {{1150.0, 0.0, 0.0}};
    p.velocityMps = {2000.0, 0.0, 0.0};
    p.damage = 30.0;
    p.shieldPenetrationRatio = 0.25;
    p.lifetimeRemainingSec = 3.0;
    projectiles.push_back(p);

    CombatSimulator::Step(vessels, projectiles, {}, 0.05, &events);
    SW_EXPECT_EQ(projectiles.size(), static_cast<size_t>(0));
}
