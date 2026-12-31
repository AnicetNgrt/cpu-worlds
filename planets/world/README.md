# The world machine

One runner makes the land of every world by the same laws: the whole globe at 2 km cells, then finer in pieces of river land, each made whole on one VM.

- [`../worlds.def`](../worlds.def): the physical facts, one line for each world. A law reads its numbers there through [`facts.hpp`](facts.hpp) and asks what follows from them (`rains()`, `blows()`, `shell()`, `scarred()`, `erupts()`), never which world it is.
- [`piece.hpp`](piece.hpp): the square window of the cube grid that every law works on. A law is `void law(Piece& p, const Facts& f)`.
- [`run.py`](run.py): every law in nature's order on one world, first the whole globe at 7.7 km, then at 1.9 km, then finer in pieces. A law whose facts do not hold is skipped, and a law runs again only when its program, its facts or what it reads has changed. `<level>/laws/<law>.json` holds the sums, the time, the memory and the size on disk. After each level it checks the land and draws the globe and three maps, in `<level>/check/`.
- [`cut.cpp`](cut.cpp): cuts the land into pieces of whole catchments, 4096 cells a side. A river that is too large is cut at a cell; its upper part runs first and hands over its water, mud and area.
- [`hand_out.py`](hand_out.py): hands the pieces to many VMs. A VM may die; its piece goes to another. `--again N` runs every Nth piece on two VMs and compares the sums. `--share N` runs N pieces at once on each VM. [`laws.py`](laws.py) says what each law reads and writes, and cuts the globe into squares for the laws that need no catchments (climate on the heights, coasts, plants, snow).
- [`run_piece.hpp`](run_piece.hpp): the program of a law on one piece, without any data of the game; one `law_<name>.cpp` for each. [`window.cpp`](window.cpp) carries the fields of a piece between VMs, [`globe.cpp`](globe.cpp) works on whole fields: smoothly finer, coarser, from another World (the crust's fields come so).
- **Finer than 1.9 km** (`basin` in [`laws.py`](laws.py)): one VM makes a piece of whole river catchments with all its laws in a row: bedrock, start, fine climate, runoff, rivers, rotting rock, what ice and wind changed later on wider cells, fine climate again, coasts, plants, snow. It gets the 1.9 km land under its window and what the pieces upstream hand down, about 0.6 GB, and sends back the tiles of its own cells and a rim of 64 cells for its neighbours. If a VM dies, only its piece is made again.
- [`law_bedrock.cpp`](law_bedrock.cpp): the big shape and the rock, the first law of a world with plates ([`../simulate/bedrock.cpp`](../simulate/bedrock.cpp)). It needs no strip round a piece. It starts from plates.txt, places.txt and three broad fields that [`../live/old_land.cpp`](../live/old_land.cpp) writes once.
- [`law_hot_crust.cpp`](law_hot_crust.cpp): the big shape before lava, the first law of a world of volcanoes ([`../simulate/hot_crust.cpp`](../simulate/hot_crust.cpp)). It starts from the facts of the world alone and also writes the lists volcanoes.txt and rifts.txt. The lava law does not read them yet.
- [`law_fine_climate.cpp`](law_fine_climate.cpp): the 1.9 km climate on finer ground, corrected by how each field changes with height round each place.
- [`law_decay.cpp`](law_decay.cpp): rock that rots where it stands, metres deep under warm, wet and gentle land.
- [`law_snow.cpp`](law_snow.cpp): the snow that lies in late winter of the north, the season that the game shows from afar, by the rule the game's land pieces use ([`../refine/snow.hpp`](../refine/snow.hpp)).
- [`tiles.cpp`](tiles.cpp): fields of a World as ready tiles for the store; the tiles of one piece; and all pieces joined, with every wider level. [`../check/joins.py`](../check/joins.py): do the pieces fit together, in height, in water and in every other field? [`../check/edges.py`](../check/edges.py): does a field stand out in the rows beside the edges of the cube? The run stops if one of them says no.
- [`../live/given.cpp`](../live/given.cpp): today's ground round the places. [`law_start.cpp`](law_start.cpp) joins it with the crust's.
- `make world-machine` builds the programs, `make build/given` the one that needs the game's sources.
- `make world-check`: windows agree where they overlap, over edges and corners of the cube too.

## The facts

The live game wins on every world: gravity, day, year and tilt in `worlds.def` are those that players feel, and the rules pages say the same. The five worlds travel round the suns together, so that players can fly between them. By distance all would be as warm as Pelagos, so the sunlight and the mean warmth of each world are given facts, not worked out from its place.

Older laws still hold numbers of their own (`simulate/climate.hpp`, `rivers.hpp`, `crust.hpp`, `coast.cpp`, `lava.hpp`, `impacts.hpp`). Each reads the facts with its next run.
