# Vesper

A planet of lava. Numbers marked "chosen" are ours. Everything else follows from them. The code reads the same numbers from [`lava.hpp`](../simulate/lava.hpp).

## The planet

| | Value | Why |
| --- | --- | --- |
| Radius | 14,000 km | chosen, from the previous game |
| Mean density | 2,900 kg/m³ | from gravity and radius. Pure rock of this size would be near 7,400 (Zeng 2016, 2017), so more than half of its mass must be water and gas held in deep magma |
| Gravity | 11.35 m/s² | the live game, 1.16 times Earth |
| Mass | 3.3 × 10²⁵ kg | gravity · radius² / G, 5.6 Earths |
| Day, tilt | 19.9 hours, 28° | the live game: the great impact left it leaning |
| Sunlight | 900 W/m², 35% reflected by sulphur haze | chosen. Without air it would be 225 K |
| Air | 2.5 × 10⁵ Pa: carbon dioxide, nitrogen, steam, 3% sulphur dioxide | chosen. Warms the ground by 95 K |
| Mean warmth at the plains | 320 K, colder by up to 13 K for each km of height | dry limit = gravity / heat capacity. Summits above 3.5 km can hold frost where the ground is not warm |
| Height over which air thins by e | 5.9 km | R · T / (molar mass · gravity) |
| Moons | two, 300 km and 90 km wide | chosen: left over from the impact. Too small to heat the planet by tides |

## Clouds and haze

Numbers in [`worlds.def`](../worlds.def), law in [`climate.cpp`](../simulate/climate.cpp), shapes as in [`pelagos.md`](pelagos.md), "Clouds from space".

| | Value | Why |
| --- | --- | --- |
| Drops | water with thin sulphuric acid: 1,400 kg/m³, freezes at 245 K, boils at 398 K under 2.5 bar | chosen: vents give both steam and sulphur dioxide. Pure acid would stay liquid and never make weather |
| Steam in the air | 15 kg over each m², always the same: no sea, so what the ground swallows the vents give back | chosen, a little less than Earth's 25, so that much sky stays clear and the lava shows |
| Rain | dries at once on ground above 330 K | so it feeds no rivers on hot fields |
| Warmth kept by the dry air | optical thickness 4.1 | fitted: 3.7 gives 311 K, 4.1 gives 321 K, 4.3 gives 325 K, with 21 waves. The chosen ground is 320 K |
| Haze above the clouds | thin, even, yellow, optical thickness 0.3 | chosen: sulphur gas turns to fine drops in sunlight, as on Venus, but the air holds far less |

Not in it: eruptions. Their plumes are drawn by themselves and do not feed the weather.

## Why it is so hot

Vesper formed with the other planets 4 thousand million years ago. 1.2 thousand million years ago (chosen) another planet hit it. The impact released enough energy to melt all of it, and the crust that formed since keeps the heat in. Heat leaving today, 0.60 W/m² (Earth 0.09, Io about 2.5):

| Source | W/m² | Check over 1.2 thousand million years |
| --- | --- | --- |
| Cooling | 0.35 | the inside cools by 510 K |
| Freezing of deep magma | 0.12 | half the mass freezes |
| Radioactive decay | 0.13 | 6 × 10⁻¹² W/kg, close to Earth's rock |

## How the heat gets out

Like Io, through pipes of magma and not through moving plates (O'Reilly and Davies 1981; Moore and Webb 2013). 80% leaves as lava (chosen).

- **Eruption rate** = heat / (density × (heat capacity × cooling + heat of freezing)) = **3.0 mm of lava per year** over the whole planet: 7,300 km³ a year, 230,000 m³/s. Earth makes about 25 km³ a year.
- **Crust:** each year's lava pushes the older lava down. Temperature below grows as exp(depth / 8.5 km), so the crust stays cold to a great depth and is **11 km** thick. The upper 7.5 km are stiff.
- Crust melts again from below after 3.8 million years. No ground is older, except blocks that float. Buried minerals carry water and sulphur back down, so no ocean gathers.
- There are no plates, so no long mountain chains. Relief comes from volcanoes, from sinking under their weight, and from blocks pushed up where sinking crust is squeezed (as on Io, Schenk and Bulmer 1998).

## Volcanoes

| Rule | Formula | On Vesper | Source |
| --- | --- | --- | --- |
| Greatest height | (rock − melt density) / melt density × depth of the source | 6.5 km for melt from 35 km | Eaton and Murata 1960 |
| Sinking | an elastic plate on soft rock, bending length (4D / (density × gravity))^¼ | bending length 22 km. Shields wider than about 110 km sink until 12% of their pile stands out. A moat forms around them and fills with lava | Turcotte and Schubert |
| Slope of a shield | equals the pressure lost along a dyke per metre: 12 · viscosity · speed / (width² · density · gravity). When the top is steeper than this, lava comes out on the flank | 0.08, or 4.5°, for dykes 0.7 m wide in cold rock. A third of that where older dykes keep the rock warm | Lister and Kerr 1991 |
| Where the next vent opens | where height + loss along the way + squeeze by older dykes is smallest. A dyke squeezes the rock beside it and pulls at the rock ahead, and it warms its way, so old ways are used again | rift zones, two or three on each volcano | crack stress: Westergaard 1939. Fiske and Jackson 1972 |
| Size of an eruption | how much the magma store swells for each metre of pressure × (squeeze + strength) | 1.4 to 18 km³ (Laki 1783: 15). A store gives 0.02 km³ for each metre of magma pressure (chosen: large stores, because so much melt arrives) | Wadge 1981 |
| Flow from the vent | falls as exp(−time / 10 days). A fissure closes to one vent within a day or two | 1,000 to 20,000 m³/s at the start | Wadge 1981; Bruce and Huppert 1990 |
| Caldera | when low vents drain the store, its roof drops as a piston. Width is that of the hot, much intruded roof: depth × 1 to 2 | 3 to 8 km wide, filled again by later lava. Walls crumble to 45° | Geshi 2014 |
| Cones | fountains throw spatter as far as speed² / gravity, and it rests at 33° | 0.86 times as wide as on Earth. 0.2% of the lava (chosen) | Wilson and Head 1981 |
| Distance between volcanoes | each store gathers melt from about 45 km around it, so no other opens near it | 60 to 100 km | ten Brink 1991 |

## Lava

Basalt at 1,450 K, 2,700 kg/m³. Solid at 1,270 K.

| Rule | Formula | On Vesper | Source |
| --- | --- | --- | --- |
| Growth of a flow | lobe by lobe. Each runs down the steepest way until its front is cold; the next takes the lowest ground left | hundreds of lobes in one eruption | Walker 1972; de' Michieli Vitturi and Tarquini 2018 |
| Reach of a lobe | 540 m × (m³/s)^0.47 | 14 km at 1,000 m³/s | Walker 1973 |
| Tubes | below 800 m³/s (chosen) a channel grows a roof. Lava stays hot, and breaks out where height of the vent − height there − 0.012 × distance is largest | up to 80 km, where it has cooled by 100 K | Keszthelyi 1995 |
| Lakes | a hollow fills level until it spills at its lowest edge | caldera floors are flat | |
| Thickness at rest | strength / (density × gravity × slope) | at 6,000 Pa: 37 m on 0.3°, 11 m on 1°, 3.7 m on 3°, 1.9 m on 6°. All 1.16 times thinner than on Earth | Hulme 1974 |
| Banks (levees) | width = strength / (2 · density · g · slope²) | 320 m on 1°, 36 m on 3°, 9 m on 6° | Hulme 1974 |
| Strength | grows by e for every 22 K of cooling, plus the strength of the crust × its share of the depth | 10 Pa at the vent, 10⁴ Pa at the front | Dragoni 1989; Griffiths 2000 |
| Crust | thickness = 1.3 mm × √seconds: 8 cm after an hour, 0.4 m after a day, 2.1 m after a month | the crust carries the cooling: a covered flow travels far | Hon 1994 |
| Rope or rubble | slow flow with whole skin stays smooth (pahoehoe). Fast or cool, stiff flow tears its skin into rubble (aa). The border is a line of strength against shear | both on one flow | Peterson and Tilling 1980 |
| Cracks | cooling pulls rock apart. Column width grows as the square of the skin's cooling time | 0.3 to 2 m in flows of 2 to 20 m | Goehring 2009 |
| Glow | temperature on top = warmth of heat led through the crust and radiated away: heat · ΔT / crust = 5.67 × 10⁻⁸ × T⁴ | dark after minutes. Only cracks, vents and falls stay red | |

## Sulphur, ash and wear

- Gas leaves magma at the vent. Sulphur settles where the ground is cooler than 388 K, its melting point, so it makes rings around hot vents, not on them. Where buried sulphur melts it flows and leaves yellow to brown sheets.
- Heavy air (2.5 bar) holds fountains low and lets ash fall close: settling speed × rise height / wind speed gives the distance. Ash lies downwind only.
- Sulphuric rain falls on slopes that make air rise, eats glass first and leaves white silica and salts. Lava dries it off for years. Mean time between two flows at one place is thickness / rate = about 1,000 years, so active land is black and sharp, and only quiet land has valleys.
- Heavy gas (carbon dioxide and sulphur dioxide) gathers in closed hollows on calm nights: the gas plains.

## The whole planet

[`vesper.cpp`](../simulate/vesper.cpp) simulates 600,000 years, in 12 eras of 150 m of lava each. Every step feeds the next.

| Step | Rule | What comes out |
| --- | --- | --- |
| Hot rock rises | a layer heats until it is full, and rising rock draws the hot layer beside it in. Above a strength of 4 it breaks up into plumes and walls that wander, meet and die (equations of Keller and Segel 1970, used here for heat). A wide pattern of 2,500 km feeds a finer one of 450 km | provinces that are active, and quiet plains between them |
| The crust is dragged | away from rising rock, toward sinking rock, at a twentieth of the speed below. It thins and thickens on the way, and floats | swells and basins |
| The crust breaks | at 0.6% of stretch, and at 2.5 times that when squeezed, because rock is stronger under pressure. A break runs on while the crust ahead is strained, moves by 0.4% of its length, takes the strain off its neighbourhood, and breaks again more easily | rifts, ridges, and rings around plumes, like the coronae of Venus |
| Melt gathers | streams on their way up pull each other in by melt / distance², and join. Streams under 0.03 km³ a year freeze on the way | 80,000 volcanoes. Middle 0.06 km³ a year, 1 in 100 over 0.5 |
| Volcano or flood | above 0.3 km³ a year (chosen) a feeder stays warm: small eruptions, often, from one place. A weaker stream finds its way frozen, waits, and comes out as one flood from anywhere within 100 km | shields over the hot places, smooth flood plains elsewhere |
| Lava runs | cell by cell downhill, as thick as its strength holds on the slope. Hollows fill | slopes, dammed plains |
| The crust sinks | under each new layer, spread over the bending length | |

## The ground under the lava

[`hot_crust.cpp`](../simulate/hot_crust.cpp) gives the big shape before lava, each cell by itself, so all levels and pieces show the same land. It is not in the game yet: the game shows the map of `vesper.cpp` above. Heights here are the only base; lava adds its thickness on top.

| Step | Rule | Source |
| --- | --- | --- |
| Rises | each draws in the hot layer from twelve times its depth. The strongest lifts a swell of 3.6 km, the next ones fall off as rank^-0.75. Some have died and left a sunken middle in a ring | the numbers are chosen |
| Rifts | over a strong rise the crust tears in three arms, which run on toward the next rise for thousands of km. Each is a bundle of faults; the deep side changes every 170 km, and where much lava came it is filled | Rosendahl 1987; the numbers are chosen |
| Old blocks | the crust is broken into blocks of 800 to 5,000 km that never sink. Between two that press each other runs a belt of ridges, between two that part a bundle of cracks. In half of the land lava has buried the borders. A belt dies out before the corner where a third block begins | Byrne 2021 |
| Ridges on the plains | long and low, each stretch with its own spacing, across the push of its block or round a rise | |
| Plateaus | old light crust floats and stays high, pressed and torn in two directions, with steep edges | Hansen 1997 |
| Tilted blocks | in pressed belts few blocks stand up along one fault, up to 9.5 km | Schenk and Bulmer 1998, on Io |
| Volcanoes | on rises and along rifts. How many are wider than w falls as w^-1.8; none is taller than the melt can stand. A wide one lies in its own moat, and where a store ran empty the roof fell in. Neighbours are mostly of one kind: stiff domes with a level top, wide low sheets with long arms, plain shields, and old ones whose top fell in and whose foot is ragged | Eaton and Murata 1960; the power is chosen |

Not right yet: the ground under a dome shows through its level top, many plains are empty for 1,000 km, and nothing here has been worn.

## From the stored cells down to 33 cm

[`refine/lava.hpp`](../refine/lava.hpp). Flows 0.7 to 5.6 km wide run down the slope of the land (layers `lava_e`, `lava_n`). Each is built of lobes 3.5 times narrower that run in its direction and spread toward its edges, those of smaller lobes again, down to toes. Newer lies on older and fills its hollows. Thickness = 0.2 × √width in metres, less on steep ground. The edge of every lobe is a row of round fronts, and theirs again. Flows on slopes keep an empty channel between two banks. The newest flow in a place is up to 11 times younger than its oldest, so they differ in darkness.

## In the live game

The flows are simulated on the game's own ground by [`live/vesper_flows.cpp`](../live/vesper_flows.cpp), 3.3 million eruptions in 1.5 million years. The game reads the result as a map (PERI_VESPER_FLOWS, 8192 x 8192 cells of 6 km, 358 MB, made in 5 minutes on 16 cores). The ground itself does not change.

- Volcanoes: 23,500, at least 160 km apart. Most of the lava comes out where melt rises (the map's "vents") and the crust is torn (troughs of the map). There the rift opens along the trough, up to 700 km long. Older than 60,000 years, lava came evenly from all volcanoes, as the mantle turns over in some 100,000 years (chosen).
- Rate: 3 mm a year over the planet, as in the simulation of the whole planet. One eruption: 10 to 30,000 km³. A flow is 3 to 14 m thick, strength / (weight · slope).
- Way: lava takes the ground that is easiest to reach. A slope of 1 in 900 makes the way down e times easier, so steep land gets long tongues and level land wide sheets. What lies there leads the next flow around it.
- Older sheets, up to 320 km long and made of lobes down to 5 km, lie one over the other below them ([`live/old_sheets.hpp`](../live/old_sheets.hpp)). Only their tone is kept.
- The map keeps the flow on top: its age, the way it ran, its number, and the tone of the older sheets. Cells 2, 4, 8 ... times wider keep the means and the share that still glows, for views from afar.

The look, in `game/scene/render/flows.hpp`, `flow-map.hpp` and `igneous.hpp`:

- Each cell of the map is one lobe of its flow, the youngest on top. It is made of lobes four times narrower that run in its direction, over six sizes down to 6 m. Between two flows stands a bank 0.25 times the root of its width high (gravity 11.35 m/s²), between lobes of one flow a fifth of that. Dust buries both after a million years.
- Form: lobes 100 to 400 m wide show most. Two lobes of five swelled up as one sheet, and the smaller ones on them hardly show, so no place is combed alike. Channels stand between levees, a third of the smooth flows have tubes that fell in, and the smallest lobes carry ropes. Fast flows (half of them) are rough with rubble. All this is light and colour in the picture; the ground under the feet does not change.
- Heat: half of a flow is dark after 24 years. Then melt runs in a channel in the middle of the newest lobes, closed over by crust in places, and lies open along their fronts.
- Colour: one flow is not one colour. Black glass, grey, rust and dust follow the weather of the place, the filled basins, and the tone of older sheets up to 320 km long that show through. Youth makes a flow somewhat darker, and dust gathers in the hollows between lobes. One colour for each age was tried: four judges found it worse in all 24 pictures from 3,000 km and farther.
- Sulphur frost gathers near vents that breathe, and on high old ground, where it is cold.

The air of Vesper is solved in cells of longitude and latitude, which shrink to slivers at the poles. `game/scene/render/poles.hpp` evens out each new state once, before the first tile of a picture, over the width of a cell at the equator, and spreads the heat of the volcanic sheet to neighbouring cells. Without it a star stands on the poles and squares glow on the night side. Vents still read their own cell. Within 1,500 km of the pole the clouds keep some rays.



- `vesper_flows`: the lava flows, see above.
- `vesper_map`: the whole planet as the game's map of Vesper (PERI_VESPER). The game adds the map to 17 bands of noise and lets the map turn them down,
  to 0.185 at the least. The band 15 km wide alone is 1,020 m high (root mean square, 40,000 points); our whole planet has 98 of 100 places within 1,630 m.
  So the tool works out the wide bands at each cell and takes them off the map height. 2048 cells across (as the live file) hold bands down to 37 km, 8192 cells down to 15 km.
  Finer bands stay, at 0.185: close to the ground their winding cliffs can still be seen.
- `lava_squares`: squares of refined flows, put into PERI_RANGES (shape) and PERI_VOLCANO (age, heat, sulphur). A square holds our land minus all that the game draws there, so inside it no noise wider than two cells is left.
- Places keep their ground. With 2048 cells the old cells are copied, and the ground within 34 km of four places is the same bit for bit (363,176 points each).

## What makes each of the 24 distances

| Distance | What you see | Why |
| --- | --- | --- |
| 30 cm | bubbles, glass skin, crystals, threads of glass | gas leaving, time to cool |
| 67 cm | ropes on smooth lava, spines on rubble | skin folded by the flow below; torn skin |
| 1.5 m | cracks between columns, ash in hollows | shrinking; settling and wind |
| 3.3 m | toes and small lobes | skin holds until pressure breaks it |
| 7.4 m | plates, pressure ridges, squeeze-ups | crust of days pushed by the flow |
| 16 m | edge of a flow as a step; skylights | strength / (density · g · slope); roof falls |
| 37 m | banks on both sides of a channel | edges stop first |
| 82 m | swollen sheets with sunken pits | crust lifted by lava under it |
| 180 m | channels, tubes with a low ridge above | flow gathers where it is hottest |
| 405 m | cones, lines of vents | fountains along a dyke |
| 900 m | fronts and arms of one flow | front cools, lava breaks out behind it |
| 2 km | several flows of different age and darkness | each fills the low ground the last one left |
| 4.5 km | pit craters, caldera walls with cut layers | roof of the magma store fell |
| 10 km | caldera floor, lava lake, sulphur ring | store drained and refilled; gas |
| 22 km | fans of flows from one rift zone | dykes line up |
| 50 km | whole flank, ash field on one side | slope = pressure loss in dykes; wind |
| 110 km | a shield with its rift zones and moat | sinking under its weight |
| 245 km | neighbouring shields that dam each other's flows | rising magma is shared between them |
| 550 km | plains of long flows between shields; gas plains | thin lava runs far on flat ground |
| 1,200 km | provinces: active black, quiet grey and white | hot currents below move and die |
| 2,700 km | raised blocks and basins | squeezed crust |
| 6,000 km | belts of volcanoes, frost on high cold ground | currents in the mantle; sunlight and height |
| 13,500 km | dark plains, yellow haze, glowing points at night | everything above |
| 30,000 km | disc with bright cloud and dark land | everything above |

## Lava lakes

Drawn from the live ground itself, no map: [`lakes.hpp`](../../game/scene/render/lakes.hpp) for the form, [`lake-crust.hpp`](../../game/scene/render/lake-crust.hpp) for the look. The feet stand on the same rule through `land.node`.

- Where a strong vent's store has drained, its roof falls in: a pit of a few joined collapses. About one vent in six. Many small ones, 60 to 180 m wide; about 11,600 great ones, 0.7 to 2.2 km wide.
- Melt fills the pit up to a level below the lowest point of its rim and stands flat.
- Walls cut through old flows that lie one on the other, none as thick as the next, and break along two sets of upright joints. Two benches show where the melt stood before, and a dark glaze its last high mark.
- Crust forms where melt wells up on one side, drifts across as plates that grow colder and larger, and sinks at the other side. Gas breaks through there.
- Lava streams end at a pit; no loose rock lies in one, and no small vent stands in one. Its own vent gives only thin gas.

## Smoke over a mouth (Vesper and Pelagos)

- Hot gas and ash rise, take in air and bend with the wind, until the air around is as light. There the ash spreads: radius³ = first radius³ + 3 λ N Q t² / 2π (Q what the column brings, N how firmly the air is layered, λ = 0.2).
- From there it goes with the wind, for 12 times as long as it needed to rise. It is drawn in pieces; pieces twice as long take over once one has spread as wide as the wind carries it before the next.
- Fine grains stay up, coarse ones sink out in a veil. Grains also clump: after time t, 1 / (1 + (t / 1.4 T)^1.5) of the ash is left, with T the time of the rise.
- Whirls press the smoke into round heads with softly filled folds between them. Each size of whirl lies its own way and is carried by the next larger one; the smallest fray the edge. Inside a head the smoke is well mixed and thins out only near its edge. Old thin smoke loses its heads and hangs in wisps.
- The melt lights the smoke from below. Light falls with the square of the distance, and the ash between takes yellow before red.

## How it is checked

- `make lava-check` pours the same lava on slopes turned to six angles. It must run straight down (at most 2.8° off), equally far (within 2%, with cells of 125 m or 250 m), and no lava may get lost (under 0.01%).
- Against real shields shaded the same way at the same cell size: Mauna Loa, the Galápagos, Etna, Holuhraun and Skjaldbreiður (Copernicus elevation, 30 m). With cells of 250 m, directions of the fine texture against the grid are 0.90 to 1.15 of the mean, on the Galápagos 0.92 to 1.13. Roughness at 750 m is 4.8 m, on the Galápagos 8.2 m. Ours was made with gravity 18 and is to be measured again.
- For the large scale: by eye against Venus and Io. Nothing measured yet.

## What is simulated now

[`lava.cpp`](../simulate/lava.cpp) grows several volcanoes together on 160 km of ground that starts flat within half a metre: first in cells of 1 km, then each finer layer of lava in cells half as wide. Run it with `make volcano`, then `build/volcano <folder> 160000 1000 3000 2500 1200`: 2,100 eruptions in 16 seconds.

The whole planet: `build/vesper <data> 3`, cells of 11 km, 8 minutes on 16 cores. No lava is lost: less than 0.0001 of it runs too far. Refining takes 65 to 160 ms for a tile on one core.

Still missing: ash, frost, rain, gas plains, valleys on old volcanoes. Sulphur is only the time since the last eruption. The whole planet and the volcano region are not joined: near a volcano, refined flows come from the rule, not from its own vents.
