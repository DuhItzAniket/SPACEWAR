# universe

Build one 60-light-year pocket of space at true scale, containing 60 star systems (Dorvi-293 plus the 59 the existing generator already places there). Eight are hand-composed and 52 are assembled from recipes. Start with Dorvi-293 alone and open the rest in stages.

**Scale.** The ship flies 1:1 inside a local frame that orbits with the nearest planet. All other bodies are drawn at their correct apparent size.

**Travel**
| Mode | Speed | Time |
|---|---|---|
| Local flight | up to 350 m/s, 700 m/s boost | about 34 s to cross a 12 km site at 350 m/s |
| In-system cruise | up to 300 times light speed | about 32 s to a moon, 68 s for 1 AU, 119 s for 30 AU |
| Interstellar jump | 30 light-years per hop | about 24 s, hiding the load |

You can walk around the ship during cruise and jumps.

**Planets.** One recipe-driven material draws every world. Its maps are baked offline with PyTorch on the laptop's own GPU. Eight hero worlds get unique 4096-pixel maps; the rest recombine a shared library.

**Landings.** None in version 1.0. The first is one hand-built site on an airless moon afterwards. Seamless whole-planet terrain is not promised.

**SpacewarCore.** Keep the random-number, ID, sector and Kepler code. Add reference frames, moving-body positions, a cruise model and a site picker. Rewrite planet and star generation as version 2. Cut the four extra galaxies.

**Checks.** I measured star counts by compiling the unmodified generator, calculated travel times and orbits, and read the 5.9 engine source on cubemap streaming. Every millisecond figure is an estimate. Nothing was rendered.

## Decisions
- **Limit version 1.0 to a 60 ly bubble: Dorvi-293 plus 59 generated neighbours. Eight are authored and 52 use recipes. The galaxy beyond stays visible on the map but locked.** — The existing generator places exactly 59 systems within 60 ly of home, 289 within 100 ly and 4,326 within 250 ly. Sixty gives real exploration and can still be reviewed by eye. Widening it later is mostly a data change.
- **Build in stages: Dorvi-293 alone first, then cruise, then jump and two more systems, then the rest.** — The critic is right that breadth before one good place sank the last build. The frame and travel code is written for many systems from the start, so waiting wastes nothing.
- **Use true radii and true distances, with the ship in a local frame that orbits its planet.** — From orbit, real size costs nothing to draw. A plain switch to 1:1 would throw the ship past the station at about 29 km/s. An orbiting frame removes that, and only small tidal forces remain (0.009 m/s2 at 10 km).
- **Put the ship at the Unreal origin during cruise and jump. In local flight the ship moves and the site stays still.** — Walking the ship during travel is then stable and cheap. Near stations, static scenery keeps shadow and lighting caches valid.
- **Set cruise speed from the distance to the nearest body: v = distance / 3 s, capped at 300c.** — Every trip takes 32 to 119 s whatever the distance, the ship cannot overshoot, and it slows before hitting a planet. Each trip also becomes a loading window.
- **Use regular cubemaps for planets, with a small far version and a large near version, instead of streaming virtual textures.** — Cubemaps have no face seams and need one simple material. In 5.9 they do not stream mips (TextureCube.cpp creates a non-streaming resource), so the two-version swap is required to control memory.
- **Write our own planet and atmosphere material from Hillaire's published paper. Use the built-in SkyAtmosphere only as a side-by-side reference in the first test scene.** — The engine renders one atmosphere at a time, and our scenes show a planet plus moons. Lighting and haze in one unlit material also handles ring shadows, cloud shadows and eclipses.
- **Bake planet maps with a PyTorch script. Keep baked files out of git and commit only recipes, scripts and hashes.** — PyTorch with CUDA already works on this PC. Baked maps total about 3.8 GB, which would use up the 10 GiB free storage after a few revisions.
- **Make Dorvi-293 an old orange star with a hot white-dwarf companion.** — The story says binary pulsar, the code makes a single G star, and the banner shows a gold and a blue star. An evolved star plus white dwarf matches the banner, is physically plausible, and keeps a compact remnant for the beacon. The pulsar moves to another system.
- **Cut the four external galaxies. The Act II rift leads to one authored black-hole system instead.** — Another galaxy looks the same from inside. One unforgettable place is worth more than four labels.
- **No planet landings in version 1.0. The first is one 4 x 4 km hand-built airless moon site afterwards.** — Landing needs terrain, rocks, ground lighting, collision, suit movement and atmosphere entry. That is close to a second game, and the brief defers it.
- **Choose each site's orbit with a scoring solver, mostly near the day-night line.** — Composition makes space look photographic. The solver puts a planet 60 to 110 degrees wide in every arrival view and avoids accidental darkness.

# Explorable universe

Labels: **[M]** measured or read in source, **[C]** calculated, **[E]** estimate to profile.

## 1. Size and stages

The world is **the Near Lattice**, a 60 ly bubble around Dorvi-293.

| | Count |
|---|---|
| Systems | 60 (home + 59 from the generator [M]) |
| Hand-composed | 8 |
| Recipe-generated | 52 |
| Sites per system | 3-5 authored, 2-3 generated |

Base jump range drops from 75 ly to **30 ly**, or about 7 neighbours per star [C]. Upgrades reach 40 ly. The map shows the whole galaxy; travel past 60 ly stays locked until generated systems pass review.

**Stages (each needs the owner's approval)**
1. Dorvi-293, one site, no cruise (the slice).
2. Cruise between four Dorvi sites.
3. Jump, plus Tessavane and Oruvane.
4. All eight authored systems.
5. The 52 generated systems.
6. First moon landing.

## 2. The eight authored systems

| System | Light | Hero world | Hazard | Landmark |
|---|---|---|---|---|
| **Dorvi-293** | Orange star (5,000 K, 3 solar radii) + blue white dwarf | Ringed ocean world, 7,574 km | None at first, then raiders | Waystation, silent beacon |
| **Tessavane** | Red dwarf, 3,000 K, disc 1.9° wide | Tidally locked: ice, twilight belt, storm eye | Flare every 6-9 min, 20 s warning; hide in shadow | Abandoned shipyard |
| **Oruvane** | Blue-white, 8,500 K, dusty disc | Half-molten young planet | Debris streams | Foundry inside a split asteroid |
| **Cael Morrow** | Pulsar | Bare iron world with aurora | Radiation beam sweeps every 11 s | Broken beacon |
| **Ishkar** | Yellow-orange | Gas giant with four moons | Lightning, magnetic belt | Gas-mining station |
| **Pelagia Deep** | Young star in a glowing nebula | Hazy orange world | 20-60 km visibility, weak sensors | Synod habitat cluster |
| **Noctis Vey** | Brown dwarf, near dark | Cracked ice moon with geysers | Cold, darkness | Lost survey fleet |
| **The Rift** | Black hole and accretion disc | None | Tides, heat | Act II ending |

The Rift hole has 1,000,000 solar masses, seen from 17 horizon radii. Its shadow is about 17° wide and an orbit takes 1.7 h [C]. The bending is real there, not faked. It lies outside the bubble and is reached only through the story.

**Generated systems** combine:
- 5 star-light classes.
- 10 world recipes: ocean, archipelago, desert, rust highland, cratered, ice, lava, haze, gas giant, ice giant.
- Modifiers: rings, tidal locking, aurora, city lights.
- 6 sky bases.
- 12 site templates built from shared station, wreck, beacon and rock kits.

Rule: neighbouring systems must differ in at least three of star colour, hero world, sky, hazard and site type. A script captures three stills per system into a contact sheet, and the owner rejects dull seeds.

## 3. Sky

- One HDR cubemap per system (2048 faces, BC6H, 33.5 MB), rendered in Blender from our own galaxy model. No Gaia data.
- Nebulae have fixed galaxy positions. The Pelagic nebula is about 8° wide from Dorvi, grows as you approach, and surrounds you at Pelagia Deep.
- **Bright stars are real destinations.** About 1,000 generated stars within 500 ly reach naked-eye brightness [M]. Draw them as points and fill to 20,000 statistically. Aim at one and its name appears.
- Generator v2 must make O, B and compact stars rarer: 255 stars currently outshine magnitude 0, against about four in our own sky.
- Sky brightness has its own control: faint beside a sunlit planet, rich in shadow.

## 4. Reference frames

```
System frame   star-centred, double metres, bodies on Kepler rails
  Site frame   origin orbits a body; axes do not rotate
    Ship       position and velocity in site frame
      Interior ship-fixed
```

- Site frame maps 1:1 to Unreal: 1 m = 100 cm, site origin = Unreal origin.
- Ship acceleration = thrust + local sources + Σ[g(body at ship) − g(body at site origin)]. At 0.5 radii above an Earth-size world the leftover is 0.009 m/s² at 10 km and 0.046 at 50 km [C]. Flight assist removes it; assist-off keeps it.
- Stations, wrecks and the optional Plumb source (mu = 3.6e8) are fixed in the site frame.
- No origin rebasing inside a site. Load radius 60 km. Flying past 100 km creates an empty site frame around the ship.
- Changing frame adds the origin and velocity differences in double precision. Test: round-trip error below 1 mm.
- Dropping out anywhere creates a circular-orbit frame at that point, so the player can stop anywhere.

**Drawing bodies**
- Within 1,000,000 km: true position and size. Unreal's limit is 43.98 million km [M].
- Farther: drawn at D′ = 10⁶ km × (1 + log₁₀(D / 10⁶ km)) and scaled by D′/D. Angular size stays exact and nearer bodies still cover farther ones.
- Planets cast no engine shadows. Eclipse dimming is calculated on the CPU and applied to the sun light.

**Site solver.** About 500 candidate orbits are scored in plain C++ for planet width 60-110°, sun angle 50-110°, visible rings or moons, and no eclipse. Altitude is normally 0.3-1.0 planet radii, giving 2-4 h orbits. The ground visibly turns below at 1.5-3° per minute [C].

## 5. Three speeds

### Local
- Assisted 350 m/s, boost 700 m/s, assist-off uncapped. Crossing 12 km takes 34 s at 350 m/s. The flight designer owns tuning; frames support up to 5 km/s.

### Cruise: "riding the Lattice"
- Enter 3 km clear of structures with no jammer within 8 km. Spool 4 s, exit 3 s.
- v = min(distance to nearest surface / 3 s, distance to target / 3 s, 300c).
- Steering stays live, with auto-drop 6-8 km from the target.

| Trip | Total including spool and exit [C] | Peak |
|---|---|---|
| Moon, 400,000 km | 32 s | below 1c |
| 0.3 AU | 61 s | 25c |
| 1 AU | 68 s | 83c |
| 5 AU | 78 s | 300c |
| 30 AU | 119 s | 300c |

- **Look:** planets grow at their real angular rate, with thin dust streaks, a field-of-view push of +6° and hull vibration. No tunnel, because the system itself is the spectacle.
- The ship sits at the Unreal origin, so autopilot lets the player walk around.
- The Lattice carries the local bubble. Entry velocity is not kept; the ship leaves at up to 200 m/s relative to the site. Update the story bible's "sub-light only" rule.

### Jump
1. Align within 5° and spool 6 s. Load the target's data and sky.
2. Commit flash, 0.5 s. Release the old system.
3. Tunnel, 14 s minimum and 45 s maximum, extended until loading and shader warm-up finish. The player may hold the exit and walk around.
4. Arrival, 3 s, at the beacon one radius above the hero world, which fills 60° of view.

Typical total: 24 s. If loading exceeds 45 s, return to the origin with a message and refund the fuel.

## 6. Planets from orbit

**Mesh:** one unit cube-sphere, 128 quads per face edge, scaled to true radius. Edge error is under 0.02 pixel [C]. Take the normal from normalised local position, which avoids the old collapsed-pattern bug.

**Offline bake** (`Tools/planetbake/`, Python + PyTorch; CUDA confirmed [M]):
1. Recipe JSON: about 60 parameters and a seed.
2. Plates and warped noise, craters or dunes at 1024 faces.
3. Erosion with face-edge exchange.
4. Upsample with flow-guided detail.
5. Climate: temperature, moisture, ice, vegetation.
6. Clouds: curl-advected flow with storm stamps.
7. Write cubemaps, atmosphere lookup tables and a hash manifest.

| Map set | Contents | Memory |
|---|---|---|
| Hero near | 4096 albedo+mask (BC7), 4096 normal (BC5), 2048 cloud | 302 MB |
| Library near | 2048 data + normal, second data cube for mixing, cloud | 134 MB |
| Far | 512 data + normal | 4 MB |

4096 faces give 2.4 km per texel on an Earth-size world. At 0.3 radii a 1080p pixel covers 2.0 km, so this nearly matches [C]. Below 0.3 radii, tiling detail normals and height noise take over.

Generated worlds mix **12 library terrains** by rotation, blend, sea level and a 256×256 climate colour table. No unique bake is needed.

Cubemaps are fully resident in 5.9 [M], so the near set loads only for the current or targeted world. It loads one layer at a time during cruise, then cross-fades.

**Shading (unlit):** sun diffuse with soft terminator, relief, two cloud layers with offset shadow, ocean glint, city lights, lava glow, ring and moon shadows, planetshine. Atmosphere: 12-16 jittered steps with 256×64 transmittance and 32×32 multi-scatter tables, as haze on the disc plus a limb shell. Distant worlds use 4-6 steps. Write it from the 2020 paper, not engine files.

**Light:** sun = 128,000 lux × luminosity / AU². Dorvi's hero world at 2.2 AU gets about 134,000 lux. Keep hero sites within 40,000-160,000 lux, with authored exceptions for dark systems.

**Rings:** 4096-sample profile, two-way shadows, and ice chunks within 20 km in the skim site.

## 7. Budgets

| GPU, 720p internal | ms [E] |
|---|---|
| Near planet, clouds, atmosphere | 1.0 |
| Far bodies, rings, sky, stars | 0.4 |
| **Normal total** (profile allows 1.5) | **1.4** |
| Asteroid site, extra | 1.5-2.5 |
| Nebula volume or black hole, extra | 2-4 |

Only one "extra" per site.

| Video memory per system | MB |
|---|---|
| Sky | 34 |
| Near hero world | 302 |
| Up to 12 far bodies | 50 |
| Detail maps and tables | 50 |
| Site kit | 300 |
| **Total** | **about 740** |

Planet maps are non-streamed. Raise the performance report's non-streamed line from 350 to 650 MB and cut the texture pool from 1,400 to 1,100 MB. Never hold two near worlds except during a cross-fade to a 134 MB set.

**Disk:** heroes 2.4 GB, library 0.8, clouds 0.2, skies 0.4: about 3.8 GB. Commit recipes, tools and hashes only. Distribute baked files with release downloads.

## 8. Streaming

- One persistent level holds the ship, celestial renderer and travel director. Each site is a streamed level placed in its frame.
- Load a site when it is the cruise target and arrival is under 20 s. Unload it at 100 km, or once cruise begins.
- Each system is a data asset with soft references.
- Saves store seed, generator version, system, frame, local state, simulation time and changes.

## 9. Landings

- **v1.0:** orbit only. Gas-giant cloud-top skimming, if it comes, is a normal site with a cloud deck.
- **After v1.0:** one airless moon, 4 × 4 km terrain, landing by autopilot descent of about 60 s. Start only if everything earlier holds 60 fps.
- **Later:** up to five hand-built sites.
- **Not promised:** walking anywhere on any planet.

## 10. Code changes

**SpacewarCore, keep:** `DeterministicRng`, `CoreTypes`, `SectorGenerator`, the strong coordinate types in `Coordinates.h`, and the delta-save design.

**Change**
- `Coordinates.h`: delete `ScaleModel::OrbitalGameplayPreview`. `OriginShiftFrame` is no longer used for rendering.
- `UniverseGenerator`: version 2. Mass-based radii, Kepler moon periods, orbiting companions, rarer giant stars, reserved home ID. Move `EvaluatePlanetPositionMeters` into the ephemeris, add velocity, and iterate to tolerance instead of four fixed steps.
- `FlightSimulation`: position becomes site-local; replace the hard `sphereOfInfluenceMeters` cutoff with difference gravity.
- `UniverseTypes.h`: add recipe and site lists.
- `Persistence`: format 2 with frame ID and time.
- `StreamingSystem`: map data only. Remove the unused level classifiers.
- `ExpansionSystems`: split it and remove `MultiGalaxyCatalog`. Keep the biome survey for probes.

**Add:** `ReferenceFrames`, `Ephemeris`, `CruiseModel`, `SiteSolver`, `AuthoredSystems`, `PlanetRecipe`.

**Unreal:** replace `SpacewarStarSystemActor` and `SpacewarStarfieldComponent` with `ASpacewarCelestialRenderer`. Split `SpacewarTransitController` into `USpacewarTravelDirector` and a map data service, keeping its worker and cancellation code. Add `USpacewarSiteStreamer` and `USpacewarSystemDefinition`. Delete the `AtmosphericScattering` and `ProceduralPlanetSurface` shaders.

## 11. Acceptance tests

1. Throttle for 10 s: actor movement equals simulated movement within 1%.
2. Idle beside a station for 10 min with assist on: drift under 1 m.
3. Cruise times within 10% of the table, never entering a planet.
4. 20 consecutive jumps: memory returns to within 50 MB, no frame over 50 ms outside the tunnel.
5. Near/far planet swap is invisible in a side-by-side still.
6. Hero orbit still, shown unlabelled: the owner says it could be a real photograph.
7. The old golden digest (`Tests/TestExpansion.cpp:52`) is replaced deliberately with version 2.

## Risks
- The planet look is unproven. Nobody has rendered one yet, so every millisecond figure is an estimate. Build the single hero-orbit scene and profile it before anything else here.
- Baked procedural terrain can look like noise. If two attempts at the first ocean world fail the owner's check, remix NASA or USGS public elevation and cloud data, credited and with terms checked per file.
- True-scale bodies up to 1,000,000 km away in Unreal are allowed by the engine limit but untested here for jitter, motion vectors and upscaler ghosting. Fallback: switch to scaled proxies at a shorter distance.
- Cubemaps do not stream, so a large near-planet load can cause a visible hitch. Mitigation is layer-by-layer loading during cruise. If that fails, convert hero worlds to virtual textures.
- The plan needs the performance report's texture pool cut from 1,400 to 1,100 MB. That takes space from ship and interior textures, so the ship designer must agree.
- 52 generated systems may feel repetitive, as happens in most procedural space games. Review every contact sheet and ship fewer systems if the variety is not there.
- Each authored system still needs a hero world, a sky and one or two unique landmark models. Eight is the upper limit for this team; four or five good ones would be an honest release.
- Cruise at 300 times light speed and a pulsar moved to another system contradict the current story bible. It must be edited, or the text and game will disagree.
- The fly-in nebula uses an engine feature Epic still marks experimental, and the black hole needs its own shader pass. Both come last and can be cut without harming the rest.
- Importing six-face cubemaps written by Python into Unreal is assumed to work and was not tested. The fallback is a small editor-side C++ importer.
- Changing generation to version 2 breaks the current golden digest and any old saves. This is harmless now, because no saves can be loaded, but costly if delayed.