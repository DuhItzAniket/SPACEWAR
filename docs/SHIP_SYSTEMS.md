# Ship Systems & Maintenance Specification

**Status:** Implemented & Verified (`SpacewarCore/ShipSystems.h/.cpp`, `Tests/TestShipSystems.cpp`) | UE Wrapper Authored (`USpacewarShipSystemsComponent`)

## MV *Kestrel-7* Component Loadout
| ID | Component | Compartment | Power (kW) | Priority | Requires Isolation |
| --- | --- | --- | --- | --- | --- |
| 101 | Fusion Core Reactor | Engineering | 0 (source: 120 kW) | 1 | Yes |
| 102 | Main Power Bus | Engineering | 4 | 1 | Yes |
| 103 | O2 Scrubber & Life Unit | Cargo Bay | 18 | 1 | No |
| 104 | Helion Main Drive | Engineering | 32 | 2 | Yes |
| 105 | RCS Thruster Manifold | Airlock | 12 | 2 | No |
| 106 | Amber Radiator Array | Cargo Bay | 6 | 2 | No |
| 107 | Cartographic Lidar | Cockpit | 9 | 3 | No |
| 108 | Deflector Field Coil | Engineering | 20 | 4 | Yes |
| 109 | Orbital Defense Turret | Cockpit | 15 | 5 | Yes |
| 110 | Ceramic Hull Frame | Airlock | 0 | 1 | No |

## Priority Power Allocation & Thermal Balance
- Available output scales with `Reactor` health and `Main Power Bus` condition.
- During brownouts, power is allocated strictly by priority `1 -> 5`; low-priority systems (e.g., `WeaponArray`) shed first so `LifeSupport` remains online.
- Waste heat from active components + propulsion rises against Stefan-Boltzmann-inspired radiative cooling (`T⁴`) scaled by `ThermalRadiators` health. Sustained overheating above `850 K` degrades engineering hardware.

## Physical Repair Sequence
1. Receive warning (`BROWNOUT`, `OVERHEAT`, `OXYGEN_LOW`).
2. `DiagnoseComponent(id)` in the matching compartment.
3. `IsolateComponent(id, true)` (enforced for high-voltage/reactor units).
4. `RepairComponent(id, availableParts, amount)` (consumes spare parts, restores health).
5. `IsolateComponent(id, false)` to restore power and live simulation efficiency.
