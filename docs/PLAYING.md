# Playing the rebuild

Double-click **Play Space War.cmd** in the project folder. The first start takes a minute or two while Unreal prepares shaders. The controls are shown the first time you play. Press **Esc** (or **Start**) at any time to see them again.

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Steer | Mouse | Right stick |
| Accelerate / reverse | W / S | Left stick up / down |
| Slide sideways | A / D | Left stick left / right |
| Slide up / down | Space / Ctrl | |
| Turbo | Shift | Left trigger |
| Fire | Left mouse | Right trigger |
| Change weapon | 1 2 3 4, or the wheel | D-pad left / right |
| Brake | X | B |
| Match the enemy's speed | T | X |
| Roll | Q / E | LB / RB |
| Cruise drive on / off | C | D-pad up |
| Leave the seat and walk around | F | Hold A |
| Sit down, use the ladder | F | A |
| Cockpit or outside view | V | Y |
| Flight assist on / off | Z | D-pad down |
| Pause and controls | Esc | Start |

The pause screen also lets you swap the stick's up and down, and switch vibration off.

## Weapons

| Weapon | Job |
| --- | --- |
| **Blasters** | All-round. The bolts fall toward the Plumb like everything else, so aim at the gold ring. |
| **Laser** | Burns shields. Perfectly straight and reaches 2.6 km, but it overheats after a few seconds. |
| **Railgun** | Hold fire for about a second and it goes off by itself: one huge hit. Letting go early wastes the charge. |
| **Missiles** | Break hulls. Keep the enemy near your nose until the ring closes, then fire. Each shot launches two. You carry eight, and new ones load slowly. |
| **Defence turrets** | Work by themselves: they shoot down missiles that come at you. |

## The planet and the cruise drive

- Switch the cruise drive on and it needs three seconds to wind up. Your speed then follows the distance to the nearest big thing, so you slow down by yourself as you arrive.
- Near the planet the ship follows its curve: fly level and you go around it.
- The thin air starts about 120 km up. The ship shakes and heats, then burns. Pull up in time.
- Cruise needs at least 5 km from the Plumb and a nose not pointed at it. Weapons are off while cruising.
- Beyond 20 km a small gold diamond shows the way back to the Plumb.

## How to fly

- **You coast.** Letting go of the keys does not stop the ship. Use X to brake.
- **Everything falls toward the Plumb**, the small bright ring. The dotted amber line shows where you will drift in the next 28 seconds.
- **Closer than 1.5 km the Plumb tears the hull. Closer than 600 m the ship is lost.**
- **Burn hard at your closest approach** and you are flung out much faster than the same burn far away.
- The left arc beside the aiming cross is your hull, the right arc is your shield.
- A raider arrives about 40 seconds after the start, and sooner once you have beaten one. Its nose glows red just before it fires. Later raiders also fire missiles, three at once: a blinking red diamond shows each one. Your turrets stop one or two, so turn hard, boost across their path or hide behind a rock.

- **Leave the seat whenever you like.** The ship holds itself still and nobody new attacks while you walk around.
- The hull mends slowly when nothing has hit you for a while.

## For developers

- Simulation: `Source/SpacewarCore/Private/Site*.cpp` (flight, raiders, weapons, collisions, cruise), tested by `Tests/TestSite*.cpp`.
- Unreal layer: `Source/Spacewar/*/Site/`.
- Rebuild all art: run the scripts in `Tools/art` with Blender, export to the work folder, then run `Tools/unreal/import_kestrel.py`.
- Automated play tests: `Tools/unreal/play_test.py` flies, fights and walks the ship, and takes pictures.
