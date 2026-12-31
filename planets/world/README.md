# The world machine

One runner makes the land of every world by the same laws: the whole globe at 2 km cells, then finer in pieces.

- [`../worlds.def`](../worlds.def): the physical facts, one line for each world. A law reads its numbers there through [`facts.hpp`](facts.hpp) and asks what follows from them (`rains()`, `blows()`, `shell()`, `scarred()`, `erupts()`), never which world it is.
- [`piece.hpp`](piece.hpp): the square window of the cube grid that every law works on. A law is `void law(Piece& p, const Facts& f)`.
- `make world-check`: windows agree where they overlap, over edges and corners of the cube too.

## The facts

The live game wins on every world: gravity, day, year and tilt in `worlds.def` are those that players feel, and the rules pages say the same. The five worlds travel round the suns together, so that players can fly between them. By distance all would be as warm as Pelagos, so the sunlight and the mean warmth of each world are given facts, not worked out from its place.

Older laws still hold numbers of their own (`simulate/climate.hpp`, `rivers.hpp`, `crust.hpp`, `coast.cpp`, `lava.hpp`, `impacts.hpp`). Each reads the facts with its next run.
