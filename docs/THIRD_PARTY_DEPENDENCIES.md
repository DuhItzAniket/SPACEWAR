# Third-Party Dependencies & Asset Register

`SpacewarCore` intentionally maintains a **zero third-party dependency footprint**.

| Dependency / Tool | Purpose | License | UE 5.9 Compatibility | Runtime Cost | Status |
| --- | --- | --- | --- | --- | --- |
| C++20 Standard Library | Containers, atomics, math, chrono | Toolchain runtime | Native | Negligible | Required (Core) |
| Unreal Engine 5.9 | Engine, rendering, physics, input, audio | Epic Games UE 5.9 EULA (Dec 2026) | Target engine | Engine baseline | Authored (awaiting workstation) |
| `EnhancedInput` (UE plugin) | 6-DOF flight & camera input bindings | UE EULA | Production | Negligible | Enabled |
| `Niagara` (UE plugin) | Thrusters, debris, combat VFX | UE EULA | Production | Scaled | Enabled |
| `Metasound` (UE plugin) | Procedural hull vibration & sonification | UE EULA | Production | Scaled | Enabled |
| `ModelingToolsEditorMode` | Editor-only blocking & hull mesh tools | UE EULA | Production | Zero runtime | Editor-only |
| Google Drive CLI (`gdrive`) | Off-Git binary & snapshot storage sync | Internal Antigravity plugin | N/A (tooling) | Zero runtime | Dev workflow |

**Generated Original Art:** `assets/banner.png` and `kestrel7_cockpit_concept.png` were freshly generated specifically for **SPACEWAR: Meridian Drift** with zero licensed third-party IP. No unlicensed assets or external libraries are bundled.
