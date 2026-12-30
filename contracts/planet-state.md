# Planet state, draft 0

Owner: planets. Fix the open points and publish a sample in the first 30 minutes.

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

The surface is a cube pushed onto a sphere. A tile is `(planet, face, level, x, y)`. Level 0 is one whole face, and each level halves the size. A tile holds 256 × 256 cells plus a border, so neighbours match exactly. On Pelagos, level 0 cells are about 60 km wide and level 18 cells about 25 cm.

- **Stored levels** come from the big simulations and lie on VMs.
- **Refined levels** are computed when needed: `refine(parent tile, planet rules) -> child tile`. Same input, same output, on every machine. A child averages back to its parent.
- Caves, arches and overhangs are extra volume blocks attached to a tile.

## What a cell knows

| Group | Values |
| --- | --- |
| Shape | Height of the ground, height of water or ice on top |
| Rock | Type, hardness, direction and thickness of layers, direction and spacing of cracks, age |
| Loose material | Depth and grain size of rubble, sand, silt, soil, dust, ash |
| Water | Amount and direction of flow, depth, wetness, waves |
| Cold | Depth, age and density of snow, ice flow |
| Air | Temperature over the year, wind, rain, sunlight |
| Life | Which plants, how dense, how tall, how healthy |
| Cause | Which processes shaped it, for the "why" tool |

Colour, roughness and small bumps are computed from these values by one shared function. No separate texture is painted on top.

Clouds, haze and storms use the same tiles with height layers, at coarser levels, and change over time.

## Cost

Refining tiles and growing plants may take at most 0.3 CPU-seconds of the worst picture. See [`frame.md`](frame.md).

## The 24 distances

30 cm · 67 cm · 1.5 m · 3.3 m · 7.4 m · 16 m · 37 m · 82 m · 180 m · 405 m · 900 m · 2 km · 4.5 km · 10 km · 22 km · 50 km · 110 km · 245 km · 550 km · 1,200 km · 2,700 km · 6,000 km · 13,500 km · 30,000 km
