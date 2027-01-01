> **Update:** the sky is no longer a fixed set of eight images. The game paints each system's sky on the graphics card from that system's seed (`Tools/sky/SeededSky.hlsl`). Four test seeds took 5.6 to 7.2 seconds each on the target PC, so the work hides inside a jump.

# look

The target is a used, working spacecraft photographed by a real camera: one hard sun, one huge planet, deep but readable shadow, a galaxy band you can see, and very few colours.

**What I tested**
- I prototyped the sky recipe in Python with no survey data. It gives a believable galaxy band with dust lanes, and two different skies from two seeds and viewpoints.
- It took 31 s for the galaxy and 6 s for the nebula at 2048x1024 on 4 CPU threads. By scaling, a shipping-size sky should take about 10 minutes.
- Result image: Tools/sky/d.png
- Script: Tools/sky/sky4.py (temp folder, so copy it out to keep it)

**What I found**
- At the recommended daylight exposure (EV100 15), Unreal's cached lighting clips unless one setting is raised from 4 to 8. I confirmed this in the 5.9 source.
- The concept banner has 11% near-black pixels. The current game screenshot has 69%. That gives a measurable target.

**What is not tested**
- I launched neither Unreal nor Blender. All GPU times, memory figures, planet bakes, effects and in-engine looks are hypotheses.

**Honest ceiling:** the sky, planets and lighting can look close to photographic. The ship and cockpit up close are the weak point, and depend on the one-panel art test passing.

## Decisions
- **Render our own galaxy and nebula skies offline in Python, bake 8 regional cubemaps, and vary each star system by rotation, tint, nebula strength and star seed.** — The prototype works, needs no Gaia data, is fully owned and can be committed. Eight BC6H cubemaps at 2048 px faces total about 256 MB, with only one or two loaded at once.
- **Keep stars out of the cubemap. Draw them as about 16,000 camera-facing quads in one mesh.** — A 2048 px face gives about 18 pixels per degree at its centre, while a 60 degree view at 1080p needs about 29, so baked stars would blur. My first prototype with 48,000 bright stars looked like snow.
- **Use real light units: sun at 128,000 lux, manual EV100 15 outside, 14 in the cockpit and 9 in interior rooms. Turn on the extended luminance range and set r.EyeAdaptation.CachedLightingPreExposure=8.** — By calculation an 18% grey card lands at 0.22 and bone hull paint (albedo 0.50) at 0.62. Engine source says the default of 4 covers only up to about EV 12, so Lumen and sky capture would clip.
- **Drive star and galaxy brightness from exposure, not real units, with a rule that dims them when a sunlit planet fills the view.** — Real stars would be invisible at daylight exposure. This is a deliberate film-style cheat and keeps the sky stable when exposure changes.
- **Draw sun, planets, atmospheres and rings in one unlit sky-dome shader using exact ray-sphere maths. Use the built-in SkyAtmosphere as the reference image and fallback.** — The vision needs several worlds in view, and the engine renders only one atmosphere. Exact spheres also give a perfect limb with no facets or sorting problems.
- **Light the ship's shadow side with planetshine through a real-time captured sky light, not a fixed blue ambient.** — At 400 km over a 0.3-albedo world, planetshine is up to about 34,000 lux by calculation. It gives correct direction and colour and replaces the false cyan fill.
- **Use no Lumen outside. Use Lumen only in the interior, with the interior kept still in its own ship-fixed space.** — Outside there is one sun and one planet, so bounce light adds little. Inside it matters, and a non-moving interior should avoid lighting lag. Both need testing.
- **Limit glowing colours: blue-white for drives, orange only for heat, pale gold for own shots, magenta-red for hostile shots.** — Current screenshots have permanent amber and cyan glow with no meaning. Each glow should tell the player one thing.
- **Build engine plumes as ray-marched volume meshes, not particles, and use Niagara lightweight emitters for simple sparks and dust.** — One mesh per nozzle has predictable cost, scales to zero with throttle and looks right from every angle. Particle plumes cause heavy overdraw.
- **Accept or reject assets with fixed cameras and scripted pixel measurements, followed by the owner's yes or no.** — Earlier tests passed without reading a single pixel. Numbers catch regressions, but only a person can judge whether it looks good.

# Visual target and pipeline

Status labels: **[T]** tested here in Python, **[S]** checked in UE 5.9 source, **[C]** calculated, **[H]** hypothesis to measure. Unlabelled values are art choices.

## 1. Art direction: "a working ship, photographed"

Reference: `assets/banner.png`. Copy its value structure, not its exact ship.

**Five rules**
1. One key light (the star), plus planetshine. No unexplained fill.
2. One dominant subject per frame. In orbit, the planet covers 30-60% of the frame.
3. Every glow means something. No decorative light strips.
4. Three sizes of detail: silhouette, panels, fasteners. Keep 40% of each hull surface quiet.
5. No floating text in the world. Labels are decals or screens.

| Role | sRGB | Use |
|---|---|---|
| Bone paint | #C2BBAD | 55% of player hull |
| Graphite | #3A3D40 | 25%, structure and nose |
| Bare metal | #8E8B85 | 15%, tanks, trusses |
| Ochre marking | #B9792B | 5%, hazard and ID marks |
| Drive | blue-white, about 9,000 K | thrust only |
| Heat | #FF6A1E | radiators, hot nozzles |
| Own shots | #FFD9A0 | player ordnance |
| Hostile | #FF2E4A | enemy shots and drives |
| UI and screens | #BFE3DC | cockpit text |

**Materials**
- Base-colour albedo stays within 0.03-0.80. Metallic is 0 or 1, except in wear blends.
- Roughness: paint 0.45-0.70, bare metal 0.25-0.50, rubber 0.80. Variation within one panel is at least 0.08.
- Density: 512 px/m on hulls, 1,024 px/m in rooms, 2,048 px/m on the cockpit console.
- Shared set: 5 CC0 tiling metals and paints (2K), one 4K trim sheet, one 4K decal atlas. One master material.
- Bevels: 8-20 mm on hull plates, 1-3 mm on console parts. Import with normals kept.

**Wear**
- Chips only on convex edges and around hatches, covering at most 8% of paint.
- Soot within two nozzle diameters of thrusters. Micrometeorite pits on forward faces.
- Panel-to-panel tint varies by ±4%.
- No rust and no rain streaks, because there is no weather.

## 2. Light, exposure, lenses

**Settings**
- Enable `r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange`.
- Set `r.EyeAdaptation.CachedLightingPreExposure=8`. The default of 4 covers only to about EV 12 **[S]**.
- Use manual exposure with 1.5 s blends between zones.

| Zone | EV100 | Lighting |
|---|---|---|
| Exterior | 15 | Sun 128,000 lux, source angle 0.53° |
| Cockpit | 14 | Same sun. Panel lights set by result: shadowed grey card at 0.03-0.06 |
| Ship rooms | 9 | 300-800 lux practicals, Lumen |

- At EV 15, a sun-facing 18% grey card renders at 0.22 scene-linear, and albedo 0.50 at 0.62 **[C]**.
- For other stars, change sun lux and EV together so image brightness stays constant. Star colour tints the light at half strength.
- Room windows use dark glass (about 1/32 transmission) that blocks the real sun. A local 4,000 lux spot makes the light shaft.
- Planetshine comes from a real-time captured sky light that sees the planet. Exclude the sun disc from it with the reflection-capture switch.
- CPU code dims and reddens the sun when the ship enters a planet's shadow.

**Cameras (horizontal FOV)**

| View | FOV |
|---|---|
| Chase | 60°, +6° under boost |
| Cockpit | 75° |
| On foot | 80° |
| Beauty and photo | 54° and 24° |

Gameplay has no depth of field. Chase framing puts the ship at 25-35% of frame width, below centre.

## 3. Sky

**Recipe [T]:** prototype at `Tools/sky/sky4.py`. Copy it to `Tools/art/` when work starts. It needs only numpy, numba, OpenCV and imageio.

1. **Galaxy model, in kpc.** Old disc: scale length 2.9, height 0.24. Bulge: 0.62. Young stars: height 0.10, on four logarithmic arms. Observer at radius 4-12, height within ±0.25.
2. **Dust.** Ridged noise, 8 octaves within 2.5 kpc and 6 beyond, gain 0.62, domain-warped, threshold 0.33. Keep the noise nearly isotropic: my 3.4:1 stretch produced ugly streaks.
3. **March.** 190 log-spaced steps from 0.03 to 26 kpc with jitter. Extinction ratio R:G:B is 0.75:1.00:1.32, which reddens dust edges.
4. **Nebulae.** 0-3 per sky. 110 steps, 9-octave warped density, lit by three embedded stars. Red outer gas, paler core. Warp the envelope, or it reads as a ball.
5. **Shape.** Subtract the 3rd-percentile floor, normalise to the 99.5th percentile, apply power 1.25.
6. **Export.** 8192x4096 `.hdr`, rendered in strips to limit RAM, imported as a 2048-face BC6H cubemap (32 MB **[C]**).

**Time:** 31 s plus 6 s at 2048x1024 on 4 threads **[T]**. About 10 minutes at 8192x4096, by scaling.

**Still to improve:** nebula edges at close crop, and grain in dense dust. Use Blender Cycles only for a hero nebula if the Python result falls short.

**Stars**
- About 16,000 quads down to magnitude 7, count N = 9,000 x 10^(0.49(m-6.5)). That gives about 56 brighter than magnitude 2 **[C]**.
- Temperature 3,000-20,000 K, denser near the band.
- Minimum size 1.5 internal pixels with energy conserved. No twinkle.
- Only the brightest 20 get a small glare.

**Brightness rule**
- Sky output is multiplied by `EyeAdaptationInverse` **[S]** and a SkyGain value.
- At SkyGain 1, the galaxy's 99.5th percentile is 0.13 scene-linear.
- SkyGain falls to 0.35 as sunlit planet coverage reaches 40%, over 2 s.

**Per-system variation**
- Bake 8 regional skies. Neighbouring systems share one, which gives regions an identity.
- Each system adds its own rotation, ±10% tint, nebula gain 0.3-1.2 and star seed.
- During a jump two skies are loaded (64 MB).

## 4. Sun

- Real disc luminance is 1.9e9 nits, about 58,000 after EV 15 exposure, just under the half-float limit of 65,504 **[C]**. Clamp at 60,000.
- Disc spans about 15 px at 1080p and 60° FOV. Add limb darkening and a corona visible only when the disc is covered.
- Use convolution bloom with our own aperture kernel (6 blades, slight dirt). Cap the prefilter so glare falls to 10% of white within 4°.
- At most two lens ghosts, each under 3% intensity.

## 5. Planets

**Rendering**
- One unlit sky-dome shader (`bIsSky`) draws, back to front: sky, sun, up to three bodies, rings. Stars apply the same ray-sphere test.
- Pass altitude h from double-precision C++, and use (2R+h)h instead of subtracting large squares. This keeps the limb clean at true scale.
- Code hides any ship or station that passes behind a planet.
- Atmosphere: written from Hillaire's published 2020 paper, not engine code. Small lookup tables, 16 steps for the near world, 6 for far ones, none below 8 px.
- First, render the same view with SkyAtmosphere. Keep the built-in version if it matches and its handover between worlds is invisible.

**Surface library [H]**
- Bake 12 "donor" worlds (start with 4): cube faces at 2048 px for height/normal, colour index and clouds. About 90 MB each.
- At runtime, a seed picks donor, rotation, colour ramp, sea level, ice line and cloud set.
- Rock: plates, ridged noise, erosion, craters with count proportional to D^-2. Gas giants: dye advected by banded jets and vortices for about 400 steps.
- Three hero worlds get 4096 px faces as virtual textures.
- Add tiling detail normals, offset cloud shadows, sea glint and sparse city lights.

**Rings:** 4096-sample radial profile, planet shadow on rings, ring shadow on planet, brighter when backlit. Real chunks only within 2 km.

## 6. VFX

Use lightweight (stateless) Niagara emitters **[S]** for fire-and-forget effects, and GPU emitters only for collision or large counts. Draw smoke and plumes at half resolution. Pool every system.

| Effect | Approach | Limit | ms [H] |
|---|---|---|---|
| Main engine | Ray-marched volume mesh, heat-driven nozzle glow | 1 mesh per nozzle, 12 steps | 0.4 |
| RCS | Short gas-cone puff, 0.12 s, with one light | 8 live | 0.1 |
| Slug | Streak mesh, muzzle flash, casing | 64 live | 0.2 |
| Laser | Thin beam, bright only at dust and hit point | 4 live | 0.1 |
| Hull impact | 40 sparks, 6 chips, cooling decal | 10 live | 0.3 |
| Shield | Hit-only ripple shell, 0.35 s, violet-blue | 4 hits | 0.2 |
| Explosion | Flash, core flipbook, 20 mesh pieces, 300 sparks, gas shell | 2 live | 1.2 peak |
| Motion dust | Camera-wrapped box, streak by velocity | 1,500 | 0.15 |
| Venting and damage | Ribbon gas, arcs | 4 | 0.3 |
| Jump | See below | 1 | 1.6 |

- **Explosions in vacuum:** debris flies straight and keeps the ship's velocity. The gas shell expands and fades within 1.5 s. No rising smoke and no flat shockwave ring.
- **Throttle zero means no plume.** Radiator colour follows real heat.
- **Jump:** 1.5 s charge (radiators heat, stars bend into a ring), 0.4 s collapse, 5-8 s corridor that hides loading, then flash and arrival with the planet already framed.
- Textures: 4 flipbooks (2K, 8x8) simulated in Blender, about 60 MB total.
- Effects ease in and out. A photosensitivity option caps flashes at three per second.

## 7. Post process

- Engine filmic curve, no LUT until the lighting passes its test.
- Saturation 0.95. Vignette 0.2. Grain 0.1. Chromatic aberration 0.
- Local exposure: highlight contrast 0.8, shadow contrast 0.85, in the cockpit only.
- Camera motion blur 0.2, maximum 2% of the screen. Object blur on.
- TSR from 66.7%. Check star stability first. If stars shimmer, draw them after TSR.

## 8. Budgets [H]

60 fps, 720p internal to 1080p, GPU limit 14.3 ms. All rows need ProfileGPU in a packaged build, on mains power, with the power mode recorded.

| ms | Orbit | Station fight | Asteroids | Interior | Jump |
|---|---|---|---|---|---|
| Nanite + base | 1.8 | 2.4 | 2.6 | 2.0 | 1.2 |
| Shadows | 1.2 | 1.8 | 2.4 | 0.6 | 0.5 |
| GI / AO / reflections | 0.5 | 0.5 | 0.5 | 4.0 | 0.3 |
| Sky, sun, planets | 2.4 | 1.4 | 0.8 | 0.4 | 2.6 |
| VFX and glass | 1.0 | 2.4 | 1.6 | 0.6 | 1.6 |
| Local lights | 0.2 | 0.6 | 0.2 | 1.5 | 0.2 |
| TSR | 1.8 | 1.8 | 1.8 | 1.8 | 1.8 |
| Post and UI | 1.3 | 1.4 | 1.3 | 1.2 | 1.6 |
| **Total** | **10.2** | **12.3** | **11.2** | **12.1** | **9.8** |
| Art memory, MB | 850 | 1,150 | 900 | 1,250 | 650 |

Art memory must fit the 1,400 MB streaming pool plus 350 MB of fixed resources. Total stays under 4.3 GB.

**Cut order when over budget:** atmosphere steps, shadow pages, bloom resolution, VFX counts, internal resolution last.

## 9. Acceptance checklist

**Capture:** fixed seed, camera and time; 1920x1080 PNG; no HUD; 64 settled frames. Keep each approved image as the baseline. Script the numbers, then the owner decides at normal viewing size.

**Lighting rig, before any asset**
- Exposure and bloom off: lit grey card at 0.22 ±0.02 scene-linear.
- Chrome ball shows one sun and one planet. Nothing else.

**Whole frame, orbit shot**

| Measure (0-255 luminance) | Banner | Current game | Pass |
|---|---|---|---|
| Pixels below 12 | 11% | 69% | 10-35% |
| Median | 45 | 2 | 25-60 |
| Pixels above 250 | 0.2% | 0.4% | under 0.5% without sun |

**Per asset**

| Asset | A reviewer must see |
|---|---|
| Hull | Identifiable in black silhouette at 64 px. No unbevelled edge at 10 m. Highlight runs along bevels as the light turns. No repeat visible within 20 m. Ship crop: 5th percentile 8-20, median 60-100, 95th 180-235 |
| Cockpit | Every screen readable at 1080p from the seat. No flat area over 30 cm without detail. No light leaks with all lamps off |
| Rooms | Purpose clear in 2 s with no text. At least 3 practical lights. No white clipping except on lamps |
| Sky | Band-to-pole median ratio 10-60. Band contrast (90th/10th percentile) at least 4. No seam, round nebula or snow. Stars at most 3 px and steady in a 5°/s pan |
| Sun | Disc 15 ±3 px at 1 AU. Glare under 10% by 4°. Hull detail survives beside it |
| Planet | No facets or banding. Atmosphere glow 1-2% of radius. Warm terminator. Relief visible at the terminator. Cloud shadows offset |
| Rings | Both shadows present. Backlit view is brighter |
| Engine | Invisible at zero throttle. Core white, edge coloured. Light reaches nearby hull |
| Impact | Visible within 1 frame, gone within 1 s, except for the decal |
| Explosion | Reads at 1 km in 0.2 s. No square particle edges. Peak cost within budget |
| Asteroids | No two adjacent rocks look identical. Contact shadows present. No popping at 300 m/s |

**Failure rule:** two failed rounds on one asset means change the approach, not add detail.

## 10. Order of work

1. Lighting rig and exposure settings.
2. Sky bake, star mesh and sun.
3. One planet, SkyAtmosphere comparison, then profile.
4. One-panel material test under that light.
5. Hero ship, then cockpit, then rooms.
6. Engine, RCS and dust. Then weapons, impacts and explosion.
7. Jump effect, then more donor worlds and regional skies.

Steps 1-3 need no modelled ship and give the first real screenshot for the owner to judge.

## Risks
- Hull and cockpit art remain unproven. The sky and planets may look photographic while the ship does not, and that contrast would be obvious. The one-panel test must pass before full ship modelling starts.
- All GPU times and memory totals are estimates at 720p internal resolution. I ran no Unreal test. Interior at 12.1 ms and the station fight at 12.3 ms leave only about 2 ms of margin.
- The sky prototype was judged only in Python at 2048x1024 or lower. It has not been imported into Unreal, and the nebula is still soft in close crops. The 10-minute figure for a full-size bake is scaled, not run.
- Small stars may shimmer or vanish under TSR at 66.7% internal resolution. Drawing them after upscaling is the fallback, but that needs its own occlusion handling.
- Drawing planets in a sky-dome shader means they write no normal depth. Ships behind planets, fog, and later atmospheric entry or landing need separate handling. If landing becomes a goal, the near planet needs a different renderer.
- Switching Lumen on inside and off outside may cause a visible pop, a hitch or unreleased memory. The view of exterior hull from interior windows is the hardest case.
- The donor-world method can make planets look related. Erosion and gas-giant baking are untested, and 12 donors at about 90 MB each use roughly 1.1 GB of the 10 GiB GitHub LFS allowance per full revision.
- Real-time sky capture with a very bright planet may flicker or add GPU cost not itemised in the budget table. Measure it in the orbit test.
- Pixel thresholds come from one generated banner and my prototype. They catch regressions but do not prove beauty, so the owner's approval is still required.
- The prototype script and images are in a temporary folder that cleanup can remove. Copy sky4.py into the project when execution begins.