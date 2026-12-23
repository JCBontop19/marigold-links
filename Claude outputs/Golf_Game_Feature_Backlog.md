# Feature Backlog — Marigold Links (Unreal)

Everything floated during design and build sessions that isn't built yet. Rewritten for the Unreal version on Nov 9, 2026: pixel-art tasks (tee tiles, blend tiles, Aseprite work, camera limits) are gone, and the course art items are done. Check items off as you build them. Organized roughly by system. The step-by-step port plan lives in `Golf_Game_Unreal_Port_Checklist.md`.

---

## Course and World

- [x] **Paved cart paths:** spline meshes with crisp edges (a curb and nicer material can come later)
- [x] Clubhouse exterior blockout and polish (pitched tiled roof, windows, sign, posts, stone base, porch steps); [ ] optional flower boxes, chimney, gabled porch roof
- [x] Clubhouse interior blockout (Office, Lobby, Pro Shop, Kitchen/Bar) with a fade door, interior lighting and materials, locked Kitchen/Bar door
- [ ] Country club upgrade: Lobby stairs, second floor with guest bedrooms, expanded Pro Shop
- [x] Fairway/green shape polish: dogleg gaps, square tee boxes, fringe rings around greens
- [ ] Hole-by-hole detail pass using Hole 1 as the template (props, tee signs with hole number and par, benches, ball washers)
- [ ] Marigold flower patches around the greens and clubhouse (foliage tool)
- [x] Remove the temporary viewing platform; PlayerStart on the ground near the clubhouse
- [x] Hazards behave as hazards (Nov 28, hazard spot boxes now block the player, raking and cleaning still work from the edge): block the player from wading into ponds (or add a penalty trigger), keep the player out of bunkers except to rake
- [ ] Town scene with a hardware store for equipment purchases (or a stand at the clubhouse if scope needs trimming)
- [x] Ambient audio: birds, wind, water, night, mower (Dec 23)
- [ ] A warm music loop

## Mowing and Maintenance (hands-on loop)

- [ ] **Course condition from coverage:** working on all nine holes (`HoleCoverageZone`, `CourseCoverageSubsystem`); satisfaction and revenue now read the condition (Nov 15); still to do: tune restore strength and the guest numbers by feel
- [ ] Equipment tiers change the mower (cut width, speed) and unlock new tools (weed whacker, aerator, sprayer)
- [x] Hazard system (Nov 24): C++ system, satisfaction penalty, save, bunker raking and pond cleaning, all 11 spots placed, HUD counter. 
- [x] Weeds on neglected holes, player pulls them (Dec 22)
- [x] Compost from pulled weeds, spent on marigold beds (Dec 22). A bin that converts grass over time is still open
- [x] Design question settled: each weed pulled restores 2% of the hole's rough
- [x] Mower models, engine sound, vibration and lean (Dec 23)
- [ ] Trail-edge polish on the stripes
- [ ] Soften the stripe edge and calm the neon mown colors in `M_Turf`

## Clubhouse

- [x] Real Kitchen and Bar room contents (Dec 23)
- [x] Furniture placing, moving and selling (Dec 23)
- [ ] Locked-room signs

## Office and Staff

- [x] Applications desk and panel: two applicants, hire one, reject the other
- [x] More `ApplicationPairData` pairs authored (six)
- [x] Browse-the-rejected-pile UI (staff board)
- [ ] Walkie-talkie UI: roster with role and assigned hole, "page" action, assign and fire from the panel
- [ ] Currently only Groundskeeper hires do anything (see Staff Depth)

## Staff Depth (deferred to later)

- [ ] Multi-stat skill system per staff member (e.g. Sociability, Intelligence, a "Special Skill")
- [ ] Placement-matching: staff perform better when placed in a role or area that fits their skills
- [ ] Staff promotion: pay to raise a staff member's skill ceiling
- [ ] Pro Shop and Instructor roles do something
- [x] Morale affects performance and recovers daily (Dec 22); wages and quitting still open
- [ ] Visible staff models and simple pathfinding (optional, only if wanted)

## UI

- [x] Report panel
- [x] Hole unlock panel, hardware store panel (see the Port Checklist, Phase 5)
- [ ] Interaction prompt widget
- [ ] New fonts (OFL or CC0 only) that suit the low-poly look
- [ ] Shared widget style defined once
- [ ] Hide the HUD whenever another panel is open

## Player and Feel

- [ ] Movement speed upgrades as a progression system
- [ ] First-person hands and mower animation (the player has no body or hands yet)
- [x] Footstep sounds that change with surface: grass, path, bridge, indoors (Dec 23)

## Systems and Tech

- [x] Save/load (done Nov 15): `UGolfSaveGame`, daily autosave, console commands. Mowing progress saved (Nov 28). Pause menu (Nov 19), main menu with Continue and New Game reset (Nov 24 to 28) done. Still to do: furniture actor rebuild on load
- [x] `GolfSystemTest` passes against the C++ systems (66/66, Nov 9); keep it in its own test level
- [ ] Performance pass: foliage culling distances, landscape LOD distance scale, shadow cost of the tree canopy
- [ ] Packaged build test on a second machine

## Release and Legal

- [ ] Check the commercial license on every Fab pack in use
- [ ] Read the current Unreal EULA royalty terms
- [ ] Steam page, store art and screenshots (keep a `Docs/` folder of screenshots in the repo)
- [ ] Final polish after graduation

## Not Started At All (from the original GDD, broader scope)

- [x] Guest counts and revenue (numbers only, `UGuestSystem`, Nov 15)
- [x] Guest NPC actors walking the course (Dec 22)
- [x] Guest satisfaction system with persistent reputation (Nov 15). To do: amenities and hazards feeding satisfaction, member tiers
- [ ] Tournaments
- [ ] Swing minigame (lessons, tournaments, testing holes)

---

## Done since the Godot backlog

- Course art: real tee boxes, fairway/rough/green/sand/path blends, fringe, water, bunkers, trees and flags are all built for the Unreal course
- Crisp fairway and green shapes from the coverage zones (procedural shape mask), spline-mesh cart paths
- Coverage zones on all nine holes feeding hole condition
- Clubhouse exterior (pitched tiled roof, windows, sign, porch) and interior (lit rooms, locked Kitchen/Bar) with a working fade door; desks are interactable
- Mowing loop: mower, cut mask, direction stripes, daily regrowth; equipment tiers change cut width and speed; hardware store panel
- Day/night lighting tied to the day cycle
- DayCycle clock and HUD

---

*Living document. Add new ideas here as they come up, check off or delete things as they get built.*

### Added Dec 22 (after the course redesign)

- Performance: about 51-60 fps in a 2906 x 1388 Play window (capped at 60 there). Do the performance pass before adding more detail.
- Delete `Lvl_Course_Old` once the new course has been played for a while.
- UI: controller support for menus.

## Added Dec 23

- [ ] **Weather:** rainy, windy, sunny, snowy, and so on. Decides how many golfers show up. The calm and gusty wind sounds are ready for it
- [ ] **Balance the later game:** with all nine holes open and nobody looking after them, a day still makes about $850. Neglect should hurt more, or late purchases should cost more
- [ ] A real cork board model for the staff board (it's a plain brown panel)
- [ ] The pro shop room sells something
- [ ] First-person hands on the mower handles and steering wheels
