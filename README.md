<p align="center">
  <img src="assets/banner.png" alt="SPACEWAR: Meridian Drift Banner" width="100%" />
</p>

<h1 align="center">SPACEWAR: Meridian Drift</h1>

<p align="center">
  <strong>Original Procedural 3D Hard-Sci-Fi Space Exploration, Ship Survival &amp; Tactical Combat</strong><br/>
  Built with <strong>C++20</strong> &amp; <strong>Unreal Engine 5.9</strong> &middot; Dual GitHub + Google Drive Storage &middot; Deterministic Multi-Galaxy Foundation
</p>

<p align="center">
  <a href="https://github.com/DuhItzAniket/SPACEWAR/actions/workflows/core-ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/DuhItzAniket/SPACEWAR/core-ci.yml?branch=main&label=SpacewarCore%20CI" alt="SpacewarCore CI" /></a>
  <img src="https://img.shields.io/badge/Unreal%20Engine-5.9-0E1128?logo=unrealengine&logoColor=white" alt="Unreal Engine 5.9" />
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white" alt="C++20" />
  <img src="https://img.shields.io/badge/Determinism-GCC%20%3D%3D%20Clang-2EA043" alt="Cross-Compiler Determinism" />
  <img src="https://img.shields.io/badge/Phase-0%20%26%201%20Core-E89D3C" alt="Phase 0 & 1 Core" />
  <img src="https://img.shields.io/badge/License-MIT-blue" alt="MIT License" />
</p>

---

## Vision

**SPACEWAR: Meridian Drift** pays historical homage to the 1962 *Spacewar!* interplay of orbital gravity and thruster inertia while reimagining the experience as a 100% original single-player 3D universe. Rather than loading hand-authored levels or holding galaxies in memory, the game combines a **deterministic, zero-dependency C++20 simulation engine (`SpacewarCore`)** with an **Unreal Engine 5.9** renderer and custom HLSL shaders.

> **The spaceship is the player's home, exploration vehicle, survival system, and primary gameplay environment.**

Set in **2389 CE** across the Heliospheric Diaspora, you captain the **MV *Kestrel-7*** — a compact, ceramic-tiled Class-IV Survey Cutter dispatched to the binary pulsar system **Dorvi-293** after the Outer **Tidal Lattice Beacons** begin drifting out of phase.

### Five Gameplay Pillars
- **Exploration** — Discover, scan, and log stars, planets, moons, belts, derelict wrecks, and Resonance Shear anomalies bound to persistent `EntityUID` keys.
- **Spaceflight** — True 6-DOF Newtonian inertia, optional toggleable Flight Assist damping, propellant burn, and symplectic Velocity-Verlet orbital gravity.
- **Ship Survival & Maintenance** — Damage to `Reactor`, `MainDrive`, `ThermalRadiators`, `LifeSupport`, `Sensors`, or `ShieldGenerator` causes real power brownouts, overheating, oxygen drain, and thrust loss — repaired physically across 4 interior compartments.
- **Tactical Combat** — Gravity-aware maneuvering, projectile & energy weapons, shields, directional vulnerability, and component damage (Phase 4).
- **Original Narrative** — Authored *Meridian Drift* campaign integrated with hard-sci-fi procedural encounters (Phase 6).

---

## Build & Verification Status (Honest Reporting)

This foundation was developed and tested on a **headless Linux x86_64 VM (Ubuntu 24.04, 4-core Xeon @ 2.30 GHz, no GPU, no Unreal Engine 5.9 installed)**. We separate verified results from authored engine code explicitly:

| Component | Target | Status | Measured Verification |
| --- | --- | --- | --- |
| **`SpacewarCore`** (Pure C++20) | Linux GCC 13.3 / Clang 18.1 | **Built & Verified (`-Werror`)** | **20/20 tests pass** (7 suites, `0.04 s`) |
| **Cross-Compiler Determinism** | GCC 13.3 vs Clang 18.1 | **Verified Bit-Identical** | `Dorvi-293`: `0xf060e6997f7dc62e` &middot; 1,000-sys XOR: `0x9a36dffc90492acf` |
| **Generation Benchmark** | `spacewar_sim_cli` (`Release`) | **Measured (CPU)** | **10.086 ms** (GCC) / **10.928 ms** (Clang) for 1,000 systems (5,399 planets); `112,144 B` for 124 sectors |
| **`SpacewarRendering` & `Spacewar`** | Unreal Engine 5.9 (Win64) | **Authored — Awaiting UBT Build** | Not yet compiled/launched (tracked in [Issue #1](https://github.com/DuhItzAniket/SPACEWAR/issues/1)) |
| **HLSL Shaders (`Shaders/Private/`)** | DX12 / SM6 | **Authored — Awaiting GPU Compile** | Not yet compiled on DX12 GPU (tracked in [Issue #4](https://github.com/DuhItzAniket/SPACEWAR/issues/4)) |

---

## System Architecture

```mermaid
flowchart TB
    subgraph Core["Tier 1: SpacewarCore (Pure C++20 — GCC/Clang Verified)"]
        Types["CoreTypes.h\nStrong IDs, EntityUID, Vec3d, Quatd"]
        RNG["DeterministicRng\nSplitMix64, PCG32, Fnv1a64"]
        Coords["Coordinates\n6-Layer Units + OriginShiftFrame"]
        Gen["UniverseGenerator\n5 Morphologies, Sector & System Gen"]
        Stream["SpatialStreamingManager\nHysteresis, Lookahead, LRU, Cancel Tokens"]
        Flight["FlightSimulator\nSymplectic 6-DOF + Orbital Mechanics"]
        Ship["ShipSystemsManager\nPower Bus, Thermal, Oxygen, Repairs"]
        Save["PersistenceManager\nVersioned Delta SaveArchive"]
    end

    subgraph UE59["Tier 2: Unreal Engine 5.9 Modules (Awaiting UBT Build)"]
        Sub["USpacewarUniverseSubsystem"]
        StarActor["ASpacewarStarSystemActor"]
        Starfield["USpacewarStarfieldComponent"]
        FlightComp["USpacewarFlightComponent"]
        ShipComp["USpacewarShipSystemsComponent"]
        Pawn["ASpacewarShipPawn\n1P Cockpit <-> 3P Chase"]
        SaveUE["USpacewarSaveGame\nAsyncSaveGameToSlot"]
    end

    subgraph GPU["Custom HLSL Shaders (/Project/SPACEWAR)"]
        S1["ProceduralStarfield.usf"]
        S2["ProceduralPlanetSurface.usf"]
        S3["AtmosphericScattering.usf"]
        S4["BlackHoleLensing.usf"]
    end

    Types --> RNG --> Coords --> Gen
    Gen --> Stream
    Coords --> Flight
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
    ShipComp --> FlightComp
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
| Canonical Digest (GCC == Clang) | `0xf060e6997f7dc62e` |
| Galaxy Coordinates | `(6024.5, -2231.8, 131.0) ly` |
| Stars | `Dorvi-293 A` (G-type, `0.84 M☉`, `5,705 K`) + `Dorvi-293 B` (**Pulsar**, `1.71 M☉`) |
| Planets | 8 worlds (`I` Ringed Rocky, `II` Anomalous HZ super-Earth, `III` Frozen, `IV–V` Ice Giants, `VI–VIII` Gas Giants) |
| Phenomena | `Dorvi-293 Belt` (1,010 instances), `Dorvi-293 Comet`, `Resonance Shear Dorvi-293`, Inactive **Lattice Beacon** |

---

## Dual Storage Architecture (GitHub + Google Drive)

| Storage | Contents | Rationale |
| --- | --- | --- |
| **GitHub** (`DuhItzAniket/SPACEWAR`) | C++20 source, UE 5.9 descriptors/wrappers, HLSL shaders, tests, CI workflows, 25 docs, `assets/banner.png` | Fast clones, clean PR diffs, automated cross-compiler CI |
| **Google Drive** (Private `SPACEWAR/`) | High-res concept art (`kestrel7_cockpit_concept.png`), exported JSON system snapshots, test/profile reports, future UE `.uasset` packs & cooked Win64 builds | Keeps Git lean while leveraging >19 TB Drive storage (see [`docs/GDRIVE_STORAGE.md`](docs/GDRIVE_STORAGE.md)) |

---

## Quickstart

### 1. Build & Verify `SpacewarCore` (Linux / macOS / Windows via CMake)

```bash
# GCC
cmake -S . -B build-gcc -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build-gcc --parallel
ctest --test-dir build-gcc --output-on-failure
./build-gcc/spacewar_sim_cli --verify --benchmark 1000 --export-json debug_system.json

# Clang (compare SYSTEM_DIGEST and rollingXor)
cmake -S . -B build-clang -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release
cmake --build build-clang --parallel
ctest --test-dir build-clang --output-on-failure
./build-clang/spacewar_sim_cli --verify --benchmark 1000
```

### 2. Open on Windows with Unreal Engine 5.9

1. Install **Unreal Engine 5.9** + **Visual Studio 2022 (17.14+)** with C++ Game Development workload.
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
│   └── Spacewar/                   # Tier 2: UE subsystem, actor, ship pawn, save wrapper
├── Shaders/Private/                # Custom HLSL (.usf) libraries
├── Tests/                          # 7 automated test suites (20 tests, zero external deps)
├── Tools/                          # spacewar_sim_cli.cpp & drive_sync.py
└── docs/                           # 25 architecture, design, lore & verification docs
```

---

## Roadmap

| Phase | Milestone | Status |
| --- | --- | --- |
| **Phase 0** | Project Foundation | Core Complete &middot; UE 5.9 UBT pending |
| **Phase 1** | First Procedural Star System (`Dorvi-293`) | Core Complete &middot; UE 5.9 level & HUD pending |
| **Phase 2** | Walkable *MV Kestrel-7* Interior | Planned |
| **Phase 3** | Physical Ship Maintenance & Repairs | Core logic ready &middot; Interior panels planned |
| **Phase 4** | Tactical Space Combat & AI | Planned |
| **Phase 5** | Multi-System Universe & Lattice Transit | Streaming core ready &middot; Galaxy UI planned |
| **Phase 6** | Exploration Scanner & *Meridian Drift* Narrative | Planned |
| **Phase 7** | Volumetric Nebulae, Atmospheric LUTs, Black-Hole Lensing & MetaSounds | Shader foundations authored &middot; Polish planned |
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
