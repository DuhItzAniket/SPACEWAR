<h1 align="center">Space War</h1>

<p align="center"><strong>Fly, fight and live aboard your own starship, where everything falls.</strong><br/>
A single-player space game in Unreal Engine 5.9 and C++20, inspired by the gravity of the 1962 original.</p>

> ### Status: early rebuild, playable
> **Play it:** double-click `Play Space War.cmd` (needs Unreal Engine 5.9). Controls are in [docs/PLAYING.md](docs/PLAYING.md).
>
> **Works now:** flying the Kestrel at true scale with keyboard or gamepad; gravity that bends ships and shots; blasters, laser, railgun, homing missiles and automatic turrets; raiders with shields and missiles; asteroids that drift, spin and shatter; ships that break into real sections; a full-size planet you can fly to, circle and burn up in; 15 rooms to walk through; a jump drive to other star systems, each made from its own seed with its own star, sky and one of six kinds of world; music, and volume and difficulty settings.
>
> **Not there yet:** voices, full saving (only the star system you are in is remembered), missions, landing, and star stations. See the [plan](docs/REBUILD_PLAN.md).

<p align="center"><img src="assets/rebuild/orbit.jpg" alt="The Kestrel low over a ringed ocean world" width="100%"/></p>
<p align="center"><img src="assets/rebuild/commons.jpg" alt="The ship's common room" width="49%"/> <img src="assets/rebuild/cockpit.jpg" alt="The cockpit" width="49%"/></p>
<p align="center"><img src="assets/rebuild/rings.jpg" alt="Low orbit beside the rings" width="49%"/> <img src="assets/rebuild/breakup.jpg" alt="The Kestrel breaking apart" width="49%"/></p>
<p align="center"><img src="assets/rebuild/laser.jpg" alt="The laser burning into a raider" width="49%"/> <img src="assets/rebuild/reactor.jpg" alt="Drive control and the reactor" width="49%"/></p>
<p align="center"><img src="assets/rebuild/worlds.jpg" alt="Six worlds in six star systems" width="100%"/></p>
<p align="center"><img src="assets/rebuild/jump.jpg" alt="The jump drive winding up" width="49%"/> <img src="assets/rebuild/clouds.jpg" alt="Diving toward the clouds" width="49%"/></p>
<p align="center"><em>All pictures are captured live from the running game.</em></p>

---

## Before the rebuild: original project notes

The sections below describe the earlier prototype. Lines marked "COMPLETE" meant the code compiled and its tests passed, not that the feature was finished for a player.

### Vision

**Space War** pays historical homage to the 1962 *Spacewar!* interplay of orbital gravity and thruster inertia while reimagining the experience as a 100% original single-player 3D universe. Rather than loading hand-authored levels or holding galaxies in memory, the game combines a **deterministic, zero-dependency C++20 simulation engine (`SpacewarCore`)** with an **Unreal Engine 5.9** renderer and custom HLSL shaders.

> **The spaceship is the player's home, exploration vehicle, survival system, and primary gameplay environment.**

Set in **2389 CE** across the Heliospheric Diaspora, you captain the **MV *Kestrel-7*** — a compact, ceramic-tiled Class-IV Survey Cutter dispatched to the binary pulsar system **Dorvi-293** after the Outer **Tidal Lattice Beacons** begin drifting out of phase.

### Five Gameplay Pillars
- **Exploration** — Discover, passively sweep, and actively scan stars, planets, moons, belts, derelict wrecks, and Tidal Lattice Beacons bound to persistent `EntityUID` keys.
- **Spaceflight** — True 6-DOF Newtonian inertia, optional toggleable Flight Assist damping, propellant burn, and symplectic Velocity-Verlet orbital gravity.
- **Ship Survival & Maintenance** — Damage to `Reactor`, `MainDrive`, `ThermalRadiators`, `LifeSupport`, `Sensors`, or `ShieldGenerator` causes real power brownouts, overheating, oxygen drain, sensor shrinkage, and thrust loss — repaired physically via diagnose → isolate → repair across 4 interior compartments.
- **Tactical Combat** — Gravity-aware maneuvering, velocity-inheriting railguns/pulse lasers/guided torpedoes, directional Fore/Aft/Port/Starboard shields, thermal buildup, subsystem damage, and range-keeping enemy AI.
- **Original Narrative** — Authored *Space War* **Act I** (Dorvi-293 Tidal Lattice Beacon) & **Act II: The Meridian Rift** (Waystation docking, low-orbit planetary biome survey, friendly convoy escort, and intergalactic relay transit across 5 distinct galaxy morphologies) integrated with hard-sci-fi discoveries, procedural side encounters, branch flags, and delta persistence.

---

## Build & Verification Status (Honest Reporting)

We verified `SpacewarCore`, HLSL shaders, and **real Unreal Engine 5.9.0 (`CL 61469031`) Win64 UBT compilation** on a Windows 11 RTX 4050 PC workstation (plus Linux GCC/Clang CI). We keep every verified result clearly separated from pending steps:

| Component | Target | Status | Measured Verification |
| --- | --- | --- | --- |
| **`SpacewarCore`** (Pure C++20) | Linux GCC 13.3 / Clang 18.1 / Windows MSVC 14.44 | **Built & Verified (`-Werror` / `/W4 /WX`)** | **11/11 CTest suites pass** (`0.21 s` MSVC Release, incl. `ExpansionSuite` for Multi-Galaxy, 3 Ship Classes, Hazards, Biome Survey & Act II) |
| **Vertical Slice CLI Loop** | `--vertical-slice` (`Dorvi-293`) | **Verified PASS** | Flight → helm handoff → combat (`driveEff` `0.597`) → Engineering repair (`1.000`) → Beacon scan (`250` cr) → Act I complete → save/reload (`1,209 B`, `0.512 ms`) |
| **3-Way Determinism** | GCC 13.3 == Clang 18.1 == MSVC 14.44 | **Verified** | `Dorvi-293`: `0xf060e6997f7dc62e` (3-way exact) · 1,000-sys `structuralXor`: `0x59099a6ca29b7a6b` (3-way exact, `11.161 ms` / `11.161 µs/sys` MSVC Release) · Raw IEEE-754 `rollingXor`: `0x9a36dffc90492acf` (GCC==Clang glibc) vs `0xafb9e94f3c005d97` (MSVC UCRT, ADR-007) |
| **HLSL Shaders (`Shaders/Private/`)** | DXC SM 6.0 (`ps_6_0`, `-WX`) | **Compiled & Verified (DXIL)** | All **5** `.usf` libraries (including LUT-sampled `AtmosphericScattering.usf` & `VolumetricNebula.usf`) compile cleanly (`ShaderCompileHarness.hlsl` → `21,888 B` DXIL, 0 warnings/errors). UE 5.9 shader path `/Project/SPACEWAR` verified mounted at runtime |
| **UE 5.9.0 Authored Assets (Materials, LUT, MetaSound, Input, Map)** | `/Game/Spacewar/{Materials,Textures,Audio,Input,Maps}/*` | **Authored & DX12 SM6 Verified (`654,687 B` / ~639 KB across 19 assets)** | `Tools/ue59_generate_assets.py` authored **5** Enhanced Input assets under `/Game/Spacewar/Input/`, linear 256×64 Bruneton-Neyret Transmittance LUT (`T_SpacewarAtmoTransmittanceLUT.uasset`), native UE 5.9 MetaSound Source (`MS_Kestrel7_HullHum.uasset`), **11/11** `custom-hlsl-verified` materials (0 fallbacks, incl. upgraded two-sided 360° SkyDome + ISM `M_SpacewarStarfield` & ultra-clear optical `M_SpacewarInteriorGlass`), and populated `L_Dorvi293.umap` (pre-placed `ASpacewarStarSystemActor` + `ASpacewarOrbitalStationActor` + `PlayerStart` + `Dorvi293_PreviewCamera` + tuned `PostProcessVolume` so the Editor Viewport renders live `Dorvi-293` immediately before Play) |
| **UE 5.9.0 Game & Editor Targets** | `SPACEWAREditor` & `SPACEWAR` Win64 Dev (UBT) | **Compiled & Linked (`UBT_EXIT=0`, 0 warnings)** | All 3 Editor DLLs + `Binaries/Win64/SPACEWAR.exe` built cleanly with `v0.9.1-alpha` camera/origin/lighting fixes (`ExternalCamera` auto-active, `CockpitCamera` no hijack, `1.0 AU` pre-anchored `OriginFrame`, origin-pinned 360° sky-dome + 720 catalog stars, movable `PrimaryStarDirectionalLight` + `SpaceAmbientSkyLight`, `GameMode` deduplication, non-occluding HUD), Phase 8 expansion, Enhanced Input, `AudioMixer`, `USpacewarScalabilityManager`, and Editor-only `PythonScriptPlugin` & `EditorScriptingUtilities` |
| **UE 5.9.0 Automation Suite** | `-d3d12 -PreferNvidia` (**RTX 4050, SM6**) | **21/21 PASS (0 Warnings, 0 Errors)** | `0.9400 s` on `D3D12 (SM6)` (`LogD3D12RHI` `Adapter Id 0` = `NVIDIA GeForce RTX 4050 Laptop GPU`; UE `index.json` `devices[0].gPU` reports Windows primary display `Intel(R) UHD Graphics`). Covers all 20 Phase 0–8 suites **plus** `#21 Spacewar.Visual.RealCameraStartupNotBlack` (verifies `ExternalCamera` startup activation & `[V]` 1P toggle, `1.0 AU` pre-anchored `OriginFrame` with 0 Tick-1 shifts, origin-pinned `SkyBackdropMesh` + `>= 600` catalog stars + `PrimaryStarDirectionalLight`/`SpaceAmbientSkyLight`, persistent `L_Dorvi293` actors, and `GameMode` deduplication) |
| **RTX 4050 1080p DX12 Scalability Profile** | `ASceneCapture2D` + DX12 `ReadRenderTargetPixel` fence (`1920×1080`) | **Measured (12 frames/preset)** | **Low:** `11.00 ms` (`90.9 FPS`, 8 vol steps, 75%, Lumen off) · **Medium:** `13.83 ms` (`72.3 FPS`, 14 steps, 85%) · **High:** `16.40 ms` (`61.0 FPS`, 20 steps, 100%) · **Ultra:** `19.83 ms` (`50.4 FPS`, 28 steps, 100%). Includes synchronous readback fence overhead (not an interactive viewport `stat unit` trace) |
| **UE 5.9.0 Live `-game` Real-Camera Verification** | `-game -d3d12 -PreferNvidia` (`/Game/Spacewar/Maps/L_Dorvi293`) | **Verified (`EXIT=0` + Real-Camera 1080p `HighResShot`)** | Loaded `L_Dorvi293`, reused persistent `ActiveStarSystemActor` & 74-mesh `HeliosphereRelayWaystation` (0 duplicates), spawned 44-mesh *MV Kestrel-7*, 22-mesh *Vespera Raider-4*, 34-mesh `Survey Convoy-1`, 22-mesh `Relay Patrol-2`, and 201-mesh interior; verified live viewport RGB pixel stats across untouched Editor (`mean [18.97,23.05,31.90]`), live `-game` 3P startup (`mean [18.94,23.03,25.12]`, `extActive=True`), and live `-game` 1P Cockpit (`mean [36.19,50.51,55.37]`, `cockpitActive=True`, 3 live 3D MFDs) |

> **Honest Visual, Verification & Audio Scope Note:** All **11** UE 5.9 materials (`M_Spacewar*`), the **5** Enhanced Input `.uasset` assets (`/Game/Spacewar/Input/*`), the **256×64 Bruneton-Neyret Transmittance LUT** (`T_SpacewarAtmoTransmittanceLUT.uasset`, `20,835 B`), and the native **MetaSound Source** (`MS_Kestrel7_HullHum.uasset`, `73,202 B`) are authored and DX12 SM6 verified on the RTX 4050. `ASpacewarStarSystemActor` applies an explicit visual presentation scale (`bUseCelestialPresentationScale=true`) so stars (~4.3° solar disk) and nearby planets (~7–10° discs with tilted rings) read crisply from `1.0 AU` orbit without altering `SpacewarCore` double-precision SI physics. All spacecraft exteriors (*MV Kestrel-7* `44` meshes, Class-II *Dart Interceptor* `22` meshes, Class-VI *Bulwark Heavy Salvager* `34` meshes, *Vespera Raider-4* `22` meshes), the *Heliosphere Relay Waystation* (`74` meshes), and the 4-compartment interior (`201` meshes) are **procedural Engine BasicShapes assemblies clad in the 4 authored uncheckered PBR materials** (external sculpted FBX art meshes are not authored yet). Real-camera verification (`fix_editor_viewport_L_Dorvi293.png`, `fix_pie_external_3p_cam.png`, `fix_pie_cockpit_1p_cam.png`) captures the untouched Editor `PreviewCamera` and live `-game` 3P/1P viewports (with live C++ `ASpacewarHUD`) via `HighResShot` on DX12 RTX 4050 (`Adapter Id 0`; UE `index.json` `devices[0].gPU` lists Windows primary display iGPU). `phase8_multigalaxy_and_biomes.png` and `dorvi293_navmap_orbital_hud.png` composite Python Vector Glass HUD layers over live DX12 `ASceneCapture2D` backdrops. All 1920×1080 RTX 4050 captures, DX12 test indexes, and `rtx4050_profile.json` are archived in private Google Drive (`SPACEWAR/`).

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
        Expand["ExpansionSystems\n5-Galaxy Catalog, 3 Ship Classes, Hazards, Biomes, Act II"]
        Save["PersistenceManager\nVersioned Delta SaveArchive"]
    end

    subgraph UE59["Tier 2: Unreal Engine 5.9.0 Modules (Editor & Game Built — 21/21 DX12 Pass)"]
        Sub["USpacewarUniverseSubsystem"]
        StarActor["ASpacewarStarSystemActor\nBinary Stars, Planets, Atmospheres, Rings, Nebulae, Beacon"]
        MatLib["USpacewarMaterialLibrary\n11 Authored M_Spacewar* + 256x64 Bruneton LUT"]
        Starfield["USpacewarStarfieldComponent"]
        HullAsm["USpacewarHullAssembler\n44-Mesh Kestrel-7, 22-Mesh Dart/Raider, 34-Mesh Bulwark"]
        Station["ASpacewarOrbitalStationActor & ASpacewarNpcShipActor\n74-Mesh Rotating Waystation + Friendly Convoy & Patrol"]
        ScaleMgr["USpacewarScalabilityManager\nLow / Medium / High / Ultra Presets"]
        FlightComp["USpacewarFlightComponent\n6-DOF, Live Hazards & Origin-Shift Propagation"]
        ShipComp["USpacewarShipSystemsComponent"]
        IntComp["USpacewarInteriorComponent"]
        IntActor["ASpacewarInteriorActor & ASpacewarCrewCharacter\n201-Mesh PBR Interior, 9 Arches, 3 MFDs, Airlock Cycle"]
        CbtComp["USpacewarCombatComponent & ASpacewarProjectileActor"]
        AudioComp["USpacewarAudioComponent\nUSynthComponent DSP + MS_Kestrel7_HullHum MetaSound"]
        ExpComp["USpacewarExplorationComponent"]
        Transit["USpacewarTransitController & FSpacewarGalaxyMapRenderer\nMulti-Galaxy Selector [1-5/PgUp/PgDn] + Lattice Transit"]
        Enemy["ASpacewarEnemyShipActor\nAI Raider (Vespera Raider-4)"]
        HUD["ASpacewarHUD\n1P Instruments, 2.5D Map, Phase 8 Telemetry, Esc Menu"]
        Pawn["ASpacewarShipPawn\n3 Ship Classes [H], Dock [K], Biome Survey [B], EnhancedInput"]
        SaveUE["USpacewarSaveGame\nAsyncSaveGameToSlot"]
    end

    subgraph GPU["Custom HLSL Shaders & UE Materials (DXC SM 6.0 + RTX 4050 Verified)"]
        S1["ProceduralStarfield.usf -> M_SpacewarStar / M_SpacewarStarfield"]
        S2["ProceduralPlanetSurface.usf -> M_SpacewarPlanet / M_SpacewarRing"]
        S3["AtmosphericScattering.usf + T_SpacewarAtmoTransmittanceLUT -> M_SpacewarAtmosphere"]
        S4["BlackHoleLensing.usf -> M_SpacewarBlackHole"]
        S5["VolumetricNebula.usf -> M_SpacewarNebula"]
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
    Expand --> Save
    Expand --> Transit
    Expand --> FlightComp
    Expand --> Pawn
    HullAsm --> Station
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
    MatLib --> S5
    HullAsm --> Pawn
    HullAsm --> Enemy
    ScaleMgr --> HUD
    AudioComp --> Pawn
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

# Verify all 5 HLSL libraries compile cleanly under Shader Model 6.0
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

Unreal Engine 5.9.0 (`$env:USERPROFILE\Epic Games\UE_5.9`, CL `61469031`) and `.NET Framework SDK 4.8.1` are verified. To build both targets, regenerate the 11 custom-HLSL materials + 256×64 Bruneton LUT + 5 Enhanced Input assets (`/Game/Spacewar/Input/*`) + MetaSound `MS_Kestrel7_HullHum` + populated `/Game/Spacewar/Maps/L_Dorvi293`, and run all 21 UE 5.9 automation tests on DX12 RTX 4050:

```powershell
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" SPACEWAREditor Win64 Development -Project="$PWD\SPACEWAR.uproject" -WaitMutex -NoHotReloadFromIDE
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" SPACEWAR Win64 Development -Project="$PWD\SPACEWAR.uproject" -WaitMutex -NoHotReloadFromIDE
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\SPACEWAR.uproject" "-ExecutePythonScript=$($PWD -replace '\\','/')/Tools/ue59_generate_assets.py" -AllowCommandletRendering -unattended -nopause -d3d12 -PreferNvidia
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
├── Content/Spacewar/               # Lean (655 KB, 19 assets): L_Dorvi293.umap, 11 M_Spacewar*, Bruneton LUT, MS_Kestrel7_HullHum, 5 Input assets
├── Source/
│   ├── SPACEWAR.Target.cs          # UE 5.9 Game target
│   ├── SPACEWAREditor.Target.cs    # UE 5.9 Editor target
│   ├── SpacewarCore/               # Tier 1: Pure C++20 deterministic simulation library
│   ├── SpacewarRendering/          # Tier 2: Shader mapping, material/LUT loader & GPU starfield
│   └── Spacewar/                   # Tier 2: UE subsystem, star system, procedural hulls, interior/crew, audio, scalability, menu & HUD
├── Shaders/Private/                # 5 custom HLSL (.usf) libraries (DXC SM 6.0 & UE 5.9 DX12 verified)
├── Tests/                          # 11 automated C++20 test suites + HLSL compile harness
├── Tools/                          # spacewar_sim_cli.cpp, ue59_generate_assets.py & drive_sync.py
└── docs/                           # 25 architecture, design, lore & verification docs
```

---

## Roadmap

| Phase | Milestone | Status |
| --- | --- | --- |
| **Phase 0** | Project Foundation | **COMPLETE** (UE 5.9.0 Editor + Game + 21/21 DX12 Tests Pass; [#1](https://github.com/DuhItzAniket/SPACEWAR/issues/1) closed) |
| **Phase 1** | First Procedural Star System (`Dorvi-293`) | **COMPLETE (Vertical Slice)** (`L_Dorvi293.umap`, 11/11 DX12 SM6 custom-HLSL materials, 256×64 Bruneton LUT, `/Game/Spacewar/Input/*` Enhanced Input assets + 6-DOF flight + zero-pop floating-origin rebase, 1P/3P + chase zoom, live `ORBITAL TELEMETRY` HUD & MFD 3, 1P pitch ladder/roll arc/prograde-retrograde/waypoint chevron, interactive 2.5D Star-System Map with all 14 waypoints incl. Belt/Comet/Resonance Shear/Beacon + Esc Pause/Settings overlay; [#2](https://github.com/DuhItzAniket/SPACEWAR/issues/2), [#3](https://github.com/DuhItzAniket/SPACEWAR/issues/3), [#4](https://github.com/DuhItzAniket/SPACEWAR/issues/4), [#5](https://github.com/DuhItzAniket/SPACEWAR/issues/5) closed) |
| **Phase 2** | Walkable *MV Kestrel-7* Interior | **COMPLETE (Procedural PBR Assembly)** (`ASpacewarInteriorActor` 201 meshes, 9 ribbed structural arches, recessed canopy mullions & glass, 3 live 3D Cockpit MFDs, 12 live 3D station panels, 3 animated sliding doors, `[C]` interactive Airlock depressurization interlock, `ASpacewarCrewCharacter` `[E]/[I]/[R]/[T]/[C]/[F]` preserving flight; [#6](https://github.com/DuhItzAniket/SPACEWAR/issues/6), [#7](https://github.com/DuhItzAniket/SPACEWAR/issues/7) closed; external sculpted FBX art optional future upgrade) |
| **Phase 3** | Physical Ship Maintenance & Repairs | **COMPLETE (In-Engine)** (12 live 3D `UTextRenderComponent` maintenance displays + beacon strips, `[E]/[I]/[R]` diagnose → isolate → repair → re-enable, spare parts, emergency brownout/overheat/airlock-pressure lighting & cockpit alarms verified; [#8](https://github.com/DuhItzAniket/SPACEWAR/issues/8) closed) |
| **Phase 4** | Tactical Space Combat & AI | **COMPLETE (Vertical Slice)** (44-mesh *MV Kestrel-7* & 22-mesh *Vespera Raider-4* procedural PBR exteriors with dynamic plumes, live 3D `ASpacewarProjectileActor` railgun/pulse laser/homing torpedo salvos, `Vespera Raider-4` AI firing + directional shield-hit pulses, 3D-projected lead reticle + 4-quadrant shield compass, subsystem damage mirroring & audio transients; [#9](https://github.com/DuhItzAniket/SPACEWAR/issues/9) closed) |
| **Phase 5** | Multi-System Universe & Lattice Transit | **COMPLETE (In-Engine)** (`USpacewarTransitController` non-blocking 50-ly sector streaming, `G`-key Vector Glass Galaxy Map, `J`-key Lattice Transit jump `Dorvi-293` → `Aetvi-306` + async save verified; [#10](https://github.com/DuhItzAniket/SPACEWAR/issues/10) closed) |
| **Phase 6** | Exploration Scanner & *Space War* Narrative | **COMPLETE (Vertical Slice)** (`ExplorationNarrative`, progressive `Tab` lidar scan bar, passive contacts list, discovery toast, `[Y]/[N]` Act I Tidal Lattice Beacon branching decision banner + persistent `SaveArchive` flags; [#11](https://github.com/DuhItzAniket/SPACEWAR/issues/11) closed) |
| **Phase 7** | Volumetric Nebulae, Atmospheric LUTs, Black-Hole Lensing, Scalability & Audio | **COMPLETE (DX12 RTX 4050 Profiled)** (`VolumetricNebula.usf` + `M_SpacewarNebula`, 256×64 Bruneton-Neyret Transmittance LUT `T_SpacewarAtmoTransmittanceLUT` wired into `M_SpacewarAtmosphere`, `M_SpacewarBlackHole`, `USpacewarScalabilityManager` Low/Med/High/Ultra presets, `USpacewarAudioComponent` `USynthComponent` + native MetaSound `MS_Kestrel7_HullHum.uasset` with Part 15 vacuum muting, and GPU-synchronized RTX 4050 1080p benchmark archived to Drive; [#12](https://github.com/DuhItzAniket/SPACEWAR/issues/12) closed) |
| **Phase 8** | Multi-Galaxy, Fleet Expansion, Hazards, Biome Survey & Act II | **COMPLETE (Vertical Slice, `v0.9.0-alpha`)** (`ExpansionSystems` 5-galaxy catalog across all 5 morphologies + intergalactic relay transit `[1–5]`/`[PgUp/PgDn]`, 3 playable ship classes `[H]` [22-mesh Dart Interceptor, 44-mesh *MV Kestrel-7*, 34-mesh Bulwark Heavy Salvager], 74-mesh rotating *Heliosphere Relay Waystation* `[K]` physical docking overhaul, friendly `Survey Convoy-1` & `Relay Patrol-2` NPC fleet, live `EnvironmentalHazardSimulator` [pulsar radiation cones, Resonance Shear interference/drift, high-speed belt debris], `[B]` low-orbit 5-region planetary biome survey + atmospheric entry hazard boundary, procedural side encounters & Act II: *The Meridian Rift* 4-stage campaign; [#13](https://github.com/DuhItzAniket/SPACEWAR/issues/13), [#14](https://github.com/DuhItzAniket/SPACEWAR/issues/14), [#15](https://github.com/DuhItzAniket/SPACEWAR/issues/15), [#16](https://github.com/DuhItzAniket/SPACEWAR/issues/16) closed — **16/16 total roadmap issues closed**; external sculpted FBX art & surface rover landing remain optional post-alpha upgrades) |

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
