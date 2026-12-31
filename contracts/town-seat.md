# Town seat: how a town stands in its land, draft 1

Owner: planets. Readers: engine (bricks, exact shapes, tiles), platform (feet). Draft of 31 December 2026, open to changes until the first town is live.

**One file for each town, `NAME.seat`**, written by one program from the town's plan and the causes round it. Nobody edits it. All that depends on the ground is made from it in one run: written towns, stored ground, walls for flyers, floors, cuts, people's ways, garden beds, berths, start points of trips. So they cannot disagree.

## Rules

1. **Plan, form and character stay.** Every part keeps its place in the plan and its turn. Only heights, foundations, streets, stairs and walls change. All parts stand upright.
2. **The lift is a function of the place on the ground**, `lift(x, z)`, never a list by hand. It reads the ground averaged over 16 m, so finer land with the same averages gives the same file. Buildings, squares, pads and gardens take it at their anchor and round it to **whole steps of 25 cm**. What stands on or beside a part (lamp, wall, bed, person) takes the lift of that part.
3. **Same input, same bytes**, on every VM: whole numbers in the file, no clock, no threads in the result.
4. **One state number for land and town.** It is the SHA-256 of the seat file. The land files round the town name the seat they were made with. If the two differ, the town is drawn with the seat and the land of the state before, both. Never half and half, and the feet follow the same number.
5. No name of a town in any rule: it reads the **kind** and the land.

## Kinds

| Kind | What the rule does |
| --- | --- |
| `ground` | Streets follow the slope, terraces between them, foundations to the rock |
| `wall` | Terraces on a crater or canyon wall: decks on arches on piers, feet on the slope |
| `ice` | Nothing is founded. Runners, piles and stairs on the measured ice |
| `shore` | Quays and piers along the real shore line, their heads where boats float |
| `span` | Bridge, dam, aqueduct: ends on rock, over a real gap or water |
| `cave` | Hall in the rock: roof thickness, mouth and way out follow the land |
| `sea`, `hang` | Only anchors and feet |

## What the rule keeps to

| What | Limit |
| --- | --- |
| Street for carts, for people | at most 1 in 8, 1 in 6. Steeper: stairs of 17 x 29 cm, at most 1 in 1.7. Steeper still: the street is held by walls |
| Terrace | level across a building, at most 6 m of cut or fill behind one wall, then a second wall |
| Steep free ground within 34 m of a house or street, 12 to 43 degrees, on worlds with soil | dry walls along lines of one height every 2.8 m: gardens and ploughed strips lie level behind walls of that height, meadows keep the ground and get a wall of 1.1 m |
| Landing pad, house over a slope, door over a drop | stone down to the ground: a level floor up to 18 m wide, a foundation, a step or stairs along the wall |
| Door | 0 to 2 steps over its street, never under it |
| Foundation | to 0.5 m under the lowest ground at its feet, or to rock if that lies less deep. Over 4 m, or on mud, sand or ice: piles |
| Quay | top 1 m over the highest water with waves; at its face as deep as its boats need |
| Bridge | only where the ground below lies 3 m lower, or water runs |
| Water | brooks and gutters go round or under parts in drains, never through a building |
| Pad, square | level; its ramp at most 1 in 8 |

## At the water

`game/places/seat/shore NAME OUT` builds the waterfront from the water of today, and forgets first what it built last time. So it runs again after each change of a shore.

- **Quay** where a street comes to the water: straight walls with clear corners, 1.3 m of water at the face, top over the highest water of the year (tide 1.1 m at sea, 0.35 m on lakes, 0.4 m on rivers).
- **Bank** where houses turn their backs: it stays. Only if a house lies lower than a flood stands a low wall before it, with a path on top.
- **Strand** where the town is thin: boats drawn up over high water, jetties out to where boats float.
- Stairs to the low water, to lower lanes and to the bank. Piles and walls of harbour towns reach down to the ground of today.
- **Marks** on stone in water ([`water-marks.hpp`](../game/scene/render/water-marks.hpp)), by height alone: weed, a black film up to the highest water, wet as far as waves throw it, a pale rim above. No snow or dust settles there.

## The file

Text first, one line each, then tables. Little-endian. Table offsets count from the byte after the line `end`.

```
seat 1
town NAME KIND BODY
origin X Y Z            metres from the planet's centre
axes EX EY EZ UX UY UZ NX NY NZ    x along E, y up, z along N, as in place.txt
from SHA RULE           sum of all causes and of the plan it read, version of the rule
moved DX DY DZ TURN     from the plan's old frame to this one, 0 0 0 0 if it stays
written FILE BYTES      this much of FILE is the town's own, the rest was written by the rule
table NAME TYPE COLUMNS ROWS OFFSET
end
```

| Table | Type | Columns |
| --- | --- | --- |
| `grid` | i32 | x0 z0 cell (cm), nx nz, base step (cm): a square grid of heights, x fastest. The finest first: squares of 64 m with a height every metre where the town asks for one, then the whole town, then 40 km round it every 250 m |
| `lift` | i32 | cm, before rounding |
| `ground` | u16 | all grids one after the other: base + step x value, cm in the frame. The ground as it was when the town was seated |
| `made` | i16 x 2 | cm that people added (+) or took away (-), and how: 0 wild, 1 levelled, 2 cut, 3 fill, 4 dam, 5 street, 6 drain, 7 dug water. Runs out to 0 before the edge |
| `part` | i32 | id, kind, of, form, stone, x z (cm), turn (1/65536), half length, half width (cm), y (25 cm from the town's origin), lift (25 cm), foot, low, top (cm from its y), y at the far end of a slope (cm) |
| `line` | i32 | part it belongs to, x y z (cm): outline of quays, course of drains |
| `start` | i32 | x y z (cm), turn: where people arrive |

So far a seat has `grid` and `ground`. The others follow with the towns that need them; a reader skips lines and tables it does not know.

**Part kinds:** 1 building, 2 street, 3 stair, 4 wall, 5 square, 6 pad, 7 quay, 8 pier, 9 bridge, 10 drain, 11 garden, 12 foundation. A foundation, a wall and the steps to a door are bodies and rows of their own, never part of the building.
**`id`** is a fixed number written into the line of the plan. A line that goes takes its number with it, no other changes. A ray that hits a part gives the same number back (`Found::house`). **`of`** is the part it belongs to, or 0. **`form`** is a hash of all it is built from except its seat: line, seed, stone, version of the maker. Equal form, equal bricks. **`low`** and **`top`** count roofs, masts and signs. **`stone`** is the material number that the places use; its looks belong to "stone and weather of the place".

## Who reads what

- **Bricks:** a building whose row changed only in `y` and `lift` is moved by whole steps. A foundation is made again when its own row changes. Streets, stairs and walls are made again when their row changes.
- **Exact shapes:** the town's own files, written from the seat in the same run.
- **Ground tiles:** land without the town, plus `made`. The rule for finished tiles adds it; the causes stay as nature left them.
- **Feet:** `ground`, then the floors, cuts and walls written from the seat.

## Check, for anybody

`game/places/seat/check [NAME...]` prints for each town, in a few minutes for all: largest gap under a building, deepest burial of a door, steepest street, largest step at the edge of the kept land, people above or below their floor. The first column is the game before the seats.

**When the land changes:** `game/places/seat/all OUT` finds the seated towns that no longer fit it, seats them again, puts them into the game and prints one table, two lines a town, before and after: floors under the ground, floors where nothing is drawn, floors steeper than 35 degrees, edges that lack a wall. The new folder of data lands in the same commit as the land.
