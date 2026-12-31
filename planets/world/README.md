# The world machine

One runner makes the land of every world by the same laws: the whole globe at 2 km cells, then finer in pieces.

- [`../worlds.def`](../worlds.def): the physical facts, one line for each world. A law reads its numbers there through [`facts.hpp`](facts.hpp) and asks what follows from them (`rains()`, `blows()`, `shell()`, `scarred()`, `erupts()`), never which world it is.
- [`piece.hpp`](piece.hpp): the square window of the cube grid that every law works on. A law is `void law(Piece& p, const Facts& f)`.
- [`run.py`](run.py): every law in nature's order on one world, first the whole globe at 7.7 km, then finer. A law whose facts do not hold is skipped, and a law runs again only when its program, its facts or what it reads has changed. `<level>/laws/<law>.json` holds the sums, the time, the memory and the size on disk. After each level it checks the land and draws the globe and three maps, in `<level>/check/`.
- [`cut.cpp`](cut.cpp): cuts the land into pieces of whole catchments, 4096 cells a side. A river that is too large is cut at a cell; its upper part runs first and hands over its water, mud and area.
- [`hand_out.py`](hand_out.py): hands the pieces to many VMs. A VM may die; its piece goes to another. `--again N` runs every Nth piece on two VMs and compares the sums. `--share N` runs N pieces at once on each VM. [`laws.py`](laws.py) says what each law reads and writes, and cuts the globe into squares for the laws that need no catchments (climate on the heights, coasts, plants).
- [`run_piece.hpp`](run_piece.hpp): the program of a law on one piece, without any data of the game; one `law_<name>.cpp` for each. [`window.cpp`](window.cpp) carries the fields of a piece between VMs, [`globe.cpp`](globe.cpp) works on whole fields: finer, coarser, from another World (the crust's fields come so), the sea, and the runoff from rain and evaporation.
- [`tiles.cpp`](tiles.cpp): fields of a World as ready tiles for the store. [`../check/joins.py`](../check/joins.py): do the pieces fit together, in height and in water?
- [`law_bedrock.cpp`](law_bedrock.cpp): the big shape and the rock, the first law of a world with plates ([`../simulate/bedrock.cpp`](../simulate/bedrock.cpp)). It needs no strip round a piece. It starts from plates.txt, places.txt and three broad fields that [`../live/old_land.cpp`](../live/old_land.cpp) writes once.
- [`../live/given.cpp`](../live/given.cpp): the ground that the laws start from: the crust's, and round the places that of today's game.
- `make world-machine` builds the programs, `make build/given` the one that needs the game's sources.
- `make world-check`: windows agree where they overlap, over edges and corners of the cube too.

## The facts

The live game wins on every world: gravity, day, year and tilt in `worlds.def` are those that players feel, and the rules pages say the same. The five worlds travel round the suns together, so that players can fly between them. By distance all would be as warm as Pelagos, so the sunlight and the mean warmth of each world are given facts, not worked out from its place.

Older laws still hold numbers of their own (`simulate/climate.hpp`, `rivers.hpp`, `crust.hpp`, `coast.cpp`, `lava.hpp`, `impacts.hpp`). Each reads the facts with its next run.
