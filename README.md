# Marigold Links

A cozy, first-person golf course management game in **Unreal Engine 5.9** and **C++**. Mow the fairways yourself, rake the bunkers, hire a crew, and grow one tired hole into a nine-hole course with a clubhouse people stay for.

In development since September 2026 by Jacob Davis.

![The waterfall on the course](Docs/waterfall.jpg)

| | |
|---|---|
| ![The clubhouse](Docs/clubhouse.jpg) | ![The stream and a bridge](Docs/stream.jpg) |
| ![Pushing the reel mower down hole 1](Docs/mowing.jpg) | ![Golfers teeing off on hole 9](Docs/hud.jpg) |
| ![The course map in the office](Docs/office-map.jpg) | ![The equipment store](Docs/store.jpg) |
| ![The kitchen, furnished](Docs/kitchen.jpg) | |

## What you can do

- **Mow by hand.** Four mowers, from a reel mower to a ride-on with five cutting reels. Stripes follow the way you drove, and how much you cut decides how much each hole recovers.
- **Keep it tidy.** Rake bunkers, clean ponds, pull weeds, and turn compost into marigold beds.
- **Run the business.** Hire from pairs of applicants, assign your crew, buy equipment, and open new holes from the map on your office wall.
- **Open the clubhouse.** Unlock a kitchen and bar, then place furniture on a grid. A comfortable room earns more.
- **Welcome golfers.** Better care brings a better reputation, and you see more golfers out on the course.

## How it's built

The game rules are in C++ as Game Instance subsystems that don't know about the level or the UI. They talk through delegates, so any part can be tested or replaced without the others.

| Folder in `Source/GolfGame` | What it does |
|---|---|
| `Systems` | Cash and holes, day cycle, staff, guests, hazards, garden, goals, clubhouse, saving, sound |
| `World` | Golfers that walk each hole, furniture placing, the mower model, garden spots |
| `UI` | HUD, screens built in code, shared style, settings |
| `Interaction` | Look at something and press E |
| `Data` | Data assets for holes, equipment, staff, rooms and furniture |
| `Tests` | `GolfSystemTest`, an actor that checks the rules and prints PASS or FAIL |

A few parts worth a look:

- **Mowing that counts.** The mower paints into a render target. At closing time the game reads it back, measures how much of each fairway and green was cut, and turns that into course condition. Saves store it at 1024 x 1024.
- **Course shapes from boxes.** Fairways, greens and tees are placed as simple boxes. A renderer draws them into a mask that the turf material reads, so moving a box moves the grass.
- **Saves that survive changes.** Slots keep loading as the game grows, and a layout number drops old mowing if the holes move.

## Running it

You need Windows, Unreal Engine 5.9, Visual Studio 2022 with the C++ game workload, and Git LFS.

1. Clone the repo with Git LFS installed.
2. Right-click `GolfGame.uproject` and choose **Generate Visual Studio project files**.
3. Open the solution, build **Development Editor**, then open the project.
4. Open `Content/Maps/MainMenu` and press Play.

**Controls:** WASD to move, mouse to look, hold left click to mow, E to interact, P to pause.

## Status

Playable from the first day through all nine holes. Next up: a tournament, seasons, and a packaged build. The full plan is in [Docs/Design.md](Docs/Design.md).

## Credits

Design, code and art direction by Jacob Davis. The code, models and sounds were made with help from Claude, an AI assistant. Fonts are Caprasimo and Nunito, both under the SIL Open Font License.
