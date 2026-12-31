# Combat System Specification

**Status:** Core Simulation Implemented (`CombatSystem.h/.cpp` + `USpacewarCombatComponent`) | UE 5.9 VFX/HUD Planned (Phase 4)

## Design Identity
Combat preserves the 1962 *Spacewar!* legacy of gravity-well positioning, thruster inertia, and resource discipline while extending it into modern 3D component-damage warfare.

## Phase 4 Vertical Slice Scope
- **Ships:** Player `MV Kestrel-7` vs. one AI hostile vessel.
- **Weapons:** Ballistic projectile weapon (kinetic, low heat, limited ammo) + energy lance weapon (high shield bleed, high thermal load, reactor power draw).
- **Defenses:** Directional shield coil powered by `ShieldGenerator` (`GetShieldRegenRate()`), ceramic hull frame (`HullPlating`).
- **Component Targeting & Damage:** Incoming hits call `ShipSystemsManager::ApplyDamage(ComponentID, amount)`, causing real consequences (brownouts, thruster loss, sensor drop) requiring post-engagement interior repairs.
- **Viewpoints:** Fully playable in both 1P Cockpit and 3P External chase cameras.

## Phase 4+ Extensions
Guided missiles, point defense turrets, environmental hazard combat (asteroid belts, pulsar radiation cones, Resonance Shear zones), salvage & boarding hooks.
