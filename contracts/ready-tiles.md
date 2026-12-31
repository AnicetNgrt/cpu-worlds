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

**Air tile:** `CWAIR003`, plus the means of 2 × 2 × 2 cells, 4 × 4 × 4 and so on, and the highest value in each block for skipping. **Cloud shadow tile:** share of sunlight that reaches the ground and three heights above it, on the ground grid, one for each moment.

**Every level is a true mean of the finer one**, made when the tile is made. A ray reads the level whose cell is as wide as the ray, mixed smoothly between two levels. So nothing smaller than a pixel is ever drawn.

## Time and state

- **State number:** a list of tiles with the SHA-256 of each. Numbers only go up.
- **The gateway writes the state number and the world's second into each order for a picture.** All VMs of that picture read exactly this state. A VM that lacks it does not take the order.
- A state is used only when all drawing VMs of the version have said that they hold it. The one before stays in memory until no picture asks for it.
- **Land** changes rarely. **Air** has moments with a wind each; a picture reads the two moments round its second and rides on their wind. The next moment must be there before it is needed, by at least one whole step.
- Same tile, same bytes, on every VM.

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
