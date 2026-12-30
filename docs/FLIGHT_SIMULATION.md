# Flight Simulation Specification

**Status:** Implemented & Verified (`SpacewarCore/FlightSimulation.h/.cpp`, `Tests/TestFlightAndGravity.cpp`) | UE Wrapper Authored (`USpacewarFlightComponent`, `ASpacewarShipPawn`)

## 6-DOF Physics Model
- **Axes (Right-Handed, matching UE axes):** `+X` Forward, `+Y` Right, `+Z` Up.
- **State:** `SystemCoordMeters position`, `Vec3d velocityMps`, `Quatd orientation`, `Vec3d angularVelocityRadPs`, `propellantKg`, `generatedHeatJoules`, `localGravityAccelMps2`.
- **Propulsion Channels:** Main drive (scaled by `GetMainDriveEfficiency()`), reverse/lateral/vertical RCS translation and roll/pitch/yaw torque (scaled by `GetRCSEfficiency()`), plus optional 4× **Lattice Drive** surge.
- **Flight Assist:** When `bFlightAssistEnabled == false`, zero artificial drag is applied — pure Newtonian inertia persists indefinitely. When `true`, controlled linear & angular damping stabilizes drift for accessible flight.
- **Integrator:** Symplectic **Velocity-Verlet** translational step keeps orbital energy tightly bounded (verified `< 1e-8` relative energy drift across 1,000 steps of circular orbit around a generated star).
- **Analytical Orbital Telemetry:** `ComputeOrbitalTelemetry(...)` calculates speed, escape velocity, specific energy, semi-major axis, eccentricity, periapsis, apoapsis, and period.

## Seamless Camera Switching
`ASpacewarShipPawn::SetCameraMode(...)` toggles `CockpitCamera` and `ExternalCamera` active flags without touching `USpacewarFlightComponent` velocity, orientation, or momentum.
