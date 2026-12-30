// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"
#include "SpacewarCore/FlightSimulation.h"
#include "SpacewarCore/UniverseGenerator.h"

#include <cmath>

using namespace SpacewarCore;

SW_TEST(FlightAndGravity, VacuumInertiaAndFlightAssistDamping)
{
    FlightConfig cfg;
    FlightState state;
    FlightInput input;
    input.bFlightAssistEnabled = false;
    input.linearThrottle = {1.0, 0.0, 0.0};

    // Burn forward for 1.0 s in zero gravity.
    for (int i = 0; i < 60; ++i)
    {
        FlightSimulator::Step(state, input, cfg, {}, 1.0, 1.0, 1.0 / 60.0);
    }
    const double coastSpeed = state.velocityMps.x;
    SW_EXPECT_TRUE(coastSpeed > 15.0);

    // Cut throttle with Flight Assist OFF -> velocity stays constant (pure inertia).
    input.linearThrottle = {0.0, 0.0, 0.0};
    for (int i = 0; i < 120; ++i)
    {
        FlightSimulator::Step(state, input, cfg, {}, 1.0, 1.0, 1.0 / 60.0);
    }
    SW_EXPECT_NEAR(state.velocityMps.x, coastSpeed, 1e-9);

    // Turn Flight Assist ON -> velocity damps smoothly toward zero.
    input.bFlightAssistEnabled = true;
    for (int i = 0; i < 240; ++i)
    {
        FlightSimulator::Step(state, input, cfg, {}, 1.0, 1.0, 1.0 / 60.0);
    }
    SW_EXPECT_TRUE(state.velocityMps.Length() < 0.5);
}

SW_TEST(FlightAndGravity, EngineConditionScalesAcceleration)
{
    FlightConfig cfg;
    FlightInput input;
    input.bFlightAssistEnabled = false;
    input.linearThrottle = {1.0, 0.0, 0.0};

    FlightState healthy;
    FlightState damaged;
    FlightSimulator::Step(healthy, input, cfg, {}, 1.0, 1.0, 0.5);
    FlightSimulator::Step(damaged, input, cfg, {}, 0.4, 1.0, 0.5);
    SW_EXPECT_NEAR(damaged.velocityMps.x / healthy.velocityMps.x, 0.4, 1e-6);
}

SW_TEST(FlightAndGravity, SymplecticCircularOrbitStability)
{
    const StarSystemData sys = StarSystemGenerator::GenerateDebugStarSystem();
    GravitySource star;
    star.position = {{0.0, 0.0, 0.0}};
    star.muM3PerS2 = sys.stars.front().muM3PerS2;
    star.sphereOfInfluenceMeters = AUToMeters(50.0);
    star.surfaceRadiusMeters = 7.0e8;

    const double r0 = AUToMeters(1.0);
    const double vCirc = std::sqrt(star.muM3PerS2 / r0);

    FlightConfig cfg;
    FlightState state;
    state.position = {{r0, 0.0, 0.0}};
    state.velocityMps = {0.0, vCirc, 0.0};

    FlightInput coast;
    coast.bFlightAssistEnabled = false;

    const OrbitalTelemetry t0 = FlightSimulator::ComputeOrbitalTelemetry(state, star);
    SW_EXPECT_TRUE(t0.valid && t0.boundOrbit);
    SW_EXPECT_NEAR(t0.eccentricity, 0.0, 1e-5);

    // Integrate 1,000 steps of 0.25 s (250 s of orbital coasting) using Velocity-Verlet.
    for (int i = 0; i < 1000; ++i)
    {
        FlightSimulator::Step(state, coast, cfg, {star}, 1.0, 1.0, 0.25);
    }

    const OrbitalTelemetry tEnd = FlightSimulator::ComputeOrbitalTelemetry(state, star);
    SW_EXPECT_TRUE(tEnd.boundOrbit);
    const double relEnergyDrift = std::abs(tEnd.specificEnergyJPerKg - t0.specificEnergyJPerKg)
                                / std::abs(t0.specificEnergyJPerKg);
    SW_EXPECT_TRUE(relEnergyDrift < 1e-8);
    SW_EXPECT_TRUE(tEnd.eccentricity < 1e-4);
}
