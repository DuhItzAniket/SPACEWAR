# Game Design Document — SPACEWAR: Meridian Drift

**Status:** Active Specification (`v0.1.0-alpha`)

## Concept & Vision
**SPACEWAR: Meridian Drift** is an original single-player 3D hard-sci-fi exploration, ship-survival, and tactical combat game built on Unreal Engine 5.9 and a deterministic C++20 simulation core (`SpacewarCore`). Taking historical inspiration from the 1962 *Spacewar!* interplay of orbital gravity and thruster inertia, it expands into a multi-galaxy universe anchored by a compact, physically inhabited spacecraft: the **MV *Kestrel-7*** Class-IV Survey Cutter.

> **Guiding Rule:** *The spaceship is the player's home, exploration vehicle, survival system, and primary gameplay environment.*

## Five Gameplay Pillars
1. **Exploration** — Discover unidentified stars, planets, moons, asteroid belts, comets, derelict relays, and Resonance Shear anomalies; log scans tied to persistent `EntityUID` keys.
2. **Spaceflight** — True 6-DOF inertia with optional toggleable Flight Assist damping, fuel/propellant burn, thermal output, and symplectic Velocity-Verlet orbital gravity.
3. **Ship Survival & Maintenance** — Real component damage (`Reactor`, `MainDrive`, `ManeuveringRCS`, `PowerDistribution`, `ThermalRadiators`, `LifeSupport`, `Sensors`, `ShieldGenerator`, `WeaponArray`, `HullPlating`) across 4 walkable compartments, causing priority brownouts, overheating, oxygen drain, and reduced thrust/sensors.
4. **Tactical Combat** — Gravity-aware maneuvering, projectile & energy weapons, shields, directional vulnerability, heat/power trade-offs, and post-battle physical repairs (Phase 4).
5. **Original Narrative** — Authored *Meridian Drift* campaign (why the Outer Tidal Lattice Beacons desynchronized 31 years ago) interwoven with constrained procedural encounters and distress signals (Phase 6).

## First Target Star System (`Dorvi-293`)
Under fixed debug seed `0x5350414345574152` (Gen v1), the vertical slice spawns **Dorvi-293**:
- **Primary:** G-type star `Dorvi-293 A` (`0.84 M☉`, `5,705 K`) + companion **Pulsar** `Dorvi-293 B` (`1.71 M☉`, `285,673 K`).
- **Worlds:** 8 planets (`Dorvi-293 I` ringed rocky world at `0.93 AU`, `Dorvi-293 II` anomalous habitable-zone world at `1.42 AU`, frozen `III`, ice giants `IV–V`, gas giants `VI–VIII`).
- **Phenomena:** `Dorvi-293 Belt` (`1,010` asteroid instance hint), `Dorvi-293 Comet`, `Resonance Shear Dorvi-293` gravitational anomaly, and an inactive **Tidal Lattice Beacon**.
