# Space War rebuild plan

> ## Decisions that override the text below
>
> These came from the project owner after the first draft. Where the sections below disagree, this box wins until they are rewritten.
>
> 1. **The ship is a sleek starship, not an industrial truss.** Jet-like energy, blended wings, a framed canopy and large engines. The "Keelback", "Gill Collar" and "Lighthouse" shapes are dropped. Model source: `Tools/art/hero.py`.
> 2. **The ship is heavily armed.** Two heavy nose cannons, six wing-edge laser blasters, twin-barrel turrets above and below, and missile bays. Each gun has a real position on the hull.
> 3. **Rooms and hull are designed together.** Distinct areas such as flight deck, armoury, engineering, quarters, medical and cargo, joined by a walking loop. Every room must fit inside the outside shape. See `docs/design/SHIP.md`.
> 4. **Star stations are part of the game.** Giant docking ports and checkpoints with walkable districts, other ships and a real maintenance bay. See `docs/design/STATIONS.md`.
> 5. **Many star systems remain the destination**, opened in stages.
> 6. **Every sky comes from a seed.** The engine paints a new night sky for each star system from its seed, the same every visit. This replaces the eight fixed skies.
> 7. **No floating text.** Information appears on real screens and instruments.
> 8. **Planets are real places, not backdrops.** Full size, with no landing for now.
> 9. **An empty pilot seat is safe.** The ship holds itself still while you walk around, and nobody new attacks.

## Progress

| Step | State on 2 January 2027 |
| --- | --- |
| **M0** Clean start, art proof | Done |
| **M1** Flight, gravity, fights, rooms | Playable. True scale, Plumb gravity, full keyboard and gamepad controls with vibration, asteroids that drift, spin and break, crashes by real mass, four weapons plus automatic turrets, raiders with shields and missiles, ships that break into real sections, a cruise drive, and all 15 rooms walkable. Calm, Normal and Hard. A jump drive to endless seeded star systems. **Still open:** the test with outside players. |
| **M2** First real picture | Working: seeded sky and a full-size ocean world, 12,000 km across, with air, clouds, city lights and rings, and five other kinds: red gardens, rust deserts, ice worlds, gas giants and moons. You can fly to each, go around it and dive into it. **Still open:** owner approval. |
| **M3** Real ship | Exterior and rooms are in the game. **Still open:** moving turrets, landing gear, opening doors, hull openings that match the windows. |

More than 60 original sounds and three pieces of quiet music are in, made from maths and not yet checked by ear. The game continues in the star system you were last in. Not started: voices, full saving, star stations, missions. See [PLAYING.md](PLAYING.md) for the controls.

## Measured on the target PC (RTX 4050 Laptop, 6 GB, native 1920 x 1080)

| Scene | GPU time | Graphics memory |
| --- | --- | --- |
| Old prototype, outside, top settings | 5.5 ms | 2.1 GB |
| Old prototype, cockpit, top settings | 7.2 ms | 2.1 GB |
| New hull sample, Nanite | 5.7 ms | 3.1 GB |
| New cockpit, Nanite | 9.2 ms | 3.2 GB |
| New ship, 880,000 triangles, Nanite | 6.7 ms | 3.1 GB |
| Full-size planet filling the view (planet only) | 2.1 to 3.2 ms | |

The budget for 60 frames per second is 16.7 ms in total. These runs used the editor build, balanced power mode and mains power. In the old prototype the slow part was game code, about 10 ms per frame, not the graphics card.


**[C]** = calculated. **[S]** = read in engine source. **[T]** = tested in Python. Costs in ms or MB are estimates until measured. Other numbers are starting values to tune.

## 1. Pillars

1. **Everything falls.** You, enemies, shots and wrecks obey the same gravity.
2. **The ship is home.** Big, walkable, breakable, and the place you spend travel time.
3. **Every star system changes the rules.** Different gravity, light and danger, not just new colours.
4. **No floating words.** The ship shows it, sounds it or does it.
5. **One finished place before many rough ones.** Code supports many systems from the start; art spreads only after approval.

**Loop, 20-30 minutes per system:** read the gravity, fall to the site, take the prize, mend the ship on foot, follow the new route.

## 2. The ship: MV Kestrel-7

| Item | Value |
|---|---|
| Length / hull width / hull height | 104 / 16 / 11 m |
| Width across radiators | about 41 m [C] |
| Decks / walkable space | 2 / about 1,100 m² with tunnels |
| Mass / main thrust | 1,900 t / 66.5 MN, boost 114 MN [C] |
| Jog | 4.5 m/s |
| Helm to drive panel | 61 m, 13.6 s [C] |
| Full two-deck loop | 133 m, 30 s [C] |

**Shape (default, "Keelback"):** armoured front hull, open truss with four tanks, four glowing radiators in an X, rear engine block with four bells. The owner compares it with Gill Collar and Lighthouse in plain grey first.

```
NOSE                                                        STERN
DECK A  [1 Flight]-[2 Chart]-[3 Commons]-[8 Hold gallery]=SPINE=[10 Drive]-[Reactor]
            |hatch    |stair    |[4 Cabins]    |stair               |stair
DECK B  [5 Avionics/Magazine]-[Corridor]-[8 Hold floor]==KEEL==[9 Workshop]-[Reactor floor]
                            [6 Garden] [7 Suits/Airlock]
```

| # | Area | Size m | What you do | Finished |
|---|---|---|---|---|
| 1 | Flight Deck | 7 x 8 | Fly, fight | M3 |
| - | Spine Tunnel | 20 x 2.4 | See outside, work breakers | M3 |
| 2 | Chart Room | 8 x 10 | Physical gravity and star map | M4 |
| 3 | Commons | 12 x 7 | Crew life, finds on display, big window | M4 |
| 4 | Cabins | 12 x 5 | Wake, save (one cabin first) | M4 |
| 10 | Drive Control + Reactor Hall | 8 x 12 + 12 x 12 | Restart, reroute, isolate | Drive M4, Reactor M5 |
| 8 | Hold | 12 x 12 | Salvage, crates | Gallery M4, rest M5 |
| 9 | Workshop | 8 x 12 | Fit modules | M5 |
| 5 | Avionics/Magazine | 12 x 8 | Power, ammunition | M5 |
| 7 | Suits/Airlock | 12 x 5 | Hull repair | M5 |
| 6 | Garden | 12 x 5 | Air and water | M6 |

All ten exist as plain walkable shapes in M1. In the M4 release, unfinished areas are sealed doors with a lamp.

Walls are 0.3 m thick, rooms 2.7 m high. Each room has one landmark and accent colour instead of labels. Every ship fault has one physical location.

## 3. Universe and travel

**The Near Lattice:** 60 light-years across its radius, 60 systems: 7 hand-made, 53 generated. The black-hole **Rift** lies beyond as the eighth hand-made place.

| Hand-made place | Its rule | When |
|---|---|---|
| Dorvi-293: orange star, white dwarf, ringed ocean world | One Plumb | M4 |
| Ishkar: gas giant | Twin Plumbs circling every 117 s [C] | M5 |
| Oruvane: young, half-molten world | Dense debris as cover | M5 |
| Tessavane: red dwarf | Hide from flares | M6 |
| Cael Morrow: pulsar | Hide from a beam every 20 s | M6 |
| Pelagia Deep: nebula | Almost blind; hunt by sound | M6 |
| Noctis Vey: brown dwarf | A Plumb crosses every 4 min | M6 |
| The Rift: black hole | Story ending | M6 |

Generated systems combine 5 star types, 10 world types, 8 skies and 12 site layouts with these rules. The owner rejects dull ones from picture sheets. If only 25 are good, ship 25.

**Main site, Dorvi-293 [C]:** planet radius 7,574 km. The Plumb orbits at 14,000 km from its centre, so the planet spans 65° of view. Rings start at 16,500 km, clear of that orbit. Sun disc 0.73° wide, 134,000 lux.

| Travel | Value |
|---|---|
| Thrust / side thrust / boost | 35 / 18 / 60 m/s² for 4 s |
| 90° turn | 3.0 s [C] |
| Assist speed limit | 1,200 m/s; 350 within 2 km of stations or while matching |
| Site spacing | 15-40 km; 18 km takes 45 s, 40 km takes 68 s [C] |
| Cruise | Up to 300 times light speed |
| Cruise time, including 7 s start and stop | Moon 38 s, 1 AU 68 s, 30 AU 118 s [C] |
| Jump | Up to 30 light-years, about 24 s, hides loading |

Hands off means **coast**, never brake. You can leave the helm and walk during cruise and jumps.

## 4. Signature: falling well

A **Plumb** is a tiny, enormously heavy piece of invented matter. It is not called a black hole, and its light-bending is openly artistic.

| Distance | Pull [C] | Meaning |
|---|---|---|
| 19 km | 1 m/s² | Cruise allowed beyond here |
| 10 km | 3.6 | Safe |
| 4 km | 22.5 | Main fight |
| 3.2 km | 35 | **Red line:** engines cannot hold |
| 1.5 km | 160 | Hull damage |
| 0.6 km | 1,000 | Ship lost |

- **Drift line:** one curve of light shows your next 20 seconds.
- **Slingshot:** burning at the closest point gives far more speed than burning far away.
- **Curved shots:** at 4 km, a shot drops about 18 m over 1 km [C]. The aim mark corrects for it.
- **Combat:** a heavy gunship, not a fighter. Range 500-1,500 m, two enemies at most in M4. Guns aim within 45° of the nose. Enemy shots fly at 500 m/s.
- **The Fling:** a hit kills the drive 4 km out while climbing at 330 m/s, drifting 40 m/s sideways. You peak near 10 km, then fall. The ship is lost at about 115 s; the last restart that saves it is about 108 s [C]. Design deadline: **100 s**. Walk 14, repair 40, return 14, seat 4: 72 s, leaving 28 s. Windows show the danger; no timer.
- **Sound:** the hull's note rises with gravity.

## 5. Look targets

*A working ship, photographed.* One hard sun, one huge planet, deep but readable shadow, few colours.

- Exposure: outside EV 15, cockpit 14, rooms 9. Fill light comes only from the planet.
- Glow has meaning: blue-white drive, orange heat, pale gold own shots, magenta-red hostile.
- Hull: bone ceramic tiles, graphite nose, bare metal tanks, small ochre marks. 40% of each surface stays quiet.
- Sky: our own galaxy render [T], 8 regional versions, about 16,000 stars. No Gaia data.
- Engine flame, gas puffs, impacts and debris each represent something real. Zero throttle means no flame.

| Orbit picture (brightness 0-255) | Banner | Old game | Pass |
|---|---|---|---|
| Pixels below 12 | 11% | 69% | 10-35% |
| Median | 45 | 2 | 25-60 |

**Hard limits:** 60 fps at 1080p output from 720p internal, GPU under 14.3 ms, memory under 4.3 GB, measured in a packaged build.

| Estimated GPU ms | Orbit | Cockpit fight | Rooms |
|---|---|---|---|
| With chosen lighting | 10.2 | 12.5 | 12.1 or less |

Planned memory is 3.9 GB including Lumen: 1,300 MB streamed textures (ship about 510), 450 MB non-streamed (sky and planets).

**Rule:** two failed rounds on one asset means change the approach, not add detail.

## 6. Architecture

Three modules, one direction: **SpacewarCore** (rules, no Unreal) → **SpacewarRendering** (space, sky, planets) → **Spacewar** (game).

**The frame rule.** Core calculates in true metres inside a frame orbiting the nearest planet, at 60 steps per second. One class, `USpacewarSimBridge`, places everything around a ship fixed at the Unreal origin. Nothing else may move outside objects.

Requirements:
- The sky dome is a movable mesh that physically rotates, scaled up. Unreal ignores movements below a tiny threshold and treats them as still [S], which would smear the sky.
- Set per-object motion-blur size to 0, or small objects lose motion data [S].
- Build sites from a few dozen grouped meshes, not thousands of separate objects.
- Check hits in Core with simple shapes swept along their path.

| | Files |
|---|---|
| **Keep** | `DeterministicRng`, `CoreTypes`, `SectorGenerator`, coordinate types, Kepler solver, `ShipSystems`, damage and shield maths, delta-save design, test harness |
| **Change** | `UniverseGenerator` (version 2), `FlightSimulation` (new assist, difference gravity), `CombatSystem` (new AI), `Persistence` (format 2, loading), `InteriorSystem` (10 areas), `TransitController` (split; keep worker code), `ExpansionSystems` (split) |
| **Add to Core** | `ReferenceFrames`, `Ephemeris`, `PlumbField`, `CruiseModel`, `SiteSolver`, `PlanetRecipe` |
| **Add to Unreal** | `SimBridge`, `CelestialRenderer`, `TravelDirector`, `SiteStreamer`, `SystemDefinition`, small ship, camera, weapon and repair components, UMG screens |
| **Rewrite** | `ShipPawn`, `FlightComponent`, `CombatComponent`, enemy, projectile and station actors |
| **Delete once replaced** | `HullAssembler`, `InteriorActor`, `HUD` and its three canvas renderers, `StarSystemActor`, `StarfieldComponent`, old planet and atmosphere shaders, `MultiGalaxyCatalog` |

Commit recipes, scripts and hashes. Keep about 3 GB of baked planet and sky files, and Blender sources, outside git. Write shaders from published papers, not engine files.

## 7. Milestones

| | Build | Pass | Fail |
|---|---|---|---|
| **M0 Clean start, art proof** | Personal data removed; real timings; one 4 m hull panel and one console | Owner says the picture looks like a modern game | After two tries, discuss buying a pack (private, never in the public repo) |
| **M1 Feel, in grey** | Full 10-area ship, flight, Plumb, one enemy, death and restart, rough cruise and jump to a second system | 3 of 5 new players choose to replay; walking is steady while the ship rolls; movement matches simulation within 1% | Change the design, not the art |
| **M2 First real picture** | Dorvi sky, suns, planet, rings; second world from data alone | Owner accepts the orbit still beside a real photo; planet and sky under 2.4 ms | Try Unreal's built-in atmosphere or public NASA maps |
| **M3 Real ship** | Exterior, Flight Deck, Spine, flame and gas effects | Recognisable as a 64-pixel silhouette; owner approves each stage; screens readable | Simplify shape or buy a pack |
| **M4 "Plumb Line"** | 20-minute game: full route, wreck, skiffs, Fling, choice, sound, save and continue | A stranger finishes in 15-25 min unaided; no floating words; 60 fps | Cut content, never the gate |
| **M5 Galaxy opens** | Polished cruise and jump, Ishkar, Oruvane, Deck B, modules, one station | Each system needs a different tactic; 20 jumps in a row return memory to within 50 MB | Ship two systems |
| **M6 Near Lattice, 1.0** | Remaining authored places, approved generated systems, Garden, ending | Testers tell systems apart from unlabelled stills; save works across all | Ship fewer, better systems |

**After 1.0:** one 4 x 4 km airless moon landing. Seamless No Man's Sky-style planets are not promised.

## 8. First 15 tasks

Run Unreal, Blender and large builds one at a time; the PC has 16 GB RAM.

1. Confirm personal data is gone from files and history; tag the old version; split code and art licences.
2. Record baseline GPU time and memory in a packaged build, on mains power.
3. Write four failing tests: movement matches simulation; ship reaches station; save and reload; idle player survives a minute.
4. Build the lighting test scene: grey card, chrome ball, one sun, fixed cameras, pixel script.
5. Make the shared material set, one hull panel and one console. **Owner decision (M0).**
6. Core: reference frames, moving planets, Plumb gravity, tests.
7. Core: new flight assist, fixed step, one state object per ship.
8. `SimBridge` with a grey ship at the origin; test roll at 10°/s and turn at 45°/s for jitter and smearing.
9. Grey-box all 10 areas, doors, stairs and loop; time the 61 m walk.
10. Compare baked light and Lumen in one grey room and cockpit; record cost and leaks.
11. Grey Plumb arena: drift line, aim mark, slingshot, one skiff, death, restart.
12. Grey Fling scene, save and load, then rough cruise and jump. **Player test (M1).**
13. Copy the sky prototype into `Tools/`; produce the first sky, stars and suns in Unreal.
14. Bake and render the Dorvi planet and rings; compare atmospheres. **Owner decision (M2).**
15. Three grey ship silhouettes from fixed angles. **Owner picks; detailed modelling starts.**

Update the story file during task 6: Dorvi is no longer a pulsar, Lattice travel exceeds light speed, and extra galaxies are removed.

**Needed from the owner:** approval of pictures at each gate, 3-5 people to play-test, and whether the game might ever be sold.

## Risks
- Ship and cockpit art is the largest unknown. No test panel exists yet, and the plan depends on task 5 passing. If it fails twice, a paid pack or a simpler ship is needed.
- Keeping the ship fixed while the world turns is untested here. Sky smearing, wrong particle trails and redrawn sun shadows are the likely faults. Task 8 tests this before any art. The fallback is a moving ship with a still collision copy.
- Every frame-time figure is an estimate. Cockpit combat has only about 1.8 ms of room, and the Plumb's distortion and debris are not itemised separately.
- Baked room lighting was not tested. Lightmap build time on 16 GB RAM, how emergency lighting looks, and how it mixes with live shadows are all unknown.
- The gravity numbers come from simple point-mass calculations. They show that orbits and timings work, not that they are fun. Only the M1 player test can show that.
- The falling-ship scene assumes the player thrusts in a sensible direction after the restart. A late or wrong burn still loses the ship, so the drift line must make the right direction obvious.
- The 1,200 m/s limit, 45 deg/s turn and 500 m/s enemy shots are my compromises between designs. Expect to retune all three in the grey-box.
- The sky-dome planets have no real depth. Ships passing behind them need separate handling, fast planet growth during cruise may blur, and landings will need a second planet renderer.
- About 410 m2 of finished interior plus the exterior before the first release is a lot for one owner and an AI agent. If it slips, start the game on the Flight Deck and drop the cabin and Commons from M4.
- Generated systems may feel repetitive. Fewer approved systems is the honest outcome, so 60 is a ceiling, not a promise.
- The laptop screen is 16:10 at 2560x1600. A 1080p picture will look slightly soft or stretched, so 1920x1200 output should also be tested. It costs about 11% more pixels.
- Another game, Periapsis: Eclipse, already advertises orbital combat with gravity-affected shots. The walkable ship and the falling-repair scenes must carry the difference. The title Plumb Line has had no proper trademark check.
- The owner may expect No Man's Sky-style landings. This plan does not include them, and he should be told that clearly before work starts.
- My calculation script (Tools/sky/td.py) and the sky prototype (Tools/sky/sky4.py) are in a temporary folder. Copy them into the project before cleanup removes them.
