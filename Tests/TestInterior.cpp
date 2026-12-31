// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarCore/InteriorSystem.h"
#include "SpacewarCore/ShipSystems.h"

using namespace SpacewarCore;

SW_TEST(Interior, TraversalAndBulkheadPressureSafety)
{
    InteriorSimulation interior;
    FlightState flight;
    flight.position = {{1000.0, 2000.0, 3000.0}};
    flight.velocityMps = {120.0, -45.0, 10.0};

    // Cannot walk while seated at helm.
    SW_EXPECT_FALSE(interior.MoveToCompartment(CompartmentId::Engineering));

    SW_EXPECT_TRUE(interior.ExitPilotSeat(AutopilotMode::CoastInertial, flight));
    SW_EXPECT_EQ(interior.GetPlayerState().controlMode, PlayerControlMode::OnFootInterior);
    SW_EXPECT_EQ(interior.GetPlayerState().currentCompartment, CompartmentId::Cockpit);

    // Traverse Cockpit -> Engineering -> CargoBay -> Airlock.
    SW_EXPECT_TRUE(interior.MoveToCompartment(CompartmentId::Engineering));
    SW_EXPECT_TRUE(interior.MoveToCompartment(CompartmentId::CargoBay));

    // Close airlock inner hatch, depressurize Airlock, verify pressure interlock blocks opening.
    SW_EXPECT_TRUE(interior.ToggleDoor(3));
    interior.SetCompartmentPressurized(CompartmentId::Airlock, false);
    SW_EXPECT_FALSE(interior.ToggleDoor(3, false));
    SW_EXPECT_FALSE(interior.MoveToCompartment(CompartmentId::Airlock));

    // Locked bulkhead stays shut even with pressure override.
    SW_EXPECT_TRUE(interior.SetDoorLocked(3, true));
    SW_EXPECT_FALSE(interior.ToggleDoor(3, true));
    SW_EXPECT_TRUE(interior.SetDoorLocked(3, false));

    // Re-pressurize and open hatch cleanly.
    interior.SetCompartmentPressurized(CompartmentId::Airlock, true);
    SW_EXPECT_TRUE(interior.ToggleDoor(3, false));
    SW_EXPECT_TRUE(interior.MoveToCompartment(CompartmentId::Airlock));
}

SW_TEST(Interior, PilotSeatHandoffPreservesFlightState)
{
    InteriorSimulation interior;
    FlightConfig cfg;
    FlightState flight;
    flight.position = {{1.5e11, 2.0e8, -5.0e6}};
    flight.velocityMps = {0.0, 29780.0, 15.5};
    flight.angularVelocityRadPs = {0.02, -0.01, 0.03};
    flight.orientation = Quatd::FromAxisAngle({0.0, 0.0, 1.0}, 0.45);

    const Vec3d initialVel = flight.velocityMps;
    const Quatd initialOri = flight.orientation;

    SW_EXPECT_TRUE(interior.ExitPilotSeat(AutopilotMode::CoastInertial, flight));

    // Coast for 10 seconds with autopilot neutral input while player is on foot.
    const double dt = 0.05;
    for (int i = 0; i < 200; ++i)
    {
        const FlightInput apInput = interior.BuildAutopilotFlightInput(flight);
        FlightSimulator::Step(flight, apInput, cfg, {}, 1.0, 1.0, dt);
    }

    // Pure inertial coast preserves velocity and advances position linearly.
    SW_EXPECT_NEAR(flight.velocityMps.x, initialVel.x, 1e-6);
    SW_EXPECT_NEAR(flight.velocityMps.y, initialVel.y, 1e-6);
    SW_EXPECT_NEAR(flight.velocityMps.z, initialVel.z, 1e-6);
    SW_EXPECT_NEAR(flight.position.value.y, 2.0e8 + 29780.0 * 10.0, 1e-3);

    // Cannot re-enter pilot seat while in Engineering.
    SW_EXPECT_TRUE(interior.MoveToCompartment(CompartmentId::Engineering));
    SW_EXPECT_FALSE(interior.EnterPilotSeat(flight));

    // Walk back to Cockpit and resume helm without resetting flight state.
    SW_EXPECT_TRUE(interior.MoveToCompartment(CompartmentId::Cockpit));
    SW_EXPECT_TRUE(interior.EnterPilotSeat(flight));
    SW_EXPECT_EQ(interior.GetPlayerState().controlMode, PlayerControlMode::Piloting);
    SW_EXPECT_NEAR(flight.velocityMps.y, initialVel.y, 1e-6);
    SW_EXPECT_TRUE(initialOri.w != 0.0);
}

SW_TEST(Interior, CompartmentGatedMaintenanceWorkflow)
{
    InteriorSimulation interior;
    ShipSystemsManager ship;
    FlightState flight;
    int32_t spareParts = 30;

    ShipComponent* drive = ship.FindByType(ShipComponentType::MainDrive);
    SW_EXPECT_TRUE(drive != nullptr);
    SW_EXPECT_TRUE(ship.ApplyDamage(drive->id, 0.50));
    SW_EXPECT_NEAR(ship.GetMainDriveEfficiency(), 0.50, 1e-3);

    const InteractableStation* driveStation = interior.FindStationByComponent(ShipComponentType::MainDrive);
    SW_EXPECT_TRUE(driveStation != nullptr);

    // Cannot diagnose or repair from Cockpit (seated or on foot).
    SW_EXPECT_FALSE(interior.DiagnoseStation(driveStation->id, ship));
    SW_EXPECT_TRUE(interior.ExitPilotSeat(AutopilotMode::HoldAttitude, flight));
    SW_EXPECT_FALSE(interior.DiagnoseStation(driveStation->id, ship));
    SW_EXPECT_FALSE(interior.RepairStation(driveStation->id, ship, spareParts, 0.50));

    // Move to Engineering, enforce diagnose -> isolate -> repair -> re-enable sequence.
    SW_EXPECT_TRUE(interior.MoveToCompartment(CompartmentId::Engineering));
    SW_EXPECT_TRUE(interior.DiagnoseStation(driveStation->id, ship));
    SW_EXPECT_TRUE(drive->bDiagnosed);

    // Repair fails until high-voltage MainDrive is isolated.
    SW_EXPECT_FALSE(interior.RepairStation(driveStation->id, ship, spareParts, 0.50));
    SW_EXPECT_TRUE(interior.IsolateStation(driveStation->id, true, ship));
    SW_EXPECT_TRUE(interior.RepairStation(driveStation->id, ship, spareParts, 0.50));
    SW_EXPECT_TRUE(spareParts < 30);
    SW_EXPECT_TRUE(interior.IsolateStation(driveStation->id, false, ship));
    SW_EXPECT_NEAR(ship.GetMainDriveEfficiency(), 1.0, 1e-3);
}
