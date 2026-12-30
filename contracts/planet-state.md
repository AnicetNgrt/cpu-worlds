# Planet state, version 1

Owner: planets. Settled 30 December 2026. New layers may be added at any time; nothing else changes without a new version number.

## Units and planets

Metres, kilograms, seconds, kelvin. Positions are 64-bit, relative to the planet's centre. Radii come from the previous game.

| Planet | Radius | Kind |
| --- | --- | --- |
| Pelagos | 10,000 km | Rock, oceans, air, life |
| Aurelia | 16,000 km | Gas, with rings |
| Cinder | 1,420 km | Moon without air |
| Vesper | 14,000 km | Volcanic |
| Glacia | 11,000 km | Ice |

## Tiles

The surface is a cube pushed onto a sphere. A tile is `(planet, face, level, x, y)`. Level 0 is one whole face, and each level halves the size. A tile holds 256 × 256 cells plus a border of 8 cells on every side, so 272 × 272.

| Level | Cell on Pelagos | Tile on Pelagos | | Level | Cell on Pelagos | Tile on Pelagos |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | 61 km | 15,700 km | | 12 | 15 m | 3.8 km |
| 4 | 3.8 km | 980 km | | 15 | 1.9 m | 480 m |
| 8 | 240 m | 61 km | | 18 | 24 cm | 61 m |

Exact definitions, in code: [`planets/state/sphere.hpp`](../planets/state/sphere.hpp).

- **Faces** 0 to 5 are +X, −X, +Y, −Y, +Z, −Z. The planet turns around Z, and north is +Z. x and y of a tile grow with the face's U and V, and U × V points out of the planet.
- **Position:** with a and b from −1 to 1 across the face, direction = normalise(N + U·tan(a·π/4) + V·tan(b·π/4)). Position = direction × (radius + height).
- **Cells** are areas, not corners. A value is the average over its cell and sits at the cell's middle.
- **Borders:** next to another tile of the same face, the border equals the neighbour's cells bit for bit. Across a cube edge, take the neighbour's cells with `wrap()`.
- **East and north:** layers ending in `_e` and `_n` point to true east and north, not along x and y.

**Where tiles come from**

- **Stored levels** come from the big simulations and lie on VMs, named `planet-face-level-x-y.tile`.
- **Refined levels** are computed when needed: [`refine(parent, quarter_x, quarter_y) → child`](../planets/refine/refine.hpp). Same input, same output, on every machine. The ground of four children averages back to their parent within 2 mm. On Vesper 99 of 100 cells stay within the thickness of a lava front, 1.2 × √(cell width) in metres, or a tenth of a cell if that is more: every level lays its lava flows anew, so no coarse edge stays behind under a sharp one.
- Streams and valleys go on in the child when the parent has `drains_to`, `catchment`, `river_x`, `river_y` and `river_height`. The program that makes a stored tile writes them, see [`refine.hpp`](../planets/refine/refine.hpp) and `sample.cpp`. Without them the child is only smooth.
- Always refine from the finest stored tile, one level at a time. Never start from another place in the chain.
- Caves, arches and overhangs will be extra volume blocks attached to a tile. Not in version 1.

## What a cell knows

Every layer, its unit and its number: [`planets/state/layers.def`](../planets/state/layers.def). Rock types: [`rocks.def`](../planets/state/rocks.def). Plant communities: [`plants.def`](../planets/state/plants.def). Processes: [`causes.def`](../planets/state/causes.def). A tile holds only the layers it needs. A missing layer means 0.

Colour, roughness and small bumps are computed from these values by one shared function in `planets/materials/`. No separate texture is painted on top.

Clouds, haze and storms: see [Air](#air-proposed).

## File

Little-endian. A head of 40 bytes, then 32 bytes for each layer, then the layers, each starting at a multiple of 64 bytes.

| Head | Type | Layer entry | Type |
| --- | --- | --- | --- |
| `CWTILE01` | 8 bytes | number | u16 |
| planet, face, level, 0 | 4 × u8 | stored as: 0 f32, 1 u8, 2 i8, 3 u16, 4 i16 | u8 |
| x, y | 2 × u32 | zeros | 5 bytes |
| 256, 8 | 2 × u16 | scale, offset: value = stored × scale + offset | 2 × f64 |
| base height in metres, added to `ground` | f64 | start of the data in the file | u64 |
| number of layers, start of the first | 2 × u32 | | |

Rows go from small y to large y and include the border. Planets are numbered in the order of the table above, from 0. Numbers 5, 6 and 7 are Earth, the Moon and Mars: measured land in the same format, only to compare with.

## Air, proposed

For all planets with air. Proposed by the gas planet; open to changes by climate and engine until the first picture uses it. In code, with reader, writer and sampler: [`planets/state/air.hpp`](../planets/state/air.hpp).

- **A block of air stands on the cells of the ground grid** at one level: usually 256 × 256 columns, starting at any cell, with any number of layers of equal height, from any floor. A finer block lies inside a coarser one, and its outer 16 cells fade into it, so there is no seam.
- **What it holds:** extinction in 1/m of up to six floating things: drops, ice crystals, falling snow and rain, ammonia ice, brown sulphide, haze or dust. One byte each: extinction = (v / 120)⁴ for v above 0, up to 1.25 per metre. Below 0 the air is clear, and v says how far it is from making cloud. So a cloud edge lies where the curve crosses 0, not at a row of cells. Colour and the way light scatters follow from the thing, in `planets/materials/`.
- **Bricks** of 8 × 8 × 8 cells, stored with one cell more on every side (10 × 10 × 10), so a sample reads one brick. A sample is a smooth curve through 27 cells; straight lines show every layer as a stripe. Clear bricks are not stored.
- **Below the size of a cell:** `Eddies`, one cube of simulated turbulence (128³, 12.6 MB) for all planets. It says where each bit of air was one turn of the eddy earlier. `AirBlock::stir` moves a sample back along it, at sizes 12 times smaller each time, down to the size of the sample. How much, comes from the shear and layering of the block.
- **Time:** blocks come every 10 minutes of the planet, each with its wind. Between two, clouds ride on that wind.
- **Pelagos, whole planet** ([`simulate/clouds.cpp`](../planets/simulate/clouds.cpp), proposed): blocks on every ground tile of level 1 or 2, drops and ice crystals, 72 layers of 250 m from sea level to 18 km, wind along the tile. A new moment about every hour, 48 minutes on the Earth test. Level 1 is 139 MB for each moment of the planet. Extinction = 1.5 · mass / (grain density · grain radius), drops of 10 µm, crystals of 35 µm. It holds storms, fronts, decks and streaks. Nothing is finer than 15 km yet.

`AirStack::sample(position, time, size)` gives the average over a ball of `size` metres. Cost on one core of a VM that lost a third of its time to neighbours, 2 million samples along rays:

| Sample | Test cloud, mostly clear | Storm of 786 km, half the bricks full |
| --- | --- | --- |
| Place already in cells, one moment | 6 ns | 49 ns |
| From a position in space, one moment | 34 ns | 176 ns |
| Between two moments | 159 ns | 407 ns |
| With eddies down to 500 m, 50 m, 1 m | - | 995, 1,119, 1,584 ns |

That is too slow for 1 µs per pixel. So walk in cells, not in space, skip clear bricks, and use eddies only near the edge of a cloud. `make air` in `planets/` measures it again and checks the promises.

File `CWAIR003`: head of 56 bytes (`AirHead`), brick numbers (i32, −1 is clear), wind (4 × i8 for every brick, also clear ones: x, y, up in steps of 2 m/s, and turns of the small eddies in steps of 1%), bricks (i8, the kinds of one cell side by side) and 8 bytes of padding. Little-endian.

## Rings, proposed

`Rings::sample(distance, angle, time, size)` in [`planets/simulate/rings.hpp`](../planets/simulate/rings.hpp) gives kg of ice per m², spiral waves included, in about 35 ns. Shade straight through is `exp(-mass × cover())`.

## Read one

```sh
cd planets && make sample     # 6 seconds: 61 km of simulated mountains and coast, then refined tiles down to 24 cm
python3 state/tile.py build/tiles/pelagos-0-8-140-190.tile
make check                    # reads them back and checks the promises above
```

C++: `#include "planets/state/tile.hpp"`, then `cw::Tile::read(path)`, `tile.height(cell)`, `tile.get(cw::L::snow, cell)` or `tile.raw<float>(cw::L::ground)` for the bare array. Python: [`tile.py`](../planets/state/tile.py).

The sample settles the format, not the look. `refine` keeps its shape. It makes streams and their valleys; rock, stones and wide river beds arrive behind the same call.

## Cost

Refining tiles and growing plants may take at most 0.3 CPU-seconds of the worst picture. See [`frame.md`](frame.md).

## The 24 distances

30 cm · 67 cm · 1.5 m · 3.3 m · 7.4 m · 16 m · 37 m · 82 m · 180 m · 405 m · 900 m · 2 km · 4.5 km · 10 km · 22 km · 50 km · 110 km · 245 km · 550 km · 1,200 km · 2,700 km · 6,000 km · 13,500 km · 30,000 km
