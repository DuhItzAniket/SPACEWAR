# game

The game is built on one original rule: small, very heavy objects called Plumbs bend everything, including your ship, enemies, shots, debris and the routes between stars.

**The loop (20-30 minutes per system):** read the gravity, fall through it, take the prize, walk your own ship to mend it, then jump to a system with a different gravity rule.

**Milestone 1** is one polished 20-minute place. It has a ringed planet with two suns in the sky, one Plumb, one wrecked beacon, one enemy type and a large ship with five walkable areas. It also has death and restart, save and continue, and no floating words. It ends with the jump drive charging. Milestone 2 makes the galaxy real with three systems that play differently. Milestone 3 widens it.

**What my simulations changed:**
- **The earlier "one orbit to repair the ship" idea fails.** From 5-6 km out, a dead ship falls in within 21-31 seconds. The scene works if the drive dies while you are being flung outward: you climb to 10 km and have about 116 seconds before you come back down.
- **Engines must be stronger.** About 35 m/s2 is needed, up from 19.6, so the danger line sits at 3.2 km.
- **Gravity affects ordinary shots.** At 4 km from the Plumb, a slug fired 1 km drops about 18 m, roughly one enemy ship's width.

**What is realistic:** one place at a strong indie standard, then growth. Seamless No Man's Sky-style planet landings are not in this plan. None of this has been playtested, so the grey-box test must pass before art is fitted to it.

## Decisions
- **Make local gravity the game's signature: one or more Plumbs (strength mu = 3.6e8 m3/s2) pull every ship, slug, rock and wreck.** — It is the 1962 game's core idea and the strongest thing that sets this game apart. Today's pull is about 0.005 m/s2, which nobody can feel. Other orbital-combat games exist (Periapsis: Eclipse says its projectiles follow orbital mechanics), so our difference is gravity plus a large ship you live in and repair.
- **Present the Plumb as invented exotic matter with a faked distortion, orbiting the hero planet. Do not call it a black hole.** — Real light-bending at this mass would be invisible. At an orbit radius of 14,000 km around an Earth-mass planet, the Plumb dominates out to about 94 km and the planet spans about 54 degrees of view. The best gameplay and the best picture therefore share one scene.
- **Raise main acceleration to 35 m/s2, with a 60 m/s2 boost for 4 seconds, and make a 90-degree turn take about 2.2 seconds.** — Today's ship takes about 23 s to reach 450 m/s and over 5 s to turn. At 35 m/s2 the no-hover line sits at 3.2 km, a clear danger boundary.
- **Flight assist cancels side-slip while thrusting, but hands-off means coasting, never braking.** — Auto-braking destroys orbits and would erase the signature mechanic. The current assist does exactly that.
- **Run the big repair scene on an outward fling, not during a direct fall.** — My simulation shows a dead ship at 5-6 km reaching the 600 m kill zone in 21-31 s. A fling that peaks at 10 km gives about 116 s, enough to walk both ways and fix the fault. The view through the windows is the clock.
- **Slug cannon at 800 m/s, with an aim marker that already accounts for gravity.** — At 4 km from the Plumb a 1 km shot drops about 18 m, so gravity matters in ordinary fights. Shooting around the Plumb takes 3.5-7 s, so it only works on a coasting target. It is a skill shot, not the main way to fight.
- **Replace all floating text with physical screens, lights, canopy light marks, ship behaviour and sound. Only the menus, subtitles and optional accessibility aids stay on the flat screen.** — The owner dislikes the floating text, and the current boxes cover the real instruments and repeat them.
- **Travel time is ship time: cruise and jumps can be spent walking the ship.** — It gives the large interior a purpose every trip, hides loading and separates the game from its rivals.
- **Star systems differ by gravity rule first and by colour second.** — A few systems that play differently feel bigger than thousands that only look different, and a solo owner can build them.
- **No seamless planet landings, mining, trade grind, base building or multiplayer in this plan.** — Each is a separate large game and would repeat the previous build's mistake of width before quality.
- **Milestone 1 stays one place and ends on the jump. The second system opens Milestone 2.** — The owner wants many systems, but the first one must be good enough to copy. Ending on the jump keeps the promise visible.

# Game design: "Plumb Line" (working title)

**Pitch:** Ships once crossed the stars by falling along lines of gravity. The lines are slipping. You live aboard a big old survey cutter, and you fly, fight and travel by falling well.

**Status of numbers:** [S] = simulated or calculated for this spec. Everything else is a starting value to tune. Nothing has been playtested.

## 1. Pillars
1. **Everything falls.** You, enemies, shots and wrecks obey the same pull.
2. **The ship is home.** It is large, walkable, breakable and visibly yours.
3. **Every star system changes the rules.**
4. **No floating words.** If the ship can't show it, sound it or do it, cut it.

## 2. Fiction
Keep the story bible's premise: 2389, beacons that map safe routes (Meridians), and drift that began 31 years ago. Changes:
- Each beacon holds a **Plumb**: captive exotic matter, tiny and enormously heavy. It is *not* called a black hole.
- A sliver of the same matter in every ship's keel gives deck gravity. That explains walking and links the ship to the mystery.
- Enemies are **Breakers**, crews who crack beacons to sell Plumb matter.
- Retire "Mly" galaxy names and Act II errands. Galaxies return only after Milestone 3.

## 3. Core loop (20-30 min per system)
**Read** the gravity chart -> **Fall** to the site -> **Take** it (scan, salvage, fight) -> **Mend** the ship on foot -> **Follow** the new route.

- Moment to moment: spend height for speed, and speed for position.
- Between sites: cruise and jumps are time to walk, repair, fit modules or look out of a window.

## 4. First 20 minutes (Milestone 1)
Place: orbit of a ringed blue planet under two suns (the banner image), system Dorvi-293. The Plumb orbits the planet. At a 14,000 km orbit radius the planet fills ~54 degrees of view and the Plumb rules space out to ~94 km [S].

| Min | Beat | Teaches |
|---|---|---|
| 0-3 | Wake in a dark cabin. Walk the spine to the cockpit as rooms light up. Throw 3 switches. Shutters open on the planet. | Walking, the ship's size |
| 3-7 | Fly to the beacon, 18 km, ~45 s [S]. Coast past the Plumb. Burn at the closest point. | Steering, drift line, slingshot |
| 7-10 | Match speed with the tumbling wreck. Scan it. A 31-year-old voice is still transmitting. | Match key, scanning |
| 10-14 | One Breaker skiff hails, then attacks. A second joins after the first dies. | Curved combat |
| 14-16.5 | A scripted hit stops the drive during an outward fling. Fix it before you fall back. | On-foot repair |
| 16.5-20 | **Choice:** drop the core into the Plumb, or tow it out. Jump drive charges. Cut to result card. | Consequence |

- *Drop it:* the Plumb goes quiet, a big light show, and three routes are revealed.
- *Tow it:* one route, a prototype Sinker (section 9), and Breakers hunt you later.
- No hostile appears before minute 10. Death restarts the current beat within 2 s.

## 5. Flight
| Item | Now | Target |
|---|---|---|
| Main thrust | 19.6 m/s2 | 35 |
| Boost | none | 60 for 4 s, 10 s cool-down, adds heat |
| Side/vertical thrust | ~6 | 18 |
| 90-degree turn | 5.2 s | ~2.2 s (90 deg/s2, 60 deg/s cap) [S] |
| Speed cap, assist on | 450 m/s | 350 near hostiles or structures, 1,200 in open space; gravity may exceed both |

Rules:
- Mouse sets a turn rate. Gamepad has equal status. Gun fires while held, with 3 degrees of auto-gimbal.
- Assist removes side-slip only while thrusting. **Hands off = coast.**
- Assist uses real thrusters and their limits.
- **Match key (hold):** face the target and match its velocity. Works on wrecks, stations and enemies.
- Assist-off mode available from the start.
- Speed is measured against the Plumb or chosen target, never the star.

**Travel:** 40 km takes ~68 s at 35 m/s2 [S]. Keep sites 15-40 km apart; no empty leg over 75 s. Cruise between planets (45-120 s, can be walked through) arrives in Milestone 2.

**Comfort:** shake, field-of-view and head-motion sliders; fixed horizon option.

## 6. Gravity, the signature
Plumb strength mu = 3.6e8 m3/s2, affecting everything.

| Distance | Pull (m/s2) | Orbit time [S] | Meaning |
|---|---|---|---|
| 10 km | 3.6 | 331 s | Safe |
| 6 km | 10 | 154 s | Outer fight |
| 4 km | 22.5 | 84 s | Main fight |
| 3.2 km | 35 | - | **Red line:** engines can't hover |
| 1.5 km | 160 | 19 s | Hull damage begins |
| 0.6 km | 1,000 | - | Ship lost |

- **Creak, don't count.** Stretch across an 80 m hull is 3.7 m/s2 at 2.5 km and 17 at 1.5 km [S]. The ship groans, then sparks, then fails.
- **Lesson flyby:** enter 8 km out at 250 m/s, aimed 5 km wide. Coasting leaves at ~241 m/s. A 7 s burn inside 3 km leaves at ~609. The same burn far out would give only ~496 [S].
- **Drift line:** one thin curve of light on the canopy shows your next 20 s. It turns amber past the red line and red if it ends in the Plumb.
- **Look:** dark core, thin hot ring at 1.2-2 km, dust falling inward, light faked distortion. No Lumen lights from it.

## 7. Combat
**Distance:** 300-1,500 m. **Hostiles at once:** 2 in Milestone 1, 4 maximum later.

**Player tools, Milestone 1**
- **Slug cannon:** 800 m/s, 4 shots/s, limited by heat, not ammunition.
- **Survey laser:** straight, short range. Scans and cuts salvage; weak as a weapon.

**Why gravity matters in an ordinary shot:** 4 km from the Plumb, a slug drops 18 m over 1 km; at 2.5 km, 45 m [S]. The aim marker solves this. Skill comes from choosing height, angle and timing.

**Shooting around the Plumb:** possible at 1.5-3 km either side, with 3.5-7 s of flight [S]. Works only on a coasting target. Reward it with its own sound and kill shot.

**Breaker skiff (18 m):**
- Dives past the Plumb, fires, climbs away, turns. It is weakest at the top of its climb.
- Must point its nose at you. Glows 0.6 s before a 3-shot burst, with 3.5 s between bursts.
- First burst always misses. Aims where you will coast, so changing thrust dodges it.
- Dies in 5 hits, tumbling for 1.5 s before it breaks. Target kill time: 12-25 s.
- A player who does nothing survives at least 60 s (today: 31 s from first hit).

**Later enemies:** *Anchor tug* (drops Sinkers that bend your shots; flank it), *Lancer* (straight beam that ignores gravity; break its line), *Warden* (dead beacon defence on a fixed orbit; learn its timetable).

**Hit feedback:** muzzle flash, tracer, sparks, shield ripple at the impact point, directional shake and thud, debris that then falls into the Plumb.

## 8. Damage and on-foot repair
Use the existing component model, including Isolate, but show it physically. Shields absorb ~4 slugs and refill after 10 s unhit. Further hits cause **faults**, not percentages.

| Fault | You notice | Fix (3 actions, 12-25 s) |
|---|---|---|
| Breaker trip | Dark section, dead screen | Pull, clear, re-seat |
| Coolant leak | White jet, hot gun | Close valve, clamp, reopen |
| Fire | Glow, smoke, alarm | Seal door, vent, unseal |
| Jammed drive | Shudder, off-centre thrust | Isolate, crank free, restart |

Rules:
- Every fault is audible through the hull and visible within 5 m.
- At most 2 faults at once. The ship never fails only because you left the seat.
- When you stand up, the ship holds its last course. Outside set-pieces, hostiles disengage for 45 s or finish their current pass.
- No "hold E for 5 seconds". Hands move real handles.

**The Fling (Milestone 1 set-piece).** A dead ship falling from 5-6 km is lost in 21-31 s [S], too short. So the hit lands 4 km out while climbing at ~330 m/s. You peak at 10 km and re-enter the kill zone after **~116 s**; the drive must restart by ~105 s.
- Budget: 18 s walk, 40 s repair, 18 s back, ~29 s spare.
- Story difficulty peaks at 12 km: ~154 s.
- Windows along the route show the Plumb shrink, stop, then grow. No timer.
- Requirement for the ship designer: seat to drive fault within 18 s at a 4.5 m/s jog, passing at least two windows.

## 9. The ship as home
Plan for ~80 m, 10-12 areas eventually. Each room needs a **verb** or it is cut.

| Area | Verb | When |
|---|---|---|
| Cockpit | Fly, fight | M1 |
| Spine | Route, windows, breakers | M1 |
| Chart room | Read gravity on a physical table, choose routes | M1 |
| Engineering | Restart, reroute, isolate | M1 |
| Cabin | Wake, save, display finds | M1 |
| Cargo and airlock | Haul modules in | M2 |
| Workshop | Combine and fit modules | M2 |
| Reactor, infirmary, observatory, gun room | Power, recovery, long scans, loading | M3 |

Unfinished rooms are sealed bulkheads with a lamp, never empty boxes.

**Progression: no levels, no grind**
- **Fixes:** survey data. Each opens one route on the chart.
- **Parts:** repair stock, carried as real crates, maximum 12.
- **Modules:** ~15 unique items found in wrecks, carried aboard and bolted into 6 visible racks. Each changes behaviour, not just a number.
- **Rooms:** parts reopen sealed sections.

Signature module, the **Sinker** (M2): a launched weight, mu 1e7 for 6 s. A slug passing 200 m from it bends ~9 degrees; 100 m, ~18 [S]. Use it as a shield, a trap or to drag salvage. Launch at least 600 m away: at 500 m it pulls 40 m/s2.

**Exploration rewards, in order:** a sight, a voice or log, a module, a route. Never only currency.

## 10. Star systems: different rules, fights and goals
| Type | Rule | Goal and fight | When |
|---|---|---|---|
| **One Plumb** | Single deep well | Core choice; diving skiffs | M1 |
| **Twins** | Two half-strength Plumbs 5 km apart, circling every ~117 s [S] | Time the shifting calm point; Lancers | M2 |
| **Ice ring** | No Plumb; dense ring as cover | Find a wreck; ambushes, Sinkers pull ice into shields | M2 |
| **Pulsar** | Beam sweeps every 20 s; hide behind rock | Race between shadows; Wardens | M3 |
| **Dead calm** | Dark cloud, 1.5 km sensors, no gravity | Hunt by sound | M3 |
| **Runaway** | A Plumb crosses every 4 min | Salvage against its timetable | M3 |

Each system needs one hero view and one rule visible from the arrival window. The generator supplies star type, colour, names and layout; **a person authors the rule, site and reward**. Target 12 authored systems by Milestone 3, then generated "uncharted" systems reusing the six types. That is a large galaxy to chart, not thousands of unique worlds.

## 11. Interface: what replaces the floating text
**Delete:** all canvas boxes, in-world text labels, key lists, lidar list, digest code, duplicate MFD text.

| Information | New home |
|---|---|
| Speed, heat, shields | Centre screen: one dial, two bars |
| Target | Right screen: silhouette with broken parts dark |
| Ship faults | Left screen: lit ship cutaway; matching lamps in each room |
| Aim, drift, off-screen threat | Light marks on canopy glass, no words |
| Objective | Physical chart table, plus one line on the left screen |
| On-foot interaction | Handle lights up and the hand reaches |
| Third person | Aim mark and drift line only; condition shown by radiator glow, scars, venting |

- Screen text at least 14 mm tall at 0.75 m: ~18 px at 1080p [S]. Maximum 6 items per screen.
- Cockpit is the main fighting view; third person is for travel and beauty.
- Allowed flat UI: menus, subtitles, a key icon for the first 3 uses of an action, and optional high-contrast labels (off by default).

## 12. Sound
No air outside, so **you hear what the hull hears**, in both cameras.
- **Gravity has a voice:** a hull note rising from ~30 to 90 Hz as pull goes from 5 to 200 m/s2. Experts can fly by it. Mirror it with a subtle lamp for deaf players.
- Hits thud from the right direction; far rooms are muffled.
- Engines are deep outside and mechanical in Engineering.
- Enemy weapon charge arrives as radio interference: a fair warning.
- Music is sparse: wake, first fall, fling, choice.
- Milestone 1 list: ~60 own or CC0 effects, 4 music cues, ~25 radio lines with subtitles. Use a willing person or a voice tool whose licence allows it.

## 13. Identity
- **No Man's Sky:** infinite surfaces and gathering. Ours: few rules, deep use, no mining.
- **Star Citizen:** online life simulation. Ours: one authored solo voyage, no fiddly chores.
- **Elite:** trade and a 1:1 galaxy. Ours: no trading; travel is time aboard.
- **Closest relatives:** Outer Wilds (gravity and mystery) and Periapsis: Eclipse (orbital combat). Avoid their look and structure.
- **Unmistakably ours:** curved fire, the groaning hull, the Fling, rust-and-ivory survey hardware with glowing radiators.

## 14. Milestones
**M1, "Plumb Line" slice:** everything marked M1. One system, ship, enemy type, wreck and planet. Includes New Game, Continue, pause, death, settings.
**M2, "The galaxy opens":** in-system cruise, walkable jump, Twins and Ice ring, cargo and workshop, Sinker, ~5 modules, Anchor tug and Lancer, one dockable station.
**M3, "The long fall":** 12 authored systems, 6 types, all rooms, ~15 modules, story ending, uncharted systems.
**Maybe later:** walking on small airless moons, other galaxies.
**Not planned:** seamless planet landings, multiplayer, mining, trading, base building.

## 15. Gates for M1
1. **Grey-box first:** plain shapes, real numbers. 3 of 5 new players choose to replay. Otherwise change the design, not the art.
2. 4 of 5 complete the lesson flyby within 3 tries.
3. 4 of 5 fix the Fling within 2 tries and can say where the ship was falling.
4. With no explanation, players name the cause of each death.
5. A stranger finishes in 15-25 min without help.
6. Packaged build holds 60 fps at 1080p, with a worst case of 2 skiffs, 60 slugs and the debris ring.
7. A screenshot of any gameplay moment contains no floating words.

## Risks
- The gravity numbers come from a simple two-dimensional simulation of point masses. They show the orbits work, not that they are fun. The grey-box test could still fail.
- Curved flight and curved shots may confuse players. If the drift line and aim marker are not enough, lower the Plumb's strength or move fights further out before adding more interface.
- Repair during danger can feel like a chore the second time. If testers groan, keep the Fling as a one-off and make ordinary faults rarer.
- A 3-minute opening walk needs five finished interior areas, which is heavy art work for the least proven part of the plan. Fallback: start in the cockpit and finish only the cockpit, spine and Engineering first.
- An 80 m ship and an 18-second walk to the drive depend on the ship designer's layout. If the layout changes, the Fling's timing must be recalculated.
- Near the Plumb, ships exceed 800 m/s within 1.5 km. Collisions with the debris ring may look unfair or be missed by physics, so collision checks must sweep the full path each step.
- The owner may expect many star systems and planet landings in the first release. He should be told plainly that Milestone 1 is one place, that systems start in Milestone 2, and that seamless landings are not in this plan.
- Hull sound and radio need good recordings, and synthesised audio alone will sound cheap. Any voice tool must have a licence that allows use in a public, possibly sold game.
- Originality is not guaranteed. Periapsis: Eclipse already advertises orbital combat with gravity-affected projectiles; I saw only search summaries and did not confirm its perspective. My quick search found no game called Plumb Line, but that is not a trademark check.
- Frame rate and memory for this scene are unmeasured on this laptop. The debris ring plus planet plus interior is the worst case and should be profiled early.
- The existing story bible calls Dorvi-293 a binary pulsar, while the game generates an ordinary star and the banner shows two suns. This spec follows the banner, so the story file and home-system data must be updated together.