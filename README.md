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
  <img src="https://img.shields.io/badge/Release-v0.2.0--alpha-E89D3C" alt="Release v0.2.0-alpha" />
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

We verified `SpacewarCore` and our HLSL shaders on both a **headless Linux x86_64 VM** and a **Windows 11 RTX 4050 PC workstation**. Because **Unreal Engine 5.9 is not installed** on either machine yet, we report verified results separately from authored UE 5.9 wrapper code:

| Component | Target | Status | Measured Verification |
| --- | --- | --- | --- |
| **`SpacewarCore`** (Pure C++20) | Linux GCC 13.3 / Clang 18.1 / Windows MSVC 14.44 | **Built & Verified (`-Werror` / `/W4 /WX`)** | **10/10 CTest suites pass** (0.09 s MSVC Release) |
| **Vertical Slice CLI Loop** | `--vertical-slice` (`Dorvi-293`) | **Verified PASS** | Flight → helm handoff → combat (`driveEff` `0.597`) → Engineering repair (`1.000`) → Beacon scan (`250` cr) → Act I complete → save/reload (`1,209 B`, `0.178 ms`) |
| **3-Way Determinism** | GCC 13.3 == Clang 18.1 == MSVC 14.44 | **Verified** | `Dorvi-293`: `0xf060e6997f7dc62e` (3-way exact) · 1,000-sys `structuralXor`: `0x59099a6ca29b7a6b` (3-way CI check) · Raw IEEE-754 `rollingXor`: `0x9a36dffc90492acf` (GCC==Clang glibc) vs `0xafb9e94f3c005d97` (MSVC UCRT, 1-ULP libm note below) |
| **Generation Benchmark** | `spacewar_sim_cli` (`Release`) | **Measured (CPU)** | **9.336 ms** (Windows MSVC i7-14650HX) / **10.086 ms** (Linux GCC) / **10.928 ms** (Linux Clang) for 1,000 systems (5,399 planets); `112,144 B` for 124 sectors |
| **HLSL Shaders (`Shaders/Private/`)** | DXC SM 6.0 (`ps_6_0`, `-WX`) | **Compiled & Verified (DXIL)** | All 4 `.usf` libraries compiled via Windows SDK `dxc.exe` (`ShaderCompileHarness.hlsl` → `8,532 B` DXIL, 0 warnings/errors). UE 5.9 material graph integration pending ([#4](https://github.com/DuhItzAniket/SPACEWAR/issues/4)) |
| **`SpacewarRendering` & `Spacewar`** | Unreal Engine 5.9 (Win64 UBT) | **Authored — Awaiting UBT Build** | Not yet compiled/launched (tracked in [Issue #1](https://github.com/DuhItzAniket/SPACEWAR/issues/1)) |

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

    subgraph UE59["Tier 2: Unreal Engine 5.9 Modules (Awaiting UBT Build)"]
        Sub["USpacewarUniverseSubsystem"]
        StarActor["ASpacewarStarSystemActor"]
        Starfield["USpacewarStarfieldComponent"]
        FlightComp["USpacewarFlightComponent"]
        ShipComp["USpacewarShipSystemsComponent"]
        IntComp["USpacewarInteriorComponent"]
        CbtComp["USpacewarCombatComponent"]
        ExpComp["USpacewarExplorationComponent"]
        Pawn["ASpacewarShipPawn\n1P Cockpit <-> 3P Chase"]
        SaveUE["USpacewarSaveGame\nAsyncSaveGameToSlot"]
    end

    subgraph GPU["Custom HLSL Shaders (DXC SM 6.0 Verified)"]
        S1["ProceduralStarfield.usf"]
        S2["ProceduralPlanetSurface.usf"]
        S3["AtmosphericScattering.usf"]
        S4["BlackHoleLensing.usf"]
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
    Sub --> StarActor --> Starfield --> S1
    StarActor --> S2
    StarActor --> S3
    StarActor --> S4
    Flight --> FlightComp --> Pawn
    Ship --> ShipComp --> Pawn
    Interior --> IntComp --> Pawn
    Combat --> CbtComp --> Pawn
    ExpNar --> ExpComp --> Pawn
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

### 3. Open on Windows with Unreal Engine 5.9

1. Install **Unreal Engine 5.9** (VS 2022 Build Tools 17.14+ already verified on workstation).
2. Right-click `SPACEWAR.uproject` → **Generate Visual Studio project files**.
3. Open `SPACEWAR.sln` and build `SPACEWAREditor` (`Development Editor | Win64`).
4. Launch Unreal Editor, verify `LogSpacewar` prints `Generated debug system 'Dorvi-293' (8 planets, digest=0xf060e6997f7dc62e)`, and report findings on [Issue #1](https://github.com/DuhItzAniket/SPACEWAR/issues/1).

---

## Repository Layout

```text
SPACEWAR/
├── SPACEWAR.uproject               # Unreal Engine 5.9 project descriptor
├── CMakeLists.txt                  # Pure C++20 SpacewarCore build (GCC/Clang/MSVC)
├── assets/banner.png               # Original hero banner key art
├── Config/                         # DefaultEngine.ini, DefaultGame.ini, DefaultInput.ini
├── Source/
│   ├── SPACEWAR.Target.cs          # UE 5.9 Game target
│   ├── SPACEWAREditor.Target.cs    # UE 5.9 Editor target
│   ├── SpacewarCore/               # Tier 1: Pure C++20 deterministic simulation library
│   ├── SpacewarRendering/          # Tier 2: Shader mapping & GPU starfield component
│   └── Spacewar/                   # Tier 2: UE subsystem, actor, ship pawn, gameplay wrappers
├── Shaders/Private/                # Custom HLSL (.usf) libraries (DXC SM 6.0 verified)
├── Tests/                          # 10 automated C++20 test suites + HLSL compile harness
├── Tools/                          # spacewar_sim_cli.cpp & drive_sync.py
└── docs/                           # 25 architecture, design, lore & verification docs
```

---

## Roadmap

| Phase | Milestone | Status |
| --- | --- | --- |
| **Phase 0** | Project Foundation | Core Complete &middot; UE 5.9 UBT pending ([#1](https://github.com/DuhItzAniket/SPACEWAR/issues/1)) |
| **Phase 1** | First Procedural Star System (`Dorvi-293`) | Core Complete &middot; Shaders DXC-verified &middot; UE 5.9 level pending ([#2](https://github.com/DuhItzAniket/SPACEWAR/issues/2), [#4](https://github.com/DuhItzAniket/SPACEWAR/issues/4)) |
| **Phase 2** | Walkable *MV Kestrel-7* Interior | **Core Complete** (`InteriorSystem` + UE wrapper) &middot; UE mesh/rooms pending ([#6](https://github.com/DuhItzAniket/SPACEWAR/issues/6), [#7](https://github.com/DuhItzAniket/SPACEWAR/issues/7)) |
| **Phase 3** | Physical Ship Maintenance & Repairs | **Core Complete** (compartment-gated repair) &middot; Interior UI panels pending ([#8](https://github.com/DuhItzAniket/SPACEWAR/issues/8)) |
| **Phase 4** | Tactical Space Combat & AI | **Core Complete** (`CombatSystem` + UE wrapper) &middot; UE VFX/HUD pending ([#9](https://github.com/DuhItzAniket/SPACEWAR/issues/9)) |
| **Phase 5** | Multi-System Universe & Lattice Transit | Streaming core ready &middot; Galaxy UI pending ([#10](https://github.com/DuhItzAniket/SPACEWAR/issues/10)) |
| **Phase 6** | Exploration Scanner & *Space War* Narrative | **Core Complete** (`ExplorationNarrative` + Act I + UE wrapper) &middot; UE UI pending ([#11](https://github.com/DuhItzAniket/SPACEWAR/issues/11)) |
| **Phase 7** | Volumetric Nebulae, Atmospheric LUTs, Black-Hole Lensing & MetaSounds | Shader foundations DXC SM6-verified &middot; UE polish pending ([#12](https://github.com/DuhItzAniket/SPACEWAR/issues/12)) |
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
