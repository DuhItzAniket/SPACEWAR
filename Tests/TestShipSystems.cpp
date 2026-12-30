// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/ShipSystems.h"

using namespace SpacewarCore;

SW_TEST(ShipSystems, PriorityPowerSheddingOnReactorDamage)
{
    ShipSystemsManager ship;
    const ShipComponent* reactor = ship.FindByType(ShipComponentType::Reactor);
    SW_EXPECT_TRUE(reactor != nullptr);

    // Damage reactor down to 35% output -> brownout must shed low-priority WeaponArray first
    // while keeping priority-1 LifeSupport powered.
    SW_EXPECT_TRUE(ship.ApplyDamage(reactor->id, 0.65));
    SW_EXPECT_TRUE(ship.GetTelemetry().bBrownoutActive);

    const ShipComponent* life = ship.FindByType(ShipComponentType::LifeSupport);
    const ShipComponent* weapons = ship.FindByType(ShipComponentType::WeaponArray);
    SW_EXPECT_TRUE(life->bPowered);
    SW_EXPECT_FALSE(weapons->bPowered);
}

SW_TEST(ShipSystems, ThermalBalanceAndRadiatorCooling)
{
    ShipSystemsManager ship;
    const double initialTemp = ship.GetTelemetry().hullTemperatureK;

    // Sustained heavy propulsion heat raises hull temperature.
    for (int i = 0; i < 40; ++i)
    {
        ship.Update(1.0, 250000.0);
    }
    const double hotTemp = ship.GetTelemetry().hullTemperatureK;
    SW_EXPECT_TRUE(hotTemp > initialTemp + 100.0);

    // Stop thrust -> radiators radiate heat back downward.
    for (int i = 0; i < 60; ++i)
    {
        ship.Update(1.0, 0.0);
    }
    SW_EXPECT_TRUE(ship.GetTelemetry().hullTemperatureK < hotTemp);
}

SW_TEST(ShipSystems, PhysicalRepairWorkflowAndConsequences)
{
    ShipSystemsManager ship;
    const ComponentID driveId = ship.FindByType(ShipComponentType::MainDrive)->id;
    int32_t spareParts = 30;

    // Damage MainDrive -> efficiency drops.
    SW_EXPECT_TRUE(ship.ApplyDamage(driveId, 0.55));
    const double damagedEff = ship.GetMainDriveEfficiency();
    SW_EXPECT_TRUE(damagedEff < 0.5);

    // High-voltage MainDrive cannot be repaired before isolation.
    SW_EXPECT_FALSE(ship.RepairComponent(driveId, spareParts, 0.55));

    // Full maintenance sequence: Diagnose -> Isolate -> Repair -> Re-enable.
    SW_EXPECT_TRUE(ship.DiagnoseComponent(driveId));
    SW_EXPECT_TRUE(ship.IsolateComponent(driveId, true));
    SW_EXPECT_NEAR(ship.GetMainDriveEfficiency(), 0.0, 1e-9);
    SW_EXPECT_TRUE(ship.RepairComponent(driveId, spareParts, 0.55));
    SW_EXPECT_TRUE(spareParts < 30);
    SW_EXPECT_TRUE(ship.IsolateComponent(driveId, false));
    SW_EXPECT_NEAR(ship.GetMainDriveEfficiency(), 1.0, 1e-6);
}
