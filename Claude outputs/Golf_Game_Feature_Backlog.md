# Feature Backlog: Marigold Links

Rewritten December 24, 2026 from Jacob's picks: 70 yes, 3 later, 0 no, plus restoring holes. Ten batches, in build order. Each batch is one Visual Studio build and one commit, and leaves the game playable. The record of what has been built is in `Golf_Game_Unreal_Port_Checklist.md`.

## Decided December 24

- **No more unlocking holes.** All nine are open from day one, but run-down (long grass, weeds, dirty ponds). You restore them, and each restored hole gives a lasting reward. The office map shows condition, not prices. The back nine is the one big course purchase.
- **Decorating rules.** Move or sell benches, signs, ball washers, lanterns and flower beds. Buy and place new rocks, bushes, flowers and small trees. Wild rocks and flowers can be cleared, not moved. Hills, water, the waterfall, bridges, paths and big trees stay put. Nothing goes on fairways, greens, tee boxes or paths.

## Batch 1. Barn and getting around

Everything else about mowers and carts depends on this.

**Dec 24: code, models and sounds are made and checked against the Unreal headers. Not in the project yet.** Every model and sound is picked. Waiting for the laptop: one Visual Studio build, placing the barn in the level, and testing. Items get ticked once they work in the game.

- [x] **Equipment barn:** (Dec 24) near the clubhouse, every mower you own is parked inside. You walk around empty-handed and take out the one you want
- [x] **Climb on and off:** (Dec 24) E to get on a riding mower or cart, park it anywhere, walk away. It stays there until night
- [x] **Hands and tools you can see:** (Dec 24) on mower handles, the rake and steering wheels
- [x] **Your own golf cart:** (Dec 24) buy it and drive it around the course
- [x] **Work cart:** (Dec 24) a cart with a bed for flowers, compost and tools
- [x] **Paint your machines:** (Dec 24) pick colors from a menu at the barn, for mowers, carts, the barn and the clubhouse walls (no brush, just a selection)
- [x] **Course map on a key:** (Dec 24, M opens it. Check that M also closes it) M shows the course, where you are, and which holes need work
- [x] **Standalone version:** (Dec 24, built and started outside Unreal on Dec 24, in `Saved/Packaged`) first packaged build and a test outside Unreal now, then again after every batch

## Batch 2. Money and progress

Settles the economy before more things to buy go in.

- [x] **Restore holes instead of unlocking them:** (Dec 24, restored at 75%: $150, wears slower, golfers like it more) all nine start open and run-down, a restored hole gives a lasting reward, the office map shows condition, mower tiers no longer gate holes, and old saves open with all nine
- [x] **Fix the late game money:** (Dec 24, golfers drop off steeply on bad holes, plus daily running costs) neglect has to cost you. Today nine neglected holes still make about $850 a day
- [x] **Set your green fee:** (Dec 24, course office) too high for the condition of the course and people stop coming
- [x] **Star rating and reviews:** (Dec 24) out of five, with short reviews in the day report
- [x] **Golfers say what they think:** (Dec 24) short lines as you walk past that tell you what to fix
- [x] **Memberships:** (Dec 24, dues every seventh day) happy golfers join and pay weekly, and leave if the course slips
- [x] **Wages and days off:** (Dec 24) staff are paid daily
- [x] **Walk faster:** (Dec 24, two pairs of boots) boots and other upgrades for the player

## Batch 3. Course jobs

More to do with your hands.

- [ ] **Tool belt:** number keys switch between rake, weeder, flower tray and hose
- [x] **Divots and ball marks:** (Dec 24) golfers leave them, you fix them
- [x] **Move the flags:** (Dec 24, four spots per green) pick where the hole goes on each green
- [x] **Greens mower:** (Dec 24, a greens reel you buy once. A separate machine is still open) very short cut, only for greens and tee boxes
- [x] **Lost balls:** (Dec 24) find them in the rough and around ponds, sell by the bucket
- [x] **Litter and bins:** (Dec 24) busy days leave trash, bins cut it down
- [x] **Compost bin:** (Dec 24) clippings turn into compost over a few days
- [x] **Fuel and sharp blades:** (Dec 24) fill up and sharpen at the barn
- [ ] **Mower upgrades:** striping roller, wider deck, headlights  **Partly done Dec 24:** hard steel blades and bigger tanks are in. Roller, deck and headlights are open
- [ ] **Better mowing patterns:** cleaner stripe edges and a bonus for neat lines  **Partly done Dec 24:** 90% of a fairway in a day gives a stripes bonus. Edges are open

## Batch 4. Staff

- [x] **Staff you can see:** (Dec 24) groundskeepers work their hole
- [x] **More jobs:** (Dec 24) cook, bartender, shop clerk and Course Pro
- [x] **Give lessons:** (Dec 24) **Jacob:** the Course Pro is a new position to hire. The Pro gives the lessons, so this doesn't need a swing game
- [x] **Training and raises:** (Dec 24) **Jacob:** skill goes up over time by working. Then they come and ask for a raise: a card shows old skill and pay next to new skill and the pay they want. Allow or deny. If denied, there's a chance they leave
- [x] **Walkie-talkie:** (Dec 24, R, outdoors) move, check on or let go staff from anywhere
- [ ] **Cork board and room signs:** a real board for staff notes, signs on rooms that aren't open

## Batch 5. Golfers

- [x] **Golfers in carts:** pairs ride the cart paths and park by the greens. Needs batch 1's cart  **Done Dec 25**
- [x] **Cart rentals:** buy club carts one at a time, golfers pay extra  **Done Dec 25**
- [ ] **Busy tee times:** groups wait, and a slow hole backs everyone up
- [ ] **More kinds of golfers:** ages, body shapes, walking styles. Outfits, hats, hair and bags are in (Dec 25)
- [x] **Ball flight you can follow:** (Dec 24, on or off in Settings) **Jacob:** an optional setting
- [ ] **Regulars with names:** a few who come back, with small stories and favors  **Partly done Dec 24:** eight names with a fixed look. Stories and favors are open

## Batch 6. Clubhouse and shop

- [ ] **Golfers in the clubhouse:** they sit at the tables you placed, eat, and play pool
- [x] **Kitchen and bar menu:** (Dec 24, typed names, 12 icons. Setting prices is still open) **Jacob:** the player types any food name and picks from a set of basic icons (spaghetti gets the pasta icon). Player sets the price
- [ ] **Pro shop that sells:** stock shelves and set prices
- [ ] **Snack cart:** staff drive it, or **Jacob:** the player can drive it and sell if there's no staff for it
- [ ] **More furniture:** rugs, lamps, paintings, plants, dartboard, TV
- [ ] **Walls and floors:** paint, wallpaper and flooring per room
- [ ] **Outdoor patio:** tables, string lights and a fire pit with a view of hole 9
- [ ] **Trophies you earn:** the trophy case starts empty

## Batch 7. Making it yours

- [ ] **Decorate the course:** **Jacob:** anything like a bench, sign or ball washer can be moved. Follow the decorating rules at the top  **Partly done Dec 24:** B opens the garden catalogue with nine pieces to place, move and sell. Moving the benches and signs that were already there, and clearing wild rocks and flowers, is open
- [ ] **Name your club:** name, colors and logo on the sign, flags and scorecards  **Partly done Dec 24:** name is in. Colors and logo are open
- [x] **Rename your holes:** (Dec 24) on each tee sign
- [ ] **Fix up landmarks:** windmill and gazebo start run-down, repairs give a lasting bonus
- [x] **Photo mode:** (Dec 24, C. Pictures go to `Saved/Photos`. Hanging one in the clubhouse is still open) free camera, no menus, hang a shot in the clubhouse

## Batch 8. Weather and world

- [x] **Weather:** (Dec 24, sun, clouds and rain. Wind and snow are still open) sunny, windy, rainy, snowy, decides how many golfers come. Calm and gusty wind sounds are ready
- [x] **Forecast board:** (Dec 24, course office) tomorrow's weather in the office
- [ ] **Seasons:** spring growth, summer crowds, fall leaves, quiet winter
- [ ] **Watering and sprinklers:** greens dry out on hot days
- [ ] **Leaf blower:** greens and paths, mostly in fall
- [ ] **Geese:** **Jacob:** only geese, no moles. Shoo them off the greens
- [ ] **Animals:** ducks, deer, rabbits. Butterflies are in (Dec 25)
- [ ] **Club dog:** follows you, naps in the office, chases geese
- [x] **Music:** (Dec 24, four songs) **Jacob:** a rotating playlist of a few songs so it doesn't get boring. Own volume slider and off switch

## Batch 9. Big goals

- [ ] **Longer goals:** **Jacob:** daily, weekly, seasonal and maybe yearly. Needs seasons  **Partly done Dec 24:** week and season are in. Yearly is open
- [x] **Tournament day:** (Dec 24, every 14th day, judged on the greens. A leaderboard is still open) get the course ready, then a crowd, a leaderboard and a prize
- [x] **Driving range:** targets, a ball picker, paid by the bucket **Done Dec 25:** see Bigger course. No ball picker yet
- [ ] **Upstairs guest rooms:** stairs from the lobby, golfers stay overnight
- [x] **An ending:** (Dec 24) something to finish for, then keep playing

## Batch 10. Release

- [x] **A proper first day:** (Dec 24) a short walk through mowing, the desks and opening. Built late so it teaches the finished game
- [ ] **Controller support:** menus included
- [ ] **Change the keys:** in Settings
- [x] **Graphics settings:** (Dec 24, quality and full screen) quality, resolution and frame rate
- [ ] **Steam achievements:** around 20. Needs the Steam page
- [ ] **Steam page and demo:** store page, screenshots, trailer, demo of the first few days  **Partly done Dec 24:** text, store art and pictures are ready in `Saved/Steam`. No page was made

## Batch 11. Upgrades (built Dec 24)

- [x] **What opens when:** restored holes open the next things to buy, and the evening report says what is new
- [x] **Barn in three sizes:** level 2 is $600, level 3 is $1,500. The building grows a bay each time. **Jacob:** a new mower can't be bought until the barn has space for it
- [x] **Compost:** a bin holds 20 (one bin per barn level). Feed a hole for 10, pay for flowers with it, or sell it for $3 each
- [x] **Upgrades:** faster cart motor, headlights, litter trailer, wide rake, long pond net, twin weeder, flowers at the tees, a mower for each groundskeeper, paint patterns
- [x] **Night golf as overnight pay:** opens at 7 restored holes. Pick the lit holes at the office desk. **Jacob:** no walking it yourself at night
- [x] **Birds:** goldfinches, robins and bluebirds land on the grass and bird baths and fly off when you come close
- [x] **Redos from Dec 24:** round bush, bird bath, divot, ball mark, snack wrapper, and five more songs (seven in all). Hacienda was dropped
- [x] **Furniture sells for half,** like the garden pieces

## New look (approved Dec 24)

- [x] **Hole 1:** new trees, bushes, flowers and grass, 60 fps (Dec 25)
- [x] **Holes 2 to 9:** same look
- [x] **Golfers:** natural people. Full swing approved Dec 25. Next: put him in the game, then putting, reactions, hanging around, walking with a bag, and more people and outfits **Done Dec 25:** in the game. Swing, putt, walk with a bag, stand around, cheer, hang their heads. Staff rake, push a mower or stand at their post
- [x] **Cart path:** warm sand sidewalk, one slab wide, lines across only. **Jacob:** no brick edge and no line down the middle
- [ ] **Logos:** A is the game title. C is the app icon and the course logo. D is a wooden sign in the game. F needs a place
- [ ] **Photos, last:** first stripe, waterfall at golden hour, rush hour, rainy morning, barn at dusk, dinner at the clubhouse, before and after, night golf, close-up, from the balcony

## Bigger course (asked for Dec 25)

**Jacob:** most par 4s 350+ yards, par 5s 450+, par 3s 120+. Total goes from about 1,660 to 3,190 yards

- [x] Layout and map: 354, 404, 495, 368, 152, 395, 381, 146 and 500 yards
- [x] Land, cart path, water, bridges and bunkers
- [x] Mowing areas, flags, tees, golfer routes, chores, sounds and signs
- [x] Hole maps, office map and M map redrawn
- [x] Wider and faster mowers. By the numbers a par 4 fairway takes 6 to 7 minutes with the push mower. Needs a real try
- [x] Old saves load. Mowed grass and open chores are cleared, parked machines go back to the barn
- [x] Planted, 60 fps at 12 spots
- [x] **Jacob:** the map is approved, nothing needs to move
- [x] **Driving range (upgrade, 5 restored holes):** beside the putting green, 250 yards, hitting toward the lake. Plain rough until it is bought **Done Dec 25:** $1,600 in the store, six stalls, boards at 50 to 250 yards, golfers practicing, bucket money in the day report
- [x] **Putting green (upgrade):** **Jacob:** not there from the start, same spot. Opens at 2 restored holes **Done Dec 25:** $450 in the store, golfers practice putting there

## Color (tester said the game needs more, Dec 25)

- [x] 18 plants made. **Jacob:** yes to every idea on the page (Dec 25)
- [x] **Jacob:** props were too close to the old art style. All remade: rounded edges, wood grain, cloth, painted tile
- [x] **Jacob:** koi and lilies must sit in the real pond water, not on a flat blue sheet. Balloons need to be sharper up close **Done Dec 25:** they swim and float in the same water as the pond, once the pond is clean
- [x] A color for each hole, and the color grows as the hole is fixed up (Dec 25)
- [x] Still to put in the game: umbrellas, chairs, butterflies, balloons, flag strings, tile steps, koi and lilies, birdhouses, rainbows, brighter golfer clothes **Done Dec 25:** all of it, plus chairs, birdhouses and umbrella tables you can buy and recolor (C)
- [x] **Flags:** **Jacob:** every flag the same, solid with the course logo, no border. Red easy, cream medium, gold hard **Done Dec 25:** pick the pin at the flag, in the office or on the M map
- [ ] **Pin positions:** the player picks easy, medium or hard for each hole

## Built December 25

- [x] Windmill and gazebo off the path, everything touches the ground
- [x] Clubhouse front door, office desks in one corner, player model at 1.80 m
- [x] Hole map on every tee sign, yards or meters setting
- [x] Clock ticks every minute and the sun moves smoothly

- [x] Grass and flowers no longer come up through the cart path, clubhouse floors, barn, bridges, gazebo or windmill
- [x] Cart path lines stay clean far from the clubhouse

## Custom fonts (asked for Dec 25)

- [x] Draw 14 fonts from scratch: 3 for headlines, 3 for reading text (each with a bold), 2 each for buttons, numbers, wooden signs and handwriting
- [x] Picked and in the game. Caprasimo and Nunito are no longer used anywhere
- [x] Marigold Bloom: logo and headlines, with a gold marigold on every i and j
- [x] Marigold Stripe: big banners (We're open!, tournament day, the grand reopening)
- [x] Marigold Ranch: names of places (Hardware Store, Clubhouse, the barn sign, the round logo)
- [x] Meadow Text: main reading text. Caddie Text: golfer thoughts. Porch Text: the day report
- [x] Pennant Label: buttons. Tin Numbers: money, clock, scores. Carved Sign: tee signs and the wooden logo
- [x] Everyone has their own handwriting: 5 styles, and the same name always writes the same way
- [ ] **Jacob:** look over the three extra handwritings (Tidy, Bubbly, Quick)
- [x] Logos, maps, tee signs and Steam pictures redone in the new fonts
- [ ] Retake the main menu background and Steam scenes with the new course look

## Batch 12. Next (approved Dec 24)

Each one opens after this many restored holes:

- [x] **2:** mailbox outside the clubhouse. 18 letters, some with a little money or compost in them
- [x] **3:** golfers on rented club carts (buy up to 6, $14 a ride), fishing at the gazebo pond (rod and dock, five fish, eight bites a day)
- [x] **4:** snack cart. Drive it yourself and press F near golfers, or hire Penny or Arlo
- [ ] **4:** club dog and geese
- [ ] **5:** pro shop shelves, beehives by the marigolds (fed beds give more honey)
- [ ] **6:** outdoor patio, scorecard wall
- [ ] **7:** hot air balloon rides. Balloons already drift over on some sunny mornings
- [ ] **8:** upstairs guest rooms, sunrise photo contest
- [ ] **All 9:** grand reopening
- [ ] **Any time:** golfers in the clubhouse, seasons, course almanac, controller support and changing keys

## Later

- [ ] **Back nine:** **Jacob:** holes 10 to 18 as one expansion you buy. A halfway house comes with it (no drinks stands on the tees)
- [ ] **Town and hardware store**
- [ ] **Play your own course:** Jacob isn't sure he wants this

## Small jobs to fit in

- [ ] Run the new `GolfSystemTest` furniture checks after the next Visual Studio build
- [ ] Hole-by-hole detail pass: ball washers and small props
- [ ] Optional clubhouse outside details: flower boxes, chimney, porch roof
- [x] `Lvl_Course_Old` deleted Dec 25 (still in git history)

## Trailer (Dec 25)

- [x] First cut: 60 seconds, with captions and without. Filmed in the game, own song and sounds. In `Saved/Trailer`, clips in `Saved/Shots/mp4`
- [x] Second cut: sunrise, groundskeeper, courtyard, waterfall, rainbow and barn filmed again after the course check below
- [x] Course check: gazebo moved to level ground, about 820 flowers, bushes and stones set to the slope, barn yard no longer overlaps the path, yard and clubhouse walk use the path's concrete, mailbox off the walk, a low second waterfall where the upper pool runs into the stream, foam where the falls land, real water in the courtyard fountain
- [x] Third cut (Dec 26): forgotten fades into restored in the same camera move, mowing, raking and pond cleaning are one scene, "Maintain your course."
- [ ] **Jacob:** watch it, and check the sound levels

## Tutorial video (asked for Dec 25)

Made in Unreal with cameras on tracks, about 90 seconds.

- [x] Camera tool tried out on the trailer
- [ ] Full video: sunrise and logo, mowing, cleaning up, golfers arriving, fee, staff and upgrades, day report, before and after
- [ ] Captions in the game fonts and the game's own sounds. No voice for now
- [ ] Leave each step on screen long enough to talk over, and keep a copy without captions
- [ ] **Jacob:** maybe a voice over later

## Project cleanup (Dec 25)

- [x] 577 unused files out (834 MB): Megascans, the stone wall pack, most of the Stylized Nature Set, Unreal's template pieces, old materials and models, old fonts
- [x] Packaging list now covers all of `Content/Models`. Before, flags, koi, rainbow and golfer animations could be missing from a built game

## Ponds and bunkers you can see (Dec 26)

- [x] Neglected ponds go murky with algae. Unraked bunkers fill with footprints
- [x] Cleaning and raking spread out from where the player stands, about 3 seconds
- [x] The rake and pond net now show on screen while you work. Before, they moved below the bottom edge

## Landmarks, carts and the range (asked for Dec 26)

- [x] **Landmarks:** gazebo starts as a ruin, rebuild it for $350 once hole 3 is at 50%. Hole 3 is not restored without it. Old things start run-down, new things start missing. Windmill later
- [x] **Koi** deeper in the water, with ripples
- [x] **Rake and net** in the middle of the view when you look down
- [x] **Cart return** (Dec 26): $900 after 3 holes, needs a club cart. Rental carts wait in six bays, drive out along the path and come back round the building
- [x] **Range cart** (Dec 26): $700 after 5 holes. Balls really lie on the range and limit how many buckets sell. Drive it yourself, or hire Ginger or Felix
- [x] **Range** (Dec 26): new ball machine and baskets with the range, six roofed bays for $1,200 after 6 holes
- [x] **Clubhouse interior redone** (Dec 26): new floors, walls, arches, windows, lights and furniture in every room, new office, all 11 catalogue pieces remodeled with new pictures
- [x] **Pro shop** opens for $600 after 3 restored holes. **Locker room** (new room) opens for $800 after 6
- [x] **Car park** behind the clubhouse (Dec 26): 70 spaces, planted islands, lamps, a road in from the edge of the map and a walk to the front. More cars when more people play
- [x] **Upgrades placed** (Dec 26): course markers $250, bunker rakes $100, welcome set $500, tee comforts $200, starter hut $450, chipping green $600, sprinklers and pump house $900
- [x] **Clubhouse** (Dec 26): restroom off the lobby, the bar is called The Buttercup, office plant out of the filing cabinet, shoe boxes and water bottles you can recognize
- [ ] **Restrooms on the course**, beside the halfway house once holes 10 to 18 exist
- Left out by choice: leaderboard, hitting nets, club wash, rain shelter, fairway bell
- [ ] Trailer, fourth cut, once all of this is in

## New people, mowers and trailer fixes (asked for Dec 30)

- [x] New mowers, hands, rake, net, grabber and cart trailer in the game
- [x] Cart no longer sinks into the path while driving
- [x] Workers push a real mower: it stays on the grass and the wheels turn
- [x] Realistic people designed: six golfers, course manager, groundskeeper (pictures only)
- [x] Realistic people in the game (Dec 31): eleven faces, random clothes, returning golfers keep their look
- [x] Pick your manager: man or woman, face, skin, hair, clothes (new game, and in the Course Office)
- [x] Crew uniform color on the staff board
- [x] 24 new applicants in 12 pairs, with portraits
- [x] Lighter dawn, so the first hour is easy to see in
- [x] Debt rule: a warning first, then the most expensive worker leaves
- [x] Save fixes: copied slots keep their own morning, slots no longer mix, carried pieces are never lost
- [x] Groundskeepers mow only the fairway, and everybody walks around bunkers (checked Jan 1)
- [x] Graphics crash from Dec 31: the same steps and 600 forced redraws did not bring it back
- [x] Trailer reshot with people, mowers and the cart (Jan 1)
- [x] Path to the 3rd tee joins the main path and stays above the ground
- [x] Sunflowers all face the sunrise
- [x] Rake held higher, so you see it in the bunker
- [x] No more all-black golfers, and mowers no longer stop halfway
- [x] Golf cart drives smoothly and its wheels turn; parked wheels stand on the barn floor
- [x] Golfers at the driving range stand ready between shots
- [x] Fishing: the fish hangs on the hook, goes up to the rod tip, then drops into your hands
- [x] Koi look like they are under the water, with thin ripples
- [x] People far away keep their own cap, hair and shoes
- [x] Tester build of Jan 1: 100 frames per second at 1080p on the laptop, 99% of frames under 12 ms
- [x] Your own character does the jobs (mow, drive, rake, net, weeds, fish), in the clothes you picked, with the camera behind you. V or Settings: at work, always, never
- [x] Trailer: mowing, raking and fishing filmed again with your own character
- [x] New tester build with your own character in it (packaged Jan 1, not played yet)
- [x] Path at the 3rd tee ends in a small loop around a flower bed
- [ ] Dark patch once seen on the wall of a hole 4 bunker, could not bring it back. Watch for it

## Next session: Jacob's notes on the people (Jan 1)

- [ ] Hands really on the mower handle, for the player and the grounds crew. Lock them to the handle, also on slopes
- [ ] Feet on the ground, for the player and the grounds crew (they float now)
- [ ] Nobody stands in the sand: rake from the edge of the bunker, and keep the player out of it
- [ ] The rake handle goes into his stomach: hold it beside the body
- [ ] Golf cart: hands on the wheel, and the wheel and hands turn when the cart turns
- [ ] Fishing pole bends with a fish on the line
- [ ] Driving range: golfers pick up a new ball and set it on the mat or tee before each swing
- [ ] Jacob films himself doing the motions, and the animations are made from his videos
- [ ] Check all of this from up close, then film the mowing, raking, crew and cart scenes of the trailer again

## Before release

- [x] No Fab packs left in the project (Dec 26). Pond flowers replaced by our own cattails and irises
- [ ] Read the current Unreal EULA royalty terms
- [ ] Packaged build test on a second machine

## Done

- [x] **Paved cart paths:** spline meshes with crisp edges (a curb and nicer material can come later)
- [x] Clubhouse interior blockout (Office, Lobby, Pro Shop, Kitchen/Bar) with a fade door, interior lighting and materials, locked Kitchen/Bar door
- [x] Fairway/green shape polish: dogleg gaps, square tee boxes, fringe rings around greens
- [x] Remove the temporary viewing platform; PlayerStart on the ground near the clubhouse
- [x] Hazards behave as hazards (Nov 28, hazard spot boxes now block the player, raking and cleaning still work from the edge): block the player from wading into ponds (or add a penalty trigger), keep the player out of bunkers except to rake
- [x] Ambient audio: birds, wind, water, night, mower (Dec 23)
- [x] Hazard system (Nov 24): C++ system, satisfaction penalty, save, bunker raking and pond cleaning, all 11 spots placed, HUD counter. 
- [x] Weeds on neglected holes, player pulls them (Dec 22)
- [x] Compost from pulled weeds, spent on marigold beds (Dec 22). A bin that converts grass over time is still open
- [x] Design question settled: each weed pulled restores 2% of the hole's rough
- [x] Mower models, engine sound, vibration and lean (Dec 23)
- [x] Real Kitchen and Bar room contents (Dec 23)
- [x] Furniture placing, moving and selling (Dec 23)
- [x] Applications desk and panel: two applicants, hire one, reject the other
- [x] More `ApplicationPairData` pairs authored (six)
- [x] Browse-the-rejected-pile UI (staff board)
- [x] Morale affects performance and recovers daily (Dec 22); wages and quitting still open
- [x] Report panel
- [x] Hole unlock panel, hardware store panel (see the Port Checklist, Phase 5)
- [x] Footstep sounds that change with surface: grass, path, bridge, indoors (Dec 23)
- [x] Save/load (done Nov 15): `UGolfSaveGame`, daily autosave, console commands. Mowing progress saved (Nov 28). Pause menu (Nov 19), main menu with Continue and New Game reset (Nov 24 to 28) done
- [x] `GolfSystemTest` passes against the C++ systems (66/66, Nov 9); keep it in its own test level
- [x] Guest counts and revenue (numbers only, `UGuestSystem`, Nov 15)
- [x] Guest NPC actors walking the course (Dec 22)
- [x] Guest satisfaction system with persistent reputation (Nov 15)
- [x] Clubhouse exterior: tiled roof, windows, sign, posts, porch

### Done since the Godot backlog

- Course art: real tee boxes, fairway/rough/green/sand/path blends, fringe, water, bunkers, trees and flags are all built for the Unreal course
- Crisp fairway and green shapes from the coverage zones (procedural shape mask), spline-mesh cart paths
- Coverage zones on all nine holes feeding hole condition
- Clubhouse exterior (pitched tiled roof, windows, sign, porch) and interior (lit rooms, locked Kitchen/Bar) with a working fade door; desks are interactable
- Mowing loop: mower, cut mask, direction stripes, daily regrowth; equipment tiers change cut width and speed; hardware store panel
- Day/night lighting tied to the day cycle
- DayCycle clock and HUD
