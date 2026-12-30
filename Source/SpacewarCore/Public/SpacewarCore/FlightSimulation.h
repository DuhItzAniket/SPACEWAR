// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/CoreTypes.h"

#include <vector>

namespace SpacewarCore
{

struct FlightConfig
{
    double dryMassKg = 42000.0;
    Vec3d inertiaDiagonalKgM2{4.5e5, 9.2e5, 1.05e6};
    double mainThrustNewtons = 950000.0;
    double reverseThrustNewtons = 420000.0;
    double lateralThrustNewtons = 280000.0;
    double verticalThrustNewtons = 280000.0;
    double pitchTorqueNm = 2.4e5;
    double yawTorqueNm = 2.4e5;
    double rollTorqueNm = 3.1e5;
    double propellantBurnKgPerMNsec = 18.5;
    double heatJoulesPerNewtonSec = 0.42;
    double assistLinearDampingGain = 1.65;
    double assistAngularDampingGain = 4.20;
    double maxAssistedSpeedMps = 450.0;
    double maxAngularSpeedRadPs = 2.5;
};

struct FlightInput
{
    // Local ship-frame throttle in [-1, 1]: +X forward, +Y right, +Z up.
    Vec3d linearThrottle{};
    // Local ship-frame torque demand in [-1, 1]: X roll, Y pitch, Z yaw.
    Vec3d angularInput{};
    bool bFlightAssistEnabled = true;
    bool bLatticeDriveEngaged = false;
};

struct GravitySource
{
    SystemCoordMeters position{};
    double muM3PerS2 = 0.0; // G * M
    double sphereOfInfluenceMeters = 1e12;
    double surfaceRadiusMeters = 1e6;
};

struct FlightState
{
    SystemCoordMeters position{};
    Vec3d velocityMps{};
    Quatd orientation = Quatd::Identity();
    Vec3d angularVelocityRadPs{};
    double propellantKg = 6500.0;
    double generatedHeatJoules = 0.0;
    double localGravityAccelMps2 = 0.0;
    bool bInsideHazardRadius = false;
};

struct OrbitalTelemetry
{
    bool valid = false;
    bool boundOrbit = false;
    double distanceFromPrimaryMeters = 0.0;
    double speedMps = 0.0;
    double escapeVelocityMps = 0.0;
    double specificEnergyJPerKg = 0.0;
    double semiMajorAxisMeters = 0.0;
    double eccentricity = 0.0;
    double periapsisMeters = 0.0;
    double apoapsisMeters = 0.0;
    double orbitalPeriodSec = 0.0;
};

// Symplectic velocity-Verlet 6-DOF spacecraft flight and gravity simulator.
// Preserves momentum under pure inertia (Flight Assist OFF) and keeps orbital
// energy tightly bounded over long durations.
class SPACEWARCORE_API FlightSimulator
{
public:
    static Vec3d ComputeGravityAcceleration(
        const SystemCoordMeters& position,
        const std::vector<GravitySource>& sources,
        bool& outInsideHazard);

    static void Step(
        FlightState& state,
        const FlightInput& input,
        const FlightConfig& config,
        const std::vector<GravitySource>& gravitySources,
        double engineEfficiency,
        double rcsEfficiency,
        double dtSeconds);

    static OrbitalTelemetry ComputeOrbitalTelemetry(
        const FlightState& state,
        const GravitySource& primarySource);
};

} // namespace SpacewarCore
