# The world machine

One runner makes the land of every world by the same laws: the whole globe at 2 km cells, then finer in pieces.

- [`../worlds.def`](../worlds.def): the physical facts, one line for each world. A law reads its numbers there through [`facts.hpp`](facts.hpp) and asks what follows from them (`rains()`, `blows()`, `shell()`, `scarred()`, `erupts()`), never which world it is.
- [`piece.hpp`](piece.hpp): the square window of the cube grid that every law works on. A law is `void law(Piece& p, const Facts& f)`.
- `make world-check`: windows agree where they overlap, over edges and corners of the cube too.

## Where the numbers disagree

`worlds.def` takes the day and the year of the live sky (`game/scene/render/ephemeris.hpp`), because players see them. The rest comes from the rules pages. The laws written before still hold their own copies until each reads the facts.

| Fact | Rules page or law | Live game | Taken |
| --- | --- | --- | --- |
| Pelagos, day | 28 h | 5.49 h | live |
| Pelagos, tilt | 24° | 41° | live |
| Pelagos, gravity | 11.7 m/s² | 9.81 | live |
| Pelagos, sunlight | 1,340 W/m² | 1,850 as drawn, 1,400 in its climate | 1,400 |
| Pelagos, year; air pressure | 380 days; 1.2 bar | 386 days; 1.0 bar | live |
| Cinder, gravity | 1.31 m/s² | 2.716 | rules: its craters are worked out with it |
| Cinder, day | 21 days | 5.49 h, locked to Pelagos | live |
| Vesper, gravity | 18.0 m/s² | 11.35 in its lava drawing | rules |
| Vesper, day | 17 h | 19.9 h | live |
| Glacia, day; year | 19 h; 981 days | 15.1 h; 1,042 days from its orbit | live |
| Aurelia, day | 9.97 h, "as in the live game" | 10.97 h | live |
| Aurelia, sunlight | 50 W/m², as far out as Jupiter | its orbit is at 1.94 times the Earth's distance | rules |

Tilts of Aurelia, Cinder, Vesper and Glacia are from the rules pages and not compared with the axes of the live sky. The mean warmth of Cinder and the gas numbers of Vesper and Glacia are worked out from their rules pages (height over which air thins, cooling with height).
