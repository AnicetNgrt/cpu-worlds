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
