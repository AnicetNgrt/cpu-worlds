# Cinder

A moon of rock with no air and no water. Only impacts, old lava and gravity shape it. Numbers marked "chosen" are ours. Everything else follows from them. Code: `simulate/impacts.hpp` (the laws), `simulate/impacts.cpp` (the history), `refine/craters.hpp` (small sizes on demand).

## The moon

| | Value | Why |
| --- | --- | --- |
| Radius | 1,420 km | chosen, from the previous game |
| Mean density | 6,800 kg/m³ | from gravity and radius: mostly an iron core, under a thin shell of rock. An early impact threw the rest of the rock away, as on Mercury |
| Gravity | 2.716 m/s² | the live game; 1.68 of our Moon |
| Mass | 8.2 × 10²² kg | gravity · radius² / G |
| Escape speed | 2.78 km/s | √(2 g R). That is under 5 times the speed of nitrogen at 390 K, so air is lost with time, and there is none |
| Day, noon to noon | 5.49 hours | the live game. It always shows Pelagos the same side |
| Tilt | 41° | the live game: the axis of Pelagos. The poles see the sun for half of every year, so no crater stays dark for ever |
| Sunlight | 1,400 W/m² | same distance from the suns as Pelagos |
| Ground temperature | 384 K at noon, near 150 K before dawn, because the night lasts under 3 hours | (sunlight × 0.88 / σ)^¼ at noon; dust holds almost no heat |
| Crust | anorthosite, 2,750 kg/m³, 40 km | light crystals floated up in the first melted shell |
| Mantle | peridotite, 3,350 kg/m³ | the rest of that melt |
| Lava | basalt, 2,950 kg/m³ | mantle melted by radioactive heat, between 3.9 and 2.8 thousand million years ago |
| Age of the hard crust | 4.2 thousand million years | chosen. Older craters are lost |

No air means: no wind, no dunes, no rivers, no haze, a black sky, and shadows lit only by nearby ground and by Pelagos. Dust thrown up by impacts flies on clean arcs and never drifts.

## Time is counted in impacts

The number of craters over 1 km made per km² since time T (thousand million years ago), from dated Apollo samples (Neukum, Ivanov and Hartmann 2001):

`u(T) = 5.44e-14 · (exp(6.93 T) − 1) + 8.38e-4 · T`

Craters form evenly in `u`, so `u` is the clock of the whole simulation. u = 0.00084 for 1 thousand million years, 0.0026 for 3, 0.063 for 4, 0.24 for 4.2.

## Sizes

The Neukum production function: log₁₀ N(>D) is a polynomial of degree 11 in log₁₀ D (km), valid from 10 m to 300 km. We continue it with its slope at both ends. Cinder has more gravity than our Moon, so the same rock makes a crater (1.62 / 2.716)^0.22 = 0.89 times as wide (Holsapple 1993, gravity regime).

Chance chooses only when, where, how big, at which angle and how fast. `impact()` makes the list for any place and size range from the place alone, so every machine gets the same craters.

## Shape of a fresh crater

With De = D × 2.716 / 1.62, the lunar size that behaves alike (collapse starts when weight beats strength, so sizes scale with 1/g). Kilometres.

| | Formula | Source |
| --- | --- | --- |
| Depth / width | 0.196, and 1.044 · De^−0.699 when that is less (from D = 6.5 km) | Pike 1977 |
| Rim height / width | 0.036, and 0.236 · De^−0.601 when that is less | Pike 1977 |
| Flat floor / width | 0.187 · De^0.249, at most 0.75 | Pike 1977 |
| Central peak height | 0.032 · De^0.9, from D = 12 km | Hale and Grieve 1982 |
| Peak ring width | 0.14 · De^1.21, from D = 120 km | Baker and others 2011 |
| Blanket outside | rim height × (r/R)^−p. p is solved so that what was dug out equals what lies outside, about 3 to 4 | McGetchin 1973 gives 3 |
| Terraces | from 7 km the wall slides down in 18 to 34 slices, some 3 to 5 above each other, each at its own place, width and height, with a level top. Over 100 km there are no slices but mountains of broken crust along the rim | seen on SLDEM2015: Aristarchus, Jackson, Petavius |
| Outline | the rim breaks away in bites, which leaves corners | same |
| Falls at a low angle | below 15°, one in 15, the hole is longer along the fall, twice as long as wide at 5° | Bottke and others 2000 |
| Lumps and streaks | the blanket lands in clumps: round near the rim, long further out, 30 to 60 jets, a few of them wide, reach 12 radii. Larger impacts break rock into relatively smaller pieces | Oberbeck 1975, Singer 2020 |

## Wear

Every small impact pushes dust downhill a little. Many of them act like slow diffusion (Soderblom 1970). A crater of width D' moves ground in proportion to D'⁴, and only craters smaller than D wear D evenly. So

`k(D) = C · ∫₀ᴰ D'⁴ dN(D')`, and a crater of radius R with age u is worn by `s = k(D) · u / R²`.

C is set by one measurement: 5.5 m² per million years for craters near 1 km on our maria over 3 thousand million years (Fassett and Thomson 2014). It gives k from 0.02 m²/My at 1 m to 1 at 100 m and 30 at 10 km.

Two limits, found by looking at old craters beside ours: only craters narrower than a shape wear it evenly, and solid rock wears four times slower than dust (chosen: old rims on the Moon are round over about 1 km, ours were over 2.5 km).

**Check of the wear in dust, nothing tuned:** a bowl is gone (depth under 2% of width) at s = 0.72. Counting craters not yet gone gives 1.04 to 1.10 times the number seen on our Moon where the ground is full of craters, 0.079 · D^−2 per m² (Trask 1966), for all sizes from 1 to 30 m. Young ground fills up to a size that grows with its age: 100 to 200 m on lava of 3.5 thousand million years.

A cell of the map is an average. Averaging over a cell of size c equals wear by c²/24, so the same formula also draws craters smaller than two cells correctly.

And a crater that dug through the dust into rock keeps its shape longer: `hold(D)` of the wear gets into its walls, all of it below 30 m, 0.4 from 200 m on (chosen, by the slopes of the Moon below 1 km).

## The first crust

It was not even. Pelagos kept one side warmer while it froze, so there the crust is some 10 km thinner. Floating on the mantle that side lies 1.9 km lower, and slow currents below left swells of some hundred metres. Our Moon has the same: 1.9 km between the middle of its shape and of its mass. This decides where lava comes up.

## Overlap

Large craters (over 4 km) are simulated one by one, oldest first: each digs out what stood there and lays its blanket on its neighbours. Landing debris makes a layer as thick as the blanket run downhill until it lies at 1 degree, so floors of older craters fill up flat and high ground keeps its edges. Lava rises where an impact broke the crust: 250 km wide on middle ground, half as wide for every 1,000 m the first crust lies lower, because there it is thinner. It stands at one level for the whole moon and runs into all lower ground it can reach. On the low side it joins basins to wide plains with ragged shores, 16% of the moon in all (our Moon 17%). On the high side it hardly comes out. It came 3.8, 3.5 and 3.1 thousand million years ago (chosen).

Smaller craters are made on demand, also oldest first. Each one wipes out the smaller detail under it and then adds its own shape. The result depends only on the place, so all levels agree.

## Dust, blocks, thrown rock

- Small impacts turned the top into dust: 5 m deep on lava of 3.5 thousand million years, 16 m in the highlands (McKay 1991 gives 4 to 5 and 10 to 14). Middle grain 0.06 mm.
- A crater deeper than the dust reaches rock and throws blocks out, 0.25 to 16 m wide. Half of them are gone after 60 million years, nearly all after 300 (Basilevsky and others 2013: 40 to 80, and 150 to 300). The largest is 0.25 · D^⅔ m (Moore 1971, from memory, not checked).
- Fresh ground is bright and darkens by e in 500 million years (chosen, so that rays are gone after about a thousand million: Copernicus is 800 million years old and still has them). Rays reach 12 radii. Clean and old dust mix by lightness, not by age. In the live game a small crater loses its light dust as soon as its rim is worn.
- Seen with the sun behind the eye the dust is brightest, because grains hide their own shadows: up to 2.8 times (Sato and others 2014 measured 1.6 to 2.2 for the extra part; ours is 1.8).
- Lava and highland dust mix over the edge of a plain, within about 4 km (Li and Mustard 2000).
- Craters under 500 m in the live game: most were dug by thrown rock at a slant, so they are 0.4 to 1 times as deep and up to a third longer than wide. In loose dust over firm ground the floor is flat (Quaide and Oberbeck 1968).
- Rock thrown from a crater over 16 km wide digs about 2,800 craters of its own, in clusters 1.7 to 7 radii away. The largest are 5% as wide as the first one (Singer and others 2020: 4 to 6%). 58,000 of them are over 4 km wide, from basins, and are part of the history.

## Checked against our Moon

Measured on the map made with gravity 1.31. To be measured again on the next one.

Middle slope between two points. Near: 6 highland and 6 lava places picked by chance, one tile of each level; the Moon from Rosenburg 2011. Far: 60 highland windows of the whole-moon map, and 48 far-side windows of SLDEM2015.

| | 17 m | 545 m | 2.2 km | 8.7 km | 35 km |
| --- | --- | --- | --- | --- | --- |
| Cinder, highlands | 8.8° | 3.7° | 3.5° | 3.0° | 1.8° |
| Moon, highlands | 7.5° | 4.4 to 4.8° | 3.7 to 4.1° | 2.7 to 3.1° | 1.4 to 1.8° |
| Cinder, lava | 1.3° | 0.4° | | | |
| Moon, lava | 2.0° | | | | |

Depth to width, measured in the finished ground for 19 craters younger than 700 million years: 0.18 to 0.20 up to 14 km wide (Pike 0.196), 0.12 to 0.14 near 30 to 40 km (Pike 0.094 to 0.115, ours too deep), 0.046 to 0.086 from 63 to 113 km (Pike 0.044 to 0.067).

Still wrong, by `laws.py` at 2.2 km cells: hollows 0.05 to 0.064 of their width deep (Moon 0.009 to 0.039), too few small ones (exponent -1.42 to -1.55, Moon -1.65 to -1.89), steepest slopes 0.44 to 0.45 (Moon 0.29 to 0.38). Old craters near basins still look too soft.

One tile of 272 × 272 takes 17 to 19 ms on one core.

Still missing: wrinkles and cracks in the lava, pools of melt, cracked floors.

## What each of the 24 distances shows

| From | You see | Made by |
| --- | --- | --- |
| 30,000 to 6,000 km | grey disc, dark plains, bright young craters | basins, lava in the lowest ground, rays of fresh rock |
| 2,700 and 1,200 km | basin rings, chains of large craters | the first 400 million years of impacts, ring collapse |
| 550 and 245 km | craters with terraces, peaks and flat floors; ghosts under lava | collapse under gravity; flooding |
| 110 to 22 km | bowls overlapping by age; soft old rims, sharp young ones | production function and wear |
| 10 to 2 km | sharp bowls, ground full of worn hollows | craters of 50 m to 1 km near balance with wear |
| 900 to 180 m | gentle hollows everywhere, a few fresh ones with blocks | balance between new and worn craters |
| 82 to 16 m | hollows of 1 to 10 m, rocks around fresh craters | the same balance; rock dug up from under the dust layer |
| 7.4 to 1.5 m | small pits, single rocks half buried in dust | craters under 1 m, rocks worn by small impacts |
| 67 and 30 cm | grains, clods, tiny pits | dust with a middle grain of 0.06 mm that sticks because it is sharp; drawn by the materials |

## Sources

- Neukum, Ivanov, Hartmann 2001, Cratering records in the inner solar system. Space Science Reviews 96. Coefficients checked against [Craterstats](https://github.com/ggmichael/craterstats).
- Pike 1977, Size dependence in the shape of fresh impact craters on the Moon.
- Holsapple 1993, The scaling of impact processes in planetary sciences. Melosh 1989, Impact cratering.
- Fassett and Thomson 2014, [Crater degradation on the lunar maria](https://ui.adsabs.harvard.edu/abs/2014JGRE..119.2255F). Minton and others 2019, [The equilibrium size-frequency distribution of small craters](https://arxiv.org/abs/1902.07746).
- Baker and others 2011, [The transition from complex crater to peak-ring basin on the Moon](https://ui.adsabs.harvard.edu/abs/2011Icar..214..377B).
- Singer, Jolliff and McKinnon 2020, [Lunar secondary craters and estimated ejecta block sizes](https://arxiv.org/abs/2008.10132).
- Basilevsky, Head, Horz and Ramsley 2013, [Survival times of meter-sized rock boulders on the surface of the Moon](https://ui.adsabs.harvard.edu/abs/2013P%26SS...89..118B). McKay and others 1991, The lunar regolith, in Lunar Sourcebook.
- Sato and others 2014, Resolved Hapke parameter maps of the Moon. Li and Mustard 2000, Compositional gradients across mare-highland contacts. Quaide and Oberbeck 1968, Thickness determinations of the lunar surface layer from lunar impact craters.
- SLDEM2015: Barker and others 2016, a map of the Moon from LOLA and Kaguya.
- Rosenburg and others 2011, Global surface slopes and roughness of the Moon: middle slope over 17 m is 7.5° in highlands and 2.0° in maria.
