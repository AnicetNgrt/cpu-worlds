# Simulations

Each topic is one function `void topic(World&, const Rules&)` in its own file, declared in its own header, with a small `main` for running it alone. A planet is a program that calls the topics in nature's order and repeats them until the land settles: `pelagos.cpp`, `glacia.cpp`, `vesper.cpp`, `cinder.cpp`, `aurelia.cpp`.

Topics talk only through the fields of a [`World`](../state/world.hpp): plain float files on a VM. Start coarse (level 1 or 2, minutes), then repeat at level 4 (Pelagos: 3.8 km, 100 million cells).

Rules for all of them:

- Chance enters only through `disturbance()` at the start, and stays tiny.
- Rivers, cracks and flows must not follow the grid. Use `Grid::point()` and real distances.
- What is taken away somewhere is put down somewhere else. Print the balance.
- Same input, same output, whatever the number of threads.

## Fields besides the layers

Names and units of [`layers.def`](../state/layers.def) come first. Extra fields:

| Field | Unit | Written by | Meaning |
| --- | --- | --- | --- |
| `uplift` | m/year | crust | speed at which plates and cooling alone lift or sink the ground. Without the floating up that follows wear: rivers works that out from what it really takes away |
| `crust` | m | crust | thickness of the crust |
| `continent` | 0-1 | crust | share of light continental rock |
| `crust_age` | years | crust | time since this piece of crust formed |
| `fold` | 1 | crust | how strongly the layers were squeezed |
| `runoff` | m/year | climate, and rivers on new land | rain and melt that reach the rivers |
| `warmth_1` to `warmth_12` | K | climate | mean air temperature of each twelfth of the year; 1 starts 79 days before the northern spring |
| `cloudiness` | 1 | climate | share of the sky under cloud, mean of the year |
| `cloud_thick`, `cloud_top` | 1, m | clouds | how thick the clouds are from top to bottom (light left = exp(-thick)) and how high their upper side lies, at the last moment |
| `rain_1` to `rain_12` | mm/year | climate | rain and snow of that twelfth, as a yearly rate |
| `wind_e_1`, `wind_n_1` to 12 | m/s | climate | mean wind of that twelfth, 10 m above the ground |
| `discharge` | m3/s | rivers | water leaving the cell, yearly mean |
| `receiver` | cell number, as the bits of a uint32 | rivers | the neighbour this cell drains into; itself at the end |
| `sand` | m | wind | depth of loose sand |
| `ice_slide` | m/year | ice | speed of the ice over its bed; 0 where it is frozen on |
| `gain` | m/year | glacia | snow minus loss to the dry air, as ice |
| `line_height`, `line_width` | m | glacia | height and full width of the greatest ridge or band that crosses the cell; `line_e`, `line_n` (m) lead from the middle of the cell to its crack, `crack_direction` is its run |
| `chaos` | 0-1 | glacia | share of the shell that broke up over a hot vent and froze again |
| `rain_swing` | -1 to 1 | nobody yet; `plants` then takes it from `rain_1..12` and `warmth_1..12` | season of the rain: rain of a month = mean × (1 + swing × cosine), 1 when it all falls in the warm half of the year, -1 in the cold half |
| `ground_start` | m | crust | ground before rain, ice and wind worked on it |
| `gas_thick` | 1 | gas | thickness of the cloud layer, against its mean |
| `gas_deep_spin` | 1/s | gas | how fast the deep air turns, counted from the turning planet; level 0 only, its wind follows from it |
| `gas_x` `gas_y` `gas_z` | m/s | gas | wind as a vector in space, not east and north |
| `gas_ice`, `gas_haze` | 0-1 | gas | ammonia ice of the white deck; brown haze made by sunlight |
| `gas_fuel` | 1 | gas | warm damp air waiting below; near 1 a storm breaks out |
| `born`, `vent` | year | vesper | when the lava on top came out; when a vent last opened here. Counted from the start of the simulation |
| `supply` | 1 | vesper | how strongly hot rock rises below |

**Aurelia's rings for the live game** (setting `PERI_RINGS`, 14 MB): `ring_blocks` makes a square piece of ring with every block in it; six densities, three starts of each, 1 to 6 minutes each on 5 cores; `rings <file> <pieces of each density> <piece>...` works out the profile of the whole ring and puts the pieces behind it. Read by [`ring-blocks.hpp`](../../game/scene/render/ring-blocks.hpp) and drawn by [`ring-drift.hpp`](../../game/scene/render/ring-drift.hpp).
**Aurelia for the live game:** `aurelia <data> film <level> <moments>` writes the clouds of the next hours, `eddies` a cube of small turbulence. [`live/aurelia_film.cpp`](../live/aurelia_film.cpp) draws finer threads with the simulated wind and packs both into the game's file `PERI_AURELIA`, about a quarter of an hour on 16 cores. `check/gas_sheet.py` makes a picture of the film. The renderer reads it in [`advection.hpp`](../../game/scene/render/advection.hpp).
