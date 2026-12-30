// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/FlightSimulation.h"

#include <algorithm>
#include <cmath>

namespace SpacewarCore
{
namespace
{

double Clamp(double v, double lo, double hi)
{
    return std::max(lo, std::min(hi, v));
}

Vec3d ClampVec(const Vec3d& v, double lo, double hi)
{
    return {Clamp(v.x, lo, hi), Clamp(v.y, lo, hi), Clamp(v.z, lo, hi)};
}

} // namespace

Vec3d FlightSimulator::ComputeGravityAcceleration(
    const SystemCoordMeters& position,
    const std::vector<GravitySource>& sources,
    bool& outInsideHazard)
{
    Vec3d accel{0.0, 0.0, 0.0};
    outInsideHazard = false;

    for (const auto& src : sources)
    {
        if (src.muM3PerS2 <= 0.0)
        {
            continue;
        }
        const Vec3d rVec = src.position.value - position.value;
        const double rSq = rVec.LengthSquared();
        const double r = std::sqrt(rSq);
        if (r > src.sphereOfInfluenceMeters)
        {
            continue;
        }
        const double minR = std::max(1.0, src.surfaceRadiusMeters);
        if (r <= minR)
        {
            outInsideHazard = true;
        }
        const double clampedR = std::max(r, minR);
        const double clampedR3 = clampedR * clampedR * clampedR;
        accel += rVec * (src.muM3PerS2 / clampedR3);
    }

    return accel;
}

void FlightSimulator::Step(
    FlightState& state,
    const FlightInput& input,
    const FlightConfig& config,
    const std::vector<GravitySource>& gravitySources,
    double engineEfficiency,
    double rcsEfficiency,
    double dtSeconds)
{
    if (dtSeconds <= 0.0)
    {
        return;
    }

    const double dt = std::min(dtSeconds, 0.25); // Guard against huge hitch spikes.
    const double engEff = Clamp(engineEfficiency, 0.0, 1.0);
    const double rcsEff = Clamp(rcsEfficiency, 0.0, 1.0);
    const double totalMass = std::max(100.0, config.dryMassKg + std::max(0.0, state.propellantKg));

    const Vec3d throttle = ClampVec(input.linearThrottle, -1.0, 1.0);
    const Vec3d angCmd = ClampVec(input.angularInput, -1.0, 1.0);

    // 1. Compute local-frame thrust forces scaled by live component condition & propellant.
    const bool hasPropellant = state.propellantKg > 0.0;
    const double fx = hasPropellant
        ? ((throttle.x >= 0.0) ? (throttle.x * config.mainThrustNewtons * engEff)
                               : (throttle.x * config.reverseThrustNewtons * rcsEff))
        : 0.0;
    const double fy = hasPropellant ? (throttle.y * config.lateralThrustNewtons * rcsEff) : 0.0;
    const double fz = hasPropellant ? (throttle.z * config.verticalThrustNewtons * rcsEff) : 0.0;

    Vec3d thrustLocal{fx, fy, fz};
    if (input.bLatticeDriveEngaged && hasPropellant && throttle.x > 0.0 && engEff > 0.05)
    {
        thrustLocal.x *= 4.0;
    }

    Vec3d thrustWorld = state.orientation.Rotate(thrustLocal);
    const double thrustMagN = thrustLocal.Length();

    // 2. Optional Flight Assist stabilization (only active when enabled).
    if (input.bFlightAssistEnabled)
    {
        const Vec3d targetSpeed = state.orientation.Rotate({
            throttle.x * config.maxAssistedSpeedMps * engEff,
            throttle.y * config.maxAssistedSpeedMps * 0.5 * rcsEff,
            throttle.z * config.maxAssistedSpeedMps * 0.5 * rcsEff
        });
        const bool playerCommandingLinear = throttle.LengthSquared() > 1e-4;
        if (!playerCommandingLinear)
        {
            const double dampForce = -config.assistLinearDampingGain * totalMass;
            thrustWorld += state.velocityMps * dampForce;
        }
        else if (state.velocityMps.Length() > config.maxAssistedSpeedMps && targetSpeed.LengthSquared() > 0.0)
        {
            const Vec3d excess = state.velocityMps - state.velocityMps.Normalized() * config.maxAssistedSpeedMps;
            thrustWorld -= excess * (config.assistLinearDampingGain * totalMass);
        }
    }

    const Vec3d thrustAccel = thrustWorld / totalMass;

    // 3. Velocity-Verlet translational integration for bounded orbital energy.
    bool hazard0 = false;
    const Vec3d grav0 = ComputeGravityAcceleration(state.position, gravitySources, hazard0);
    const Vec3d accel0 = grav0 + thrustAccel;

    state.position.value += state.velocityMps * dt + accel0 * (0.5 * dt * dt);

    bool hazard1 = false;
    const Vec3d grav1 = ComputeGravityAcceleration(state.position, gravitySources, hazard1);
    const Vec3d accel1 = grav1 + thrustAccel;

    state.velocityMps += (accel0 + accel1) * (0.5 * dt);
    state.localGravityAccelMps2 = grav1.Length();
    state.bInsideHazardRadius = hazard0 || hazard1;

    // 4. Propellant consumption & propulsion waste heat.
    if (hasPropellant && thrustMagN > 0.0)
    {
        const double impulseNs = thrustMagN * dt;
        const double burnKg = (impulseNs / 1.0e6) * config.propellantBurnKgPerMNsec;
        state.propellantKg = std::max(0.0, state.propellantKg - burnKg);
        state.generatedHeatJoules += impulseNs * config.heatJoulesPerNewtonSec;
    }

    // 5. Rotational 6-DOF integration in body frame.
    Vec3d torqueLocal{
        hasPropellant ? (angCmd.x * config.rollTorqueNm * rcsEff) : 0.0,
        hasPropellant ? (angCmd.y * config.pitchTorqueNm * rcsEff) : 0.0,
        hasPropellant ? (angCmd.z * config.yawTorqueNm * rcsEff) : 0.0
    };

    if (input.bFlightAssistEnabled && angCmd.LengthSquared() <= 1e-4)
    {
        torqueLocal.x -= state.angularVelocityRadPs.x * config.inertiaDiagonalKgM2.x * config.assistAngularDampingGain;
        torqueLocal.y -= state.angularVelocityRadPs.y * config.inertiaDiagonalKgM2.y * config.assistAngularDampingGain;
        torqueLocal.z -= state.angularVelocityRadPs.z * config.inertiaDiagonalKgM2.z * config.assistAngularDampingGain;
    }

    const Vec3d angAccel{
        torqueLocal.x / std::max(1.0, config.inertiaDiagonalKgM2.x),
        torqueLocal.y / std::max(1.0, config.inertiaDiagonalKgM2.y),
        torqueLocal.z / std::max(1.0, config.inertiaDiagonalKgM2.z)
    };
    state.angularVelocityRadPs += angAccel * dt;

    const double angSpeed = state.angularVelocityRadPs.Length();
    if (angSpeed > config.maxAngularSpeedRadPs)
    {
        state.angularVelocityRadPs = state.angularVelocityRadPs.Normalized() * config.maxAngularSpeedRadPs;
    }

    const double postAngSpeed = state.angularVelocityRadPs.Length();
    if (postAngSpeed > 1e-10)
    {
        const Quatd deltaQ = Quatd::FromAxisAngle(state.angularVelocityRadPs / postAngSpeed, postAngSpeed * dt);
        state.orientation = (state.orientation * deltaQ).Normalized();
    }
}

OrbitalTelemetry FlightSimulator::ComputeOrbitalTelemetry(
    const FlightState& state,
    const GravitySource& primarySource)
{
    OrbitalTelemetry t;
    if (primarySource.muM3PerS2 <= 0.0)
    {
        return t;
    }

    const Vec3d rVec = state.position.value - primarySource.position.value;
    const double r = rVec.Length();
    if (r < 1.0)
    {
        return t;
    }

    const double vSq = state.velocityMps.LengthSquared();
    const double mu = primarySource.muM3PerS2;
    t.valid = true;
    t.distanceFromPrimaryMeters = r;
    t.speedMps = std::sqrt(vSq);
    t.escapeVelocityMps = std::sqrt((2.0 * mu) / r);
    t.specificEnergyJPerKg = 0.5 * vSq - (mu / r);

    const Vec3d hVec = rVec.Cross(state.velocityMps);
    const Vec3d eVec = ((state.velocityMps.Cross(hVec)) / mu) - (rVec / r);
    t.eccentricity = eVec.Length();

    if (std::abs(t.specificEnergyJPerKg) > 1e-9)
    {
        t.semiMajorAxisMeters = -mu / (2.0 * t.specificEnergyJPerKg);
    }

    if (t.specificEnergyJPerKg < 0.0 && t.eccentricity < 1.0)
    {
        t.boundOrbit = true;
        t.periapsisMeters = t.semiMajorAxisMeters * (1.0 - t.eccentricity);
        t.apoapsisMeters = t.semiMajorAxisMeters * (1.0 + t.eccentricity);
        const double a = std::max(1.0, t.semiMajorAxisMeters);
        t.orbitalPeriodSec = kTwoPi * std::sqrt((a * a * a) / mu);
    }
    else
    {
        t.boundOrbit = false;
        t.periapsisMeters = (hVec.LengthSquared() / mu) / (1.0 + t.eccentricity);
        t.apoapsisMeters = 0.0;
        t.orbitalPeriodSec = 0.0;
    }

    return t;
}

} // namespace SpacewarCore
