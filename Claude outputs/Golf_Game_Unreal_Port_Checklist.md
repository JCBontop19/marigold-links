# Unreal Engine Port Checklist — Marigold Links

Moving from Godot 4.5 (2D pixel art) to Unreal Engine 5.9 (stylized low-poly, first-person, farming-simulator-style hands-on play with management UI on top). The Godot project stays untouched as the working reference. Every ported system gets checked against the numbers in the **Acceptance Tests** section, which come straight from `test.gd`'s verified output.

*Last updated: Dec 23, 2026. Legend: `[x]` done, `[ ]` not done. "(code written)" means the C++ exists in `UnrealSource/` or `Phase5Source/` but still needs confirming in the project (compiled, data assets created, test passing).*

---

## Status at a glance

- **Done and working in the project:** first-person character, mowing system (mower, cut-mask, travel-direction stripes, daily regrowth), stylized turf material, lighting and the day/night sun, the full nine-hole course (landscape, layers, bunkers, ponds, trees, flags, tee markers), paved cart paths as spline meshes, crisp fairway and green shapes from the coverage zones (shape mask), mowing linked to hole condition (all nine holes have coverage zones), DayCycle clock, HUD widget, clubhouse exterior and interior blockouts with a working fade door, desks interactable, interior lighting and materials, locked Kitchen/Bar door, exterior polish (pitched tiled roof, framed windows with glass, sign, corner posts, stone base, porch with steps, cream walls).
- **Done and passing `GolfSystemTest` (66/66):** the data layer and Data Assets, CourseManager, StaffSystem, DayCycle, ClubhouseSystem.
- **Code written, needs confirming in the project:** the interaction component, the UI manager and panel base classes.
- **Next (made Dec 24, not installed yet):** batch 1 in `Golf_Game_Feature_Backlog.md` (barn, climbing on and off, golf cart, visible hands, map). Batch 2 replaces unlocking holes with restoring them.

---

## Phase 0 — Decisions and setup

**Decisions made**
- [x] **Naming convention:** class prefixes stay (`A`/`U`/`F`/`E`, required by Unreal Header Tool), variables are camelCase, functions are PascalCase.
- [x] **Course layout:** one continuous course level, no streaming. Add streaming later only if performance forces it.
- [x] **Clubhouse interior:** changed on Nov 12. The interior is built in the same level, under the map (around X = 102000, 64 x 40 m, same size as the exterior), and the door fades and teleports the player (`BP_ClubhouseDoor`). Reason: world subsystems (coverage) stay alive and there is no level loading. Game Instance subsystems keep all state either way.
- [x] **Art direction:** stylized low-poly, one asset family, one palette, warm lighting. Do not drift toward realism.
- [x] **C++ vs Blueprints split:** systems and data in C++, UI layout and level interaction in Blueprints.
- [x] **Name:** Marigold Links (display name only; the folder, `.uproject` and C++ module stay `GolfGame`).

**Setup**
- [x] Install UE 5.8, create a C++ project.
- [x] Source control with Git + LFS, with a proper `.gitignore` (packaged builds and `Content/Fab/` ignored). Pushed to GitHub (`JCBontop19/marigold-links`) with a bare-repo backup.
- [ ] Folder structure: `Content/Data`, `Content/UI`, `Content/Characters`, `Content/Course`, `Content/Clubhouse`, `Source/GolfGame/Systems`, `Source/GolfGame/Data` (partly in place; tidy as content grows).
- [ ] Read the current Unreal EULA royalty terms (this is a game you plan to release).
- [ ] Check commercial-use license on every Fab pack before using it, same standard you applied to fonts.
- [x] Keep the Godot project folder intact as the reference spec.

---

## Phase 1 — Data layer

Godot `.tres` resources become Unreal **Data Assets** (`UPrimaryDataAsset` subclasses).

**Design change made:** Data Assets stay **read-only definitions**. Anything that changes during play lives in **runtime state structs** held by the subsystems. This also makes save/load much simpler later.

- [x] `UHoleData`, `FHoleState`, `UEquipmentData`, `UStaffData`, `FStaffState`, `EStaffRole`, `UApplicationPairData`, `URoomData`, `UFurnitureItemData`, `GolfDataRegistry`, `GolfSettings` (code written in `UnrealSource/Data/`).
- [x] Create the Data Assets in the editor: 9 x HoleData, 4 x EquipmentData, Jake / Maria / Bob / Kyle (StaffData), the application pair, and the registry, with **Project Settings > Game > Golf Game > Data Registry** pointing at it.
- [x] Re-enter all hole data from the table below (holes 1–9).

**Hole data (from your verified test output)**

| Hole | Par | Tier | Cost | Starts unlocked | Fairway |
|---|---|---|---|---|---|
| 1 | 4 | 0 | 0 | yes | 1.00 |
| 2 | 4 | 0 | 150 | no | 0.90 |
| 3 | 5 | 1 | 300 | no | 0.70 |
| 4 | 4 | 2 | 500 | no | 0.40 |
| 5 | 3 | 1 | 250 | no | 0.60 |
| 6 | 4 | 2 | 550 | no | 0.40 |
| 7 | 4 | 2 | 600 | no | 0.30 |
| 8 | 3 | 3 | 700 | no | 0.20 |
| 9 | 5 | 3 | 900 | no | 0.20 |

Godot's Hole 0 (clubhouse exterior) and Hole 10 (clubhouse interior) are dropped. The clubhouse is now a building on the course, so `countsForRevenue` is no longer needed and the revenue calculation simply counts unlocked holes.

---

## Phase 2 — Core subsystems (C++, Game Instance Subsystems)

**CourseManager subsystem** (code written)
- [x] State: hole states, ownedEquipmentTier, playerCash (starts at 1000).
- [x] Load hole definitions through the registry (no hardcoded filenames).
- [x] `GetHole`, `TryUnlockHole`, `PurchaseEquipment`, `ApplyConditionChange` (enum for the stat, clamped 0.0–1.0), cash-changed delegate.
- [x] Confirmed compiled and passing in the project (`GolfSystemTest`: 66 passed, 0 failed, Nov 9).

**StaffSystem subsystem** (code written)
- [x] Roster, rejectedApplicants, `HireStaff`, `FireStaff`, `AssignToHole`, `GetTotalWages`, `GetMaintenanceEffects` (`0.10 * (1.0 + skillLevel)`), `ApplyMoralePenalty`, `RejectApplicant`.
- [x] Confirmed compiled and passing in the project (`GolfSystemTest`).

---

## Phase 3 — DayCycle

- [x] Tickable subsystem in the project: day starts 5:00 (300 minutes), ticks every 10 real seconds advancing 15 in-game minutes.
- [x] Phases: MorningPrep 300–419, OpenHours 420–1139, Close 1140+.
- [x] Exposes `GetCurrentTimeMinutes`, `GetCurrentDay`, `GetCurrentPhase`, and the `OnDayStarted` / `OnPhaseChanged` delegates. Already used by the HUD, the sun (`BP_DayNightLighting`) and grass regrowth.
- [x] Penalty at midnight, close processing, `CloseOutDay`, `dayReportReady` and `midnightPenaltyTriggered` delegates, and the 12-hour time format (code written).
- [x] Close-out and penalty path pass `GolfSystemTest` (day advances, -100 cash, morale 1.00 to 0.85).
- [ ] **Lessons from the Godot bugs:** use `>=` for threshold checks, keep phase transitions as sequential checks, and make sure the clock actually stops when the game is paused or any UI panel is open.

---

## Phase 4 — ClubhouseSystem

- [x] Tier, rooms, built flags, placed items, `CanUnlock`, `BuildRoom`, `UpgradeClubhouseTier`, `PlaceItem` (with the conflict-loop fix), `RemoveItem`, `GetItemsInRoom`, delegates (code written).
- [x] Confirmed compiled and passing in the project (`GolfSystemTest`).

---

## Phase 5 — UI (UMG)

Base classes written in `Phase5Source/` (interaction component, `IInteractable`, `AGolfDesk`, `UGolfUIManager`, `UGolfPanelBase`, `UGolfHudWidget`).

- [x] HUD widget (`WBP_Hud`): day, time, phase, cash. Created and added to the viewport at BeginPlay.
- [ ] Confirm the HUD binds to delegates (no polling) and hides while a panel is open.
- [x] Choose new fonts (OFL or CC0 only). Done: all fonts were drawn for this game. Pixelify Sans was chosen for pixel art and may not suit the new look.
- [x] Report panel (opens only during Close, closes the day).
- [x] Application panel (two applicants, hire one, reject the other). Offers the next undecided pair, with a Decide later button (Dec 22).
- [x] Hole unlock panel (dynamic list, buttons disabled by tier/cash), done.
- [x] Hardware store panel (four tiers, already-owned tiers locked out), done Nov 13; buys through `PurchaseEquipment`.
- [ ] Interaction prompt widget ("Press E to ...").
- [ ] Input mode switching: Game vs Game-and-UI, mouse cursor show/hide, and game pause while panels are open.
- [ ] Shared widget style: fonts and label styles defined once.

---

## Phase 6 — World and gameplay foundation

**Done**
- [x] First-person character (`BP_FirstPersonCharacter`): movement, look, mowing input.
- [x] **Course greybox and beyond:** new 630 m landscape, `M_Turf` layers (Rough, Fairway, Green, Sand, Path) with an unmown look, nine fairways and greens routed as a loop from the clubhouse, fringe, bunkers (dug), five ponds with a stylized water material, rolling terrain with a raised rim, trees (foliage tool, rough only), cart paths (Landscape Splines on an Edit Layer), flagsticks, tee boxes and tee markers, blocking volumes along the rim.
- [x] Pick one low-poly asset family (Stylized Nature Set) and set the scale standard.
- [x] Lighting pass: movable sun tied to the day cycle, real-time sky capture, height fog, fixed post-process exposure.

**Still to do**
- [x] Remove the temporary viewing platform and put the PlayerStart on the ground near the clubhouse and tee 1.
- [x] Clubhouse exterior blockout on the course level (64 x 40 m, 5 m walls, rotated about 20 degrees, porch, 2 m door). Polish done Nov 13 (pitched tiled roof, gable ends, framed windows with `M_Glass`, sign, corner posts, stone base, porch with steps, `M_Wall_Cream`). Flower boxes still optional.
- [x] Clubhouse interior blockout (shell, Lobby, Pro Shop front-left, Office back-left, Kitchen/Bar on the right, 2 m doors with lintels), built under the map at X about 102000.
- [x] Door transition: `BP_ClubhouseDoor` (box trigger, camera fade out, teleport player to `Destination`, set control rotation, fade in, `Busy` guard). Exterior door goes to the lobby target point, interior door to the porch target point.
- [x] Desks converted to interactables (`BP_...Desk`, placed in the Office).
- [ ] Interactables still to convert or build: hardware store stand and the remaining panels (see Phase 5).
- [x] Locked-room behaviour (done Nov 13): Kitchen/Bar door shows "Locked" until unlocked (flag on the door; Pro Shop is open from the start).
- [x] Interior lighting (done Nov 13, Movable lights to avoid the stationary overlap limit; materials matched per room): a point light per room, different floor color per room.
- [ ] Interior polish later: stairs in the Lobby and the second floor for the country club upgrade (guest bedrooms), Pro Shop expansion.
- [x] Whole-landscape mow test: stripes line up and regrowth works on a hole far from the start.
- [ ] Bunker rim polish, per-hole detail pass using Hole 1 as the template.
- [x] Fairway and green shape polish (done Nov 12): holes 6 to 9 zones adjusted, dogleg gaps closed, tee boxes with square corners, fringe rings around greens (Affects Coverage off).
- [x] **Upgrade the cart paths from painted gravel to a real paved path.** The painted Path layer has soft, stair-stepped edges at the landscape's ~1 m resolution. Pick one:
  - [ ] **Option A, paved material:** change the Path layer color in `M_Turf` (both layer blends) to asphalt or concrete: a grey base with fine noise, and for a sidewalk look, slab joints from `Frac(AbsoluteWorldPosition / slabSize)` drawn as thin darker lines. Cheapest, but the edges stay soft.
  - [x] **Option B, spline meshes (crisper, recommended), done Nov 11:** keep the Landscape Splines and fill each segment's **Spline Meshes** list with a flat paved-path or sidewalk mesh (with slight curbs). The mesh bends along the spline and gives hard edges and real geometry. Needs a path mesh with enough length subdivisions, and a paved material (`M_Pavement`).
  - [ ] Decide asphalt vs. sidewalk (sidewalk slabs suit the cozy, low-poly look). Keep a warm, slightly desaturated grey so it fits the palette.
  - [x] Keep the Path layer under the mesh (or a narrow strip of dirt at the edges) so the mesh doesn't look like it's floating on the grass.
  - [ ] Check the path meets each tee box and green edge cleanly, and add a small ramp or flat apron where it meets the clubhouse.

---

## Phase 7 — Hands-on maintenance gameplay

**Done**
- [x] Mower actor attached to the player, painting a cut-mask render target (`RT_CutMask`, 4096 recommended) with travel-direction stripes.
- [x] Daily regrowth driven by the `OnDayStarted` delegate.
- [x] Mower cut width is already a variable (`cutRadiusCm`), ready to be tied to equipment tiers.

**Still to do**
- [ ] **Course condition from coverage** (code written and hooked up Nov 9, zones placed on all holes: `HoleCoverageZone` + `CourseCoverageSubsystem`). At the start of Close it reads the cut mask once, measures each zone, and calls `ApplyConditionChange` scaled by the owned mower tier. Keep the hole-level condition float; do not simulate individual grass blades.
  - [x] Copy the four files into `Source/GolfGame/Systems/`, regenerate project files, build, and re-run `GolfSystemTest` (must still be 66/66).
  - [x] Call `Configure` (cut mask, MowOrigin (-5000, -5000), MowSize 63000) from a Blueprint at BeginPlay.
  - [x] Place `HoleCoverageZone` boxes over each hole's fairway and green (hole 1 first), then verify with `force = true` and the `LogGolfCoverage` output.
- [x] Equipment tiers affect the mower (done Nov 13): `UEquipmentData` has Cut Radius Cm and Move Speed Multiplier, `UCourseManager::GetOwnedEquipmentData()`, the mower BP binds to `onEquipmentTierChanged` and captures Base Speed once at BeginPlay. Debug: `golf.SetTier <n>`.
- [x] Hazard system (Nov 24): `UHazardSystem` saves and loads (sand flag with a 50% daily chance per unlocked hole, water condition -0.04 a day, satisfaction penalty of 0.10 for unraked sand and up to 0.15 for foul water, `golf.MessHazards`, `golf.HazardStatus`). `BP_HazardSpot` implements the Interactable interface; raking and pond cleaning tested, all 11 spots placed (sand: holes 2, 4, 5, 7, 8, 9; water: holes 3, 4, 6, 8, 9), and the HUD "Hazards to Tend" counter works (unlocked holes only). Real daily roll checked. Player is kept out of ponds and bunkers (Nov 28): the `BP_HazardSpot` box blocks Pawn, is tall, and interact works from the edge.
- [ ] Player movement speed upgrades.

---

## Phase 8 — Walkie-talkie staff system

- [x] Roster UI: the staff board in the office lists everyone with skill, morale, wage and hole (Dec 22).
- [ ] "Page" action returns the staff member's location or status.
- [x] Assign/fire staff from this panel (Dec 22).
- [ ] Staff do not need models or pathfinding yet. Add visible staff later only if wanted.

---

## Phase 9 — Save/load (plan early)

- [x] `UGolfSaveGame` covers cash, day and time, hole states, equipment tier, roster and staff state, rejected applicants and clubhouse state (done Nov 15). Mowing progress is saved too (Nov 28): the cut mask is downsampled to 1024x1024 bytes (about 1 MB, empty if nothing mowed) and redrawn on load. `Configure` clears or restores the mask, so there is no Clear node in `BP_DayNightLighting`.
- [x] `UGolfSaveSubsystem`: `SaveToSlot`, `LoadFromSlot`, `GetSaveInfo`, autosave to slot `Auto` at the start of each day, `onGameLoaded` event, console `golf.Save` / `golf.Load`. Tested with a real round trip.
- [x] Pause menu (Resume, Auto and Slot1-3 rows with Save and Load, labels from `GetSlotLabel`), built and tested Nov 19. The day clock now stops while the game is paused.
- [x] Main menu with Continue (Nov 24): `MainMenu` level and `WBP_MainMenu` (Continue shows the latest slot's label, disabled with no save; New Game; Quit). Continue calls `SetPendingLoadSlot`, opens `Lvl_Course`, and the course BeginPlay calls `LoadPendingSlot`, then sets Game Only input. Pause menu Quit to Menu now opens `MainMenu`. `UGolfSaveSubsystem::StartNewGame()` (Nov 28) resets every system and the cut mask, so New Game after playing starts clean.
- [x] Furniture actors rebuild from the clubhouse's placed items on `onGameLoaded` (Dec 23, `UClubhouseDecorSubsystem`).
- [ ] Because definitions are read-only and all runtime state sits in structs, saving is mostly serializing those structs.

---

## Phase 10 — Documents

- [x] Rewrite the backlog for Unreal (see `Golf_Game_Feature_Backlog.md`).
- [ ] Update the GDD: engine, camera, art direction, the hands-on-versus-management pillar decision, the name, and that this is a personal release project rather than a school deliverable.
- [ ] Keep `GolfSystemTest` in a separate test level, never in the real playthrough (it spends cash and unlocks hole 2).

---

## Phase 11 — Carried-over unbuilt features

From the old backlog, still unbuilt and engine-independent:
- [x] Guest satisfaction and revenue (Nov 15): `UGuestSystem`. Per-hole satisfaction from fairway/rough/green condition (weights 0.35/0.15/0.50), arrivals scale with a persistent reputation (0..1, starts 0.5), paying guests x green fee replaces the flat 200-per-hole placeholder. `FDayReport` now carries guests, satisfaction and reputation. Saved with `UGolfSaveGame`. Debug: `golf.SetReputation <0..1>`.
- [x] Guest actors on the course (Dec 22): `UGuestCrowdSubsystem` spawns `BP_GuestGolfer` along `AGolferPath` splines, one golfer per expected guest.
- [x] Clubhouse effects on satisfaction and income (Dec 23): furniture comfort adds up to 5 points, and guests spend in the kitchen and bar.
- [x] More ApplicationPairData pairs (six in total, Dec 22).
- [x] Browse-the-rejected-pile UI (on the staff board, Dec 22).
- [ ] Staff depth: multi-stat skills, placement matching, promotions, Pro Shop and Instructor roles, morale effects.
- [ ] Furniture placement UI.
- [x] Kitchen and Bar real contents (Dec 23).
- [x] Weeds, compost and marigold beds (Dec 22): `UGardenSystem`, 45 `BP_Weed` and 9 `BP_FlowerBed`.
- [ ] Tournaments and the swing minigame.

---

## Build notes (gotchas already hit)

- **Landscape brush Size is a radius**, not a diameter. Sculpt/paint with **Ctrl**; **Ctrl+Shift** inverts (lower, erase).
- **Orthographic Top view** only works if no material node divides by a zero-length camera vector; `M_Turf` no longer normalizes the camera direction.
- **Mow mask:** `MowOrigin` must be (−5000, −5000) and `MowSize` 63000 to match the landscape in `MPC_Course`. Update both if the landscape changes.
- **Foliage:** per-mesh Density and Radius control how many trees one click paints; restrict with the Rough landscape layer.
- **Splines with Edit Layers on:** a spline paints a layer only after you add a layer in the Splines tool and enable the Landscape Edit Layer Splines option. Until then they are just an editor overlay.
- **Landscape paint resolution is about 1 m**, so narrow paths and small bunkers have soft, stair-stepped edges. Fairways and greens no longer use paint: they come from the shape mask (below). Bunkers still use the Sand paint layer.
- **Shape mask (Nov 11):** every `HoleCoverageZone` with Draw Shape on is drawn as a rounded rectangle into `RT_ShapeMask` (R fairway, G green, B rough) by `CourseShapeRenderer`; `M_Turf` reads R and G for the fairway and green Lerps. Needs `M_ShapeStamp` (User Interface, Additive) and the Course Shapes settings in Project Settings > Golf Game. Console: `golf.RebuildShapes`, `golf.ShapeYawSign`. Zone box = visible fairway shape, so resizing a box resizes the fairway.
- **Cart path spline meshes:** each segment needs its own Spline Meshes entry. Control points must sit on the ground (Ctrl+click places them on it); a point set high with Raise Terrain on pulls the terrain into a tower. Set the point Width to cover the mesh plus the side falloff, and add points on hills and cross-slopes.
- **Clubhouse:** exterior is rotated about 20 degrees (centre about (6314, 44331)), so work out door and porch positions in its local axes. Interior sits under the map; keep it fully enclosed, above Kill Z, and light it with its own lights.

---

## Acceptance tests (from `test.gd`'s verified output)

Run these against each ported system. If a number doesn't match, the port is wrong, not the spec.

**Courses**
- 9 holes loaded. Par total = 36.
- Unlocking hole 4 at tier 0 fails.
- Starting cash 1000. Unlocking hole 2 succeeds and leaves 850.

**Staff**
- Hire Jake (cost 80): cash 770. Hire Maria (cost 200): cash 570. Roster size 2.
- Assign Jake to hole 1: succeeds. Assign Maria to hole 4 (locked): fails. Assign Maria to hole 1: succeeds.
- Total daily wages: 105.
- Combined restore on hole 1: 0.30.

**Day cycle**
- Starts MorningPrep at 300.
- Hole 1 fairway knocked to 0.50. After a full day: 0.75 (0.50 + 0.30 restore − 0.05 decay).
- Revenue 375 (15 guests × 25: hole 1 at 0.825 satisfaction draws 7, hole 2 at 1.0 draws 8), wages 105, net +270. Cash 570 → 840. (Was 400 / +295 before the guest system.)
- Clock does not advance during Close.
- After close-out: day 2, phase MorningPrep, time 300, close timer 0.
- Midnight penalty: cash −100 (1160 → 1060), Maria morale 1.00 → 0.85, day auto-advances.
- Firing Jake: roster 1, wages 70.

**Clubhouse**
- Kitchen (tier 0, cost 200) can unlock; Bar (tier 1, cost 400) cannot at tier 0.
- Build Kitchen: cash 1060 → 860. Building it again fails. Building Bar before the tier upgrade fails.
- Tier upgrade (cost 300): cash → 560. Bar now unlockable; build Bar: cash → 160.
- Bar stool in the Kitchen (wrong room) fails. In the Bar at (1,1): succeeds, cash 160 → 110 (stool cost 50).
- Second stool at (1,1) fails (conflict). At (2,1) succeeds.
- Items in Bar: 2. Remove (1,1): true. Remove it again: false. Items remaining: 1.

---

*Living document. Check items off as they're built; update acceptance numbers if design values change.*

## Notes added Nov 13

- **Wall texture lesson:** cube UVs scale with actor scale, so long wall cubes stretch and noise any texture. Use a flat color material (`M_Wall_Cream`) or WorldAlignedTexture in the master. Window glass is its own plain material (`M_Glass`).
- **Marketplace content is not in git.** `.gitignore` excludes `Content/Fab/`, `Content/FreeStoneWall01A/` and `Content/__ExternalActors__/AdvancedGlass/`. A fresh clone needs these re-added from the Fab library: Megascans Roof Tiles (`tlwmdb1ew`), Megascans Wood Planks (`throbglfw`), FreeStoneWall01A, and the Stylized Nature Set (now under `Content/Fab/Stylized_Nature_Set`). Own assets (`M_Glass`, `M_Wall_Cream`, the two `_GENERATED/jacob/Cylinder_*` gable meshes) are committed.
- **Git Bash paste gotcha:** do not paste the `>` continuation prompts into a heredoc; they end up inside the file.

## Notes added Nov 19

- Done this stretch: equipment tiers driving the mower, hardware store, applications and hole unlock panels, save/load with daily autosave, guests and reputation, pause menu, and the hazard system (all 11 spots placed, HUD counter working; real daily roll checked).
- Hazard backlog is closed: the player can't enter ponds or bunkers (Nov 28).
- Gotcha: a Blueprint implementing the Interactable interface must return true from `CanInteract`, or the player's E press is ignored.
- Gotcha: `FTickableGameObject` ignores the pause flag for a GameInstance subsystem, so `UDayCycleSubsystem::Tick` checks `World->IsPaused()` itself.
- Gotcha: the `backup` git remote moved from `E:/GolfGame.git` to `D:/GolfGame.git` when Windows changed the drive letter; it needed `git config --global --add safe.directory D:/GolfGame.git`.

## Notes added Dec 22

- Project upgraded to Unreal 5.9 on the `ue-5.9` branch (`BuildSettingsVersion.V8` in both Target.cs files). `main` is still the 5.8 version.
- Claude can now drive the editor through Epic's Unreal MCP server, using `unreal-bridge.mjs` in the Claude desktop config. `mcp-remote` does not work with it (missing `params._meta`).
- Hazard daily roll verified in Play over 8 day closes with holes 2 to 7 unlocked and no `golf.MessHazards`: water fell 0.04 a day (1.00 to 0.68), bunkers went messy at random, locked holes 8 and 9 never changed, and tending raised hole satisfaction by exactly the penalty.
- Hole 8 has two rake spots (`H8Rake`, `H8Rake2`), so there are 12 `BP_HazardSpot` actors for 11 hazards.
- [x] `WBP_PauseMenu`: quit button now says "Quit to Menu" (Dec 22).
- [x] `WBP_PauseMenu` `RefreshLabels`: with no autosave the Load button is now disabled (Dec 22).
- [x] `WBP_ReportPanel`: wages show "$0" when there are no wages (Dec 22).
- [x] Day clock only runs in `Lvl_Course` (Dec 22), so the main menu no longer closes days or overwrites the Auto save. If the course level is renamed, update `courseLevelName` in `DayCycleSubsystem.h`.
- [x] Day length is 15 real minutes from 5 AM to 7 PM (Dec 22). The knob is `realMinutesPerDay` in `DayCycleSubsystem.h`. Removed the leftover node in `BP_FirstPersonCharacter` that forced the tick to 0.2 seconds.

### "Make it a much better game" list (started Dec 22)

- [x] 1. Test commands (`golf.SkipToClose`, `golf.UnlockAll`, `golf.GrowWeeds`, `golf.AddCompost`) and gentler decay (0.03 a day)
- [x] 2. Visible golfers
- [x] 3. Staff: six applicant pairs, staff board, morale affects work
- [x] 4. Daily goals (`UGoalSystem`) on the HUD and in the report
- [x] 5. Weeds, compost and marigold beds
- [x] 6. Kitchen/Bar unlock, furniture placing and reload (Dec 23)
- [x] 7. Sound pass (Dec 23; every sound picked by Jacob)
- [x] 8. Course look and hole details (Dec 22)
- [x] 9. UI restyle and main menu backdrop (Dec 22)
- [ ] 10. Mower and movement feel: models, lean, shake and engine sounds are in (Dec 23); walking speed and turning still need Jacob's feel test
- [x] 11. Performance pass, GDD update (Dec 23). A long playtest by hand is still open
- Gotcha: do not Live Code batches that add new classes. It froze the editor; do a full rebuild.

### Course and clubhouse redesign (Dec 22, branch `course-redesign`)

- [x] New nine holes in `Lvl_CourseV2` (terrain, stream, ponds, bunkers, zones, two bridges)
- [x] Planting and landmarks: waterfall, giant tree, windmill (`BP_WindmillBlades`), gazebo, tee signs, benches, putting green
- [x] Gameplay re-placed: golfer routes, 45 weeds, 9 beds, 12 rake spots, water purify spots, unseen shore wall
- [x] Hacienda clubhouse outside, and new interior dressing over the old room shells
- [x] New course is now the real `Lvl_Course`; the old one is kept as `Lvl_Course_Old`
- Bridges carry the actor tag `GolferGround` so golfers walk on them.
- Gotcha: after a Live Coding compile, `golferClass` is empty in memory and no golfers appear until the editor restarts.
- [x] Only fairways, greens and tee boxes can be mowed; the rough never changes look (`M_TurfReal`)
- [x] Realistic turf (`M_TurfReal`), 3D grass blades (`LGT_LongGrass`, `LGT_ShortGrass`), water (`M_WaterReal`), waterfall (`M_WaterfallReal`) and mist, all in `Content/Models/Nature`
- [x] Build in Visual Studio, then load an old save: cash and day come back, old mowing does not (`courseLayout` in `GolfSaveGame.h`)
- If the holes ever move again: bump `currentCourseLayout`, and repaint the `Rough` and `Fairway` landscape layers, which decide where 3D grass grows.
- Gotcha: water and waterfall meshes need Full Precision UVs on, or the flow turns into streaks.
- [x] Waterfall rocks rebuilt as one solid cliff (`SM_FallsCliff`, `M_RockCliff`); 29 flat-bottomed rocks removed
- [x] Every other rock swapped to match the cliff: 28 boulders (`SM_Boulder_*`, `SM_Slab_*`, `SM_Stone_Tall_*`) and 509 shoreline stones (`SM_ShoreStone_*`), all in `Content/Models/Nature`

### UI restyle and office map (Dec 22)

- [x] One look for every screen: art in `Content/UI/Art`, fonts in `Content/UI/Fonts` (Caprasimo and Nunito, both free for commercial use under the OFL)
- [x] HUD: clock with sun/moon and day bar, open/closed tag, cash with floating changes, goals card, key prompt, phase banners
- [x] Popups pop in: store, course map, applicants, staff board, day report
- [x] Pause menu and main menu (backdrop is a shot of the real course)
- [x] Office wall is a framed course map; locked holes are sketched and fill in with color when bought (`M_CourseMap`, `HolesUnlocked` in `MPC_Course`)
- [x] Holes use their real names in `Content/Data/Holes`
- [x] Build in Visual Studio (Dec 23)
- If the holes ever move again: redraw `T_Map_*` and `T_MapUI_*`.
- Code finds these widgets by name, so do not rename: Card, PhasePill, DayBar, SkyIcon, GoalsList, PromptPill, Banner, CashPop, RowSub, RowIcon.

### Sound, settings, clubhouse and mowers (Dec 23)

- [x] Sound: `UGolfAudioSubsystem` plays everything from `Content/Audio/S_*`. Volumes go through `SC_Effects`, `SC_Nature` and `Mix_Volumes`
- [x] Water and fire are heard from Target Points tagged `Sound.Stream`, `Sound.Falls` and `Sound.Fire` (Outliner folder `Sounds`). Move them if the stream ever moves
- [x] `S_wind_calm_loop` and `S_wind_gusty_loop` are imported for a future weather system. The game plays `S_wind_loop`, which drifts between the two
- [x] Mower starts: `S_mower_start` is a pull cord (Walk-behind), `S_mower_start_key` is a key and starter motor (Riding Mower, Pro mower)
- [x] Settings screen from the main menu and pause menu: Background, Transparent, Bordered, three volumes, mouse speed. Saved in GameUserSettings.ini
- [x] Kitchen ($500), renovation ($600), bar ($700), 11 pieces of furniture in `Content/Data/Furniture`, rooms in `Content/Data/Rooms`
- [x] Room actors use tags: `Room.Kitchen.Closed` shows until the kitchen is open, `Room.Kitchen.Open` after. The same goes for `Bar`
- [x] Mowers: `UMowerModelComponent` on `BP_Mower`, one model per tier in `Content/Models/Mower`
- [x] Office: report desk, equipment counter, filing cabinet for applications
- [x] First-person template arms hidden (they swung into view on the ride-on mowers)
- [x] Performance: `DefaultScalability.ini`, and no sun shadows from the interiors or cart path. About 47 to 58 fps on the course at 3465 x 1599, and the evening shadow warning is gone
- [x] New C++ was checked against the 5.9 headers before building; the build passed first time
- [ ] The next Visual Studio build picks up four small edits that are only live-compiled: driver or iron swing sounds, clubhouse card spacing, the push mower handle position, and the key start on the ride-on mowers
- [x] New `GolfSystemTest` checks for furniture limits, turning, free moves and comfort (written; run them after the next build)

### Overnight work: barn to Steam materials (Dec 24)

- [x] Barn, carts, map and paint checked in Play and polished (steering wheel height, paint pots, store icons)
- [x] `Lvl_SystemTest` runs `GolfSystemTest` on its own: 129 checks pass. Running it writes over the autosave, so copy `Auto.sav` first
- [x] New rules: `CourseJobsSystem` (divots, ball marks, lost balls, litter, cups, clippings, blades), `MenuSystem`, `UCourseDecorSystem`. Changed: guests, staff, goals, machines, course
- [x] New in the world: `JobSpot`, `JobStation` (bins, fuel, grindstone, compost), `CourseDecor`, `WeatherSubsystem`, `PhotoMode`. Staff and thought bubbles live in `GuestGolfer`
- [x] New screens: course office (replaces the hole unlock panel), names, menu, garden catalogue, ending. Shared pieces are in `UI/GolfUIParts`
- [x] Staff stand at Target Points tagged `Staff.Clerk`, `Staff.Pro`, `Staff.Cook` and `Staff.Bartender` (Outliner folder `Stations`)
- [x] Old saves load. Holes that were still locked come back open and run-down
- [x] First packaged build. `DefaultGame.ini` lists the folders that code loads by name. Add a line when a new folder is loaded that way
- [x] Test commands: `golf.Weather 0/1/2/-1`, `golf.Carts`, `golf.AddCompost`, `golf.SetReputation`
- Keys: M map, R staff, B garden, C photo mode, E use, P pause
- Rebuild watcher: `Saved/A_rebuild/rebuild_watcher.bat` builds and reopens Unreal when `Saved/ImportModels/build_go.txt` appears

**Still to check by hand:** how the songs and rain sound, how the carts feel to drive, M closing the map, how dark 5 AM looks, and the grass in the packaged game

### Upgrades batch (Dec 24)

- [x] `EquipmentData` has Restored Needed, Barn Needed and Upgrade. Rooms have Restored Needed. Change the order and prices in `Content/Data`, no code needed
- [x] `EquipmentBarn.SetLevel` swaps `SM_Barn1` to `SM_Barn3`. Actors tagged `Barn.From2` or `Barn.From3` appear with that level, and `Barn.Until2` or `Barn.Until3` go away with it
- [x] New code: `World/BirdSubsystem`, `UI/NightPanel`. Tee flowers are `JobStation` actors named `Tee_H1` to `Tee_H9`
- [x] Old saves get a barn big enough for what they already own
- [x] `Lvl_SystemTest`: 148 checks pass. All three saves load, 60 fps at three spots on the course

**Check by hand:** the five new songs, how fast the upgraded cart feels, and the prices over a few real days

### December 25

- [x] Clock: rules still run in 15-minute steps, but `DayCycle.GetCurrentTimeMinutes` now moves every frame. The HUD clock and `BP_DayNightLighting` read it, so no Blueprint changes were needed. The time is saved to the minute
- [x] Distances setting (yards by default) changes tee signs, hole maps, the office map and the M map
- [x] `SM_TeeSignMap`, `SM_TeeMap`, `SM_OfficeRoom`, `SM_Door_Club`, `SM_Player` added
- [x] Bigger course: new `Landscape_Course` (1,260 m), `RT_CutMask` and `RT_ShapeMask` are 8192, `MPC_Course` and `GolfSettings` (maskOrigin, maskSize) match it
- [x] The clubhouse interior moved 1,000 m further out so the land does not run through it. `IsIndoors` and the room data moved with it
- [x] `World/HoleBlooms`: one actor per hole (`Blooms_H1` to `Blooms_H9`). Flowers come in at 30%, 50% and 70% condition
- [x] Tag anything `Upgrade.<Name>` to show it once that upgrade is bought, or `Until.<Name>` to show it only before
- [x] Mower widths and speeds are in `Content/Data/Equipment` (`tierZero` to `tierThree`)
- [x] `Lvl_SystemTest`: 148 checks pass. All three saves load
- [x] Landscape `Rough` layer is 0 under every floor, path and building, so no grass grows there. `Fairway` layer covers fairways and tees
- [x] `SM_CartPath` and `SM_Forecourt` use full precision UVs. Without it the path lines turn into thick stripes far from the start
- [x] Fonts are in `Content/UI/Fonts`. In code use `GolfUI::EFace` (Headline, Place, Celebrate, Reading, Label, Number, Talk, News) or `GolfUI::Handwriting(name, size)`
- [x] `Slate.DefaultTextShapingMethod=2` in `DefaultEngine.ini` must stay. Without it the gold marigolds and letter spacing are lost
- [x] Tee signs use `F_SignLetters` with `M_SignLetters`. Names too long for the board shrink to fit

- [x] People: `Content/Models/People/SK_Person` with ten movements (`AN_...`). `World/PersonAnim` plays and fades them, no animation Blueprint. `BP_GuestGolfer` still sets the walking speed
- [x] Clothes, skin and hair colors are lists in `AGuestGolfer::Dress`. The same name always gives the same person
- [x] The old `SM_Golfer_...` parts in `Content/Models` are no longer used
- [x] Flags: actors tagged `Flagstick`. Three pins per hole are in `Content/Data` hole data (`pins`: easy, medium, hard)
- [x] `UpPuttingGreen` and `UpDrivingRange` in `Content/Data/Equipment`. Range and green pieces are tagged `Upgrade.DrivingRange` and `Upgrade.PuttingGreen`
- [x] `World/CourseLife`: butterflies, balloons, rainbow after rain, `KoiPond` actors. Anything tagged `Party` shows on tournament days, and always once all nine are restored
- [x] 60 fps with 25 people on the course

**Check by hand:** mowing a whole fairway with each mower, the walk between holes, the office map and M map in meters, and continuing a save at an odd time like 9:22

### Carts, snacks, mail and fishing (Dec 25, evening)

- [x] `Systems/ExtrasSystem`: club carts, snack sales, letters and fish, saved with the game. Prices and limits are at the top of the header
- [x] `World/ClubCart`: a cart somebody else drives. Routes are in the hole data (`cartRoute`, `cartStops`, `cartShots`) and the whole path loop is `cartPath` in `GolfDataAsset`. If a path or a hole moves, these need working out again
- [x] `World/Leisure`: `Mailbox` and `FishingDock` actors. The dock opens the invisible pond walls while you stand on it and has its own rails
- [x] `EquipSnackCart`, `UpClubCart` and `UpFishingRod` in `Content/Data/Equipment`, staff `Penny` and `Arlo`
- [x] Reviews with a complaint can no longer give five stars. Mower widths in the store follow the distances setting
- [x] The course is cleared of golfers and carts when a new day starts

**Check by hand:** riding pairs on all nine holes, selling from the snack cart, and how often the fish bite

### How moving and mowing feel (Dec 25, night)

- [x] `World/MotionFeel`: footsteps in the camera, curbs and stairs smoothed out, leaning and a wider view on carts, slower starts and stops with a mower. All numbers are at the top of the .cpp
- [x] The mowed strip is now drawn in code: flat at the front, right at the blades. The line in `BP_FirstPersonCharacter` still runs but has no width
- [x] Grass clippings fly off the mower, and the engine works harder in long grass
- [x] Settings has a "Camera sway" switch
- [x] `World/FilmReel`: camera tracks for videos, editor only
- [x] Measured at six spots with golfers and carts out: graphics 11 to 12 ms a frame, game logic 4 to 5 ms (about 80 fps without a limit). One slow frame in 1,384 on a fast drive across the course
- [x] `Lvl_SystemTest`: 160 checks pass

### Grounds around the clubhouse and the range (Dec 26)

- [x] `World/RangeSubsystem`: every ball the range is short of lies on the grass, and the range cart picks up what it rolls over. Stock, bucket size and price are in `ExtrasSystem.h`
- [x] `World/CourseDetails`: clock hands, cars in the car park and sprinklers from 5:00 to 6:45 AM. Actors are found by tag (`HandMin`, `HandHour`, `CarParked` with `Car0` and up, `Spray`)
- [x] `GuestCrowdSubsystem`: club carts leave from the cart return and drive home to it. Out of sight they travel faster. `RangeSpot` target points are the mats in the bays
- [x] New machine `RangeCart` (parks at the target point tagged `Spot.RangeCart`) and new staff role `RangePicker` (pair `PairRange`)
- [x] Tag `ClearGrass` next to an `Upgrade.` tag keeps long grass off a floor once it is bought
- [x] Ten new entries in `Content/Data/Equipment`, models in `Content/Models/Grounds`
- [x] The ground behind the clubhouse was leveled. Heights and grass came in from files, so sculpt from what is in the level now
- [x] `Lvl_SystemTest`: 176 checks pass

**Check by hand:** picking the whole range, how much money the range brings in, and whether the car park looks right from the road
