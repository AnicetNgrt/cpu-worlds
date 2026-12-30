# Findings

The critic's list, worst first. Made by looking at full size beside real land with the same light, and by `laws.py`. Solved lines are removed.

Round 1, 30 December, 16:30 UTC. Seen: Cinder whole (level 4) and near; refinement on the sample tiles and on real land (`laws coarse`: only the 600 m cells of real land are kept, `refine()` grows the rest with the same rock everywhere, the truth stands beside it). Not on `main` yet as whole planets: Pelagos, Vesper, Glacia. Aurelia only started.

| # | Where | What gives it away | Rule likely behind it | Topic |
| --- | --- | --- | --- | --- |
| 1 | Refinement of real land, 4 to 110 km | The same small bumps cover all land alike. Flat river plains and plateaus become bumpy, long ridges break up. Appalachians: 3.4 times too rough at 38 m cells (0.167, real 0.049), middle slope 0.37, real 0.13; 49 holes per 1000 cells at 150 m, real 14 | Valley spacing is a number of cells (`RIDGE`, `VALLEY_START`), so every level cuts valleys everywhere. It must follow from relief, rain, rock and creep in metres, and flat land must stay flat | Refinement |
| 2 | Refinement, 37 m to 2 km | Hills like melted clay: round tops, no crests, no gullies, no cliffs. Grand Canyon at 9.5 m cells: roughness 0.12, real 0.23 | Slopes only smoothed between streams. Rock strength, beds and cracks do not work yet | Refinement |
| 3 | Cinder, 30 cm to 7 m | Shattered rock with black cracks everywhere. A moon is covered by metres of grey dust with few stones | The impacts write no `loose`, `grain` or `dust`, so the ground counts as bare rock | Impacts |
| 4 | Refinement, 16 m and nearer | Nothing at all: one even slope from 37 m down to 30 cm | Hill size stops new valleys, and nothing else makes shape there | Refinement, materials |
| 5 | Refinement, valley floors, 3 to 180 m | Rows of equal pits like a ladder or beads along each stream | Bed height differs from cell to cell along the river line | Refinement |
| 6 | Cinder, 110 to 550 km | Crater walls are staircases of even rings, all alike | Terraces are evenly spaced rings. Real walls slump in broken pieces, few and uneven | Impacts |
| 7 | Cinder, 110 to 245 km | Young craters wear a star of straight spokes | Ejecta as an angular pattern. Real blankets are hummocks near the rim, then chains of small craters | Impacts |
| 8 | Cinder, 4 to 250 km | Ground between craters is smooth as wax. The Moon is rough there. Roughness of the finest shapes in cells of about 300 m: 0.024, Moon 0.032 (middle of 4 and 5 highland places). At 2 to 40 m the Apollo 11 and 16 models show low worn hummocks and ragged old craters; ours has only sharp perfect circles, and hollows 0.048 to 0.072 deep, Apollo 16 0.030 to 0.036 | No secondary craters and no ejecta hummocks from 200 m to 5 km; small craters do not wear down by the ones that follow | Impacts |
| 9 | Cinder, whole | Hollows too deep: 0.07 of their width, Moon 0.009 to 0.039. Too few small ones: exponent −1.45, Moon −1.65 to −1.89 (2.2 km cells, 8 places) | Old craters fill too little: missing ejecta of later craters, see 8 | Impacts |
| 10 | Cinder, lava shores, 110 to 550 km | A rippled shelf follows every shore at the same distance | Lava meets the terraces of 6 | Impacts |
| 11 | Materials, 30 cm to 7 m | Flat many-sided plates with hard edges, one tint each | Cells around scattered points, seen as they are | Materials |
| 12 | Sample tile, 4 to 50 km | Valleys turn only at right angles. Grid number 0.18 and 0.22, real land under 0.12 and 0.04 | `sample.cpp` drains to 8 neighbours on a bare grid. The big simulation must use `Grid::point()` | Lead |

## State of the 24 distances

`ok` stands beside real land, `weak` shows its rule, `no` gives it away at once, `-` nothing to see yet.

| | 0.3-1.5 m | 3-16 m | 37-180 m | 0.4-2 km | 4.5-22 km | 50-245 km | 550-2,700 km | 6,000 km and more |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pelagos | no | no | no | no | - | - | - | - |
| Cinder | no | no | ok | ok | weak | no | weak | ok |
| Vesper, Glacia, Aurelia | - | - | - | - | - | - | - | - |
