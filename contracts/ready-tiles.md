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

**How fine:** stored down to 16 m, and 4 m where a simulation really made it. From 16 m to 25 cm the drawing VM makes the shape once for each patch, by one rule ([`land-detail.hpp`](../game/scene/render/land-detail.hpp)), and keeps it as a tile of the same kind. Finer than 25 cm: grass and stones are things, grains are only roughness.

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

## Open

- Overhangs, caves and arches: today's own shapes stay until volume blocks exist.
