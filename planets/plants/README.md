# Plants

Trees and grass as real geometry, grown from rules. Triangles come with a part (bark, leaf, needle, blade, straw, ear) and an amount; `planets/materials/` turns those into colour and light.

- **Trees** ([`tree.cpp`](tree.cpp), values in [`species.def`](species.def)): year by year, every bud saves up growth from the light it gets, then makes new wood. Leaves shade what is below them. A branch whose leaves get too little light dies. Thickness follows the pipe model, and branches bend under their own weight.
- **Grass** ([`grass.cpp`](grass.cpp)): tufts start every 12 cm and fight for ground during 8 rounds. Winners spread, losers vanish, and that makes the clumps. Blades come out in a golden-angle spiral and bend by their length.
- **Coarser versions:** `keep` leaves out leaves or blades in a fixed order and enlarges the rest, so the leaf area stays the same and a finer version only adds.

## Cost, one core of a 16-core AMD EPYC VM

`make plants` repeats this and checks the promises.

| 50 years old | Stored | Time to grow | Finest triangles | Time for each | At 1% of the leaves |
| --- | --- | --- | --- | --- | --- |
| Birch | 1.1 MB | 101 ms | 1.5 million | 81 ns | 24,000 triangles, 2.8 ms |
| Oak | 0.44 MB | 26 ms | 0.30 million | 48 ns | 9,900 triangles, 0.6 ms |
| Spruce, at 4% of its real needles | 1.5 MB | 214 ms | 2.8 million | 176 ns | 42,000 triangles, 96 ms |

Grass: 7,600 blades per m², 36 bytes and 65 ns each to grow, 429 ns each to shape. That is 80,000 triangles and 3.7 ms per m².

- Coarser trees keep 98.5 to 101.7% of the leaf area, coarser grass 92 to 95%.
- Neighbouring squares of grass agree bit for bit.
- Too slow today: grass near the camera, and coarse spruce, which visits every needle before leaving it out.

## See them

`make build/plants-draw && build/plants-draw oak 3 oak.ppm 8 70`. A small path tracer for judging shape. Leaf colours come from `materials/table.hpp`. Bark and light passing through leaves are still a stand-in.
