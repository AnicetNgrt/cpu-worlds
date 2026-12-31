# Pelagos

Rock, oceans, air and life. Numbers marked "chosen" are ours. Everything else follows from them.

| | Value | Why |
| --- | --- | --- |
| Radius | 10,000 km | chosen, from the previous game |
| Mean density | 3,500 kg/m³ | from gravity and radius. Dry rock of this size would press itself denser, so much light matter is bound in it |
| Gravity | 9.81 m/s² | the live game: players walk and jump as on Earth |
| Mass | 1.47 × 10²⁵ kg | gravity · radius² / G, 2.5 Earths |
| Day | 5.49 hours | the live game: it turns once while Cinder goes round it once |
| Tilt | 41° | the live game |
| Year | 386 Earth days, nearly round orbit around two suns | the live game |
| Sunlight at the planet | 1,400 W/m² | chosen: the suns as drawn would give 1,850, and the ground would be 36 °C after 46 days and still warming |
| Air pressure at sea level | 1.0 × 10⁵ Pa, nitrogen and oxygen | the live game |
| Sea | about two thirds of the surface | chosen amount of water, 2.4 km spread evenly |
| Age | 4.0 thousand million years | chosen |

Each topic adds its own section below: what it computes, the formulas, the sources, the numbers that follow, and how they are checked.

## What each distance shows, and which process makes it

Seen straight down with a 60° view, the picture is about 1.15 times as wide as the distance, and one pixel is the distance divided by 1,660. Tile levels are those whose cells are about one pixel.

| Distance | Pixel | Level | What you see | What makes it |
| --- | --- | --- | --- | --- |
| 30,000 km | 18 km | 2 | The whole globe: oceans, continents, polar ice, bands of cloud | Plates; sunlight by latitude; wind cells set by the day of 5.49 hours |
| 13,500 km | 8 km | 3 | Mountain belts along edges, dry belts near 25°, green tropics | Collisions; sinking dry air; rain where air rises |
| 6,000 km | 3.6 km | 4 | Continents with shelves, ridges on the sea floor, cyclones | Crust floating by thickness; spreading; warm meets cold air |
| 2,700 km | 1.6 km | 5 | One mountain belt, its dry side, great river basins | Rain shadow; rivers gathering water |
| 1,200 km | 720 m | 6 | Ranges and plateaus, inland seas, sand seas, cloud fronts | Folded and faulted crust; closed basins; wind carrying sand |
| 550 km | 330 m | 8 | Main valleys, deltas, forest and steppe borders | River wear; sediment meeting the sea; water balance |
| 245 km | 150 m | 9 | Side valleys at even spacing, glaciers, giant dunes | Creep against river wear sets valley spacing; ice flow; height of the mixed air |
| 110 km | 66 m | 10 | Ridges, fans at the mountain foot, bays and capes | Slides to the resting angle; sudden loss of slope; waves against hard and soft rock |
| 50 km | 30 m | 11 | River bends, lakes, fields of dunes, snow on shaded sides | Bend growth at 10 to 14 widths; ice-dug hollows; sun angle |
| 22 km | 13 m | 12 | Gullies, terraces, moraines, forest edges, single large dunes | Stream heads; rivers cutting down in steps; ice margins; fire, wind and soil |
| 10 km | 6 m | 13 | Cliff bands, rubble cones, sandbars, streets of cloud | Hard and soft layers; rockfall; sediment sorted by flow |
| 4.5 km | 2.7 m | 14 | Cliffs, crevasses, surf zone, single tree crowns | Cracks; stretched ice; breaking depth of waves; competition for light |
| 2 km | 1.2 m | 15 | Cracks in rock faces, landslide scars, small streams, canopy gaps | Crack spacing by layer thickness; wet soil on steep ground; fallen trees |
| 900 m | 54 cm | 16 | Blocks under cliffs, pools and riffles, shrubs, drifts behind ridges | Rockfall sorted by size; steps every 5 to 7 widths; wind behind obstacles |
| 405 m | 24 cm | 18 | Boulders, branches, beach berms and cusps, snow cornices | Flow strong enough to move each size; swash; wind over an edge |
| 180 m | 11 cm | stones and plants | Rock ledges, tall grass clumps, wave crests | Layers of different hardness; water and seed distance; wind over water |
| 82 m | 5 cm | same | Cobbles, tree bark ridges, sand ripples, foam | River sorting; growth of the trunk; grains hitting grains; breaking waves |
| 37 m | 2.2 cm | same | Leaves, single grass blades, gravel, mud plates | Light and branching; drying and shrinking |
| 16 m | 1 cm | same | Leaf shape, small stones pressed into soil, lichen spots | Species; rain washing out fines; slow growth in circles |
| 7.4 m | 4 mm | materials | Needles, gravel faces, rock grain, wet edges at water | Breakage along crystals; water rising in pores |
| 3.3 m | 2 mm | materials | Coarse sand, moss, cracks in rock, bubbles | Weathering along cracks; shade and damp |
| 1.5 m | 0.9 mm | materials | Crystals in granite, blade veins, snow grains | Slow cooling; age and warmth of snow |
| 67 cm | 0.4 mm | materials | Single sand grains, droplets, roots, humus crumbs | Wear in river or wind; cooling at night; soil life |
| 30 cm | 0.2 mm | materials | Grain colours, crystal faces, hairs on leaves, water between grains | Minerals of the source rock; wetness |

Below 24 cm nothing is stored: stones, plants and the materials function continue from the state of the cell.

## The live planet: big shape and rock

Code: [`simulate/bedrock.cpp`](../simulate/bedrock.cpp), a law on pieces: `make world-machine`, then `build/law_bedrock <data> pelagos <level> <face> <x> <y> <bits>`. The live game has fixed plates, continents and places. [`live/old_land.cpp`](../live/old_land.cpp) writes down once what is kept of them. The law works out all the rest, each cell by itself, so every level and every window shows the same land. It writes the ground **before rivers**; valleys are not in it.

| Step | Rule | Source |
| --- | --- | --- |
| Borders, today and before | Each plate is turned back by its own motion, to eight times. The borders it had then are the old belts of today, worn to between six tenths and a quarter of their height. Of the land that belts lifted by more than 200 m, about two thirds stand on old ones | plate motion; the shares are chosen |
| Bows | A plate that sinks bends down in bows that bulge toward it and meet in cusps. Each border has its own length of bow, 600 to 3,900 km, and its own depth: old cold sea floor hangs steeply and gives long deep bows, young floor hardly bends and the front stays nearly straight | Frank 1968; the lengths are chosen |
| Belts | Where plates close in: a front that broke into stretches of some 50 km, blocks in echelon in rows 35 km apart, up to 3 km over the land round them, troughs of gravel between. 150 km wide where sea floor dives, up to some 600 km where two lands meet and both crumple. The load presses down a basin before the front, 400 m deep | live Dune Gulf |
| High plains | Behind a border that closes fast the thick crust spreads, 2.3 km higher over some 600 km | England and McKenzie 1982 |
| Rifts | Where plates part: a trough 25 to 70 km wide, deep on one side, the deep side changing every 110 km with a bar of rock between; shoulders of up to 750 m. Of the tears of older times about half gave up on their way. The others are filled and worn to a third: the beds show them more than the land | Rosendahl 1987; the shares are chosen |
| Wear on plains | A hard bed stands out by up to 520 m where land was lifted, in ranges and in some high table land, and by up to 170 m on quiet plains. In smooth land 0.15 to 0.8% of the steps between cells of 15 km are higher than 100 m, on Earth 0.3% | the numbers are chosen, checked against Earth's heights |
| Built ground | The squares of a town keep their height and the shore beside them. The land round them rises or sinks to meet them over 60 km; of many squares the nearest counts most | |
| Wide cells | A cell wider than a fold or a fault holds the mean of its ground: 16 points at 7.7 km, 4 at 1.9 km, 1 below. One point alone made knobs and rows of dots | |
| Where three plates meet | Within some 100 km of the next plate the borders of both count, so no range or plateau ends at a line (`check/walls.py`) | |
| Coasts | Continents broke along faulted blocks, 170, 55 and 18 km wide, that sank or stayed up. The two small sizes show only on young, active or high margins; on an old low one sand and mud smoothed them. There the sea lies on land that falls 1 m in 240, so the shore follows each gentle arch and basin, bays fill the valleys that rivers cut when the sea stood lower, and hard old rock stands out as capes. Where a block stands up the shore is bare rock, where it sank there is mud. A range goes on into the sea for some 100 km: ridges are islands, valleys straits | On cells of 15 km 11% of the shore is straight over 100 km (`check/shores.py`); the Earth, counted the same way, has 10.8% (ETOPO 2022, 60 seconds) |
| Shelf and slope | The shelf is as wide as the shore it belongs to tells: 10 to 50 km where sea floor dives, 30 to 180 km where continents parted long ago, widest in great bays and near the poles, where ice lay, narrow round islands and capes. Then the slope, 65 km wide, cut by canyons that begin in the edge of the shelf, and a foot of mud. 7% of the sea is shallower than 200 m, as on Earth | the widths are chosen after Earth's. Still missing: the mud of great rivers does not widen it here; no shelf of 200 to 500 km, because the map of the shore knows only 300 km |
| New sea floor | Where plates part it is hot, stands 2.7 km high and sinks with the root of its distance, over 700 km where they part slowly and 1,200 km where they part fast. The line is cut into pieces of 50 to 350 km, each moved to the side; the cuts go on as steps and troughs far over the floor. Slow lines have a valley in the middle, and low hills run beside all of them | Parsons and Sclater 1977; the numbers are chosen |
| Old sea floor | 4 to 5.5 km deep. Where it dives lies a trench 2 km deep, with a broad ridge behind it | |
| Volcanoes | On that ridge, and on land some 150 km behind the front: single ones at uneven distance, each with its size and age. The list is `volcanoes.txt` in the folder of the world. Granite froze under the highest blocks | |
| Fields of volcanoes | Along rifts, behind the border where sea floor dives, rarely on old land: vents in rows on cracks that open along the push, 2 to 5 km apart. Lava runs from them down the ground as it lies, 5 to 40 km, spreads where that is flat, and lies on older flows | |
| Sheets and folds | The pushed pile of beds breaks into sheets as far apart as it is thick, 6 to 16 km. Every 70 km along the belt the beds have another thickness, so the sheets have another spacing and start further out or back. Each is 45 to 160 km long, bows and dies out at both ends, and a neighbour's takes over. Most are small, a few carry the range. Each rides up along its fault and bends into one long fold, steep in front; where it moved little the fault stays below. Toward the plain they get lower and end, toward the core slabs of old rock take their place | Dahlstrom 1970; the lengths are chosen |
| Parts of a belt | Great faults across a belt cut it every 300 km or so. Each part has its own blocks, narrow or broad, its own height, and a front that ran out over the plain or hangs back, by up to 34 km times the width of the belt | Marshak 2004; the numbers are chosen |
| Foothills and the plain before | Foothills of some 500 m reach 30 to 95 km out, times the width of the belt. The load presses the land down for 400 km, and what the rivers of the range laid down fills it to a slope of up to 420 m | DeCelles and Giles 1996; the numbers are chosen |
| Shields and basins | Land that no border reached bulges and sags over some 900 km. On the bulges the old rock is bare, in the hollows the beds lie flat. Gentle arches and basins of 60 to 420 km lie over all of it, and the beds bend with them | |
| Old rock | Under the beds: roots of belts older than any border. Each part of a continent has its own direction; strips of gneiss, schist, slate, dark lava, quartzite and marble stand on edge, cut by faults (field `old_rock`) | |
| Salt | In some basins plugs a few km wide rose and bent the beds up round them | |
| Wear | It comes from above and stops where a bed is hard enough for how far it stands out, up to 300 m. So hard rock makes ridges, steps and the tops of table land; thin hard beds between shale give the flat lands steps too | |
| The stack | One pile of beds for the whole planet: [`state/beds.hpp`](../state/beds.hpp). `stack` is the height of its quartzite; the rock at height h is `beds::at(h - stack, old_rock)`, for the surface and for every depth | |
| Places | The shore stays as it is within some 90 km of a place of the menu. The land round a place is lifted or lowered as a whole to meet it, and keeps its own shapes | |

**Chosen, not worked out:** heights of blocks, sizes of bodies of granite, the share that wear has left, the pile of beds itself, where a block sank. The broad height of the land comes from the game's older ground, averaged over 70 km, filled so that it falls to the sea and lowered to about the Earth's shares of low and high land.

## Crust and rock

Code: [`simulate/crust.cpp`](../simulate/crust.cpp). `make crust`, then `build/crust <data> <level>`. Pictures and numbers: [`simulate/crust.py`](../simulate/crust.py). Nothing is drawn: a young hot mantle gets a disturbance of at most 1 K, and 4 thousand million years follow.

| Step | Rule | Source |
| --- | --- | --- |
| Mantle flow | Slow flow of a 6,100 km deep shell in 3D, viscosity changing with depth, solved exactly for 63 harmonics. Heat is carried, led and made by decay. Continents let out 30% of the heat, so it gathers below them | Hager and O'Connell 1981 |
| Where plates break | The shell moves in the way that costs least: rubbing against the flow, c/2 · (flow − plate)², plus tearing, strength · slip. The cheapest cut is found, not drawn. The same rule makes the first plates, later rifts and trenches, and welds plates | plastic limit analysis, Strang 1983; Chambolle and Pock 2011 |
| Strength | Sea floor 0.9 × 10¹³ N/m at 80 million years, growing with √age. Continents 0.4 to 1.4 × 10¹³, weak in their youngest belts. Less on the hot young planet | order of size from Earth; the exact numbers are chosen |
| How plates turn | Each plate turns so that mantle drag, slab pull (5 × 10¹² N/m) and the push of collisions add up to nothing | Gable, O'Connell and Travis 1991; Forsyth and Uyeda 1975 |
| New sea floor | Crust 7.0 km thick today: melting starts at a given pressure, so it goes as 1/gravity. The gap is shared along the line of motion, and each cell knows when the ridge passed it | Klein and Langmuir 1987 |
| Ridges and fracture zones | A break that runs aslant falls apart into straight pieces across the motion, joined by faults along it, once it strays 60 km | shortest spreading line |
| Breaking continents | A continent stretches before it parts: its last 150 km thin to half, and as much again reaches out to sea. It sinks as it cools and becomes a shelf | McKenzie 1978 |
| Depth of the sea floor | 350 m · √(age in million years) below the ridge, levelling off after 70. Gravity cancels out | Parsons and Sclater 1977 |
| Who dives | The side that floats lower over some 300 km. A slab that already hangs keeps its side | |
| Mud at a trench | The lowest kilometre goes down with the slab. A thicker pile is scraped off into a wedge at most 25 km thick; what finds no room goes down too | von Huene and Scholl 1991 |
| Volcanic arcs | Water leaves the slab at a given pressure, 84 km deep here, 145 km behind the trench. 1.8 km³ of rock per km² of slab, twice that at the hot start. Melt from 40 km around gathers in the vent that is already hot, so an arc is a row of volcanoes that merge. Arcs stop at 40 km of crust, dense roots drop off | Jicha and Jagoutz 2015; Reymer and Schubert 1984 had half as much |
| Collisions | Crust too light to dive piles up, 65% on the upper side, until it is as thick as rock can carry, 59 km: a plain 5 km above normal land, as on Earth, because gravity is the same. Then the plain widens. What finds no room slides under the other plate and stays, and the two plates jam | England and McKenzie 1982; Molnar and Lyon-Caen 1988 |
| Hot spots | Where hot rock rises from the deep, lava breaks through the plate above, 0.1 km³ a year | Hawaii |
| Floating | Every column floats: crust 2,830, sediment 2,400, mantle 3,300, water 1,030 kg/m³ | Airy |
| Wear, coarsely | 0.06 mm a year for each km of height on low land, up to 13 times as much on high ground cut by steep valleys. Mud runs downhill, fills inland basins and then shelves up to 100 m below the sea, and the rest settles in the deep. What is worn off is laid down, to the last cube | Pinet and Souriau 1988 |
| Rock at the surface | Sea floor is basalt. Thick sediment is sandstone on land, limestone in warm shallows, shale below. Otherwise by the rock already worn off: andesite or slate, then granite or schist below 3 km, gneiss below 9 km | metamorphic depth |
| Bending | A plate 4.2 km · √(age in million years) stiff carries lava poured on it, sinks under thrust sheets in front of mountains, and into a trench under the slab, 2.5 × 10¹² N/m at 80 million years | Watts 2001; Turcotte and Schubert |
| Layers | Sediment piled up while the sea rose and fell: sandstone near the shore, limestone in warm shallows, shale below. The height in the pile says which one is at the surface. Squeezed layers buckle in waves of 38 km, only on grids finer than 6 km | Biot 1961 |
| Cracks | As far apart as the bed is thick, along the squeeze | Bai and Pollard 2000 |

**Still wrong or missing:** the sea floor holds some 3.5 km of mud in the first 400 million years, Earth's holds 0.5; basalt that turns to mud counts as continental rock; a whole history of 4,000 million years with these rules has not been judged yet; folds are untested on the whole planet; the strength of plates, the viscosity of the mantle and the growth of arcs are chosen inside the range known from Earth.

## Rivers and slopes

Code: [`river_rules.hpp`](../simulate/river_rules.hpp), one set of rules for the whole planet and for every refinement.

| Rule | Formula | Source |
| --- | --- | --- |
| Rivers cut | speed = wear × √(yearly flow) × slope, solved for the end of the step | Braun and Willett 2013 |
| Wear of rock | 1.28 × 10⁻⁵ · e^(−2.37 · hardness) · gravity / 9.81 | chosen inside the wide range measured on Earth. Shear on the bed grows with gravity |
| Rivers drop their load | share dropped = `LAY` × area × mean runoff / flow | Yuan and others 2019. `LAY` = 1 is chosen; [Guerit and others 2019](https://doi.org/10.1130/G46356.1) call rivers above 0.4 load-bound |
| Lakes and passes | graph of basins, lowest pass first | [Cordonnier, Bovy and Braun 2019](https://doi.org/10.5194/esurf-7-549-2019) |
| Dry basins | a lake loses water by warmth and sunlight. If it loses more than it gets before it can overflow, its basin stays closed, holds a salt lake and fills up flat. Where nothing melts in a year no water runs, and wind takes 0.1 m a year from the ice of its hollows: they hold no lake. A hollow with room for less than 0.6 km³ is full of mud after some thousand years, in dry land too, and rivers run on over it. So does a basin whose lake would cover more than 0.3 of it: it stood full in wet ages, and its river has cut a way out | Priestley and Taylor 1972. The Caspian covers 0.1 of its basin, Titicaca 0.15, from memory |
| Slides | nothing loose stands above 33°, solid rock stands steeper the harder it is | Coulomb friction |
| Soil | made at 0.1 mm/year on bare rock, slowed e times by each 0.5 m of cover | Heimsath and others 1997 |
| River bed | width = 7.2 · Q^0.5, depth = 0.27 · Q^0.3, both × (gravity / 9.81)^−0.2 | [Moody and Troutman 2002](https://doi.org/10.1002/esp.403), numbers from memory |
| Bends | one wave is 11 widths long, radius 2.4 widths | Leopold and Wolman 1960 |
| Stones | the river moves stones up to depth × slope / 0.074; they wear smaller and rounder on the way | Shields 1936, Sternberg 1875 |
| Sea | a river that brings more than 0.5 million m³ a year beyond what waves carry off builds land. The rest spreads as a cloud and settles where there is room: within 50 km on the shelf, 300 km in deep water. The shelf deepens 1.5 m per km down to 130 m. Loose sea floor slides above 3.4° | chosen from Earth's shelves and margins |
| Fans | running water builds no bed steeper than 0.06 × (km² upstream)^−0.35, at most 3°: steep below a gully, nearly flat below a whole range. One slope for all buried whole mountain blocks under gravel | falls with size as on Earth's fans, numbers chosen |
| Valley floors | a river clears a floor 480 m × (km² upstream / 100)^0.42 wide in middle rock, up to three times wider in the softest and five times narrower in the hardest. While the river still cuts down it has no time to clear: at 100 m in a million years the floor is half as wide, faster it is a gorge. The floor rises 1.2 % from the river and bends up into the wall, where rubble and fans lie | grows with size as measured in mountains; gorges where cutting is fast: Suzuki 1982; numbers chosen |
| Ground of places | it stays as it is, to the bit. Rivers, mud and lakes pass over it as over any land. In the 5 km round it the new land passes over into the old, twice while rivers still shape it and once at the end. A hollow there holds no lake: its river runs over at the lowest pass and has cut a gorge down to lower land | the river was there when the place was built |
| Old rivers | a place that stands at a river keeps it. The course of today's river of 5 m³/s or more, from where it carries 30 m³/s down to the sea, stays the way of a river while the land rises: it cuts down as fast, up to 1,400 m deep through a range, and fills the small hollows of its bed. Where the new land gives it less than 1 m³/s it has lost its head and begins further down. Below ground that stays, its bed comes down to the lower land gently at first: 6 m in 5 km, 370 m in 40 km. How much water runs there follows from the new rain and snow alone | rivers older than the ranges they cross keep their course where the land rises no faster than they cut: Indus, Colorado. The five numbers are chosen |
| Gorges in wide cells | where a cell is more than 1.5 km wide its ground is the mean of the gorge's floor, its walls and the land above them. The bed is kept beside it and finer cells go on from there | |
| Gullies | a stream cuts with full strength only where some 6,000 m³ of water run together in a year, storms included; half of that in shale, five times as much in quartzite. Where it rains enough that is 1.5 hectares, in dry land three to ten times more. Above that, water runs as a sheet | channel heads on Earth lie at about 1 to 10 hectares, from memory; numbers chosen |
| Creep, below 16 m | 0.01 m²/year × slope, growing without limit toward 33° | Roering and others 1999 |
| Creep, regions | 0.005 to 0.065 m²/year, most in soft rock. It rounds crests, and with the row above it sets how far apart the smallest valleys lie | chosen, then checked against the shares of slope by size on real ranges (`check/shapes.py`) |
| Rise of the land | a region made from scratch rises at most 1.25 mm a year. A finer square holds the mean height that the larger one gives it and may rise 6 mm a year for that; only the main ranges need it | young ranges rise 1 to 10 mm a year, from memory; the numbers found by trial against the same check |
| Mud floods | the bed of a steep gully keeps at most 1 / (1 + 0.3 × √(hectares upstream / 10)) of the steepest slope of the hillside beside it, down to 3 km² of land. Without this, gullies hang as steep as the hill and cut nothing. Fades out in cells wider than 300 m, which hold whole hillsides | shape after Stock and Dietrich 2003, numbers chosen so that slope falls with size as on eight real ranges |
| Strength of the rock | the steepest slope varies in patches of 6 and 2 km, and of 600 and 200 m where cells are narrow enough to show them: mostly by a third, at most 3.3 times up or down for the large two together. Hardness varies with it. Crests rise to peaks and fall to saddles, as measured on real ranges; in even rock ours ran level | numbers chosen |
| Beds | where a pile of beds is given, the bed at the height that a slope has reached decides how hard it is, so hard beds become ledges. A cell takes the mean over at most 250 m up and down, however wide it is: averaged over 8 km all rock is alike, and the folds of a range wore away | the pile of `fold_belt.cpp` |
| Landslides | patches of 900 and 2,300 m lose up to 35 % of their strength and win it back over some ten steps | chosen |
| Finer squares | from the larger square come rock, rain, the beds of rivers with more than 1,000 of its cells, the border and the mean height over eight of its cells. The slopes are made anew: started from two different surfaces, they came out alike | |
| Wet ages | every hundred thousand years dry land has a wet age: three times the water in its rivers, and lakes lose 0.6 of what they lose now. What the land looks like, and where a basin has cut its way out, was decided then; whether a lake stands there now, by today's rain and sun. With today's rain alone a dry continent was a foam of 747 closed basins | Lake Chad, the Great Basin and the Sahara were wet 9,000 to 20,000 years ago, from memory; the factors are chosen |
| Drowned valleys | rivers cut their valleys while the sea stood 100 m lower and run on over the shelf. Then the sea rises: the mouths of the valleys become bays, and only since then, for 8,000 years, rivers fill them and build land | the sea stood 20 to 130 m lower through most of the ice ages, from memory; one height stands for all |
| Salt and old lake beds | a closed basin keeps its water until the air has taken it. On the ground where that happens in a mean year, and up to four times as wide, salt stays; out to twenty times the flat clay of the lake that stood there in a wet age, at most 15 m above the bottom. Even the driest land gave 0.03 m a year in the wet ages | the widths are chosen |
| Borders of pieces | a large world is made in pieces, each a set of whole basins. The border is a crest that no water crosses, and it bends with the land from level to level. Where a long river is cut, the upper piece is made first and hands its water and mud down. A strip of 48 cells of the neighbours is worked out too and dropped; rivers from further off come into it with all their water. The drowned land before a coast goes to the piece whose river reaches it first, a river of four times the water twice as far. So each river keeps its own way to the sea | the two sides of a crest are not made together: a small step stays |
| Big shape | rivers start from the big shape that the crust gives, and the plates push wherever the land falls below its mean over 20 km, so ranges keep their folds. Where there is none yet, from today's ground averaged over 120 km, with today's coast. Where a river has built land into the sea, the finer level draws the shore through the wide cells, not along their sides | today's small waves are noise: every one of its hollows became a pan |

**How it is worked out.** Each cell has one point, moved off its middle, where its river passes. Water runs to the steepest of 8 neighbours by real distance, so rivers do not follow the grid. In a region, each finer level also bends the land, by up to 3.3 of the wider cells in waves of 3 to 18 of them, because water on even land runs hundreds of kilometres along one of eight directions of the grid. On planes tilted every way, water met the neighbours across corners too often; their slope counts 0.945. Work starts at 31 km cells and goes on at 15, 8 and 4 km. A region or a piece starts at cells of about 8 km. The whole globe can be made at once down to 8 km (`build/live_piece` with face -1), then a finer piece goes on from there, over one or several levels; its edge is sea, a watershed or the coarser level's ground. Each step: the crust rises, water finds its way, rivers cut and lay down, slopes slide, the sea takes the load, the crust bends under what moved.

**How long the plates push.** `ground_start` is today's height if nothing had worn it down, `uplift` today's speed without the floating up that follows wear. A plate moves thousands of kilometres in 30 million years, so ground that rises fast is young: it starts to rise only as long ago as it needs to reach `ground_start` at that speed. Rivers cut it all the while, and what they take off lets the crust float up.

**Streams of the live game.** Code: [`river-law.hpp`](../../game/scene/render/river-law.hpp). The live game works out its small streams while it draws, on a grid of 128 m; its large rivers come from a map with 89 mouths. The rules are the same on every coast; places that somebody built keep the rivers they were made for.

| Rule | Formula | Source |
| --- | --- | --- |
| Where a stream starts | at 60 cells of the mean rain of that land. A strip one cell wide loses 2.1 % of its water in each cell and never holds more than 48, so a stream needs land that leads its water together. Before, every strip had a stream, side by side like a comb. On slopes steeper than 12 to 37 % the ground holds no first water and falls stay as they were | follows from the loss; the share above 48 and the slopes are chosen |
| Width and water | half the width = 1.6 m · km²^0.38, water = 0.9 m³/s · km²^0.8, area weighted by rain | shape after Leopold and Maddock 1953 and Bieger and others 2015, numbers from memory |
| Water of the strips without a stream | goes to the streams that stay: a stream starts with its own land and soon carries that of eight | one strip in eight keeps a stream |
| The bed lies in the ground | the river's ground is at least 0.45 m below the land beside it, never a bank above it. Waves shape the beach first, then the stream cuts through it. Between 0.2 and 2.4 m under the sea it ends. A large river keeps its level water also where it stands above the land; its bank falls to the land over 80 m, a natural levee. Beach sand and sea salt reach the land by its own height, not the fresh banks that a stream cut into it: those stay green | chosen |
| The valley is wider than the stream | the land comes down to the water over the width of the bed that the grid of 128 m found, 19 to 66 m on each side, mostly 10 to 20 degrees steep. Hummocks of the land up to some metres high fade out in it | the grid's own banks |
| Tide in the mouth of a stream | the bed widens toward the sea, up to five times where its water stands level with the sea, e times less for each 0.8 m above, but never wider than the bed that the grid of 128 m found. It lies up to 1.1 m deeper where the land is lower than 1.4 m, so the sea comes in | tidal channels widen like that on Earth; numbers chosen |

**Still wrong or missing:** a large river ends in one straight line at the sea, without bars, spits, lagoons, arms or brown water before it; a stream on dry land begins abruptly.

**Valleys of a region.** `build/live_region` ([`region.cpp`](../live/region.cpp)) runs the same rules on a plain square, from its big shape, rock and climate, or on from a finished larger region with the rivers that come in over the edge. The country stays: the plates push wherever the land, averaged over 40 km (10 km inside a larger region), has fallen below its old height. Places keep their ground. New against the planet's run: short storms cut bare dry hills, a hillside has the slope limit of its own length and not of the cell, a delta is no older than 8,000 years, lakes with less than 30 m of water are flat floors of mud, and the soil loses its water to the air. Sources: Budyko 1974 for what runs off; Langbein and Schumm 1958 for the most erosion in half-dry land. At 128 m cells single-cell tops cover 0.41% of the ground above 1,500 m, as in the Andes at 33 degrees south.

**How it is checked.** `build/rivers-check` fails when water does not arrive, runs uphill or jumps a cell, when rain and river mouths differ by 0.1%, or when a slope is steeper than its material allows. The run prints the balance of moved rock. `rivers.statistics.py` compares the network with real basins.

## Snow

Code: [`refine/snow.hpp`](../refine/snow.hpp), the same rule at every level. A level takes the drift of its parent, moves the snow its own finer ground lets it move, and hands it on. Drift 1 means as much snow as fell. No chance enters.

| Step | Rule | Source |
| --- | --- | --- |
| Snowfall | Share of days below 1 °C, days spread ±5 K round the season's mean. Packed to 350 kg/m³. For wind and slides only what fell since the last height of summer counts | |
| Slides | A slope of angle θ holds the depth c / (ρ g (sin θ − tan 30° cos θ)), c = 1,480 Pa. On Earth 2.1 m at 40°, 1.1 m at 50°, 0.75 m at 60°; measured 2.0, 1.3 and 0.9. Pelagos pulls 1.2 times harder, so it holds 0.84 of that. The rest slides on until the ground, or the pile in front of it, is flatter than 15° | Bernhardt and Schulz 2010, the measured depths |
| Wind | Speed rises on bumps and windward sides and falls behind them. Snow moved goes with its 4th power. Hollows fill until the snow is level. Over a crest the wind is up to half as fast again and behind it half as fast. Only snow that fell below −4 °C moves | Liston and Elder 2006 |
| Melt | 1.2 mm a day for each degree above freezing, 0.226 mm for each W/m² taken in. Cold snow takes in 20% of the sun, wet old snow 50% | Pellicciotti and others 2005 |
| Sun | Beam and sky light on the slope over the day, in 16 steps of the year | Ramamoorthi and Hanrahan 2001, the cosine in three terms |

The day shown is early June: snow left in gullies, on ledges and shaded sides, rock bare on ribs and faces.

Checked by `make snow` (neighbours equal, nothing lost) and `check/snow_real.py`: real Swiss ground, climate of two weather stations, no fitting to the pictures. Snow against satellite pictures of three days in spring:

| | Covered, real | Covered, ours | Same cells | Pattern |
| --- | --- | --- | --- | --- |
| Eiger, 8 km, cells of 16 m | 63, 54, 42% | 74, 48, 33% | 86, 89, 84% | 0.29, 0.33, 0.29 |
| Alps, 61 km, cells of 30 m | 45, 33, 15% | 59, 26, 12% | 81, 84, 90% | 0.21, 0.25, 0.32 |

"Same cells" flatters any rule: a height line fitted to each picture reaches 82 to 94%. "Pattern" is the correlation inside height bands of 100 m, where a height line has 0. Known fault: mountains do not yet shade each other.

Wind that bares a fifth of the high ground looks right on photographs of dry ranges, but fits these pictures worse: 80 to 81% same cells in the Alps on 25 April and 30 May, pattern 0.15 to 0.20. So most bare rock has to come from steep faces.

**On new land** `gulf-ice snow` ([`live/gulf_ice.cpp`](../live/gulf_ice.cpp)) runs this rule on a square of cells, each finer square going on from the drift of the wider one. How much of a cell is white, measured on 16 m snow inside cells of 128 m: 1 − exp(−(depth / 7 cm)^1.6). Below 16 m the picture itself fills hollows and lays drifts (`game/scene/render/land-snow.hpp`).

**In the live game** (`game/scene/render/snow.hpp`) one short rule decides at every pixel, without chance. It counts in degrees: snow lies where degrees are left.

| Adds or takes | Degrees |
| --- | --- |
| The game's own share of snow for this date and place, and the true height | 5.5 a kilometre |
| Side facing the sun | up to −3 |
| Steepness | −2.7 at 45°; nothing holds above 62° |
| A whole mountain face steeper than 40° | up to −2.8 at 60° |
| Hollow or bump of the mountains | by its bend, + or − |
| Stones and clods | 1.3 m of snow for each degree: what is higher stands out |

The edge is only as soft as what the pixel cannot show. The numbers come from the same satellite pictures (`check/snow_degrees.py`), so this is a fit and not a prediction: 89 to 93% same cells and pattern 0.41 to 0.53, against 73 to 89% and 0.15 to 0.44 for the game's old noise. A fit on the Alps alone still reached 0.37 to 0.47 on the Eiger. Snow blown from windward to leeward changed the pictures by 0.1 to 0.4 degrees only, so it is left out.

## Coasts and water

Code: [`simulate/coast.cpp`](../simulate/coast.cpp). It works on a flat piece of coast with cells of 30 to 60 m, on top of land made by crust and rivers. The sea has stood near its present level for about 6,000 years, as after an ice age. Before that rivers cut valleys below it, so a new shore starts as flooded hills.

| What | Rule | Source |
| --- | --- | --- |
| Waves from wind | height = 0.0016 · √x · u²/g, period = 0.286 · x^⅓ · u/g, x = g · fetch / u². Never above 0.243 · u²/g and 8.13 · u/g | JONSWAP, Hasselmann 1973; Pierson and Moskowitz 1964 |
| What gravity does | the same wind makes the same full waves as on Earth | the line above |
| Bending and shoaling | energy × speed × group speed stays the same along a ray. Rays turn toward slower, shallower water. 32 directions | Longuet-Higgins 1957 |
| Breaking | loss grows with height³ / depth³, waves stay below about 0.42 of the depth | Thornton and Guza 1983 |
| Bed friction | 0.067 m²/s³ | JONSWAP |
| Sand along the shore | underwater weight carried = 0.77 × push of the breaking waves along the shore | CERC; Komar and Inman 1970 |
| Sand across the shore | settles into depth = A · distance^⅔, A from the falling speed of the grain | Dean 1977; Ferguson and Church 2004 |
| Highest wash, and so the beach crest | from wave height, length and beach slope | Stockdon and others 2006 |
| Cliffs | retreat = 1 m/year × power / 10 kW per metre × 10^(−3 · hardness), less under sand | shape after Sunamura 1992; the speed is fitted to clay 0.3 and granite 0.003 m/year |
| Rock under water | worn in proportion to the power lost there, less under sand and mud | shape after Trenhaile 2000; the speed is fitted |
| Rubble | 15% of clay rocks and up to 60% of hard rocks stays as sand, the rest drifts off as mud | chosen |
| Mud | up to 2.5 mm/year in calm water, up to the high tide line | salt marsh cores, 1 to 10 mm/year |

**The coast of a region**, [`live/shore_square.cpp`](../live/shore_square.cpp), on the land that the rivers left:

| What | Rule | Source |
| --- | --- | --- |
| Shelf | sand and mud lie in front of the land with depth 0.12 · distance^⅔, then 1 in 25. It is as wide as 2 million years of river load can fill | the load, 50 m³ a year for each km² of basin, is chosen inside the range of Milliman and Syvitski 1992 |
| Firm rock | hardness, or land that rises more than 3 to 20 m within 750 m of the water: soft ground would not stand | the idea of rock strength from slope: Selby 1980; the numbers are chosen |
| Falling edges | ground slides only where waves made it steeper than its rock can stand and steeper than it was | |
| River mouths | large rivers leave their sand at the mouth, the waves carry it on along the shore | |
| Lagoons | mud under a coastal plain packs together by a tenth of its thickness, with firm land under it at 1 in 50. Waves keep the beach ridge up, rivers the ground beside them. What sinks below 0.3 m between them fills with water | that plains of young mud sink by packing: Törnqvist and others 2008; the numbers are chosen |
| Rivers on new land | they reach the new shore in bends, course angle = sine along the river, and cut their bed | Langbein and Leopold 1966 |

### Every shore of a world

[`simulate/coasts.cpp`](../simulate/coasts.cpp) works on a window of the cube grid, on every world with an open sea. It moves no ground: on cells wider than a beach only the causes can be known, and the profile below draws beach, bars and cliff from them.

| What | Rule | Source |
| --- | --- | --- |
| Waves of a sea | in 16 directions height² grows in a line with the way over water, 0.0016² · u²/g for each metre, up to the full sea of that wind. Land stops them, water holds no more than half its depth | JONSWAP; the spread of the wind over directions follows how much it turns in the year |
| Swell | what is higher than the wind here can make dies out over 3,000 km. It is long, height 1 in 80 of the length, young waves 1 in 25 | the numbers are chosen inside the usual range |
| Mean of the year | half the height of the strongest usual wind | chosen |
| Tide | 0.6 m in the open ocean, more over a wide shelf: divided by the cosine of its width in quarter waves, at most 4 m | resonance of a shelf; 0.6 m is Earth's |
| Highest wash | from height and length of the waves in a storm of twice the usual height | Stockdon and others 2006 |
| Sand of a shore | from rivers 17 m³ a year for each km², from cliffs by power, height and softness of the rock; it spreads along the shore over some 80 km | Milliman and Syvitski 1992, a third taken as sand |
| Share of beach | what comes against what the waves can carry off. Steep, hard land keeps no room for one | the two ends are chosen |

**The shore of land without a finer map**, [`shoreline.hpp`](../../game/scene/render/shoreline.hpp). In some 6,000 years at one sea level waves have cut the small rises and filled the small hollows. So near the sea the relief of 0.4 m to 1.7 km goes, by the height of that relief, and the ledges of the hard bed go with it, and one line of long curves is left instead of specks. On it lies the ground that waves give sand: 7.5% up to a crest 1.2 m over the land, 6% down and ever less, one bar 1.1 m high some 130 m out where the land is flatter than 4.5%. The distances come from the slope of all land that stays, measured ranges and hills included; without them the crest stood as a step at the water. Steeper land gets a washed strip too: up to 1.2 m are cut from its foot, and what falls lies before it as a shelf. Waves run up 1.6 m, and no plant stands lower than that, except on the banks of a river. 10 m up and 14 m down the old ground goes on. Firm, broken land keeps its headlands. Slopes, crest and bar are chosen inside the usual range of sand beaches; later they follow from the waves above. Rays, feet and plants ask the same function.

**The shore zone at every distance**, [`refine/shore.hpp`](../refine/shore.hpp). The simulation stores the distance to the water line, how high waves wash, the share of sand, and the height of the cliff. From these one profile runs from deep water to the soil. Every level draws it averaged over its own cells, so no edge appears or jumps while you come closer.

The water line itself is found again in the ground of every level, so coarse land gets a shore too. Coarser than 50 m it is taken as it is; finer, it moves only half way to the measured place, so it stays a smooth curve and never takes the shape of the cells. Nothing here reaches more than 600 m from the line, and islands of one or two cells stay bare until they are larger (both chosen). Streams and rock ledges do not cut loose sand.

| What | Rule | Source |
| --- | --- | --- |
| Sea floor of sand | depth = 0.115 · distance^⅔, with a bar where storm waves break and one where usual waves break | Dean 1977; the bars are chosen |
| Beach | rises 7.5% up to the highest wash, then almost flat | sand of 0.3 mm |
| Dune | behind the beach, 1.3 times as high as the highest wash. Its sand is taken from the sea floor in front | chosen |
| Wet sand | from the high tide line down; it dries over the height of the wash | |
| Dune grass, then soil | begin where the beach ends, and on plains that the waves built | |
| Cliff | as steep as its rock can stand: tangent 0.8 + 5 · hardness². Its ledges come from the rock layers | chosen |
| Platform | falls 2% from just below low water | Trenhaile 2000 |
| Water | its surface is smooth from cell to cell, not its depth, so finer ground decides where a lake or the sea ends | |

What follows, without being put in: headlands take more power than bays, bays fill with curved beaches, valleys are cut off by sand bars and silt up, islands wear to stacks and shoals.

**The water you see**, [`materials/water.hpp`](../materials/water.hpp). Height, slope, foam and colour of the sea are a pure function of place, time and state, so every VM draws the same wave.

| What | Rule | Source |
| --- | --- | --- |
| Waves | about 280 waves from 800 m to 2 cm, each moving at its own speed, ω² = g k + tension · k³. Short ones ride on long ones | linear wave theory; Gerstner for sharp crests |
| Which way | narrow at the peak, wide for short waves | Hasselmann and others 1980 |
| Short waves | mean squared slope 0.003 + 0.00512 · wind | Cox and Munk 1954 |
| Waves smaller than a pixel | their squared slopes are summed and given to the light, so the sea does not change its brightness with distance | |
| White caps | cover 3.84 × 10⁻⁶ · wind^3.41 | Monahan and O'Muircheartaigh 1980 |
| Surf | crests lie where the travel time to the beach is equal. They stand up, lean forward and break at 0.78 of the depth | Abreu and others 2010 |
| Wash | sheets of water thrown up the beach, falling back under gravity | Stockdon and others 2006 |
| Colour | absorbed and scattered light of water, algae and mud, then the bottom through it | Pope and Fry 1997; Morel 1988; Babin and others 2003 |
| Mirror | rough water near the horizon mirrors far less than a flat one | Bruneton and others 2010 |

Water has no light of its own: at night it is dark except for what it mirrors.

**Checks.** `make water` compares height, steepness and foam with what was asked and prints the time per pixel. Sand on the map changes only by what cliffs give. The wiggliness of the shore, [`check/shore.py`](../check/shore.py), is compared with real coasts.

**Not yet:** flowing rivers and falls, rivers' sand and river mouths, tides and inlets, currents that swing past headlands, reefs. Between 24 cm and 16 m sand is bare of ripples, cusps and shells. Edges of rock types still show the 60 m cells of the simulation.

## Plants

**Where plants live.** Code: [`simulate/plants.hpp`](../simulate/plants.hpp), one rule for the whole planet and for refinement. Eleven kinds of plants: [`plants/kinds.def`](../plants/kinds.def). Nothing says where a zone goes.

- **Water:** twelve steps a year. The air wants 1.26 × s/(s+γ) × net sunlight (Priestley and Taylor 1972); net sunlight after Prentice and others 1992. Ground holds 25 to 172 mm by depth. Snow waits for spring. "Water used / water wanted" from 0 to 1 decides most of what grows. The denser air of Pelagos raises γ by 18%, so plants need a little less water. More carbon dioxide lets leaves close their pores and lose less water: loss falls by 26 % for each doubling (Ainsworth and Rogers 2007), from the fact `carbon` of the world (Pelagos: 800 parts in a million, chosen). Snow on low plants sends sunlight back, so cold open land warms later.
- **Limits:** coldest month, warm sum over 5 °C, warmest month, waterlogging, depth of ground, slope. Every limit is a slope, never a line, so neighbours mix.
- **Competition:** kinds of higher rank grow over lower ones (Tilman 1994). Birch comes first after a fire, spruce and beech replace it. Water sets how much ground can be covered.
- **Single trees:** warm grassland is never without trees. They thicken evenly with the water, from none in the desert to a quarter of the ground under crowns (Sankaran and others 2005, 854 places in Africa).
- **Fire:** yearly chance = something to burn × dry season × kind. Lightning strikes by a chaotic map that starts from the tiny disturbance. A fire runs 11 km (chosen) while there is fuel. Grass survives and burns again, young trees do not: that keeps savannas open.
- **Humus:** litter in, rot out, twice as fast for each 10 K. Grass roots bury it deeper.

Test on Earth, `plants/earth.py`: the real climate goes in (WorldClim, 18 km), and the zones are compared with mapped biomes (RESOLVE 2017), 8 zones, land that thaws in summer.

| | Result |
| --- | --- |
| Same zone | 67% of the land, kappa 0.62 (0 is luck, 1 perfect) |
| Best zones | boreal forest 84%, desert 82% |
| Worst zones | dry shrub 33%, grassland 45%, savanna 47%, mostly taken for the neighbouring zone |
| Fitting | 28 numbers moved by up to 30% to fit the western half. The eastern half, never shown, went from 0.633 to 0.642 |
| Land burnt in a year | 1.6% with cells of 15 km, 2.1% with 7.7 km. About 3% on Earth by satellite, from memory |

Mapped biomes ignore farms, and so does the rule. Without `rain_swing`, the season of the rain, savannas lose ground to forest (found 42% instead of 47%) and dry shrub is found less (26% instead of 33%).

**Plants on fine ground of any world.** Code: [`simulate/plants_fine.hpp`](../simulate/plants_fine.hpp), `plants_fine(Piece, Facts)`: the same rule with the slope, soil, snow, rivers, floods and waves of each cell. It needs the ground, rain and warmth of the piece, and takes the rest if a law has made it. Tested on a piece of 1024 × 1024 cells of 7.7 km: the same bytes with 4 and with 13 threads, 69 CPU seconds. Rain differs by a fifth between the ridges and hollows of a coarse cell, soil by more. Rock that rotted in place is no gravel. Where no river is known, a hollow gathers at most the rain of twice its own ground. Trees cover 0.90 of the wet tropics of the 7.7 km Pelagos (more than 1,400 mm of rain; before 0.60), 0.21 to 0.74 at 500 to 1,000 mm, 0.05 under 200 mm.

**Plants when the land gets finer.** Code: [`refine/plants.hpp`](../refine/plants.hpp). At each step a share v becomes v + v(1 − v) × w. w is above 0 where the finer land suits plants better than the mean of the parent cell, so the mean stays.

- Dry places gain in hollows and along streams: wetness index ln(area / (width × slope)), Beven and Kirkby 1979. Wet hollows lose trees.
- Cold places gain on lower ground (6.5 K per km) and on slopes that face the noon sun (up to 5.6 K, chosen).
- No plants on rock steeper than 40 to 60 degrees, or under water. This is the only step that changes the mean.
- Soil gathers in hollows. Beside rivers floods keep the plants young. Where two communities meet, each place goes to the one it suits, with seeds from the four nearest cells.
- 43 ms for a whole tile together with its land. Neighbours agree bit for bit (`make check`).

**Single trees and grass**

- **Shoots:** growth in a year = light × speed, in whole units. Light = exp(−0.5 × leaf layers above), from shade that widens downward. After Palubicki and others, "Self-organizing tree models" (2009). Each branch lives from its own leaves: Sprugel and others, "The theory and practice of branch autonomy" (1991).
- **Height:** yearly growth falls in proportion to height and ends at the greatest height the site allows, because water has to be lifted.
- **Thickness:** radius^p = sum of the radii^p it feeds, p = 2.2 to 2.3, including lost branches. Pipe model, Shinozaki and others (1964).
- **Bending:** moment × length / (stiffness × π/4 × radius⁴), green wood of 9 GPa and 900 kg/m³, gravity 9.81 m/s². Divided by 2.5 (chosen), because new wood sets in the bent shape.
- **Grass:** each tuft has a circle of influence; where two overlap, the larger takes most. Zone of influence model, Weiner and others (2001).
- **Woods:** each tree holds a circle that grows with its height. Where circles overlap, the taller takes the light, weighted by how dark its crown is. Under its limit of light a tree most likely dies. Field of neighbourhood and zone of influence models: Berger and Hildenbrandt 2000, Weiner and others 2001. Light-loving birch comes first and spruce replaces it, without a rule that says so. Crown widths, life spans and limits of light in [`stands.def`](../plants/stands.def) are chosen from common forestry knowledge, not fitted.
- **Seeds** come from mothers up to 30 m away, so two kinds of wood mix where they meet.
- **Check:** open-grown trees of 50 to 70 years come out 17 to 19 m tall with trunks of 40 to 68 cm and 2.5 to 6.8 layers of leaves. These have been compared with photos by eye, not yet with measured tables.

## Ice

Code: [`simulate/ice.cpp`](../simulate/ice.cpp), for the whole planet or for one mountain region with cells of 100 to 200 m.

| Step | Rule | Source |
| --- | --- | --- |
| Gain and loss | The snow rule over a year: what does not melt becomes ice. Wind and slides feed the hollows under ridges. Bare ice melts 1.4 times faster than snow | above |
| Flow | Glen: speed goes with the 3rd power of the pull on the bed, ρ g × depth × slope, and with depth. A = 2.4 × 10⁻²⁴ Pa⁻³ s⁻¹ at melting, a tenth when cold | Cuffey and Paterson 2010 |
| Sliding | 2.7 × 10⁻⁹ m/year for each Pa² of pull, only where the bed is thawed. Ground heat adds 2.4 K for each 100 m of ice, and summer water that freezes again in the snow adds 159 K × the share of the snow that melts. Speed is evened out over 300 m, for ice pulls and holds the ice beside it | 334 kJ/kg of melting over 2.1 kJ/kg K; Kamb and Echelmeyer 1986 |
| Walls | The pull shrinks by 1 + depth × curvature of the bed across the valley | Nye 1965, after his table for parabolas |
| Wear | 2.7 × 10⁻⁷ × sliding², m/year. Loose stones 10 times faster, hard rock slower. It ends where the bed rises 1.5 times steeper than the ice falls: water freezes there and stones settle | Herman and others 2015; Alley and others 2003 |
| Walls fall | Rock cut steeper than it can stand falls on the ice | [`river_rules.hpp`](../simulate/river_rules.hpp) |
| Moraines | The ice carries the stones and drops them where it melts. A quarter stays, the meltwater takes the rest | |
| Crevasses | Where the surface is stretched beyond 1 bar. Depth 2 × tension / (ρ g), square to the stretch | Nye 1955 |

The surface is solved for the end of each step, never below the bed, so a step is half a year at 120 m. Rock may wear faster than the clock (`hurry`): ice settles in 1,000 years, valleys take 100,000.

**The ice age of the Dune Gulf** ([`live/gulf_ice.cpp`](../live/gulf_ice.cpp)). Pelagos leans 24° instead of today's 41°, so summers are cool. The climate program makes the air 9.5 K colder above 3,000 m; it was read one year after the change, while snow and sea ice still grew, and 3 K more stand for the rest of the way: 12.5 K in all. At the height of the last ice age the uplands and mountains of central Europe were 8 to 15 K colder (quoted in Becker and others 2016). The ice wears for 180,000 years, as in several ice ages one after the other, then the cold goes in three steps and today's ice is left. Cells are 128 m or finer: with 512 m only pits of one cell come.

Checked on real river-cut mountains without old ice (middle of Taiwan, 61 km, cells of 120 m), 9 K colder, 500,000 years of wear, then today's climate again, 44 s on 4 cores. [`check/valleys.py`](../check/valleys.py), same 400 lines across the valleys before and after:

| | Before | After | Real troughs |
| --- | --- | --- | --- |
| Exponent of the valley side, V = 1, U = 2 | 1.27 | 1.44 | 1.5 to 2.5 |
| Half width 100 m above the floor | 240 m | 300 m | |

The solver loses 2.6% of the snow at the coldest, under 0.2% in a mild climate. Known faults: troughs are still a little too V-shaped, and high ground between the ice streams changes too little.

## Sand and dunes

Code: [`simulate/dunes.cpp`](../simulate/dunes.cpp) with the moving sand of [`refine/sand.hpp`](../refine/sand.hpp). `make dunes`, then `build/dunes <years> <latitude> <longitude> <cells> <cell in m> <folder> [the same five for each wider square]`. No dune is placed. Sand comes from rivers and waves, the wind carries it, rain grows grass on it.

| What | Rule | Source |
| --- | --- | --- |
| Sand to start with | what rivers laid down, 25% (coarse) to 70% (fine) of its upper 20 m is dune sand | chosen |
| Sand that comes | 5 m³ a year for each metre of beach; 0.03% of a stream's water on banks of sand | chosen |
| Wind that moves it | mean of each month, spread by 2.6 m/s from day to day; flow of sand after Kawamura, from 5 m/s on | Kawamura 1951; roughness 0.3 mm chosen |
| Thin sand | travels up to three times as fast over hard ground, so sand gathers on sand | Bagnold 1941; the factor is chosen |
| Bare or held | 100 · hours of strong wind / (rain / evaporation): under 50 held, over 200 bare, between them only the crests move | Lancaster 1988 |
| Grass on dunes | stands 0.3 m of sand a year laid down or dug out, less where it is dry | after Durán and Herrmann 2006; chosen by the shape of the dunes |
| Dry age | 85% of the time had half of today's rain and a quarter more wind; then today's climate | Stokes, Thomas and Washington 1997; the numbers are chosen |
| Rivers and sea | from 1 m³/s on, water carries off the sand that dunes push into it | chosen |
| Stony floor | where the wind took the sand, stones too heavy for it stay, half sunk in sand: 2 mm in the middle, badly sorted | chosen |
| Sheet between dunes | up to 0.8 m of sand on its way from one dune to the next, closed where the land within about 400 m holds 2 m of sand on average, thinner toward bare gravel | chosen by photographs of the Namib and the Wahiba |
| Steep side | slides to 34° after each step, so no face stands steeper | [`refine/sand.hpp`](../refine/sand.hpp) |
| Ripples | 7 to 15 cm from crest to crest, farther where the wind is stronger, a fifteenth of that high, gentle toward the wind and steep behind; the slope turns them, behind a crest they are lower and closer | Howard 1977; the size is chosen |

Wide cells (over 40 m) get only the mean depth of the sand and its way. Finer cells get the dunes. Where sand is thin only small dunes rise, and they need cells no wider than about ten times its depth: 0.9 m of sand stays flat on cells of 16 m and grows crescents up to 27 m high on cells of 4 m.

**Sand of the whole globe** ([`simulate/wind.cpp`](../simulate/wind.cpp), cells of 30 km and finer). It runs after rivers and plants, and before the finer steps.

| Step | Rule | From |
| --- | --- | --- |
| Supply | loose ground that floods turn over, 0.6 mm a year. The share that is sand follows from its grain and sorting. Rock with quartz gives sand that lasts, other rock 0.3 of it | chosen |
| Plants | from 5% of the ground covered they slow the sand, from 25% it lies still | field sites stop near 14 to 20% |
| Way | the wind of twelve months as a mean over 100 km. Over the long time it swings half a radian to either side, five times | chosen |
| Rivers | a m³ of water takes 80 g of sand along | chosen |

On the Earth's own winds and rain, without plants, sand over 1 m lies on 25% of the dry land; in truth it is about a fifth. It lies along the southern Sahara, in Arabia, the Taklamakan, the Kalahari and Australia.

What follows, without being put in: ridges across the wind that join and end; ridges between two winds that blow against each other; bare floor between them; small dunes on large ones; a ridge behind the beach with hollows blown out of it, and dunes shaped like a U with grassy arms.

**Not yet:** dunes do not change the wind of the next valley, floods between dunes, grains sorted by size along a dune.

## Climate

Code: [`climate.cpp`](../simulate/climate.cpp) (columns of air, ground and sea), [`climate_flow.hpp`](../simulate/climate_flow.hpp) (moving air). Input: ground, water, ice and the numbers at the top of this page. No belt, wind cell, desert or monsoon is written anywhere: they come out.

| Part | Rule | Source |
| --- | --- | --- |
| Moving air | Primitive equations in 10 layers that follow the ground, solved with spherical harmonics, half-implicit steps | Hoskins and Simmons 1975; Simmons and Burridge 1981 |
| Sunlight | Daily mean by latitude and date from tilt, year and distance; absorbed by vapour, sent back by cloud, snow, ice, dry ground | Geometry |
| Heat to space | Grey air whose thickness grows with its vapour, so warm wet air holds more heat | Byrne and O'Gorman 2013 |
| Showers | A column that a rising wet parcel can overturn leans toward the parcel's warmth within 2 hours; what no longer fits rains out | Frierson 2007 |
| Steady rain | Air over 100% rains | Clausius and Clapeyron |
| Mixing near the ground | Grows with shear and with air warmed from below | Louis 1979 |
| Vapour | Read where the air came from; one factor for the planet keeps the total exact | Staniforth and Côté 1991 |
| Ground | Holds 150 mm of water. The fuller it is, the more rain runs off. Snow whitens it and melts into it | Manabe 1969 |
| Sea | 40 m follow the seasons. Wind turns great gyres, with a narrow warm current on their west side; wind along a coast pushes the top layer away and cold water rises | Stommel 1948; Ekman 1905 |
| Low decks | Over sea, cover grows by 5.7% for each K the air at 3 km is warmer than the water, both brought to sea level | Klein and Hartmann 1993 |
| Warm layer of the sea | Wind piles warm water up at the far coast until its slope pushes back, so cold water comes up mainly on the other side | slope × buoyancy × depth = push / density |
| Sea ice | Grows by the heat that leaks through it, whitens the sea | Semtner 1976 |
| Rain on single mountains | Wet wind that climbs makes drops; they need about 1,000 s to form and 1,000 s to fall, so rain lands past the slope and the far side stays dry | Smith and Barstad 2004 |

What follows for Pelagos: it turns 4.4 times faster than Earth and is 1.57 times larger, so storms are much smaller against the globe and the wind belts are narrow and many. Dry air cools by 9.8 K for each km it rises, as on Earth.

Six numbers are not from first principles: how much heat and how much sunlight dry air and vapour hold back, how white clouds are, and how much heat they hold. They are set once on the real Earth, where the answer is known, and then used unchanged.

**Checked on the real Earth** (real heights, 21 waves, mean of years 8 to 15 from rest, 20 km cells) against WorldClim 2.1 on land and NOAA (CPC and GPCP rain, NCEP winds) everywhere. [`check/climate.py`](../check/climate.py):

| | Ours | Measured | Correlation |
| --- | --- | --- | --- |
| Warmth on land | 12.8 °C | 13.1 °C | 0.96 |
| Warmth everywhere | 14.3 °C | 14.2 °C | 0.94 |
| Half the swing over the year, land | 11.4 K | 9.7 K | 0.88 |
| Rain on land | 709 mm/year | 795 mm/year | 0.60 |
| Rain everywhere | 949 mm/year | 983 mm/year | 0.46 |
| East wind over sea, January / July | | | 0.75 / 0.72 |

- **Thin clouds.** A cloud sends light back and holds heat only as far as there is water in it: 3% of the vapour of its layer, 1 g/m² has an optical depth of 0.15. Without that a cold, dry world has a full bright cover of nothing, and Glacia froze to 150 K.
- **Snow on ice.** Old ice where the wind takes the snow sends back 55% of the light, 75% under 30 kg/m² of snow.
- **Vapour** follows the curve of water over every liquid: brine and thin acid freeze later, but give off nearly as much.
- **A world without a sea** keeps a fixed stock of vapour (`steam` in [`worlds.def`](../worlds.def)): what the ground swallows, vents give back. Haze above the clouds sends light back by its optical thickness (`haze`).
- One number is set on the Earth: a full cover sends back 22.8% of the light. With 21% the free Earth warms without end, with 24.5% it was 6 K too cold.

**With the sea held at its yearly warmth of each latitude**, as on Pelagos (`sea_warmth` in the Earth's line of [`worlds.def`](../worlds.def); the table above is without it; mean of years 3 to 5), the winds alone decide how warm the poles are. Air at 2 m, ours and measured, °C:

| Latitude | January | July |
| --- | --- | --- |
| 80 to 90 north | -29.0, -30.1 | 0.0, 0.8 |
| 60 to 70 north | -22.8, -20.0 | 3.7, 10.6 |
| 0 to 10 north | 28.1, 26.0 | 28.3, 26.1 |
| 60 to 70 south | 1.6, -1.0 | -13.0, -16.7 |
| 80 to 90 south | -19.1, -16.9 | -46.9, -48.8 |

So the cold winter pole of Pelagos follows from its long night (it leans 41 degrees) and its fast turning: -67 °C on the sea's ice, 0.02 kg/m2 of vapour above it, and cloud as thin as over inner Antarctica. Warmth on land 13.6 °C, everywhere 15.4 °C, rain on land 909 mm/year, correlations 0.98, 0.97 and 0.52.

Known faults: without that hold sea ice covers 13% of the globe instead of about 5%, and the law answers a change of light three times more strongly than the Earth. On Pelagos the sea is held at its known warmth, so that hardly shows there. Summer rain on land is the weakest part (0.32 in July: monsoons too weak). With 42 waves the rain belt at the equator splits in two and rain on land fits worse, so check the Earth with 21.

### In the live game

The live Pelagos turns once in 5.49 hours, leans 41 degrees and spins around an axis 37 degrees away from the y axis of its maps. `planets/live/` runs this same climate on the live land and sea:

- `live_land` writes the game's own height, sea and land in our cells. No ground moves.
- `live_climate` runs the air on it. Its sunlight is 1400 W/m2. The suns as drawn would give 1850: then the ground was at 36 C after 46 days and still took in 71 W/m2 more than it lost.
- `live_maps` packs two files. One is the plants (2048 x 2048 cells, from the plant rules above). The other is the year: rain, water an open pool would lose, warmth at the height of the sea, mud and cloud, on 2560 x 2560 cells (more than 1024 along each side of a cube).
- The game reads the year with one function, `peri::rain::yearly(point)` in [`yearly-rain.hpp`](../../game/scene/render/yearly-rain.hpp). It is smooth everywhere. Rain on the picture, the sand of the dune fields and the damp of the ground all ask it, so a desert is dry for all of them.
- Dryness is 0 where rain gives 40% of what the air can take and 1 where it gives 5%, with a smooth curve between. UNEP calls land arid below 20%. Deep sand keeps 40% of the water that loam keeps for roots (FAO: 70 and 170 mm for each metre), so there plants live as if 40% of the rain had fallen. `live_land` reads how deep the game's sand is: when the sand changes, run it and `live_maps` again.
- The sea is pulled to the warmth the game already gives each latitude, with 40 W/m2 for each degree (Haney 1971). Our own slab of sea has no currents and got too warm at the equator (33 C, the game has 29) and too cold at the poles (-16 C, the game has -7).
- `live_cover` makes the fine list of ground cover again with the game's own colour rule. The game refuses the list when the plant map has changed.

**Coasts.** `live_coast` changes the ground of the live land. The continents tear along the faults of their plates, rivers cut the land behind the coast to the slope that carries their load (85 / area^0.45, Flint 1974), the sea rises 95 m and drowns the valleys, and the drowned side becomes a shelf that ends 138 m deep. Volcanoes stand on a ridge under water behind trenches where sea floor dives; each has three ridges, because lava comes up along three cracks (Fiske and Jackson 1972). `places.py` lists every spot and region that must keep its ground. New land is smooth, as sand and mud build it: it starts 28 m above the sea and has 36 m a little behind the shore, more than the waves of the game's old height pattern reach (30 m at the smallest share the map can hold), and the shelf starts 18 m deep and falls evenly to its edge, without the old pattern. It is nowhere flat and shallow for long: the map holds slopes in steps of 24 m per cell, which leaves ripples of some 3 m that show as stripes in shallow water. Lower land broke into thousands of ponds and islets. `specks` counts those smaller than 4 pixels: around eight coasts, from 5,000, 2,500 and 1,000 km, there are 493, 354 and 547; the coast before had 3,459, 1,898 and 904. Order: `live_coast`, `live_lakes` (with the spots only, or the lakes of a region fill up), `live_cover`, `live_drainage`, because the files carry each other's checksums.

**Islands of the open sea.** `live_isles` lets the plates slide over 110 plumes of hot rock that stand still, away from the cold slabs. The melt comes in bursts; when a volcano's cracks can carry no more, a new one breaks up where the older ones press the plate down least. So chains have two or three strands, gaps and crowds, and bend where the plate changed its way. Each island then lives its life in cells of 45 to 480 m: flows pile up along three cracks, flanks slide, streams cut valleys by the same rules as all rivers, deeper where the wind brings the rain and where the flows are soft; into young lava the rain sinks and leaves it whole, the plate cools and sinks by 345 m x (root(25 + age) - 5), waves cut cliffs where no reef breaks them. Coral stands on the first shore and grows up as the rock goes down, where the sea stayed above 21.5 C on the whole way: a fringe, then a barrier with a lagoon, then a ring. Where great valleys met the shore the water was muddy, and there the passes stay. The wind's side of a reef is wide and carries the islets. Storms throw broken coral up to a beach a few metres high, and wash the soil from the rock shelf at the foot of a cliff where the sea is cold.

Fast spin makes small storms and carries less warmth to the poles, so 42 waves are too few and the step may not be longer than half a radian of the turning wind: 786 s. With 0.7 radians the air blew up.

### Clouds

Code: [`clouds.cpp`](../simulate/clouds.cpp), whole planet. The climate goes on with day and night and up to 340 waves, and writes its air about every hour (`weather`). 24 sheets of heat and water ride on that wind over the cells of the planet, so fronts and spirals are drawn out much finer than the wind itself.

| Part | Rule | Source |
| --- | --- | --- |
| Cover inside a cell | Water varies by 7% (chosen) around its mean; the part above 100% is cloud. With 15% more than half of all cells were a thin grey wash, neither clear nor closed | Smith 1990 |
| Tops of clouds | The top of a cloud of drops loses heat to space, 75 W/m2 under dry air, less under damp air (a factor of e for each 40 kg/m2 of vapour above) or under other cloud. So a closed deck stays cold, stirred and closed, and a gap warms and stays open: over the sea that makes wide sheets with borders | size of the loss from measured decks over the sea; reach in vapour chosen |
| Towers | A wet parcel rises from the ground for as long as it is warmer than the air around it, and spreads its water below its top. The country within 25 km drives them together, and warm ground turns over in groups of all sizes from 45 to 720 km, the wider the stronger with the cube root of their size, new ones at every step: one size alone looks like crumbs from space. Their rain cools the air at the ground | parcel test; the growth with size is that of the eddies below; speeds and reach chosen |
| Small heaps | How much of a cell small heaps cover, their base and their top follow from how far the air at the ground is from being full and how strong the mixing is. They hold 0.045 g of water in each m3 over the ground they cover | Cuijpers and Bechtold 1995; Siebesma and others 2003 |
| Eddies the wind is too coarse for | From twice the shortest wave down to four cells, turning only: 2 m/s at 100 km, falling with the cube root of their size | measured on Earth by aircraft |
| Rising air | Four passes of 1 2 1 over the grid of the wind: near the equator the last waves alone lift air in stripes along the grid | chosen |
| Mixed air | Air warmed from below turns over up to the first warmer lid and eats into it within 2 hours, slower by 1 + the lid in K. The flux must grow with the lid: a rule that mixes weak lids faster tips every sheet over to in or out, and low clouds show contour lines | chosen |
| Ground under the air | Heights as wide as real ranges, some 180 km (a mean with 75 km of spread), for the climate and the clouds alike: air flows over ranges, not into every valley. A range one cell wide would lift air along its whole length and stand under a straight bar of cloud | width of ranges on Earth: 100 to 300 km |
| Rain and drizzle | Drops run together to drizzle, and what falls sweeps up more of them. A cloud keeps some 40 to 100 g/m2 and rains out the rest | Khairoutdinov and Kogan 2000, with the factors of Morrison and Gettelman 2008 for uneven cells |
| Ice | Crystals sink, the faster the more there are, through as many sheets as a step allows | Heymsfield and Donner 1990 |
| Rain of the air | The clouds' rain goes back into the hour of air it came from, so rain in the game and rain of the climate are one number | |
| Memory | Sheets lean back to the climate's own air within 1.5 days, four times faster near the ground | chosen |

Checked on the Earth, 3.2 days at 170 waves, 15 km cells: clouds thicker than 0.3 cover 69%, satellites see about 67%. A cyclone with an eye, fronts and streaks in the trade winds appear by themselves. The volume blocks hold the thickness of the field with a correlation of 0.9999, and neighbours store the same numbers at their shared edge. Read back through the smooth curve of `AirBlock::at`, clouds of one layer lose thickness: correlation 0.97.

**Size of storms.** Storms grow about as wide as `N H / (2 spin sin(latitude))`, with `N` = 0.012 1/s, how strongly the air is layered, and `H` = 8.5 km, how deep it is. At 45 degrees that is 990 km on the Earth (spin 7.29e-5 1/s) and 227 km on the live Pelagos (3.18e-4 1/s, a day of 5.5 hours): 4.4 times smaller. Bands of wind are about `pi sqrt(U / beta)` wide, `beta = 2 spin cos(latitude) / radius`: with wind `U` of 15 m/s 3,000 km on the Earth and 1,800 km on Pelagos.

**The game's weather.** [`live/weather.cpp`](../live/weather.cpp) computes a year of it once, on the land of the live game and with its two suns, and stores every hour. The game plays the hours ([`game/feed/stored-weather.mjs`](../../game/feed/stored-weather.mjs)): a step of 56 minutes of air is 84 s of play. A run that was killed and started again gave 18 of 18 hours the same to the byte.

**Decks.** Finer clouds, near a player and from space, grow from two decks in each cell. Base and top of a deck are those of an even layer with the same middle and the same spread of cloud, so one thin wisp far below does not move them.

Known faults: nothing is finer than 15 km, so near clouds are smooth. The check on the Earth above is older than the groups, the small heaps, the eddies and the cooling tops. Parallel bands east of the Andes may be ripples of the 170 waves and not waves behind mountains.

### Reference climate for packing the sky

The following column model supplies cloud types, deck coverage and ice thickness to [the atlas packer](../simulate/near_sky.cpp). The player sees [the same simulated volumes](#skies) from the ground to orbit.

The weather says where cloud is, how much, how high and how thick. Simulated tiles give the shapes. [`cloud_sheet.cpp`](../simulate/cloud_sheet.cpp) boils a tile down to a file of half a MB, [`globe_air.cpp`](../simulate/globe_air.cpp) lays the tiles out over the whole planet by the weather ([`weather_clouds.hpp`](../simulate/weather_clouds.hpp)) and writes finished air for drawing: [`ready_air.hpp`](../state/ready_air.hpp) and the shapes ([`ready-tiles.md`](../../contracts/ready-tiles.md)). The same for every world with air.

**The tiles.** Code: [`heaps.cpp`](../simulate/heaps.cpp) on [`cloud_block.hpp`](../simulate/cloud_block.hpp): the equations of moving air in three dimensions, 123 km wide, sides joined. No cloud shape is drawn anywhere: warm damp air rises from the sea, cools, and its water turns into drops. A tile grows for hours in cells of 480 m, then goes on in cells half as wide, several times.

| Part | Rule | Source |
| --- | --- | --- |
| Heaps | Trade wind air measured in the RICO campaign: mixed up to 740 m, then 5.8 K warmer for each km, dry above 3.3 km. Used at the same pressures, so all heights shrink by 9.81 / 11.7 | Van Zanten and others 2011 |
| Closed cells | A deck under a lid at 1.6 km, over water 2.5 K warmer than the air. It hardly rains. Cold air sinks from the cooled tops along dark cracks, and the cells between them widen for hours | round numbers of my choice, no measured day. Kind of air: Stevens and others 2005 |
| The deck and its ages | Closed cells run on for 19 hours in a tile 123 km wide, cells of 480 m; their groups grow to about 20 km and stop there. Then in clean sea air: 40 drops in each cm3, which rain uses up and the sea gives back (5 x 10^5 to each m2 in a second, Clarke and others 2006, round number), a sea that grows 1.7 K warmer in a day, and the sun of Pelagos' short day, of which a thick cloud keeps up to 100 W/m2. In 13 hours the drops in the cloud fall to 8, clear water grows from 0 to 15 %. Kept: the state after 2.7, 5.2, 7.7, 10.2 and 12.7 hours. With 100 drops, from calm air and in cells of 960 m, the sheet is still closed after 14 hours | simulated; law of rain from Khairoutdinov and Kogan 2000 |
| Torn sheets | The streets below, run on until their air is clean: cloud water over 0.15 g/kg starts to fall, not 0.6. The air that the rain cools tears the sheet | the threshold is chosen. Savic-Jovcic and Stevens 2008 |
| Rings | Air of 276 K far out over a sea 7 K warmer, damp up to 2.6 km. Its showers spread on the sea and lift the next ring between them. Grown with slower snow and with clouds whose floors are warmed from below | open cells behind cold fronts; the numbers are round |
| Streets, only the start of the torn sheets | A cold wind over water 3 K warmer, 7 m/s at the sea and 16 m/s at 1.2 km, under a lid at 1.2 km. Ridges and gaps form along the wind. Not shown themselves: their ribs all stand 2.9 km apart, stiffer than real ones | round numbers of my choice. LeMone 1973; Etling and Brown 1993 |
| Cooling tops | A thick cloud loses 40 to 70 W/m² to the sky, within the uppermost 12 g/m² of its water | Stevens and others 2005 |
| Sea under heaps | 0.6 K warmer than the air on it. Heat, vapour and wind are traded at 0.12% of the wind | Van Zanten and others 2011 |
| Air from above | Sinks at 5 mm/s from 1.9 km up, loses 2.5 K a day | the same |
| Rain | Cloud water over 0.5 g/kg starts to fall, dries on the way, and cools the air below | Kessler 1969; the threshold is chosen |
| Drops | 70 in each cm³, as over open sea, so thicker cloud has larger drops. Where dry air mixes in, whole drops vanish and the rest keep their size | measured over oceans, rounded |
| Edges finer than a cell | A simulated cube of turbulence turns the air, as strong as shear and lift make it. Half of the air is what it brings, half what was there | the half is chosen |

**From the weather to the sky.**

| Part | Rule | Source |
| --- | --- | --- |
| How much | Each bit of air knows how many metres it is above or below the height where its water turns into drops. The weather lifts all air by so many metres that exactly the wanted share of the sky holds cloud. Floors stay flat, tops stay round | the tile itself |
| Which tile | Single heaps where less than a tenth of the sky is covered. Where the tops of the low clouds are over 1.5 km, the deck: its youngest age where 95 % and more is covered, its oldest under 35 %, by chance between two ages; where it rains, half of the open part are rings. Under 500 m the layer is shallow: narrow closed cells where more than 85 % is covered, torn sheets under 55 % and where the wind is above 13 m/s, for wind rolls up shallow layers. By chance in between. Half of the pieces of the deck are turned round | chosen, after satellite pictures |
| No repeats | The planet is laid out in pieces 61 km wide. Each shows its own part of a tile, turned with its wind. Where two meet, they flow into each other over 12 km to each side, with the contrast of one | |
| Lumps and fibres in sheets of ice | Patches of the rings, 480 m to 31 km, so not simulated ice. Which place is thicker comes from there, how much from a bell curve, or a few thick spots stand out as a grid. Twice as wide lasts 2^(2/3) times as long | falling streaks; lengths and strength chosen by eye |
| Drift | Each piece carries the wind there, and its clouds move through it at that speed | |
| Left out | Cloud with an optical thickness under 0.02: it sends back less than 0.3 % of the light | |
| Seen from far | Every distance takes columns two pixels wide, true means of the finer ones | |
| Thickness | As the weather gives it | |
| Brightness | A cloud of optical thickness t sends t / (t + 8) of the light back up | two-stream, forward share 0.86 |

Not yet right: closed cells and rings are 10 to 15 km wide, real ones often 30 to 50. The rings were grown with two changes to the solver that are not in this folder yet. One steady wind turns a whole piece of 61 km.

### Skies

The clouds a player sees from the ground, inside them and from above. Eight kinds of sky grew as moist air, sides joined, the same way as the tiles above but finer: cells of 30 m, or 60 to 240 m for wide ones. Code: [`skies.hpp`](../simulate/skies.hpp) (the air of each kind), [`skies.cpp`](../simulate/skies.cpp) (grows it), [`sky_tile.cpp`](../simulate/sky_tile.cpp) (cloud, rain and light of one moment), [`near_sky.cpp`](../simulate/near_sky.cpp) (all tiles and the map of which stands where).

| Kind | Air | Source |
| --- | --- | --- |
| Heaps of the trade winds | The RICO campaign; its wind only slackens with height, it does not turn | Van Zanten and others 2011 |
| Heaps over warm land | Noon, mixed up to 1.2 km, a weak lid at 2 km | after Brown and others 2002, rounded |
| Streets | A wind that grows from 7 to 16 m/s under a lid at 1.1 km, sea a little warmer | round numbers of my choice |
| Swelling heaps | Damp up to 5 km, little to hold it down | round numbers of my choice |
| Storms with anvils | The air of Weisman and Klemp, wind turned less | Weisman and Klemp 1982 |
| Closed cells | DYCOMS, a deck under a strong lid at 840 m, cooled at its top | Stevens and others 2005 |
| Open cells | Air of 276 K over a sea 8 K warmer | round numbers of my choice |
| Ice in fibres | Air too damp for ice stirred at 9 to 10 km; flakes fall for an hour through slower wind | round numbers of my choice |

| Part | Rule | Source |
| --- | --- | --- |
| How much, which kind | The reference climate supplies the type and available cover every 15 km. The live water column supplies the fraction currently condensed in each deck. Storms where it rains hard under a thick roof, swelling heaps where low cloud is deep and rains. A kind that cannot cover as much as wanted gives way to the next | one weather for both |
| Clouds stand or go whole | Every cloud of a tile has a rank, large ones mostly first. It stands where its rank is below the cover at its middle. In sheets the thinnest places clear first | the ranks carry some chance |
| Where two cells meet | Each cell has its own place in its tile. With shares w and 1 - w both leave out clouds, 1 - (1 - c)^w of each, so together they cover c. Overlapping sheets mix how much light they take | chance of two independent clouds |
| Height | Base, height and wind as in the reference weather. A tile is stretched by .5 to 1.6 | |
| Light | Each cloud interpolates the light at its own position from paths through the tile for 25 places of the sun, including straight, turned a few times, turned often, from the sky. Near the eye the nearest cloud toward the sun is looked at cell by cell | |
| Thick ice | Ice of depth t sends back .11 t / (1 + .11 t) more than its thin tile, and lets bright cloud below shine through | two streams, a tenth to a fifth of the light turned back each time |
| Smallest whirls | A cube of 640 m cut out of the swelling heaps, for edges finer than a cell | the tile itself |
| Rain and snow | Fall from the same clouds: 10 mm/h take .74 x .00018 x 10^.63 of the light in each metre | Marshall and Palmer 1948 |
| Missing | Layers in rolls, fog in valleys, clouds that stand on mountains | |
