# Marigold Links: Game Design Document

**Version 1.0 for Unreal, December 23, 2026.** Replaces the Godot version from September.
**Engine:** Unreal Engine 5.9 | **Genre:** cozy management sim, first person | **Platform:** Windows PC (Steam is the goal)

## 1. The pitch

You take over a small, tired golf course. Mow it, rake it, hire people to help, and open it up one hole at a time until it's the prettiest nine holes around, with a clubhouse people stay for after their round.

You do the work with your own hands. Management happens at desks in your office, not in menus floating over the course.

## 2. What the game is about

1. **The course is alive.** What you mow, neglect, or plant shows on the grass.
2. **Hands-on first, management second.** You push the mower yourself. The big choices (staff, equipment, holes, furniture) are short stops between jobs.
3. **Real golf, no gatekeeping.** The upkeep is true to life, and you never need to know golf to enjoy it.
4. **You can see your progress.** Every purchase changes something you can walk up to.

## 3. A day

A day runs from 5 AM and takes about 15 real minutes up to closing time.

| Phase | Time | What you do |
|---|---|---|
| Getting ready | 5 AM to 7 AM | Mow, rake, pull weeds before golfers arrive |
| Open | 7 AM to 7 PM | Golfers play the open holes. Keep working, shop, hire |
| Closed | 7 PM on | Write up the day at the report desk. Miss midnight and it costs $100 and some staff morale |

Each morning brings up to three optional goals, like "Mow 70% of hole 2" or "Rake or clean 2 hazards." They pay cash or reputation.

## 4. Taking care of the course

- **Mowing.** Only fairways, greens and tee boxes can be cut, and stripes follow the way you drove. The rough always stays long. At close, how much of each area you cut decides how much it recovers.
- **Condition.** Each hole has fairway, rough and green condition. Each drops 3% a day.
- **Bunkers** may need raking in the morning. **Ponds** slowly get dirty.
- **Weeds** grow faster on neglected holes. Pulled weeds and grass clippings become compost, up to 20 for each bin.
- **Compost** plants marigold beds (4), feeds a hole overnight (10, fairway and green 10% better), pays for garden flowers, or sells for $3 each.

## 5. Golfers and money

- How happy golfers are with a hole: 50% green, 35% fairway, 15% rough. Messy bunkers, dirty ponds and weeds take some away. Marigolds and a comfortable clubhouse add some.
- Happier golfers and a better reputation bring more people. Each one pays the green fee you set.
- Reputation follows happiness slowly, so one bad day doesn't sink you.
- The golfers you see on the course match the number expected that day.

## 6. Growing the business

**Equipment** (each tier cuts a wider strip and moves faster)

| Tier | Machine | Cost | Cut width | Restored holes | Barn level |
|---|---|---|---|---|---|
| 0 | Push Mower | Start | 1.2 m | 0 | 1 |
| 1 | Walk-behind | $300 | 1.8 m | 1 | 1 |
| 2 | Riding Mower | $450 | 3.0 m | 3 | 2 |
| 3 | Pro mower | $650 | 4.4 m | 6 | 3 |

**The barn** grows. Level 1 holds the two mowers you push. Level 2 ($600, 2 restored holes) adds a bay for the riding mower and carts, a second compost bin, sharper blades and bigger tanks. Level 3 ($1,500, 6 restored holes) adds room for the pro mower, a third bin, a cart charger and paint patterns.

**What opens when**

| Restored holes | New to buy |
|---|---|
| Start | Three garden pieces, groundskeepers |
| 1 | Walk-behind, Walking Boots, wide rake, long pond net, all garden pieces, shop clerk |
| 2 | Barn level 2, golf cart, hard steel blades, twin weeder, kitchen, tee flowers |
| 3 | Riding Mower, greens reel, bigger tanks, cart motor and headlights, mowers for the crew |
| 4 | Work cart, cart trailer, bar |
| 5 | Course pro |
| 6 | Pro mower, barn level 3 |
| 7 | Night golf, Trail Boots |

**Night golf.** Pick holes to light at the office. Golfers play them while you sleep, and the money comes in the morning, less $20 a hole for the lights. The greens wear a little.

**Holes.** All nine are open and run-down from the first day. A hole counts as restored at 75% overall condition. That pays $150 once, and from then on the hole wears more slowly and golfers like it more. The office map colors in as holes are restored.

**Staff.** Applicants come in pairs and you hire one: groundskeepers, a cook, a bartender, a shop clerk or a course pro. Skill rises with every day worked. Once it has grown enough they ask for a raise, and a no can make them quit. Five days in a row without a day off wears down morale.

**Money.** You set the green fee. Golfers compare it with the reputation. Badly kept holes draw almost nobody, and water, power and seed cost money every day. Members pay dues every seventh day. Every fourteenth day is a tournament, judged on the greens.

**Small jobs.** Golfers leave divots, ball marks, lost balls and litter. Every green wants its cup moved. Clippings become compost, blades need sharpening and tanks need filling.

**Weather.** Sun, clouds or rain, with tomorrow shown in the office. Rain waters the grass and keeps some golfers home.

**Making it yours.** Name the club and holes, write the menu, place garden pieces on the rough, paint machines and buildings, and take pictures in photo mode.

**The clubhouse**

- **Kitchen, $500.** Golfers start spending money indoors.
- **Renovation, $600,** then **the bar, $700.**
- **Furniture.** Eleven pieces from $50 to $420, bought at the catalogue stand and placed by hand on a floor grid. Turn them, move them for free, or sell them back for half.
- **Comfort** comes from furniture. At 80 comfort, golfers spend four times what they would in an empty room, and every hole's satisfaction goes up 5%.

## 7. Look and sound

- Stylized low-poly buildings and props, warm light, and realistic grass, water and rock. A Spanish hacienda clubhouse.
- Marigold orange is the accent everywhere: signs, flowers, buttons.
- UI looks like painted wood signs and paper cards. Fonts are Caprasimo and Nunito.
- On-screen info has three styles in Settings: Background, Transparent and Bordered.
- Sound is made for the game: acoustic guitar and marimba for big moments, wood taps for buttons, and birds, wind and water outside.

## 8. Not in the game yet

| Idea | Notes |
|---|---|
| Swing minigame | Three-click timing, for lessons and testing holes |
| Seasons | Spring to fall changes growth and golfer numbers. Wind and snow |
| Golfers on carts, snack cart | The carts exist, golfers don't use them yet |
| Golfers in the clubhouse | Sit at the tables, eat and play pool |
| Second floor | Guest rooms, for the country club ending |
| More decorating | Nine garden pieces can be placed, moved and sold. Next: moving the benches and signs that were there, and clearing wild rocks and flowers |
| Back nine | Holes 10 to 18 as one big purchase, after the first nine are fun for 10 or more days |

## 9. Roadmap

- **By graduation, May 2027:** the front nine complete, playable start to finish in a packaged build, with one tournament.
- **After:** seasons, more staff roles, Steam page, launch.

## 10. Open questions

- Answered December 24: there is an ending, the grand reopening, and play goes on after it
- How long until all nine holes are restored? The target was about 3 hours to open hole 9.
- Controller support before or after launch?
