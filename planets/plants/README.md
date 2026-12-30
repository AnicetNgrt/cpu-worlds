# Plants

Trees, woods and grass as real geometry, grown from rules. Triangles come with a part (bark, leaf, needle, blade, straw, ear) and an amount; `planets/materials/` turns those into colour and light.

- **Trees** ([`tree.cpp`](tree.cpp), values in [`species.def`](species.def)): year by year, every bud saves up growth from the light it gets, then makes new wood. Leaves shade what is below them. A branch whose leaves get too little light dies. Thickness follows the pipe model, and branches bend under their own weight.
- **Grass** ([`grass.cpp`](grass.cpp)): tufts start every 12 cm and fight for ground during 8 rounds. Winners spread, losers vanish, and that makes the clumps. Blades come out in a golden-angle spiral and bend by their length.
- **Woods** ([`stand.cpp`](stand.cpp), values in [`stands.def`](stands.def)): seeds fall, trees grow, the taller take the light of the shorter, the shaded die. Seven steps of 25 years, only as far back as the last fire. A list comes out: place, kind, height, crown, trunk, age, how crowded; also dead standing trees and fallen logs.
- **Wind** ([`wind.hpp`](wind.hpp)): gusts of 4 to 500 m ride along with the wind, 17 ns for each place asked.
- **Coarser versions:** `keep` leaves out leaves or blades in a fixed order and enlarges the rest, so the leaf area stays the same and a finer version only adds.

## Cost, one core of a 16-core AMD EPYC VM

`make plants` repeats this and checks the promises.

| 50 years old | Stored | Time to grow | Finest triangles | Time for each | At 1% of the leaves |
| --- | --- | --- | --- | --- | --- |
| Birch | 1.2 MB | 119 ms | 1.7 million | 180 ns | 27,000 triangles, 3.6 ms |
| Oak | 0.47 MB | 29 ms | 0.33 million | 82 ns | 12,000 triangles, 0.8 ms |
| Spruce, at 4% of its real needles | 1.6 MB | 216 ms | 2.9 million | 188 ns | 43,000 triangles, 7.5 ms |
| Beech | 1.4 MB | 107 ms | 1.1 million | 107 ns | 31,000 triangles, 3.5 ms |

Grass: 7,600 blades per m², 36 bytes and 95 ns each to grow, 592 ns each to shape. That is 80,000 triangles and 5.2 ms per m².

Woods, 85% covered: 8 to 13 ms per hectare, 7 to 11 µs and 36 bytes for each tree. Savanna: 0.7 ms per hectare.

- Neighbouring squares of wood hold the same trees, bit for bit, and the crowns cover as much ground as `tree_cover` asks: within 0.002 for spruce woods, within 0.012 for savanna.
- A wood thins itself out from 740 to 390 trees per hectare between 30 and 150 years. Mean volume goes with number to the power −1.76; −1.5 is the known law (Yoda and others 1963).
- Coarser trees keep 97 to 101% of the leaf area, coarser grass 92 to 95%.
- Neighbouring squares of grass agree bit for bit.
- Every point carries `sky`, how much open sky it sees among the leaves. Against rays, for birch, oak and acacia: groups given 0.12, 0.38 and 0.62 see 0.17 to 0.24, 0.30 to 0.39 and 0.54 to 0.65.
- Too slow today: grass near the camera.

## For the engine

1. `stand(seed, face, x0, y0, n, land)` for a square of 64, 128, ... places of level 15 (1.87 m). `land` reads the layers `plant`, `tree_cover`, `plant_height`, `plant_age`, `wetness`.
2. A few shapes for each kind and size: `grow(TREES[kind], seed, years, site)`, then `shape(tree, keep, thinnest)` for each distance. Turn and stretch them to the `height` and `crown` of the stem.
3. `grass(...)` for squares of level 19 cells near the eye. Trees come first; grass grows where `cover` is left.

`wood()` in [`draw.cpp`](draw.cpp) does all three.

## See them

`make build/plants-draw && build/plants-draw oak 3 oak.ppm 8 70`. `build/plants-draw wood 3 wood.ppm 14 150 2 360 tall=24 trees=.8` draws a wood of community 2, 150 years old. A small path tracer for judging shape. Leaf colours come from `materials/table.hpp`. Bark and light passing through leaves are still a stand-in.
