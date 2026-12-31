<p align="center">
  <img src="assets/banner.png" alt="Space War Banner" width="100%" />
</p>

<h1 align="center">Space War</h1>

<p align="center">
  <strong>Original Procedural 3D Hard-Sci-Fi Space Exploration, Ship Survival &amp; Tactical Combat</strong><br/>
  Built with <strong>C++20</strong> &amp; <strong>Unreal Engine 5.9</strong> &middot; Dual GitHub + Google Drive Storage &middot; Deterministic Multi-Galaxy Foundation
</p>

<p align="center">
  <a href="https://github.com/DuhItzAniket/SPACEWAR/actions/workflows/core-ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/DuhItzAniket/SPACEWAR/core-ci.yml?branch=main&label=SpacewarCore%20CI" alt="SpacewarCore CI" /></a>
  <img src="https://img.shields.io/badge/Unreal%20Engine-5.9-0E1128?logo=unrealengine&logoColor=white" alt="Unreal Engine 5.9" />
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white" alt="C++20" />
  <img src="https://img.shields.io/badge/Determinism-GCC%20%3D%3D%20Clang%20%3D%3D%20MSVC-2EA043" alt="3-Way Determinism" />
  <img src="https://img.shields.io/badge/HLSL-DXC%20SM6.0%20Verified-6F42C1" alt="DXC SM6.0 Verified" />
  <img src="https://img.shields.io/badge/UE%205.9%20Editor-9%2F9%20DX12%20Pass-2EA043" alt="UE 5.9 Editor 9/9 DX12 Pass" />
  <img src="https://img.shields.io/badge/Release-v0.5.0--alpha-E89D3C" alt="Release v0.5.0-alpha" />
  <img src="https://img.shields.io/badge/License-MIT-blue" alt="MIT License" />
</p>

---

## Vision

**Space War** pays historical homage to the 1962 *Spacewar!* interplay of orbital gravity and thruster inertia while reimagining the experience as a 100% original single-player 3D universe. Rather than loading hand-authored levels or holding galaxies in memory, the game combines a **deterministic, zero-dependency C++20 simulation engine (`SpacewarCore`)** with an **Unreal Engine 5.9** renderer and custom HLSL shaders.

> **The spaceship is the player's home, exploration vehicle, survival system, and primary gameplay environment.**

Set in **2389 CE** across the Heliospheric Diaspora, you captain the **MV *Kestrel-7*** — a compact, ceramic-tiled Class-IV Survey Cutter dispatched to the binary pulsar system **Dorvi-293** after the Outer **Tidal Lattice Beacons** begin drifting out of phase.

### Five Gameplay Pillars
- **Exploration** — Discover, passively sweep, and actively scan stars, planets, moons, belts, derelict wrecks, and Tidal Lattice Beacons bound to persistent `EntityUID` keys.
- **Spaceflight** — True 6-DOF Newtonian inertia, optional toggleable Flight Assist damping, propellant burn, and symplectic Velocity-Verlet orbital gravity.
- **Ship Survival & Maintenance** — Damage to `Reactor`, `MainDrive`, `ThermalRadiators`, `LifeSupport`, `Sensors`, or `ShieldGenerator` causes real power brownouts, overheating, oxygen drain, sensor shrinkage, and thrust loss — repaired physically via diagnose → isolate → repair across 4 interior compartments.
- **Tactical Combat** — Gravity-aware maneuvering, velocity-inheriting railguns/pulse lasers/guided torpedoes, directional Fore/Aft/Port/Starboard shields, thermal buildup, subsystem damage, and range-keeping enemy AI.
- **Original Narrative** — Authored *Space War* Act I campaign integrated with hard-sci-fi discoveries, branch flags, and delta persistence.

---

## Build & Verification Status (Honest Reporting)

We verified `SpacewarCore`, HLSL shaders, and **real Unreal Engine 5.9.0 (`CL 61469031`) Win64 UBT compilation** on a Windows 11 RTX 4050 PC workstation (plus Linux GCC/Clang CI). We keep every verified result clearly separated from pending steps:

| Component | Target | Status | Measured Verification |
| --- | --- | --- | --- |
| **`SpacewarCore`** (Pure C++20) | Linux GCC 13.3 / Clang 18.1 / Windows MSVC 14.44 | **Built & Verified (`-Werror` / `/W4 /WX`)** | **10/10 CTest suites pass** (0.29 s MSVC Release) |
| **Vertical Slice CLI Loop** | `--vertical-slice` (`Dorvi-293`) | **Verified PASS** | Flight → helm handoff → combat (`driveEff` `0.597`) → Engineering repair (`1.000`) → Beacon scan (`250` cr) → Act I complete → save/reload (`1,209 B`, `0.403 ms`) |
| **3-Way Determinism** | GCC 13.3 == Clang 18.1 == MSVC 14.44 | **Verified** | `Dorvi-293`: `0xf060e6997f7dc62e` (3-way exact) · 1,000-sys `structuralXor`: `0x59099a6ca29b7a6b` (3-way exact) · Raw IEEE-754 `rollingXor`: `0x9a36dffc90492acf` (GCC==Clang glibc) vs `0xafb9e94f3c005d97` (MSVC UCRT, ADR-007) |
| **HLSL Shaders (`Shaders/Private/`)** | DXC SM 6.0 (`ps_6_0`, `-WX`) | **Compiled & Verified (DXIL)** | All 4 `.usf` libraries compile cleanly (`ShaderCompileHarness.hlsl` → `8,608 B` DXIL, 0 warnings/errors). UE 5.9 shader path `/Project/SPACEWAR` verified mounted at runtime |
| **UE 5.9.0 Procedural Materials & Map** | `/Game/Spacewar/Materials/*` & `Maps/L_Dorvi293` | **Authored & DX12 SM6 Verified (`118 KB`)** | `Tools/ue59_generate_assets.py` compiled **6/6** custom-HLSL materials (`M_SpacewarStar`, `M_SpacewarPlanet`, `M_SpacewarAtmosphere`, `M_SpacewarBlackHole`, `M_SpacewarStarfield`, `M_SpacewarRing`) as `custom-hlsl-verified` (0 fallbacks) + dark deep-space `L_Dorvi293.umap` set as default startup map |
| **UE 5.9.0 Game Target (`SPACEWAR`)** | `SPACEWAR Win64 Development` (UBT) | **Compiled & Linked (`UBT_GAME_EXIT=0`)** | `Binaries/Win64/SPACEWAR.exe` built across `SpacewarCore`, `SpacewarRendering`, and `Spacewar` |
| **UE 5.9.0 Editor Target (`SPACEWAREditor`)** | `SPACEWAREditor Win64 Development` (UBT) | **Built & Verified (`UBT_EDITOR_EXIT=0`)** | All 3 Editor DLLs compiled cleanly with `PythonScriptPlugin` & `EditorScriptingUtilities` scoped to `TargetAllowList=["Editor"]` |
| **UE 5.9.0 Automation Suite** | `-d3d12 -PreferNvidia` (**RTX 4050, SM6**) | **9/9 PASS (0 Warnings, 0 Errors)** | `0.416 s` on `D3D12 (SM6)` (`LogD3D12RHI` `Adapter Id 0` = `NVIDIA GeForce RTX 4050 Laptop GPU`; note UE's `index.json` `devices[0].gPU` reports Windows primary display iGPU `Intel(R) UHD Graphics`). Covers determinism, shader mapping, star system assembly, authored assets/map, flight/camera/interior, physical crew walk & repair, combat/exploration, enemy AI, and Galaxy Map + Lattice Transit jump (`Dorvi-293` → `Aetvi-306`) |
| **UE 5.9.0 Live `-game` Launch** | `-game -d3d12 -PreferNvidia` (`/Game/Spacewar/Maps/L_Dorvi293`) | **Verified (`GAMEMODE_EXIT=0`)** | Loaded `L_Dorvi293` (`0.158 s`), built `Dorvi-293` (`2` stars, `8` planets, `7` atmospheres, `4` rings, `beacon=yes`, `1,010` asteroids, `authoredMats=yes`, `M_SpacewarStarfield fallback=no`), spawned `ASpacewarInteriorActor` (`4` compartments, `3` sliding doors, `12` stations, `132` procedural BasicShapes placeholder meshes) & `ASpacewarEnemyShipActor` |

> **Honest Art & Visual Scope Note:** The 6 celestial `.uasset` materials (`M_Spacewar*`) compile and render live custom HLSL shaders on DX12 SM6 RTX 4050, while the walkable 4-compartment *MV Kestrel-7* interior (`ASpacewarInteriorActor`) currently uses procedural Engine BasicShapes geometry with tinted `BasicShapeMaterial` (checker-patterned placeholder surfaces) rather than sculpted static-mesh art assets. High-resolution live RTX 4050 1920×1080 captures are archived in private Google Drive (`SPACEWAR/06_Test_Reports_And_Profiles/`).

> **Cross-OS Floating-Point Note (ADR-007):** Across 1,000 generated systems (5,399 planets), raw IEEE-754 bit hashes (`rollingXor`) match bit-for-bit on glibc (`GCC == Clang = 0x9a36dffc90492acf`), while MSVC/UCRT produces `0xafb9e94f3c005d97` due to 1-ULP transcendental differences (`std::pow`/`std::log`/`std::sin`/`std::cos`). We preserve canonical `ComputeSystemDigest` unchanged (where `Dorvi-293` matches all 3 compilers: `0xf060e6997f7dc62e`) and enforce `ComputeCanonicalStructuralDigest` 3-way across all 1,000 systems in CI.

---

## System Architecture

```mermaid
flowchart TB
    subgraph Core["Tier 1: SpacewarCore (Pure C++20 — GCC / Clang / MSVC Verified)"]
        Types["CoreTypes.h\nStrong IDs, EntityUID, Vec3d, Quatd"]
        RNG["DeterministicRng\nSplitMix64, PCG32, Fnv1a64"]
        Coords["Coordinates\n6-Layer Units + OriginShiftFrame"]
        Gen["UniverseGenerator\n5 Morphologies + StructuralDigest"]
        Stream["SpatialStreamingManager\nHysteresis, Lookahead, LRU, Cancel Tokens"]
        Flight["FlightSimulator\nSymplectic 6-DOF + Orbital Mechanics"]
        Ship["ShipSystemsManager\nPower Bus, Thermal, Oxygen, Repairs"]
        Interior["InteriorSimulation\n4 Compartments, Bulkheads, Seat Handoff"]
        Combat["CombatSimulator\nWeapons, Shields, AI, Subsystem Damage"]
        ExpNar["ExplorationManager & NarrativeEngine\nSensors, Active Scan, Act I Campaign"]
        Save["PersistenceManager\nVersioned Delta SaveArchive"]
    end

    subgraph UE59["Tier 2: Unreal Engine 5.9.0 Modules (Editor & Game Built — 9/9 DX12 Pass)"]
        Sub["USpacewarUniverseSubsystem"]
        StarActor["ASpacewarStarSystemActor\nBinary Stars, Planets, Atmospheres, Rings, Beacon"]
        MatLib["USpacewarMaterialLibrary\n6 Authored M_Spacewar* + Safe Fallback"]
        Starfield["USpacewarStarfieldComponent"]
        FlightComp["USpacewarFlightComponent"]
        ShipComp["USpacewarShipSystemsComponent"]
        IntComp["USpacewarInteriorComponent"]
        IntActor["ASpacewarInteriorActor & ASpacewarCrewCharacter\nWalkable 4-Room Kestrel-7 (BasicShapes) + E-Key Repair"]
        CbtComp["USpacewarCombatComponent"]
        ExpComp["USpacewarExplorationComponent"]
        Transit["USpacewarTransitController & FSpacewarGalaxyMapRenderer\nG-Key Galaxy Map + J-Key Lattice Transit"]
        Enemy["ASpacewarEnemyShipActor\nAI Raider (Vespera Raider-4)"]
        HUD["ASpacewarHUD\nTactical HUD + System Map + Galaxy Map"]
        Pawn["ASpacewarShipPawn\n1P/3P, Seat Handoff, EnhancedInput"]
        SaveUE["USpacewarSaveGame\nAsyncSaveGameToSlot"]
    end

    subgraph GPU["Custom HLSL Shaders & UE Materials (DXC SM 6.0 + RTX 4050 Verified)"]
        S1["ProceduralStarfield.usf -> M_SpacewarStar / M_SpacewarStarfield"]
        S2["ProceduralPlanetSurface.usf -> M_SpacewarPlanet / M_SpacewarRing"]
        S3["AtmosphericScattering.usf -> M_SpacewarAtmosphere"]
        S4["BlackHoleLensing.usf -> M_SpacewarBlackHole"]
    end

    Types --> RNG --> Coords --> Gen
    Gen --> Stream
    Coords --> Flight
    Flight --> Interior
    Ship --> Interior
    Flight --> Combat
    Ship --> Combat
    Gen --> ExpNar
    Ship --> ExpNar
    ExpNar --> Save
    Gen --> Save
    Flight --> Save
    Ship --> Save

    Gen --> Sub
    Stream --> Sub
    Save --> Sub
    Coords --> Sub
    Sub --> StarActor --> MatLib
    StarActor --> Starfield --> S1
    MatLib --> S2
    MatLib --> S3
    MatLib --> S4
    Flight --> FlightComp --> Pawn
    Ship --> ShipComp --> Pawn
    Interior --> IntComp --> IntActor --> Pawn
    Combat --> CbtComp --> Pawn
    ExpNar --> ExpComp --> Pawn
    Stream --> Transit --> HUD
    Transit --> Pawn
    Save --> SaveUE
```

### Hierarchical Procedural Generation Tree

```mermaid
flowchart LR
    U["UniverseSeed\n0x5350414345574152"] --> G["GalaxyID\nSpiral / Barred / Elliptical / Irregular / Cluster"]
    G --> S["SectorID\n50 ly Spatial Cubes"]
    S --> SS["StarSystemID\nHabitable Zone & Frost Line"]
    SS --> ST["StarID\nO–M, Neutron, Pulsar, Black Hole"]
    SS --> P["PlanetID\n8 Archetypes + Atmosphere + Rings"]
    P --> M["MoonID\n0–4 Satellites"]
    SS --> PH["CelestialFeatureID\nBelts, Comets, Nebulae, Anomalies"]
```

---

## Featured Debug System — `Dorvi-293` (`0x5350414345574152`, Gen v1)

| Property | Value |
| --- | --- |
| Canonical Digest (GCC == Clang == MSVC) | `0xf060e6997f7dc62e` |
| Galaxy Coordinates | `(6024.5, -2231.8, 131.0) ly` |
| Stars | `Dorvi-293 A` (G-type, `0.84 M☉`, `5,705 K`) + `Dorvi-293 B` (**Pulsar**, `1.71 M☉`) |
| Planets | 8 worlds (`I` Ringed Rocky, `II` Anomalous HZ super-Earth, `III` Frozen, `IV–V` Ice Giants, `VI–VIII` Gas Giants) |
| Phenomena | `Dorvi-293 Belt` (1,010 instances), `Dorvi-293 Comet`, `Resonance Shear Dorvi-293`, Inactive **Lattice Beacon** |

---

## Dual Storage Architecture (GitHub + Google Drive)

| Storage | Contents | Rationale |
| --- | --- | --- |
| **GitHub** (`DuhItzAniket/SPACEWAR`) | C++20 source, UE 5.9 wrappers, HLSL shaders, tests, CI workflows, 25 docs, `assets/banner.png` | Fast clones, clean PR diffs, automated 3-compiler + DXC CI |
| **Google Drive** (Private `SPACEWAR/`) | High-res concept art, exported JSON snapshots, compiled DXIL shader check artifact, vertical-slice test reports, future UE `.uasset` packs & cooked Win64 builds | Keeps Git lean while leveraging >19 TB Drive storage (see [`docs/GDRIVE_STORAGE.md`](docs/GDRIVE_STORAGE.md)) |

---

## Quickstart

### 1. Build & Verify `SpacewarCore` (Windows MSVC + DXC SM 6.0)

```powershell
# Inside VS 2022 x64 Developer Prompt (or vcvars64.bat)
cmake -S . -B build-msvc -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-msvc --parallel
ctest --test-dir build-msvc --output-on-failure
.\build-msvc\spacewar_sim_cli.exe --verify --benchmark 1000
.\build-msvc\spacewar_sim_cli.exe --vertical-slice --export-report build-msvc\vertical_slice_report.json

# Verify all 4 HLSL libraries compile cleanly under Shader Model 6.0
dxc.exe -T ps_6_0 -E MainPS -I Shaders/Private -WX -Fo build-msvc\ShaderCompileHarness.dxil Tests\ShaderCompileHarness.hlsl
```

### 2. Build & Verify `SpacewarCore` (Linux GCC / Clang)

```bash
cmake -S . -B build-gcc -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build-gcc --parallel
ctest --test-dir build-gcc --output-on-failure
./build-gcc/spacewar_sim_cli --verify --benchmark 1000
./build-gcc/spacewar_sim_cli --vertical-slice
```

### 3. Build, Generate Assets & Test UE 5.9.0

Unreal Engine 5.9.0 (`$env:USERPROFILE\Epic Games\UE_5.9`, CL `61469031`) and `.NET Framework SDK 4.8.1` are verified. To build both targets, regenerate the 6 custom-HLSL materials + `/Game/Spacewar/Maps/L_Dorvi293`, and run all 9 UE 5.9 automation tests on DX12 RTX 4050:

```powershell
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" SPACEWAREditor Win64 Development -Project="$PWD\SPACEWAR.uproject" -WaitMutex -NoHotReloadFromIDE
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" SPACEWAR Win64 Development -Project="$PWD\SPACEWAR.uproject" -WaitMutex -NoHotReloadFromIDE
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\SPACEWAR.uproject" "-ExecutePythonScript=$PWD\Tools\ue59_generate_assets.py" -AllowCommandletRendering -unattended -nopause -d3d12 -PreferNvidia
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\SPACEWAR.uproject" -ExecCmds="Automation RunTests Spacewar.;Quit" -TestExit="Automation Test Queue Empty" -unattended -nopause -d3d12 -PreferNvidia
```

---

## Repository Layout

```text
SPACEWAR/
├── SPACEWAR.uproject               # Unreal Engine 5.9 project descriptor
├── CMakeLists.txt                  # Pure C++20 SpacewarCore build (GCC/Clang/MSVC)
├── assets/banner.png               # Original hero banner key art
├── Config/                         # DefaultEngine.ini (L_Dorvi293), DefaultGame.ini, DefaultInput.ini
├── Content/Spacewar/               # Lean (~115 KB) UE 5.9 L_Dorvi293.umap & 6 M_Spacewar* materials
├── Source/
│   ├── SPACEWAR.Target.cs          # UE 5.9 Game target
│   ├── SPACEWAREditor.Target.cs    # UE 5.9 Editor target
│   ├── SpacewarCore/               # Tier 1: Pure C++20 deterministic simulation library
│   ├── SpacewarRendering/          # Tier 2: Shader mapping, material loader & GPU starfield
│   └── Spacewar/                   # Tier 2: UE subsystem, star system, ship/interior/crew, transit & Galaxy Map HUD
├── Shaders/Private/                # Custom HLSL (.usf) libraries (DXC SM 6.0 & UE 5.9 DX12 verified)
├── Tests/                          # 10 automated C++20 test suites + HLSL compile harness
├── Tools/                          # spacewar_sim_cli.cpp, ue59_generate_assets.py & drive_sync.py
└── docs/                           # 25 architecture, design, lore & verification docs
```

---

## Roadmap

| Phase | Milestone | Status |
| --- | --- | --- |
| **Phase 0** | Project Foundation | **COMPLETE** (UE 5.9.0 Editor + Game + 9/9 DX12 Tests Pass; [#1](https://github.com/DuhItzAniket/SPACEWAR/issues/1) closed) |
| **Phase 1** | First Procedural Star System (`Dorvi-293`) | **COMPLETE (Vertical Slice)** (`L_Dorvi293.umap`, 6/6 DX12 SM6 custom-HLSL materials, binary stars, 8 planets, 7 atmospheres, 4 rings, Beacon, 1,010 asteroids, 6-DOF flight, 1P/3P, tactical HUD + System Map; [#2](https://github.com/DuhItzAniket/SPACEWAR/issues/2)–[#5](https://github.com/DuhItzAniket/SPACEWAR/issues/5)) |
| **Phase 2** | Walkable *MV Kestrel-7* Interior | **Playable (BasicShapes Placeholder)** (`ASpacewarInteriorActor` 4 rooms/3 sliding doors/12 stations + `ASpacewarCrewCharacter` F-key seat handoff preserving flight; sculpted mesh art pass pending; [#6](https://github.com/DuhItzAniket/SPACEWAR/issues/6), [#7](https://github.com/DuhItzAniket/SPACEWAR/issues/7)) |
| **Phase 3** | Physical Ship Maintenance & Repairs | **Playable (BasicShapes Consoles)** (`E`/`I`/`R` diagnose → isolate → repair → re-enable + emergency brownout/overheat lighting verified; diegetic UMG console polish pending; [#8](https://github.com/DuhItzAniket/SPACEWAR/issues/8)) |
| **Phase 4** | Tactical Space Combat & AI | **Core + Actor Complete** (`CombatSystem`, `ASpacewarEnemyShipActor`, directional shields, HUD target telemetry; projectile VFX/audio pending; [#9](https://github.com/DuhItzAniket/SPACEWAR/issues/9)) |
| **Phase 5** | Multi-System Universe & Lattice Transit | **Playable In-Engine** (`USpacewarTransitController` non-blocking 50-ly sector streaming, `G`-key Vector Glass Galaxy Map, `J`-key Lattice Transit jump `Dorvi-293` → `Aetvi-306` + async save verified; warp VFX/audio pending; [#10](https://github.com/DuhItzAniket/SPACEWAR/issues/10)) |
| **Phase 6** | Exploration Scanner & *Space War* Narrative | **Playable (HUD Integrated)** (`ExplorationNarrative` + Act I + Discovery/Mission Log panels inside Galaxy Map overlay; dialogue audio/cinematics pending; [#11](https://github.com/DuhItzAniket/SPACEWAR/issues/11)) |
| **Phase 7** | Volumetric Nebulae, Atmospheric LUTs, Black-Hole Lensing & MetaSounds | Custom HLSL materials DX12-verified; volumetric nebulae & MetaSounds audio pending ([#12](https://github.com/DuhItzAniket/SPACEWAR/issues/12)) |
| **Phase 8** | Multi-Galaxy & Planetary Surface Expansion | Planned |

---

## Documentation Index

| Design & Lore | Core Architecture | Engineering & Ops |
| --- | --- | --- |
| [`GAME_DESIGN.md`](docs/GAME_DESIGN.md) | [`ARCHITECTURE.md`](docs/ARCHITECTURE.md) | [`ENVIRONMENT_AUDIT.md`](docs/ENVIRONMENT_AUDIT.md) |
| [`STORY_BIBLE.md`](docs/STORY_BIBLE.md) | [`TECHNICAL_DESIGN.md`](docs/TECHNICAL_DESIGN.md) | [`TESTING_STRATEGY.md`](docs/TESTING_STRATEGY.md) |
| [`VISUAL_STYLE_GUIDE.md`](docs/VISUAL_STYLE_GUIDE.md) | [`SYSTEMS_OVERVIEW.md`](docs/SYSTEMS_OVERVIEW.md) | [`PERFORMANCE_GUIDELINES.md`](docs/PERFORMANCE_GUIDELINES.md) |
| [`AUDIO_DESIGN.md`](docs/AUDIO_DESIGN.md) | [`UNIVERSE_GENERATION.md`](docs/UNIVERSE_GENERATION.md) | [`DEVELOPMENT_ROADMAP.md`](docs/DEVELOPMENT_ROADMAP.md) |
| [`EXPLORATION_SYSTEM.md`](docs/EXPLORATION_SYSTEM.md) | [`COORDINATE_SYSTEM.md`](docs/COORDINATE_SYSTEM.md) | [`AGENT_TASKS.md`](docs/AGENT_TASKS.md) |
| [`COMBAT_SYSTEM.md`](docs/COMBAT_SYSTEM.md) | [`STREAMING_ARCHITECTURE.md`](docs/STREAMING_ARCHITECTURE.md) | [`ARCHITECTURE_DECISIONS.md`](docs/ARCHITECTURE_DECISIONS.md) |
| [`SHIP_INTERIOR.md`](docs/SHIP_INTERIOR.md) | [`RENDERING_ARCHITECTURE.md`](docs/RENDERING_ARCHITECTURE.md) | [`THIRD_PARTY_DEPENDENCIES.md`](docs/THIRD_PARTY_DEPENDENCIES.md) |
| [`SHIP_SYSTEMS.md`](docs/SHIP_SYSTEMS.md) | [`FLIGHT_SIMULATION.md`](docs/FLIGHT_SIMULATION.md) | [`GDRIVE_STORAGE.md`](docs/GDRIVE_STORAGE.md) |
| | [`SAVE_SYSTEM.md`](docs/SAVE_SYSTEM.md) | [`CONTRIBUTING.md`](CONTRIBUTING.md) |

---

## License

Released under the [MIT License](LICENSE). Copyright &copy; 2026 Aniket Kumar / SPACEWAR Contributors.
