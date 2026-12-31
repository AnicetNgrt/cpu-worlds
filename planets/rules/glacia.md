# Glacia

An ocean under a moving shell of ice, with a few rock islands that stand in its way. Numbers marked "chosen" are ours. Everything else follows from them.

## The planet

| | Value | Why |
| --- | --- | --- |
| Radius | 11,000 km | chosen, from the previous game |
| Mean density | 3,600 kg/m³ | chosen: like Vesper, rock without an iron core, with much water locked in it. At 1,900 it would be nearly all water (Zeng 2016), its ocean over 100 km deep, and no rock could reach the light |
| Gravity | 11.1 m/s² | 4/3 · π · G · density · radius |
| Mass | 2.0 × 10²⁵ kg | 3.4 Earths |
| Day, tilt | 15.1 hours, 4° | the live game. Almost no seasons: the poles are the coldest places all year |
| Year | 386 Earth days | the live game: the five worlds travel round the suns together, so that players can fly between them |
| Sunlight | 378 W/m² | chosen, 27% of Pelagos: the warmth of each world is a given fact |
| Reflected | 55% | snow and blue ice together |
| Without air | 166 K | (378 × 0.45 / 4 / σ)^¼ |
| Air | 3 × 10⁴ Pa, nitrogen with 3% carbon dioxide and some methane | chosen. Warms the ground by 26 K |
| Mean warmth | 192 K. 204 K at the equator, 172 K at the poles, 10 K colder for each km up | dry air: gravity / heat capacity. Too little vapour to change it |
| Density of the air | 0.54 kg/m³, 5 km for a factor e | 44% of the Earth's molecules at the ground, a quarter of them over it |
| Light in the air | 1% of red, 3% of green, 7% of blue is scattered on the way straight down. Fine ice dust that the wind lifts takes 8% more in the lowest 2.5 km. Its crystals turn light only a little (mean cosine 0.85), so it is white round the sun and leaves the rest of the sky alone; no ozone | the sky is dark blue overhead and bright at the horizon, and from space the ground keeps its colours. `live/air.cpp` works it out from these facts |
| Ocean | 9 km deep on average, 3% salt | chosen. Freezes at 262 K under the shell |
| Moon | Rime, 4 × 10²³ kg, 3,100 km in radius, 46,400 km away | chosen. Its month is one day of Glacia: both always show each other the same side. 15 times as wide in the sky as our Moon |
| Its orbit | eccentricity 0.01, kept up by a small outer moon in step 1:2 | chosen, like Io, Europa and Ganymede |
| Age | 4.0 thousand million years | chosen |

## History

1. It formed far out, where ice is solid, and kept its water.
2. The star was 25% dimmer. Glacia froze over within its first hundred million years and never thawed.
3. Rime moved out until month and day were equal. Since then the bulge under Rime stands still and only breathes.
4. Hot spots under the rock floor built volcanoes. Most drown in the ocean. About a thousand reach the shell, and some twenty break through it.
5. Radioactive heat fades, so the shell thickens by about 1 m in a million years and stays under tension. Cracks heal and open again.

## The shell

| What | Rule | Result | Source |
| --- | --- | --- | --- |
| Heat from the rock | 3 × 10⁻¹² W/kg (chosen, half of Earth's) | 28 mW/m² | |
| Heat of the tide | stretching, squared, × stiffness × rate, in the warm lower half where the ice relaxes about once a day | 10 mW/m² on average, 4 under Rime, 16 at the poles | Tobie and others 2003; Ojakangas and Stevenson 1989 |
| Thickness | 567 / heat × ln(262 K / surface). Cold ice carries heat better | 4.5 km on average, thinnest at the equator, a few hundred metres over hot vents | Klinger 1980 |
| Height above the water | 11.5% of the thickness | 520 m on average. 100 m of relief needs 870 m of thickness | floating |
| Turning over | Rayleigh number = density · g · 1.6 × 10⁻⁴ · 70 K · thickness³ / (1.3 × 10⁻⁶ · viscosity) | passes 10⁶ only where the shell is thicker than 7 km. It is nowhere that thick, so no warm columns rise | Solomatov 1995 |
| Snow and loss | vapour over ice × wind. 0.3 Pa at 204 K, 0.001 Pa at 172 K | the tropics lose 2 to 6 mm a year, high latitudes gain 1 to 3 mm. Low warm vents lose up to 13 | Warren and others 2002 on sea glaciers |
| Flow | the shell spreads from where it gains toward where it loses | 1 to 2 m a year toward the equator, up to 8 where rock is in the way | Goodman and Pierrehumbert 2003 |
| Refreezing | what the tropics lose at the top freezes on at the bottom | after a million years the ice at the surface is sea ice: clear, blue, with salt | same |

## Cracks

The numbers of the tide below were worked out for a day of 19 hours. With 15.1 hours Rime stands nearer and the tide is 1.6 times stronger; the next run brings the new ones.

Tension comes from three causes, and they work together: the thickening shell (steady, the same in all directions), the flow (steady, strongest where the ice fans out or passes an island) and the daily tide (55 m high, 70 kPa, turning through the day).

| Form | How it grows | Size | Source |
| --- | --- | --- | --- |
| Crack | opens where tension passes the strength of the ice, runs square to the tension, stops where it falls off or where it meets an open crack. It relieves its sides for about its own depth × 3 | 0.1 to 1 km deep, 100 to 3,000 km long | Greenberg and others 1998 |
| Arc | the tide turns while the crack runs, at about 4 km an hour, so it bends in arcs of one day | 75 km | Hoppa and others 1999 |
| Double ridge | the tide works the crack every day. Water comes up, freezes and is pressed out on both sides | grows for some 10,000 years to 150 m high and 2 km wide. The weight bends the shell down 4 km away | Johnston and Montesi 2014 |
| Brine | the tide opens and shuts the crack each day and pumps salt water up its sides. A crack of 3,500 km gives way most and works for 140,000 years, a short one for 20,000. Then frost and snow cover the stain | two dark stripes up to 5 km wide, one on each side of the ridges | after Europa's dark lines: Greenberg and others 1998 |
| Band | the flow keeps pulling, and new smooth ice fills the gap | 2 to 30 km wide, with fine grooves along it | Prockter and others 2002 |
| Shifted lines | one side slides when the tide opens the crack | older lines are cut and moved by km | Tufts and others 1999 |
| Chaos | warm columns or a hot floor melt a lens inside the shell. The lid breaks into plates that drift, tilt and freeze in | 10 to 300 km across, plates 1 to 20 km, rubble between them, 100 to 200 m of relief | Schmidt and others 2011 |
| Crevasse | tension over 1 bar at the surface. Depth 2 · tension / (density · g) | 20 to 120 m deep, thickest round the islands | Nye 1955 |

## Rock islands and grounded ice

The ice cannot push through rock. Upstream it is squeezed and thrown up in ridges, at the sides it shears and breaks, and downstream it pulls apart and leaves a wake of open water that freezes to thin, flat, dark ice, tens of km long. Stones fall on the ice from the cliffs and travel in lines for hundreds of km. Where the floor is less than about 4 km deep the shell rests on it, drags, and flows slower than its surroundings. Its foot holds 1 bar, so its top rises as the root of the way to open water: 1 km after 50 km.

## Surface

- **Snow** at high latitudes, a few hundred metres of it, packed by wind to 400 kg/m³. Air is thin, so it takes 11 m/s to move a grain. The wind cuts it into ridges 0.1 to 1 m high that point into the wind, and polishes it to glaze where it only loses.
- The wind sweeps every slope that faces it down to blue ice and drops the snow behind the crest, so ridges have a blue and a white side.
- **Blue ice** in the tropics and downwind of every obstacle, where more leaves than falls. Bubbles have been squeezed out at depth. The sun and the wind eat shallow scallops into it, 5 to 30 cm wide.
- **Salt and stones** stay when the ice leaves: a thin brown and pale crust that thickens toward the equator, with every meteorite of a million years on top.
- **Refrozen water** is glassy and dark: in fresh cracks, in wakes, between the plates of chaos.

## What each distance shows

Width of the picture and size of a pixel: as in [pelagos.md](pelagos.md).

| Distance | What you see, and why |
| --- | --- |
| 30 cm | crystals of old ice as large as a thumb, bubbles, brine threads; or packed snow grains rounded by the wind |
| 67 cm | hair cracks from cold nights, frost flowers on fresh ice, single stones sunk in their own melt |
| 1.5 m | scallops in blue ice, glaze on snow |
| 3.3 m | wind ridges in snow, steps where layers of snow end |
| 7.4 m | wind ridges in rows, stones left by the loss of ice |
| 16 m | edge of a crevasse, layers of years in its wall |
| 37 m | fields of wind ridges, tails of snow behind blocks |
| 82 m | crevasses in rows, square to the pull |
| 180 m | blocks along a ridge, rubble at its foot |
| 405 m | a ridge from crest to foot, its crack in the middle |
| 900 m | both crests of a double ridge, old ridges cut by young ones |
| 2 km | grooves of a band, plates in chaos with their old ridges still on them |
| 4.5 km | the trough that the ridge's weight makes, wakes behind small islands |
| 10 km | a plate field, a rock island with its pressure ridges and its wake |
| 22 km | crossing ridges of several ages, shifted along younger ones |
| 50 km | bands, domes over warm columns |
| 110 km | arcs of cracks, one for each day they grew |
| 245 km | chaos regions, streams of ice between islands, lines of stones |
| 550 km | sets of cracks from one time, all square to the tension of that time |
| 1,200 km | flow turning round a chain of islands, grounded ice |
| 2,700 km | edge between white snow and blue ice |
| 6,000 km | long cracks round the point under Rime, chains of islands over hot spots |
| 13,500 km | pale poles, blue and brown tropics |
| 30,000 km | a pale world with a darker belt and fine lines |

## Simulated

`make build/glacia`, then `glacia <data> <level>`. Every level has the same volcanoes. Cracks grow on level 2 cells and are drawn on finer ones, so from level 2 on they are nearly the same. Level 3 (8.4 km cells, 25 million) takes 4 to 5 minutes and 9 GB on a busy VM with 16 cores.

- **Order:** floor (900 million years of hot columns under a turning crust), then air, shell and flow three times in turn, then cracks (20 times 5,000 years while the shell slips under the bulge), then the surface.
- **Solver:** on a smooth field with a known answer the mean error is 0.03% at levels 1 and 2, with nothing to see at the cube edges.
- **Balance:** snow and loss cancel to under 0.001 mm a year over the planet.
- **Cracks:** 287,000, together 58 million km, the longest 7,200 km. In 2% of the cells the flow has pulled a band wider than 3 km open.
- **Not simulated yet:** single plates in chaos, lines shifted along younger ones, wear of the rock islands by ice, wind-cut snow. Ground finer than the cells only gets smoothed.

## In the live game

- `live/glacia_lines.cpp` turns the cracks into PERI_GLACIA_LINES. The planet is unfolded into 2048 x 2048 cells of 17 km. Each cell keeps its two longest lines: where a line comes in and leaves, how wide, how dirty and how high it is. A line leaves one cell where it enters the next, so it stays whole and sharp at every distance.
- `game/scene/render/lineae.hpp` draws them: brine 4 km to both sides, two ridges and a trough between them.
- `live/glacia_map.cpp` turns the shell into PERI_GLACIA_LAND: its height, how much its flow presses it together, how much of it hot water broke, and what lies on it. The gateway runs the picture's own C++ (`game/land/land-node.cpp`), so feet stand on what players see.
- `game/scene/render/glacia.hpp` adds what is finer than the cells of 8 km: two ridges along each crack, ridges 0.2 to 6 km apart and up to some 300 m high, highest where the shell loses more than 4 parts in ten million of its length a year, and about half as high elsewhere, where they are left from cracks of earlier ages, blocks of three sizes where hot water broke the shell, swells where water froze on unevenly from below.
- `game/scene/render/glacial.hpp` lays the snow by depth: what falls, less what the dry air takes, less what cliffs, crests and working cracks shed. The wind strips it in patches down to blue ice.
- **Cold nights:** the skin of the ice shrinks until it tears, some 10, 40 and 170 m apart. Water rises in the tears and freezes clear, so they are dark blue lines.
- Round each of the 301 places, the three towns among them, the older ground stays, to the last bit. The new one takes over 30 km further out. Under the three towns lies the ground that they were built on: `live/town_ground.mjs` measures it in both versions and stores the difference (PERI_GLACIA_TOWNS).
