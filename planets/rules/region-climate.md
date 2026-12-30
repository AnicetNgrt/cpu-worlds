# Climate of one square of land

`region_climate <planet run> <level> <folder> <latitude> <longitude> <cell m>` (live/region_climate.cpp). It reads the square's own `ground.f32` and the twelve months of the planet run (`live_climate`, simulate/climate.cpp). Rows run from south to north.

| Step | Rule | From |
|---|---|---|
| Rain | Storm winds from 16 sides. Air full of water climbs, loses what it cannot hold and comes down dry; drops need 2000 s to form and fall, some dry up on the way down. Slow wind goes round a high range: only part of the water it loses falls as rain | Smith and Barstad 2004; Smith and Evans 2007 |
| How much | A storm gives 1.5 mm an hour on flat land; the planet run says how many hours a month has | chosen; the run |
| Warmth | On plains: the ground's own warmth, sea air mixed in over 100 km. Crests stand in the free air, which changes little between seasons: after 700 m above the land around, two thirds of the way | the run's air at 2500 and 5000 m; 100 km and 700 m chosen |
| Wind | Faster on ridges and on slopes that face it, slower in hollows and behind; 25% faster for each km of height | Liston and Elder 2006; the 25% chosen |
| Strong wind | The fastest 2 hours of a hundred. A month's winds are a round cloud about its mean, as wide as in the run, and 2.2 m/s each way for weather smaller than its 490 km | the run; 2.2 chosen |
| Sunlight | The path of the suns the player sees (they climb to 41 degrees), the slope, the shade of the land within 60 km. 35% comes from the whole sky | ephemeris.hpp; 35% chosen |
| Snow all year | Snow falls below 1 C. Each degree above 0 melts 4.5 mm a day, more in the sun | Hock 2003 |
| Dry sand | Sand keeps 40% of the water that loam keeps, as in live/maps.cpp | FAO 56 |

Layers beside those of state/layers.def, all as plain f32 rows: `wind_e`, `wind_n` are the mean of the dry months; `wind_strong_e`, `wind_strong_n` m/s; `wind_snow_e`, `wind_snow_n` the hours over 5 m/s of months 11 to 3, `wind_snow_share` how many of them there are, 0-1; `evaporation` mm that open water would lose in a year; `sand_dryness` 0-1, 1 is bare sand; `snow_left` mm of water that a year adds to old snow; `melt_sun` MJ/m2, direct sun on the slope in months above 0 C; `rain_01` to `rain_12` as mm/year, `wind_e_01` to `wind_n_12`; month 1 is the first after midwinter; `snow_02` mm of water lying as snow at the end of month 2, the coldest.
`live/slope_sun.hpp` gives the sun on any slope finer than the grid.

Not in it: valley winds, cold air lying in hollows, snow carried by wind, and clouds that a range holds.
