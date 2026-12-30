# Findings

The critic's list, worst first. Made by looking at full size beside real land with the same light, and by `laws.py`. Solved lines are removed.

Round 2, 30 December, 17:15 UTC. Seen: Pelagos whole, 30 km cells, crust of 400 million years, then climate and rivers four times, with half the time step in the climate; Cinder whole again after its dust; Glacia whole, 38 km cells; refinement on real land and on Earth cut down to 20 km cells. Not whole on `main` yet: Vesper. Aurelia: next round.

| # | Where | What gives it away | Rule likely behind it | Topic |
| --- | --- | --- | --- | --- |
| 1 | Pelagos, 50 to 2,700 km | Wrinkled everywhere like an orange skin, plains too. Earth from there is flat, with rough belts in the mountains only. Steepest 1% at 1.9 km cells: 0.61 to 0.71, real 0.05 to 0.24 in all 12 places | Rivers doubles the unevenness from cell to cell (middle 55 m, its crust 26 m, Earth 25 m at like cells); refinement then cuts valleys everywhere, see 3 | Rivers, refinement |
| 2 | Pelagos, whole | Land stands 2.5 km high on average after rivers, Earth 0.66 km. No low plains, no wide river lands | Crust gives 3.6 km. Continents float too high or too little is worn away | Crust, rivers |
| 3 | Refinement of real land, 4 to 110 km | The same bumps cover all land alike, flat valley floors too. Appalachians at 38 m cells: middle slope 0.40, real 0.13; roughness 0.18, real 0.05; 49 holes per 1000 cells at 150 m, real 14 | Valley spacing is a number of cells (`RIDGE`, `VALLEY_START`), so every level cuts valleys everywhere. It must follow from relief, rain, rock and creep in metres | Refinement |
| 4 | Pelagos, 200 m to 2 km | Hills in even steps like a contour map or rice terraces, every bed the same height, all around every hill | Rock layers of one thickness stand out everywhere. Real beds differ in thickness and strength, and soil hides most of them | Refinement, crust |
| 5 | Pelagos, 7 m to 1 km | Rows of equal pits like stitches along each stream; lines at right angles across smooth slopes | Bed height differs from cell to cell along the river line; tile or cell edges show | Refinement |
| 6 | Pelagos, 10 to 50 km | Squares of dense right-angle ridges with straight sides, one parent cell wide, beside smooth land | A property of the parent (rock or `loose`) changes at the cell edge and switches the valley rule | Refinement |
| 7 | Pelagos, 50 to 1,200 km, colour | Rocks change along stairs of square cells. Strips and stairs of beads follow every coast | Kinds are taken from the nearest parent cell; the coast of the parent shows. Borders must be refined like heights | Refinement |
| 8 | Pelagos, 2 to 30 m | Loose ground steeper than it can lie: up to 0.58 of it, real under 0.01. Slopes of 1.8 to 5.4 (steepest 1% at 7.5 m), real up to 1.15 | Sliding does not act on the finest levels | Refinement |
| 9 | Climate, 21 waves | The air blows up in the first quarter year over high steep land. 42 waves, or half the step, hold | Time step | Climate |
| 10 | Glacia, all distances | White and flat. A million cracks are in the state (`line_*`) and none is seen. Only faint squares at 110 km | Nothing turns the lines into ridges, bands and colour | Ice, refinement |
| 11 | Refinement, 16 m and nearer | One even slope from 37 m down to 30 cm | Nothing makes shape under the smallest hill | Refinement, materials |
| 12 | Cinder, 50 to 550 km | Crater walls are staircases of even rings, all alike. The rings also show through old worn craters | Terraces are evenly spaced rings. Real walls slump in broken pieces, few and uneven | Impacts |
| 13 | Cinder, 110 to 245 km | Young craters wear a star of straight spokes in the ground itself | Rays may be bright, but are not ridges. Real blankets are hummocks near the rim, then chains of small craters | Impacts |
| 14 | Cinder, 4 to 250 km | Ground between craters is smooth as wax; round Apollo 16 it is hummocky everywhere. Hollows at 2.2 km cells 0.062 to 0.076 deep, Moon 0.009 to 0.039 | Old craters are not filled by the throw-out of later ones | Impacts |
| 15 | Cinder, 3 to 16 m, colour | A maze of short marks in two directions at right angles covers the dust | A small shape drawn finer than the pixel, or on a square lattice | Materials |
| 16 | Cinder, 30 cm to 1.5 m, colour | Better: dust instead of cracked rock. Still too rough and too dark in the hollows; real dust is soft | Roughness of dust as strong as that of rubble | Materials |

Solved: Cinder's shattered rock near the ground; straight valleys of the sample tile (whole Pelagos: grid numbers 0.018 and 0.024). Water is kept: rain to rivers equals rivers to sea and basins.

## State of the 24 distances

`ok` stands beside real land, `weak` shows its rule, `no` gives it away at once, `-` nothing to see yet.

| | 0.3-1.5 m | 3-16 m | 37-180 m | 0.4-2 km | 4.5-22 km | 50-245 km | 550-2,700 km | 6,000 km and more |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pelagos | no | no | no | no | no | no | no | weak |
| Cinder | weak | weak | ok | ok | weak | no | weak | ok |
| Glacia | weak | no | no | no | no | no | no | no |
| Vesper, Aurelia | - | - | - | - | - | - | - | - |
