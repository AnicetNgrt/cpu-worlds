# Ready tiles: land and air worked out ahead, draft 1

Owners: planets fills them, engine carries and reads them. Draft of 30 December 2026, open to changes by both until the first picture reads one.

**Why.** On the ground in nature the ground takes 47% of a picture's instructions and haze and clouds 16%. Every drawing VM works them out again for every picture, although they do not depend on where a player looks. Background VMs work them out once for all players.

**Target.** A nature picture on the ground at least 2 times cheaper, whole picture, carrying included. So ground and air together may cost 13% of today's picture instead of 63%: 4.8 times less.

## What a drawing VM reads

Finished values, not causes. A pixel must not mix rock, soil, rain and wind again: that is the cost to remove. The causes stay in [`planet-state.md`](planet-state.md), and planets turns them into these tiles.

**Ground tile:** the grid, borders and file of `CWTILE01`, with only these layers, about 16 bytes for each cell.

| Value | For |
| --- | --- |
| Height | Shape and first hit |
| Lowest and highest height inside the cell | Skipping empty space along a ray |
| Mean slope, east and north, and how much slopes vary inside the cell (3 numbers) | Light on shapes smaller than a cell: far land keeps its roughness instead of going smooth or noisy |
| Colour as share of light sent back, without snow (3), roughness, wet share | Material |
| Depth of water; plant cover and kind | Water and plants, which are still drawn by themselves |
| Share of the sky that is seen, its main direction | Sky light in valleys and hollows |

**Snow tile:** depth and share, on the same grid, by itself. One real day is 40 days of season, so snow tiles are renewed often and land tiles almost never.

**Causes for the patch maker:** rock kind, grain, cracks and wind at 16 m, about 6 bytes for each cell. No pixel reads them.

**How fine:** causes are stored down to 16 m, and 4 m where a simulation really made it. From 16 m to 25 cm the drawing VM makes the shape once for each patch, by one rule ([`land-detail.hpp`](../game/scene/render/land-detail.hpp)), and keeps it as a tile of the same kind. Finer than 25 cm: grass and stones are things, grains are only roughness.

**Air tile:** file `CWAIR006`, [`planets/state/ready_air.hpp`](../planets/state/ready_air.hpp), written by [`globe_air.cpp`](../planets/simulate/globe_air.cpp) for a whole planet, one file for each face, coarsest ring first. Read as an example by [`check/globe_air.cpp`](../planets/check/globe_air.cpp). A drawing VM reads one cell per step and works out no cloud and no light.

| In the file, in this order | Meaning |
| --- | --- |
| Head, 64 bytes | place, second, where the sun stands and how far it moves until the next moment, heights of the shadow map |
| One head of 40 bytes for each ring | level of the ground grid, columns, layers, first cell on that grid, height of the floor, height of a layer, width of a cell, `most`. Wider rings follow finer ones |
| Shadow map | share of straight sunlight at four heights, one byte each, on the columns of the ring that the head names |
| For each ring its bricks, 12 bytes each | where the cells lie or -1 for clear air, wind in steps of 0.5 m/s, thickest cell, bricks to the nearest cloud |
| For each ring its cells, 2 bytes each | thickness: light lost per metre is most · (v / 127)^2, `most` stands in the head of the ring. Sunlight: 255 · e^(-t / 8), t the cloud between this place and the sun, so b^8 is straight light and b is light that has turned many times |

A brick is 8 x 8 x 8 cells and stored with one more cell on every side, so a smooth read stays inside it. Below 0 a finest cell is clear and says how far it is from cloud: the edge lies where the smooth curve crosses 0.

The light byte of a whole planet does not know the sun: it says how much a cloud sends back up, as under a sun straight above. Blue light of the sky must fall with b^2 as well, or thin cloud turns blue. The way of the real sun and the relief of the tops belong to the drawing.

**Shapes of the clouds:** file `<name>-shapes.bin`, written by `globe_air` with the six faces. The air of a whole planet holds only the weather, so without this file every cloud is fog. Reader to copy from: `struct Shapes` in [`planets/check/globe_air.cpp`](../planets/check/globe_air.cpp).

| In the file, in this order | Meaning |
| --- | --- |
| Head: 8 numbers, uint32 | 0x31485343 (`CSH1`), low kinds L, widths W, columns S along the finest tile, steps T of a table, pieces P along a face, weather cells N along a face, width of a tile in m. Today 4, 7, 512, 64, 256, 1024, 122718. L may grow, so read it |
| L floats | weight that a piece of this kind loses for each metre |
| W times, for columns of a tile / S (240 m), twice as wide ... 15.3 km: L + 1 tiles of S, S/2, S/4 ... columns a side, one byte, row 0 south | the low kinds, then ice. Low: rank of a column, the share of the tile that has better air, 256 for all. There is cloud where the rank is below the cover. Ice: the logarithm of its thickness, 0 thickest, 255 thinnest. x runs along the wind. A tile has the same width in m on every world, its sides are joined |
| after each L + 1 tiles: `deep` for each of them, T covers x T ranks, float | thickness of this column for that of the weather |
| then `bright` for each of them, the same size | the light byte is multiplied by it |
| for each face (P + 2) x (P + 2) pieces of low cloud, 8 bytes each, one more on every side, a plain copy of the neighbour | middle x, y (signed, 127 is 0.35 of a piece from the middle of its square); place in the tile x, y (256 is the whole tile); turn (256 is a circle); kind; cover of the high deck (255 is all, only for ice); speed in m/s, signed |
| the same for pieces of ice | kind L |
| for each face (N + 2) x (N + 2) bytes | cover of the low deck, 255 is all |

e and n: metres east and north of the middle of a piece. Place in the tile: X = x + e cos + n sin - speed t, Y = y - e sin + n cos, with t the seconds since the moment of the weather: the wind carries the clouds through their pieces. Take the four pieces round a place.

The four flow into each other: rank = 0.5 + sum of s (rank - 0.5) / sqrt(sum of s^2), so the contrast stays that of one. **Low cloud** (layers under 4 km): s = (1 - loss d)^2, 0 where that is under 0, with d how many metres farther its middle is than the nearest one. So most places need one piece. **Ice** (layers above 4 km; between 3 and 4 km a mixture): with u and v the place between the four squares' middles, smoothed (3u^2 - 2u^3), s are the four weights of a smooth read. Then read `deep` and `bright` at the cover here and this rank, smooth between steps, from the table of each piece's kind, mixed by s^2.

**Take columns two pixels wide**, mixed between the two nearest widths; wider than the widest all is even (1). Then no cloud is finer than a pixel at any distance, and nothing pops.

In wider rings a column lets through the same share of light from above as its finer columns do on average. The plain mean would be wrong: a tenth of the sky full of thick heaps would hide nearly everything below. Sunlight is the mean over what holds cloud, so far clouds do not go dark. A ring moves in whole cells of the next wider one, so nothing shifts when a player moves.

**Every level is a true mean of the finer one**, made when the tile is made. A ray reads the level whose cell is as wide as the ray, mixed smoothly between two levels. So nothing smaller than a pixel is ever drawn.

## Time and state

- **State number:** a list of tiles with the SHA-256 of each. Numbers only go up.
- **The gateway writes the state number and the world's second into each order for a picture.** All VMs of that picture read exactly this state. A VM that lacks it does not take the order.
- A state is used only when all drawing VMs of the version have said that they hold it. The one before stays in memory until no picture asks for it.
- **Land** changes rarely. **Air** has moments with a wind each; a picture reads the two moments round its second and rides on their wind. The next moment must be there before it is needed, by at least one whole step.
- Same tile, same bytes, on every VM.

## One weather for all

Proposed, not built. Clouds from space, near clouds, rain, snow, haze and sea read the same hours of the same run of [`weather.cpp`](../planets/live/weather.cpp).

- **A moment** is `<second>.decks`, the fields of [`decks.py`](../planets/live/decks.py) for cells of 15 km. The times stand in the names: seconds of the game's clock. Pelagos has one every 84 s, about an hour of air; another world has another step. 40 seconds of air pass in one of play. The head says how many fields there are; new ones come at the end. Read fields evenly between cells: winds, rain and lid are stored for every fourth cell. No other file says where a cloud is or where rain falls.
- **Between two moments** a at second A and b at second B, a reader at second t takes the place p in a at p - 40 wind (t - A), in b at p + 40 wind (B - t), and mixes them by (t - A) / (B - A). So fronts travel. A plain mix would let them fade out here and in there.
- **Shapes** are the same at all moments: the tiles and tables of `-shapes.bin` lie in the store once for all worlds. Only its pieces and its cover, 13 MB, belong to a moment. The maker adds to the place in the tile of each piece what its speed made of it since the moment before, so a piece goes on where it was. A piece that changes its kind or turns is mixed from both moments by the rule for low cloud, with s of a multiplied by the root of 1 - share, that of b by the root of share.
- **Who makes it:** one background VM for all players runs `globe_air` for each moment (4 s on 16 cores), another the weather itself (about 50 s for each 84 s of play) and puts it into the store. A drawing VM only maps it and computes no weather.
- **Never an end:** the store is always at least a day of air (36 minutes of play) ahead of the clock, and the run goes on from its kept state. Nothing is played in a circle: the last hour does not fit the first. If a moment is late, the last one stays and its clouds drift on; the next one comes in over one step.
- **Memory:** two moments of the finished air of a planet at once, so only for the planet a picture looks at.

## The road

1. A background VM writes a tile and its sum, then puts it on the list.
2. Drawing VMs take it from each other over the private network, as game data already goes (`9161483`), into a file mapped read-only, shared by all threads.
3. All coarse levels of a planet are always in memory. Fine levels come round the players and along their way, ahead of them. If a fine tile is late, the coarser one is drawn, and the finer one fades in: no hole, no sudden change.

**Limits, first proposal:** 3 GB of land and 1 GB of air in the memory of a drawing VM; 20 MB a second to each drawing VM on average; a background VM may stop at any time, and the picture goes on with the last state.

## Who builds what

- **Planets:** the programs that fill the tiles, from their simulations; colour and looks; how small shapes inside a cell vary.
- **Engine:** list, state number, road, memory, the walk of a ray through the tiles, light on them.
- **First test:** square B1 of the Dune Gulf, 65 km wide with 16 m cells, and one moment of clouds from [`clouds.cpp`](../planets/simulate/clouds.cpp), one drawing VM. Whole picture against main in five nature views. Under 1.5 times for land and air together: stop and change the method.

## The whole globe, and every world

Land no longer travels inside a version. One region of 524 km is a file of 3.8 GB, and Pelagos has 4,600 times its area. So tiles are split by how wide their cells are. Sizes are for Pelagos (radius 10,000 km), at 0.3 MB for a packed tile, measured on fine tiles.

| Levels | Cell | Tiles | Packed | Where, and when made |
| --- | --- | --- | --- | --- |
| 0 to 4 | 61 to 3.8 km | 2,046 | 0.6 GB | In the version. 0 to 3 always in the memory of every drawing VM |
| 5 to 8 | 1.9 km to 240 m | 522,000 | 157 GB | In the store, whole globe, made ahead once: 8 hours of one core at 55 ms a tile |
| 9 to 18 | 120 m to 23 cm | too many | what players visit | In the store, made by background VMs when a player comes near, then kept |

Other worlds the same: in the version down to cells of 4 km, in the store down to 250 m, finer near players. All worlds together stay under 1 GB in the version.

**Two kinds of tiles, same grid, same names, same file, same store:**
- **Causes**, from planets: ground, rock, soil, rivers, climate, wind, snow, plants. The whole globe at 1 km, finer wherever a simulation was run. Only background VMs read them. A finer piece carries the share `known`, so it joins the wider one without a seam.
- **Finished tiles**, 24 bytes a cell as above, made from causes by one rule. Only these go to drawing VMs. The gateway reads their heights for feet and wheels, so foot and picture agree.

**A tile's name in the store** is the sum of all that decides it: world, face, level, x, y, the rule's version, and the sums of the causes it read. So a better region or rule gives new names only to the tiles it changes, two versions of the game share all the others, and going back needs no copying. Any background VM makes the same bytes.

**The rule may only read** the place and the causes within 8 cells of the tile's border at the cause's own level. No simulation runs while a player waits: what flows over long distances (rivers, ice, sand, climate) is in the causes before.

**Coming near.** The gateway names the tiles for where a player will be in the next 10 s, coarse ones first. Background VMs make what is missing, drawing VMs fetch it and pass it on to each other. A picture never waits: it draws the finest level it has, and a finer one fades in. A trip from the menu asks for its goal's tiles when it starts.

**The store** is a folder of files on several VMs in the private network, every tile on two of them. Finest tiles that nobody read for 30 days may be deleted, they can be made again.

**Planets' answers, 31 December.** Numbers marked * are guesses until the first piece has run.
- **Causes a finished tile reads:** ground, water, lake; rock, crack spacing, bed thickness, bed height; loose, grain, roundness, soil, dust, wetness; sand, share of it under grass; plant kind, cover, height, health, tree cover, needle share, lichen; distance to the shore, wash, beach; on worlds with lava heat, sulphur, melt, age. Snow depth and drift go into the snow tile. Warmth, its swing, rain and wind change slowly and stay at 3.8 km, read smoothly. About 30 bytes a cell, about 14 packed*. The open sea has only ground: about 500 of the 1,260 million cells at 1 km carry the rest, 7 GB*.
- **Work:** about 8 CPU hours for 4096 x 4096 cells through all laws*, so 200 for all land at 1 km, 8 for a region of 65 km at 16 m, 3,500 for all land at 240 m. Measured numbers by 02:30 UTC.
- **From 1 km to 1 m:** no rule does this well enough today. [`land-detail.hpp`](../game/scene/render/land-detail.hpp) is made for 16 m and finer. Between, slopes must be cut by their own water, and ground made by averages of 1 km looks like crumpled foil. So planets simulates all land down to 240 m ahead, and 15 m round players' usual ways and the 51 places. From 240 to 15 m the finished-tile rule calls [`refine()`](../planets/refine/refine.hpp): it lays the streams of the coarse cell and cuts their slopes, reads only the parent and its border, and is being made better. Points chosen by chance judge it, see [`KINDS.md`](../planets/KINDS.md).
- **Worlds:** Pelagos 10,000 km, land in part from causes, the rest old rules; Glacia 11,000 km and Vesper 14,000 km, whole maps from causes, near ground old; Cinder 1,420 km, old, causes on a branch; Aurelia 16,000 km has no ground. A piece that is not there yet keeps today's ground, whole continents at a time.
- **First set for the road:** square B1 with its wider levels, 2,276 cause tiles of levels 5 to 12, made by [`causes.cpp`](../planets/live/causes.cpp) in one minute on 16 cores with 15 GB, checked by [`stored.cpp`](../planets/check/stored.cpp). `make causes`, `make stored-check` in `planets/`.
- **How to read cause tiles:** a layer stands only in the levels where a simulation made it. If a tile lacks it, take the next wider tile that has it, as for a place without a tile. So a missing layer is not 0 here. `known` stands in level 7 and wider; where it is 0, the other layers say nothing and today's ground stays. Water holds the sea too. A coarse cell is the true mean of its four finer ones; kinds take the most common, crack directions the mean of lines.
- **Size, measured:** 53 to 78 bytes a cell as stored. zstd alone packs a tile to 1.0 to 1.8 MB. Written as steps from cell to cell with the bytes of a number apart, it is 0.5 to 0.8 MB, 7 to 11 bytes a cell (18 tiles tried). So the store should pack in that way. Heights are whole steps of 1/128 m, so nothing is lost.
- **Not in the first set:** the paths of rivers (`drains_to`, `river_x`, `river_y`, `river_height`). They belong to the grid they were computed on. Pieces of the world machine are computed on this grid and will carry them.

**Until drawing from tiles is live**, the old file `PERI_LAND` stays, at 4 GB at most for all regions together, because every drawing VM holds it in memory. New regions go into the store as causes and wait there.

## Open

- Overhangs, caves and arches: today's own shapes stay until volume blocks exist.
