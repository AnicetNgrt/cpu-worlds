# The climate on the land of a finer level

`local_climate(Piece&, const Facts&)` (simulate/local_climate.cpp), for every world with air. The planet run (simulate/climate.cpp) knows land and sea some 500 km wide and gives twelve months at level 3. This law brings them onto the heights of level 5 (1.9 km) and finer.
The world runner (world/run.py) runs it, in squares on many machines.

| Step | Rule | From |
|---|---|---|
| Rain | Storm winds from 16 sides. Air full of water climbs, loses what it cannot hold and comes down dry; drops need 2000 s to form and fall, some dry up on the way down. Slow wind goes round a high range: only part of the water it loses falls as rain. Each place weighs the 16 sides by the winds and the rain of its own months | Smith and Barstad 2004; Smith and Evans 2007 |
| How much | A storm gives 1.5 mm an hour on flat land, in air that holds 85% of what it can; half of the water squeezed out over a rise becomes rain. These two make rain as uneven over hills under 800 m as WorldClim shows (`check/uneven_rain.py`); over the highest ranges ours is more even, 1.4 against 1.7 as usual factor. What falls over some 300 km stays what the planet run says, ranges only share it out | chosen; the run |
| Finer than level 5 | The rain of level 5 is read, not worked out again | the hill that makes rain is wider than 2 km |
| Warmth | On plains: the ground's own warmth, sea air mixed in over 100 km, 0.56 of the dry fall of warmth with height (gravity / heat of the air). Crests stand in the free air, which changes little between seasons: after 700 m above the land around, two thirds of the way | the run's air at 2500 and 5000 m; 0.56, 100 km and 700 m chosen |
| Cold air in basins | Land that lies 400 m or more below what stands within 25 km on three sides of four is up to 5 K colder in the months when the sun gives little; nothing where a day of sun is worth 280 W/m2 above the air | Daly and others 2008 for the cause; 5 K, 400 m and 280 W/m2 chosen |
| Wind | Faster on ridges and on slopes that face it, slower in hollows and behind; 25% faster for each km of height | Liston and Elder 2006; the 25% chosen |
| Strong wind | The fastest 2 hours of a hundred. A month's winds are a round cloud about its mean, as wide as in the run, and 2.2 m/s each way for weather smaller than its 490 km | the run; 2.2 chosen |
| Sunlight | The path of the sun through the year, the slope, the shade of the land within 60 km. 35% comes from the whole sky | 35% chosen |
| Snow | Month by month: single days differ by 4 K round the mean of their month, what falls below 1 C is snow, each degree above 0 melts 2.5 mm a day, more in the sun. `snow_left` is what three years of this leave behind. `build/snow_year` gives how much lies on the ground in each month | Hock 2003; 2.5 fits the snow charts of the Earth |
| What runs off | Month by month: the ground takes in rain and melted snow, plants and sun take from its store, the rest runs off, both along Budyko's curve. Frozen ground takes in nothing; where the year is colder than about -3 C only the ground that thaws in summer holds water; plants in cold air give off little | Zhang and others 2008; Stefan; Jarvis 1976; five numbers fitted to the runoff of the Earth |
| Dry sand | Sand keeps 40% of the water that loam keeps, as in live/maps.cpp | FAO 56 |

Units beside those of state/layers.def: `wind_e`, `wind_n` are the mean of the dry months; `wind_strong_e`, `wind_strong_n` m/s; `wind_snow_e`, `wind_snow_n` the hours over 5 m/s of the months with frost, `wind_snow_share` how many of them there are, 0-1; `evaporation` mm that open water would lose in a year; `runs_off` mm a year of rain and snow that reach the rivers; `sand_dryness` 0-1, 1 is bare sand; `snow_left` mm of water that a year leaves behind; `melt_sun` MJ/m2 in the months above 0 C.
`live/slope_sun.hpp` gives the sun on any slope finer than the grid.

Checked by `check/local_climate.py`: places by lot in the climates that lie furthest from each other, beside measured places on Earth alike in latitude, height and distance to the sea. `check/uneven_rain.py`: how much rain differs from hill to hill, on Earth and here. `check/snow_months.py`: with the measured warmth and rain of the Earth the snow rule gives the share of land under snow to 4 points, by month and latitude; autumn snow comes two weeks late.

`check/runs_off.py`: with the measured warmth, rain and sun of the Earth, `runs_off` gives 1.00 of the runoff that GRUN has from gauged rivers, and the share that runs off is right to 0.08 in most climates with more than 250 mm of rain. Beside 670 gauged rivers of the USA that the fit did not see: 1.11 of the water, half of the rivers within a factor of 1.24 (a yearly sum on Budyko's curve: 1.33). In dry land under 500 mm of rain it is weak: twice the water, half of the rivers only within a factor of 3. In cold land with little rain it gives less than measured, partly because rain gauges lose snow to the wind.

Not in it: valley winds, snow carried by wind, clouds that a range holds, and rain that comes from one side in one season and from another in the next.
