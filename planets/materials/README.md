# Materials

`look(spot, look)` in [`material.hpp`](material.hpp) turns the state of 16 spots into colour, roughness, small shape, light let through and glow. Header only, no libraries.

The headers live with the game's renderer, in `game/scene/render/materials/`. The names here are links to them. The live game asks for them in `game/scene/render/made-of.hpp`, which turns what the game knows of a place into a state.

## For the engine

1. Include `materials/material.hpp`. Fill `cw::material::Spot s{}` for 16 pixels, call `cw::material::look(s, l)`, read `cw::material::Look l`. No setup, no memory, safe from any thread. Compile with `-ffp-contract=off` for the same bits everywhere.
2. Pass the layers of a tile in the units of [`layers.def`](../state/layers.def), under the same names. Blend numbers between cells. Take the nearest cell for `rock`, `plant` and `cause`. A layer the tile does not have stays 0.
3. `pixel`: true width of the pixel on the surface in metres. Things fade into their average before they are smaller than a pixel, so do no smoothing of your own. Seen at a slant, divide the width by √(cosine between view and normal).
4. `x y z`: place in planet axes, whole 1/64 m. `fx fy fz`: the rest, 0 to 1. Only needed where `pixel` is under 1.7 m; exact to 1/1000 mm on every planet.
5. `nx ny nz`: normal of the ground as your tiles have it. `ux uy uz`: direction up. `sx sy sz`: direction to the main light, or 0 0 0. All of length 1, in planet axes.
6. `plants_drawn`: share of the plants you draw as shapes, 0 to 1. The rest is mixed into the colour, so nothing changes when shapes take over.
7. Light from the sun = colour × sun × max(0, new normal · sun) × `sunlit`. Light from the sky = colour × sky × `open`. Use both at every pixel size: they hold the shade between shapes too small to see, so brightness stays the same while zooming.
8. Shine: GGX with alpha = `roughness` and F0 = `mirror`. `roughness` already holds `slope_variance`; do not add it twice. `through_*` and `spread` (m) are light let through leaves, snow and ice.
9. `height`: how far small shapes stand out, m, for silhouettes. `glow_*`: cd/m², add it as it is.
10. Water deeper than a film is not in here: see Water below. Sea ice is: where `water` and `ice` are both there and the ice is under 12 m, draw this and not the sea. Bark of trees you draw as shapes: `bark()` in [`bark.hpp`](bark.hpp).

## A region worked out step by step

[`region.cpp`](region.cpp) runs the same rules once for every cell of a sheet and writes `red`, `green` and `blue`: what the ground looks like from far, as a mean. The game reads them in `game/scene/render/land-look.hpp`. A pixel narrower than a cell runs the rules on the cell it stands in, a wider one takes the stored colour. Snow is in none of the three: it lies on top, by its depth. The files are built with `make build/region`, use: `region <out> <picture.ppm>`, then `<layers> <latitude> <longitude> <n> <cell>` for the square and for each wider one round it.

## Small shapes

Nothing is painted. Each stone, clod, crystal, block, layer, gas hole, lichen, crack and mud plate is one thing with a place, size and turn that follow from its place on the planet ([`shapes.hpp`](shapes.hpp)).

| What | Where it comes from |
| --- | --- |
| Stones and grains, 1 mm to 2 m | Bell curve around `grain`, as wide as `sorting` says. `roundness` goes from broken faces to pebbles. Round stones have travelled, so they come from several rocks |
| Clods | Soil with humus, dry enough to crumble |
| Broken surface | Faces of every size from 1 mm to 50 cm. Height grows with size^0.8, as measured on real breaks (Bouchaud 1997). The faces are triangles, so no right angles show. Dust of an airless world slopes 17 degrees; close-up pictures of the Moon's gave 16 to 25 at 0.1 to 85 mm (Helfenstein and Shepard 1999, numbers taken from a later review). Every larger thing is drawn on top of it, so stones, blocks and cracks have ragged edges |
| Blocks and columns | `crack_spacing`. Most rock breaks along two sets of straight joints, plumb and level on cliffs. The older set runs on, the younger ends at it. Every eighth joint is a large one that cuts a whole cliff. Lava breaks into many-sided columns, tall on cliffs. The table is `COLUMNS` |
| Rock layers | `bed_height`, `bed_thickness` and tilt; thin sheets inside them in slate, shale and schist (`SPLIT`, `LEAF`). Flat ground is a stair of layers, cliffs are ribbed |
| Colour of layers | Iron from the time each formation of 16 layers was laid down: pale, yellow, orange or red |
| Gas holes, crystals | Holes in lava, 1 to 20 mm. Dark, grey and pink crystals in granite and its kin, 1 to 8 mm |
| Lichen and moss | Lichens grow outward as round patches, each of one kind, until they meet. Moss fills wet lows |
| Wind ripples | Clean dry sand. Spacing from `grain` and wind, crests across the wind |
| Lava crust | Dark plates 50 cm wide at 0.78 times the `heat`, and 17% open cracks at 1.1 times |
| Sea ice | Floes 64 m wide with open leads, finer cracks every 16 m, blocks piled up where floes were pressed together, broken pieces in the leads. Thin ice is dark because the sea shines through |
| Snow crystals, drops | Single crystals that flash like small mirrors; drops of 1 to 5 mm on damp rock. From 1 mm pixels on |
| Bark | Tears as the stem grows. Furrowed ridges, scales or smooth with pores; `build/bark oak 0.001 512 out.f32` draws a trunk |
| Dried mud | Fine river mud without plants. Plates as wide as 0.4 times the depth, edges curl up |
| Snow, dust, litter, puddles | Fill the lowest places first |

`build/patch <ground> <pixel in m> <side> out.f32` draws one of the grounds of [`grounds.hpp`](grounds.hpp) and prints its mean colour beside the coarse colour. Add `ball` to see it on every slope at once. `sheet.py` puts it beside a scan of real ground.

The shapes lie on a square grid that turns with the slope: flat ground, or one of 8 directions on cliffs. Close to a switch the ground is computed on both grids and the higher shape wins. This costs twice the time there.

## Rules

| What | Rule | Source |
| --- | --- | --- |
| Powder, soil, rock, snow, ice | R = 1 + k − √(k² + 2k), k = absorption / scattering. k of a mix is the mean of the k's | Kubelka and Munk 1931 |
| Things side by side, layers on top | Colours mixed by area. A layer hides 1 − e^(−depth / full depth) | |
| Grain size | k grows with size^0.6 | Fitted to the USGS olivine and chlorite size series |
| Iron | Natural rust is a very thin skin that colours about 20 times more than the same mass of coarse rust. Yellow goethite where it is cool, red hematite where it is warm | USGS mixes with 2% of 0.02 µm grains |
| Shade between shapes | Light seen from above falls as (1 + 0.66 v) / (1 + 1.16 v), v = mean squared slope. Low sun is kept from being counted twice | Fitted to our own broken surface; Smith 1967 |
| Rock colours | Minerals mixed by volume, from measured spectra: fresh, weathered, and as sand | [`make_table.py`](make_table.py) |
| Blown sand | 96% quartz: long ways in the wind leave hardly a dark grain. With the thin iron coat of 500 years it sends back 0.47, 0.37, 0.28 of red, green, blue | the quartz mix of [`make_table.py`](make_table.py); the coat is chosen |
| Wet ground | k × 3.2 when pores are full. Sand at 0.26 falls to 0.12; USGS measured 0.26 to 0.13 | Twomey 1986 |
| Snow and bubbly ice | k = 6.5 × absorption × grain size, plus dust | Warren and Wiscombe 1980, Kokhanovsky and Zege 2004 |
| Glow | Planck's law | |

Numbers in the code without a source here are chosen by us: how fast rinds grow, how thick layers hide what is below, slope of small shapes.

`make materials` runs `check.cpp` and prints the speed on one core. The check measures the averages used for shapes too small to see, and at three heights of the sun, and fails if any ground changes colour by 6% or brightness by 5% between pixels of 0.3 mm and 300 m.

`colours.py build/patch` compares 19 grounds with measured colours. The scans have no known exposure, so their lightness is only a hint; `hue` leaves it out.

## Water

[`water.hpp`](water.hpp): make one `Sea` for each tile, one `Moment` for each picture with `sea.at(time, pixel)`, then `sea.look(moment, spot, look)` for every 16 pixels.

- `height` is above still water. March to it, or move the flat surface by it. Then light it with `slope_x`, `slope_y` and `slope_variance`.
- `below(look, ground)` is the light coming back out of the water. `mirrored(cosine, slope_variance)` is the share mirrored. Foam covers both, with colour `FOAM`.
- `make water` prints the speed on one core. `build/water out.ppm 2 60 0.2 0` draws a test beach.
