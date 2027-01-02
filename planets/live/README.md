# Data files for the live game

These programs make the files that the live game reads. The files stay on VMs; `tools/data` carries one to the game.

## What the law of rock keeps of today's land

`make build/live_old_land`, then `build/live_old_land PLACES DATA`, once for a World: it writes plates, places, today's coast and how high the land lies into `DATA/pelagos`. `PLACES` comes from `places.py`; the files of the live game are named by the `PERI_` variables of its settings. After that [`simulate/bedrock.cpp`](../simulate/bedrock.cpp) needs nothing of the game. Rules: [`pelagos.md`](../rules/pelagos.md), "The live planet: big shape and rock".

## New land: squares

`square.sh` makes a square of land, some 130 km wide, in which rivers and slopes have worked for 20 million years.
Shapes wider than 15 km stay, everything finer is new: valleys that join, ridges, basins, beds of hard and soft rock.

1. `heights` asks the game itself for its ground, with an empty square there, and where lakes stand.
2. `squares grow` runs the rivers and slopes (`../refine/region.cpp`), from 256 m cells down to the last.
3. It stores the difference to the old ground in the game's own form (`game/scene/render/ranges.hpp`, kind 3).
   The difference fades to nothing over 8 km at the edge and over 4 km at a lake.

A square must not touch a place: `heights pick` tells how far the next one is.
`heights points` before and after shows whether ground stayed the same to the bit, `heights rays` whether rays and feet agree.

## The shore of a square

`make shore-square` builds `shore_square`: waves, cliffs, sand along the coast, deltas, lagoons behind the beach, then beach and bars in the cells. It takes a folder of layers and comes after the rivers. Rules: [`pelagos.md`](../rules/pelagos.md), "Coasts and water".

    build/shore_square FOLDER CELLS CELL_M YEARS FETCH_KM SWELL_M SWELL_S SWELL_FROM_DEGREES

- It writes the shore layers and a new `ground`, keeps the one it got as `ground_before_coasts`, and leads the rivers on across land that is new.
- With 0 years only the profile of the shore is drawn. Use that for a finer square whose coast line comes from a wider one.

## Snow and ice of a square

`make gulf-ice` builds `gulf-ice`. It takes a folder of layers of a square with today's climate and, for the ice, the climate of the ice age (`ice_*`). Rules: [`pelagos.md`](../rules/pelagos.md), "Snow" and "Ice". The first lines of [`gulf_ice.cpp`](gulf_ice.cpp) say how to call it.

## What the land is: the sheet

`sheet` writes the file `PERI_LAND` from the plain layers of a region, `sheet_check` reads it back as the game does. The format and how to ask it: [`land-sheet.hpp`](../../game/scene/render/land-sheet.hpp). Layers and units: [`layers.def`](../state/layers.def).

    make sheet
    build/sheet out.land LATITUDE LONGITUDE CELLS CELL_M FOLDER [the same five for a finer square inside]
    PERI_LAND=out.land build/sheet_check LATITUDE LONGITUDE CELLS CELL_M FOLDER

- A folder holds `<layer>.f32` (in the unit of the layer) or `<layer>.u8` (as stored). Missing layers are left out. A layer may have 2, 4, 8 ... times wider cells than the square.
- A finer square lies inside a wider one and takes over from its edge to a 32nd of its width inside.
- The writer makes three layers itself: `lake` and `lake_level` (still water is level, the ground draws its shore) and `known` (how far the new land counts against the old one: 1 inside, 0 at the edge, over some 50 km of uneven width).
- Inside, the sheet's ground replaces every older band of relief, for rays, feet and server alike. Built places keep their own ground, to 9 km round them. Shapes finer than a cell go into `detail()` in [`land-detail.hpp`](../../game/scene/render/land-detail.hpp).
- In the game every frame has `frame.landSheet`: `const auto here=frame.landSheet.at(p,footprint);` then `here.inside`, `here(landsheet::snow)`, `here.id(landsheet::rock)`, `here.colour()`.

## What drawing reads: ready tiles

`ready` works out the finished ground of a square, once, with the game's own rules: height, lowest and highest point, slopes and their spread, colour without snow, water, snow, plants, seen sky. The format is [`ready-tiles.md`](../../contracts/ready-tiles.md); the layers are 100 to 116 in [`layers.def`](../state/layers.def).

    make ready
    PERI_LAND=out.land build/ready FOLDER LATITUDE LONGITUDE CELLS CELL_M [FINEST_LEVEL]
    PERI_LAND=out.land build/ready check FOLDER

- It needs the game's data files in the environment, as `heights` does. 65 km at level 12 (15 m cells) with all coarser levels: 2 minutes 18 seconds on 16 cores.
- Each cell is worked out at 4 x 4 points, then averaged. A coarser cell is the mean of its four; its lowest and highest are theirs, its spread is theirs and that between their slopes.
- `check` reads the tiles back: borders of neighbours equal to the bit, coarser cells the mean of the finer ones, the game's ground between lowest and highest.

## Valleys of the whole planet

`valleys` makes the file `PERI_VALLEYS` ([`valley-file.hpp`](../../game/scene/render/valley-file.hpp)), `valley_check` compares the game's fast reader with the plain one.

## Islands of the open sea

    make build/live_isles
    PERI_CRUST=... PERI_COVER=... build/live_isles PLACES OLD_LIST FOLDER

- Writes `pelagos.isles` (where each island stands), `pelagos.island` (the ground of each one, 76 MB) and `islands.txt` for the maker of the rock. `PLACES` comes from `places.py`; islands of the old list at such a place stay as they are.
- `../simulate/island.hpp` grows one island, with the rules of the rivers for its streams. The game draws and stands on both files with [`isles.hpp`](../../game/scene/render/isles.hpp). Without `PERI_ISLAND` it draws plain shapes on the same places.
- 846 islands take three minutes on 16 cores.

## Pelagos clouds

Every viewing distance, shadow and precipitation query reads `PERI_NEAR_SKY`. The [reader](../../game/scene/render/near-sky-read.hpp) uses one volume per cloud type. Each weather square has a wind, a base, a height, an orientation and a share of the sky that each deck can occupy. The live water column sets the current share, independently above and below 5,190 m. Sunlight is interpolated at the cloud, so a change of observer leaves it in place.

The source fields are procedural. The [skies solver](../simulate/skies.cpp) grows nine kinds of moist air from the [specified atmospheric profiles](../rules/pelagos.md#skies). The [tile builder](../simulate/sky_tile.cpp) integrates rain, extinction and illumination at 25 sun positions. `cloud_globe.py IN OUT` packs the reference climate from `IN-<face>.air` and `IN-shapes.bin` for the offline [packer](../simulate/near_sky.cpp). The runtime has no second cloud map for distant views.

The [regional forecast](mesoscale.cpp) moves vapour, liquid, rain and ice through 6,291,456 columns. It imports the winds, water, temperature and cold pools of the same saved [16-layer atmosphere](../../game/sim/src/sim/hydrometeors.hpp) at one instant. It combines them with boundary-layer winds and local terrain. Water exchanged through a face is counted once in each direction, including across cube edges. Precipitation, surface exchange and ventilation enter the global budget. A run stops on an invalid time step, unphysical mass or excessive water imbalance.

Over land, the forecast measures how far the condensation level varies along the low wind. It weights neighbouring heights by the air crossing each face in half an hour. When the resulting vertical excursion exceeds two local deck depths, the renderer gets a lifted layer in place of a thin marine inversion. This rule selects 7,438 cells in the archived forecast. It uses no place names, camera positions or distances.

The ninth volume grows in a periodic box about 15 km wide, with moist air beneath a stable lid. After ten simulated minutes on a 128 × 128 × 36 grid, the solver refines all three axes and integrates ten more minutes. The [volume packer](../simulate/near_volume.hpp) supplies the same extinction levels, occupancy, cover ranks and photon samples as for the original eight volumes. Both decks keep the forecast's cover and cloud bases.

The [mixing pass](../simulate/sky_mixing.cpp) transports the fine fluctuations by periodic shears, lifts the undersides of warm clouds and lets falling ice drift with height. It refits the ice coverage curve and integrates sunlight along 25 sets of rays. For a field of separate clouds, the coverage curve stops when all available clouds are visible. Otherwise the transition to a wetter patch would fill the clear air between clouds and draw a bright ring. Continuous sheets retain their full optical range.

Open and closed marine cells share a horizontal grid of about 120 m. The two simulations retain their own vertical profiles, condensate, rain and cell structure. The mixing pass rescales their horizontal extent before tracing the direct solar beams. This keeps the change of cloud type from also changing the sampling pitch by a factor of four.

All these calculations run ahead of play. The stored field represents one seven-hour forecast. During a flight the live circulation and hydrometeor services keep advancing and the renderer uses their changing optical depths and the local drift of the volumes. Neither the regional forecast nor the solar solve runs per picture.

To reproduce the reference atlas from archived simulation outputs on a build VM, use the same world second for the reference climate and the weather. The [packing recipe](pelagos_sky.py) lists the eight tile names and their SHA-256 digests in packing order. It verifies all ten inputs and the final bytes before publishing the file. The weather input is the output of `decks.py FILE.decks weather-982988.u8`.

```sh
cd planets
make near_sky two_skies
python3 live/pelagos_sky.py sky weather-982988.u8 d2d4a4dcad6492dc-clouds-of-pelagos.globe d7800cf8b034332e-skies-of-pelagos.near
PERI_NEAR_SKY=d7800cf8b034332e-skies-of-pelagos.near PERI_CLOUD_GLOBE=d2d4a4dcad6492dc-clouds-of-pelagos.globe build/two_skies 200
```

To produce the worker atlas, use the reference atlas, the archived atmospheric state and the game data of this release. The [forecast recipe](pelagos_fronts.py) checks each input, the forecast, the lifted layer, the packed volume and the final atlas by SHA-256 before it runs the ray tests. Use `--surface surface.bin` to repeat the run from the exact sampled terrain instead of rebuilding it.

```sh
make cloud_ground mesoscale ridge_cloud sky_mixing cloud_prefix
python3 live/pelagos_fronts.py d7800cf8b034332e-skies-of-pelagos.near weather-15776.bin skies-of-pelagos.near --data "$CPUW_DATA"
```

The [convection recipe](pelagos_convection.py) uses that forecast as its input. It keeps the weather map and six other cloud types intact. It grows separate land and marine boundary layers using variations in vapour, surface energy exchange and wind shear. Clouds of different areas lose cover according to their peak optical depth within each size class.

After 90 simulated minutes, the land solver restores two bands of velocity fluctuations at fixed mean and energy per component and level. It projects the velocity, then moves heat, vapour and condensate for a further minute.

In the high layer, ice settles through winds that change with height. The solver adds internal waves on the last refinement and lets them carry moisture. A distribution of fall speeds spreads the crystals. The model keeps a separate field of ice-bearing updrafts at every height. For each receiving layer it integrates the wind relative to each source overhead, with a correction for the local air motion over one eddy turnover. The 500-second conversion time weights how many crystals survive the descent. A symmetric transfer draws ice toward those trails and leaves any excess at the source. It checks the mass balance separately for each receiving layer before converting ice to optical depth. The optical calculation uses an equivalent-sphere radius of 22 to 75 microns assuming 65 crystals per litre. The number and size limits are model assumptions.

Each simulation advances on three successive grids. The land regime covers a 15.3 km square with a final spacing of 30 m. The other regimes cover a 30.7 km square with a final spacing of 60 m. The simulations, crystal transport and 25 photon fields run on the build machine. The game reads the same volume format and uses the forecast to place and advect the clouds. For a faster rebuild, pass `--tiles DIR` with the three verified simulation outputs `land.sky`, `marine.sky` and `cirrus.sky`.

```sh
make ridge_cloud sky_mixing cloud_prefix
python3 live/pelagos_convection.py skies-of-pelagos.near convection.near
```

The next forecast starts from `convection.near`. Six additional moist-air
simulations supply broken inland cloud, a capped marine layer, open cells along
a front, sheared thunderstorms, falling ice and deep cumulus. Each starts on a
128 by 128 horizontal grid. Storms grow to 256 by 256 and the others to 512 by
512. The 25 light fields and the rain and extinction volumes are prepared here.

The global forecast advances saturated area on the six connected faces for
264 steps of 256 seconds. Wind and rain-driven outflows redistribute that area.
The solver checks conservation using cell areas on the sphere. The packer
then measures how much light the actual columns transmit. The renderer uses
those same columns when it builds the lower resolution projections.

```sh
make ridge_cloud sky_mixing organisation cloud_prefix
python3 live/pelagos_marine.py convection.near marine.near
```

With `--tiles DIR`, the script checks and reuses `gaps.sky`, `shelf.sky`,
`curl.sky`, `squall.sky`, `streak.sky` and `congestus.sky`. It always
recomputes the global circulation and verifies the packed result.

The [air-mass recipe](pelagos_airmass.py) starts from that complete marine
atlas. It holds the forecast, geography and world time fixed while replacing
the mixed layer, organised storms and falling ice. Pressure and buoyancy
start as a spectrum of disturbances in physical coordinates. The model
retains the phases of those disturbances across refinements. Cloud edges,
plumes and gaps develop in the evolving velocity, water and heat fields.

The mixed layer covers 61.36 km and finishes at 59.9 m horizontal spacing.
Moist and dry sectors meet on broad fronts. Horizontal pressure
gradients on the velocity faces set convergent flow below the inversion
and a sheared current along each front. The inversion follows the same
humidity and temperature profile. Advection and condensation then set
the extent of cloud at each height.

The storm profile includes evaporatively cooled
outflows of different ages. The model assumes a shallow-pool speed given
by the square root of twice its depth times the reduced gravity. The
initial evaporative temperature decrease balances the heat added as
vapour. The [NWS discussion of storm cold pools](https://www.weather.gov/media/zhu/ZHU_Training_Page/convective_parameters/storm_type_hodographs.pdf#page=2)
describes the circulation. The numerical depths, ages and initial
perturbations are model parameters.

The solver continues the existing pressure projection, heat and water
transport, precipitation and ice fall calculations. Each replacement
recomputes the 25 incident solar fields and the packed volume. The
closure step measures the columns again before the worker builds its
projections and shadow lookups. The recipe verifies the atmosphere,
the exact bytes of the unchanged forecast and the prefix ray check.

```sh
make ridge_cloud sky_mixing cloud_prefix
python3 live/pelagos_airmass.py marine.near airmass.near
```

With `--tiles DIR`, supply all three matching tiles `squall.sky`,
`gaps.sky` and `streak.sky`. Each must match its recipe digest.

The [upper ice recipe](pelagos_ice.py) uses the air-mass atlas as input.
It transports falling crystals on the 1,024 × 1,024 grid, with 60 layers
at the final step. The tile and its directional lighting are packed into
the same cloud volume. The lower decks and the weather forecast stay
byte-identical. Use a matching `streak.sky` with `--tiles DIR` to skip
the growth run.

```sh
make ridge_cloud sky_mixing cloud_prefix cloud_sun
python3 live/pelagos_ice.py airmass.near ice.near
build/cloud_sun
```

For experiments with new simulations, run the underlying programs directly.

```sh
make skies sky_tile sky_view
build/skies streets start out/s 128 26 10 90 && build/skies streets finer out/s 90 52 40
build/sky_tile streets out/s-11 130 streets.sky
build/sky_view streets.sky
PERI_CLOUD_GLOBE=clouds.globe build/near_sky near.bin weather.u8 982988 streets=streets.sky ice=ice.sky
```
