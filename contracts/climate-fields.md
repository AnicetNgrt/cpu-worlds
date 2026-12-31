# Weather and climate: the files on the hub

Owner: planets, climate. Folder `gulf` on the hub. Cells run face, row, column as in [`planet-state.md`](planet-state.md). `.f32` is one 4-byte float for each cell, `.zst` is packed with zstd.

| File | What it holds |
| --- | --- |
| `worlds/pelagos/3/<name>.f32`, 7.7 km, from the world machine, on the new ground | `warmth` K, mean of the year at the ground, over sea that of the water; `warmth_swing` K, half of summer minus winter; `rain` mm/year with snow; `sunlight` W/m2 at the ground; `frozen_days` a year; `wind_e`, `wind_n` m/s, usual strong wind 10 m up, to the east and north; `wind_turn` 0 steady to 1 from everywhere |
| the same with `_1` to `_12` | each month, 1 is January of a northern winter, `rain_` as a yearly rate: `warmth_` K, `rain_` mm/year, `wind_e_`, `wind_n_` m/s mean wind, `wind_square_` m2/s2 for waves and sand, `air_2500_`, `air_5000_` K at 2.5 and 5 km |
| `planet/3/<name>.f32`, 7.7 km | the same for the ground of today's game, without months; also `thirst` mm/year that the sun could lift: rain / thirst under 0.2 is dry land, under 0.05 desert (UNEP); `rain_swing` -1 all rain in winter to 1 all in summer |
| `planet-new-coast/snow-months-15km.u8.zst` | share of ground under snow in each month, see the `.txt` beside it |
| `planet-new-coast/weather-decks-<second>.u8.zst`, 15 km | one moment of weather, 17 bytes for each cell: cover, base, top and thickness of the clouds under and over 5 km, winds at the base, at the top and high up, rain, lid, height of snow. Units and reader: [`decks.py`](../planets/live/decks.py) |
| `<second>.air`, 98 km, 8 layers | the same moment as the game reads it: drops, ice, rain, snow. Writer: [`weather.cpp`](../planets/live/weather.cpp) |

A step from file to file is 56 minutes of air, 84 s of play. Near the ground and from space take the same `<second>`. The newest moment is 977444. As long as the globe from space stands still at one moment, the game's weather folder holds only the `.air` of that second: the feed then shows it all the time, and both skies are one. Finer than 7.7 km, rain and warmth come from the law [`local_climate.cpp`](../planets/simulate/local_climate.cpp); no smooth map of 7.7 km may be stretched over ranges.
