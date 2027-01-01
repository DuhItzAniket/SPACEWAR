# The Kestrel: decks and layout

**Status:** first layout. It passed 40 automatic checks (every room inside the hull, no overlaps, every room reachable). A second reviewer is still checking it, and nothing has been built inside Unreal yet.

The outside shape is the blended-wing starship in `Tools/art/hero.py`. The rooms below were designed for a slightly smaller hull and then tested against this one: they all fit with at least 0.4 m of wall once the belly is about 1.3 m deeper, which `Tools/art/hero.py` now includes.

**Walk from cockpit to engine room:** 44.6 m, about 10 seconds at a jog. Other routes still work if one passage is blocked.

X runs toward the nose, Y to the left, Z up. All sizes are in metres.

| Area | Deck | Length x width | Height | What you do there | Connects to |
| --- | --- | --- | --- | --- | --- |
| **Flight deck** | A, raised | 5.6 x 4.0 | 2.3 | Fly, fight, start-up switches; two seats behind a real canopy | Nav and sensor room (steps, 1.6 m rise) |
| **Nav and sensor room** | A | 5.9 x 6.8 | 2.7 | Plan jumps, read scans, sensor repairs | Flight deck, Commons, Workshop (ladder) |
| **Commons** | A | 8.4 x 10.0 | 2.7 | Central hub: eat, talk, trophies, ship status board | Nav and sensor room, Galley alcove, Airlock and suit room, Port passage, Starboard passage, Cargo hold (stair) |
| **Galley alcove (part of commons)** | A | 5.4 x 2.7 | 2.7 | Cook and sit by the window | Commons |
| **Airlock and suit room** | A | 5.2 x 2.4 | 2.7 | Suit up, spacewalk, hull repair | Commons, Outside (starboard wing root) |
| **Port passage** | A | 13.0 x 1.8 | 2.7 | Quiet side of the walking loop, overlooks the hold | Commons, Crew quarters, Captain's cabin, Drive control gallery |
| **Starboard passage** | A | 13.0 x 1.8 | 2.7 | Working side of the walking loop, overlooks the hold | Commons, Armoury, Med bay, Drive control gallery |
| **Crew quarters** | A | 7.0 x 3.0 | 2.7 | Bunks and enclosed washroom; passengers | Port passage |
| **Captain's cabin** | A | 5.7 x 3.0 | 2.7 | Save, rest, log, customise | Port passage |
| **Armoury** | A | 7.0 x 3.0 | 2.7 | Choose weapons and ammunition, mend guns; supplies the dorsal turret | Starboard passage |
| **Med bay** | A | 5.7 x 3.0 | 2.7 | Heal; air and water repair | Starboard passage |
| **Drive control gallery (upper engineering)** | A | 7.4 x 10.0 | 2.7 | Restart drive, reroute power; closes the upper walking loop | Port passage, Starboard passage, Engine room (half stair down) |
| **Workshop** | B | 10.5 x 6.8 | 2.7 | Craft, fit upgrades, drone bench, power breakers | Cargo hold, Nav and sensor room (ladder) |
| **Cargo hold** | B | 13.3 x 10.4 | 2.7 | Salvage, crates, later a small rover; 7.4 x 4 m belly ramp opening | Workshop, Commons (stair), Reactor hall, Outside (belly ramp) |
| **Reactor hall (lower engineering)** | B | 7.4 x 10.0 | 2.7 | Reactor repair, coolant valves, shield generator | Cargo hold, Engine room (half stair up) |
| **Engine room** | Between A and B | 8.7 x 8.8 | 4.5 | Main drive repair; joins both decks | Drive control gallery, Reactor hall |

## Known mismatch

The glass canopy on the outside model runs from x 16.5 to 38, while the flight deck above sits at x 14.9 to 20.5. The flight deck must move forward, or the canopy back, before the cockpit is built. The automatic fit check does not cover this.

## Landmarks

Rooms are recognised by shape, light and one big object, never by floating labels.

- **Flight deck:** Seven-pane canopy with the nose ahead of you
- **Nav and sensor room:** Glowing physical star map table, off-centre to port
- **Commons:** Big round-ended table under a lit ceiling recess
- **Galley alcove (part of commons):** Largest side window on the ship, in a 2 m deep reveal
- **Airlock and suit room:** Hanging suits and a round-cornered hatch opening onto the wing
- **Port passage:** Soft wall panels, personal lockers, railing over the hold
- **Starboard passage:** Exposed pipes and overhead ammunition rail
- **Crew quarters:** Stacked curtained bunks set into the curved hull
- **Captain's cabin:** Bunk under a porthole facing the port nacelle
- **Armoury:** Caged weapon racks and an ammunition hoist rising through the ceiling
- **Med bay:** Treatment bed beside a wall of green plants
- **Drive control gallery (upper engineering):** Top of the cyan reactor column through a 4 m floor opening
- **Workshop:** Overhead gantry arm above a long bench
- **Cargo hold:** Belly ramp and crane rail, open to the deck above
- **Reactor hall (lower engineering):** Base of the 3.2 m reactor column with moving coolant pipes
- **Engine room:** Two large drive turbines flanking a walkway, slot windows showing the glowing radiators

## Coordinates

```json
[
 {
  "name": "Flight deck",
  "deck": "A, raised",
  "x0": 14.9,
  "x1": 20.5,
  "y0": -2,
  "y1": 2,
  "floor_z": 1.9,
  "height": 2.3
 },
 {
  "name": "Nav and sensor room",
  "deck": "A",
  "x0": 8.7,
  "x1": 14.6,
  "y0": -3.4,
  "y1": 3.4,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Cockpit stairwell (open void above steps)",
  "deck": "void",
  "x0": 12.2,
  "x1": 14.6,
  "y0": -0.75,
  "y1": 0.75,
  "floor_z": 3,
  "height": 1.15
 },
 {
  "name": "Commons",
  "deck": "A",
  "x0": 0,
  "x1": 8.4,
  "y0": -5,
  "y1": 5,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Galley alcove (part of commons)",
  "deck": "A",
  "x0": 0,
  "x1": 5.4,
  "y0": 5,
  "y1": 7.7,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Airlock and suit room",
  "deck": "A",
  "x0": 0,
  "x1": 5.2,
  "y0": -7.7,
  "y1": -5.3,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Port passage",
  "deck": "A",
  "x0": -13.3,
  "x1": -0.3,
  "y0": 3.2,
  "y1": 5,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Starboard passage",
  "deck": "A",
  "x0": -13.3,
  "x1": -0.3,
  "y0": -5,
  "y1": -3.2,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Crew quarters",
  "deck": "A",
  "x0": -7.3,
  "x1": -0.3,
  "y0": 5.3,
  "y1": 8.3,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Captain's cabin",
  "deck": "A",
  "x0": -13.3,
  "x1": -7.6,
  "y0": 5.3,
  "y1": 8.3,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Armoury",
  "deck": "A",
  "x0": -7.3,
  "x1": -0.3,
  "y0": -8.3,
  "y1": -5.3,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Med bay",
  "deck": "A",
  "x0": -13.3,
  "x1": -7.6,
  "y0": -8.3,
  "y1": -5.3,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Drive control gallery (upper engineering)",
  "deck": "A",
  "x0": -21,
  "x1": -13.6,
  "y0": -5,
  "y1": 5,
  "floor_z": 0.3,
  "height": 2.7
 },
 {
  "name": "Workshop",
  "deck": "B",
  "x0": 0.3,
  "x1": 10.8,
  "y0": -3.4,
  "y1": 3.4,
  "floor_z": -3,
  "height": 2.7
 },
 {
  "name": "Cargo hold",
  "deck": "B",
  "x0": -13.3,
  "x1": 0,
  "y0": -5.2,
  "y1": 5.2,
  "floor_z": -3,
  "height": 2.7
 },
 {
  "name": "Hold well (open void above hold)",
  "deck": "void",
  "x0": -13.3,
  "x1": -0.3,
  "y0": -2.9,
  "y1": 2.9,
  "floor_z": -0.3,
  "height": 3.3
 },
 {
  "name": "Reactor hall (lower engineering)",
  "deck": "B",
  "x0": -21,
  "x1": -13.6,
  "y0": -5,
  "y1": 5,
  "floor_z": -3,
  "height": 2.7
 },
 {
  "name": "Engine room",
  "deck": "Between A and B",
  "x0": -30,
  "x1": -21.3,
  "y0": -4.4,
  "y1": 4.4,
  "floor_z": -1.5,
  "height": 4.5
 }
]
```
