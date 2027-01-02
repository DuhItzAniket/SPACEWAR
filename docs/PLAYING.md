# Playing the rebuild

Double-click **Play Space War.cmd** in the project folder. The first start takes a minute or two while Unreal prepares shaders. Press **Esc** at any time for the list of controls.

| Key | Action |
| --- | --- |
| Mouse | Steer |
| W / S | Thrust forward / back |
| A / D / Space / Ctrl | Slide left / right / up / down |
| Q / E | Roll |
| Shift | Boost |
| X | Brake, and hold still against gravity when the engines can |
| T | Match the enemy's speed |
| Left mouse | Fire. Put the nose on the gold ring |
| V | Cockpit or outside view |
| F | Leave the pilot seat, sit down again, or use the ladder |
| Z | Flight assist on or off |
| Esc | Pause and show the controls. Enter continues, Backspace quits |

A gamepad also works: sticks to fly, right trigger to fire, Y for the view, D-pad down to leave the seat.

## How to fly

- **You coast.** Letting go of the keys does not stop the ship. Use X to brake.
- **Everything falls toward the Plumb**, the small bright ring. The dotted amber line shows where you will drift in the next 28 seconds.
- **Closer than 1.5 km the Plumb tears the hull. Closer than 600 m the ship is lost.**
- **Burn hard at your closest approach** and you are flung out much faster than the same burn far away.
- The left arc beside the aiming cross is your hull, the right arc is your shield.
- A raider arrives after about 40 seconds. Its nose glows red just before it fires.

## For developers

- Simulation: `Source/SpacewarCore/*/SiteSimulation.*`, tested by `Tests/TestSiteSimulation.cpp`.
- Unreal layer: `Source/Spacewar/*/Site/`.
- Rebuild all art: run the scripts in `Tools/art` with Blender, export to the work folder, then run `Tools/unreal/import_kestrel.py`.
- Automated play tests: `Tools/unreal/play_test.py` flies, fights and walks the ship, and takes pictures.
