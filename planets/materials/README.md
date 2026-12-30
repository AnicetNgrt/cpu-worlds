# Materials

`look(spot, look)` in [`material.hpp`](material.hpp) turns the state of 16 spots into colour, roughness, small shape, light let through and glow. Header only, no libraries.

## For the engine

- Give each layer in the unit of [`layers.def`](../state/layers.def). Blend numbers between cells, but take the nearest cell for `rock`, `plant` and `cause`. Leave the rest at 0 with `Spot s{}`.
- `pixel` is the width of the pixel on the surface in metres. `x y z` is the place in planet axes in 1/64 m, plus the rest from 0 to 1. This is exact to 1/1000 mm anywhere on every planet.
- `plants_drawn` is the share of plants you draw as geometry. The rest is mixed into the ground colour, so nothing changes when geometry takes over.
- `roughness` already includes `slope_variance`. Do not add it twice.
- `sx sy sz` is the direction to the main light. `sunlit` is the share of it that gets past the small stones around the pixel, `open` the share of the sky. Multiply your light by them at every pixel size: they also hold the shade between shapes too small to see.
- `nx ny nz` is the normal with small shapes. `height` is how far they stand out, for the edge of a silhouette.
- Every small shape fades into its average before it gets smaller than about one pixel. So use the true pixel width, and no extra smoothing.
- Glow is in cd/m². Water deeper than a film is not part of this: the `water` layer is drawn by its own rule.
- Compile with `-ffp-contract=off` for the same bits everywhere.

## Small shapes

Nothing is painted. Each stone, clod, crystal, ledge, crack and mud plate is one thing with a place, size and turn that follow from its place on the planet ([`shapes.hpp`](shapes.hpp)).

| What | Where it comes from |
| --- | --- |
| Stones and grains, 1 mm to 2 m | Bell curve around `grain`, as wide as `sorting` says. `roundness` goes from broken faces to pebbles. Round stones have travelled, so they come from several rocks |
| Clods | Soil with humus, dry enough to crumble |
| Broken surface | Faces of every size from 1 mm to 50 cm. Height grows with size^0.8, as measured on real breaks (Bouchaud 1997). Every larger thing is drawn on top of it, so stones, ledges and cracks have ragged edges |
| Ledges | Plates of rock at different heights, along the main cracks |
| Lichen and stains | Patches that follow the broken surface |
| Wind ripples | Clean dry sand. Spacing from `grain` and wind, crests across the wind |
| Cracks | `crack_spacing` and `crack_direction` |
| Rock layers | `bed_height` and `bed_thickness`. Hard layers stand out on slopes |
| Lava crust | Dark plates 50 cm wide at 0.78 times the `heat`, and 17% open cracks at 1.1 times |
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
| Rock colours | Minerals mixed by volume, from measured spectra: fresh, weathered, and as sand | [`make_table.py`](make_table.py) |
| Wet ground | k × 3.2 when pores are full. Sand at 0.26 falls to 0.12; USGS measured 0.26 to 0.13 | Twomey 1986 |
| Snow and bubbly ice | k = 6.5 × absorption × grain size, plus dust | Warren and Wiscombe 1980, Kokhanovsky and Zege 2004 |
| Glow | Planck's law | |

Numbers in the code without a source here are chosen by us: how fast rinds grow, how thick layers hide what is below, slope of small shapes.

`make materials` runs `check.cpp` and prints the speed on one core. The check measures the averages used for shapes too small to see, and fails if any ground changes colour by 6% or brightness by 25% between pixels of 0.3 mm and 300 m.

## Water

[`water.hpp`](water.hpp): make one `Sea` for each tile, one `Moment` for each picture with `sea.at(time, pixel)`, then `sea.look(moment, spot, look)` for every 16 pixels.

- `height` is above still water. March to it, or move the flat surface by it. Then light it with `slope_x`, `slope_y` and `slope_variance`.
- `below(look, ground)` is the light coming back out of the water. `mirrored(cosine, slope_variance)` is the share mirrored. Foam covers both, with colour `FOAM`.
- `make water` prints the speed on one core. `build/water out.ppm 2 60 0.2 0` draws a test beach.
