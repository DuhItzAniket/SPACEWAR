# Physical Ship Interior Specification

**Status:** Core Simulation Implemented (`InteriorSystem.h/.cpp` + `USpacewarInteriorComponent`) | UE 5.9 3D Geometry Planned (Phase 2)

## MV *Kestrel-7* Layout (Compact 4-Compartment Survey Cutter)
1. **Flight Deck / Cockpit (`CompartmentId::Cockpit`)** — Angular structural canopy, amber/phosphor-teal vector cartography glass displays, pilot yoke/throttles, `Cartographic Lidar`, `Orbital Defense Turret` console.
2. **Engineering Core (`CompartmentId::Engineering`)** — `Fusion Core Reactor`, `Main Power Bus`, `Helion Main Drive` manifold, `Deflector Field Coil`, physical isolation breakers.
3. **Dorsal Cargo Bay (`CompartmentId::CargoBay`)** — Spare parts rack, `O2 Scrubber & Life Unit`, `Amber Radiator Array` service hatch.
4. **Ventral Airlock (`CompartmentId::Airlock`)** — `RCS Thruster Manifold`, EVA suit locker, `Ceramic Hull Frame` inspection bulkheads.

Color-coded structural conduits guide navigation naturally without floating UI markers: **coolant teal**, **power ochre**, and **O₂ chalk-white**.

## Flight-State Preservation Contract
When the player exits the pilot seat in Phase 2, `ASpacewarShipPawn` remains the active physical vessel governed by `USpacewarFlightComponent` (coasting or autopilot-hold). The on-foot character operates in the ship's attached local frame so exiting the chair never resets ship velocity, orbit, or thermal state.
