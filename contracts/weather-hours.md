# Weather that stands still, and weather that goes on

Clouds from space, near clouds, their shade, rain, snow and haze show the same weather at the same second, from the same files. First as one fixed moment. Later the hours follow each other.

**Words.** An hour here is one step of the weather of Pelagos: 56 minutes of air, 84 seconds of play, because 40 seconds of air pass in one of play. A day of air is 26 steps, so 26 files and 36 minutes of play. A real day of play is 1,029 steps.

## The fixed set

| World | Second | Files |
| --- | --- | --- |
| Pelagos | 982988 | the globe of clouds from space: `<name>-shapes.bin` and `<name>-0.air` to `-5.air` ([`ready-tiles.md`](ready-tiles.md)); the near clouds and rain of the same second ([`climate-fields.md`](climate-fields.md)) |
| Vesper, Glacia | one moment each | the same files |

- Each file stands in [`game/data.json`](../game/data.json) with its size and SHA-256, and the first 16 digits of the sum are in its name. So a version always draws the same sky, and a file never changes. Another moment is another file and another version.
- One moment for each world, for all flights of the benchmark. It is part of the version, so nothing is fetched on the way.
- **One switch when the program starts: only this set.** With it no hour is asked for, and if a file of the set is missing or has another sum, the program ends and says its name. The benchmark flies with it. Without it, for players, the hours below come on top as soon as they are there. Name of the switch: Engine's choice.

## The hours (not in the game yet)

They wait until the road that carries the state of the world has run quietly for 24 hours. They travel on it, there is no road of their own.

| Rule | |
| --- | --- |
| Name | `<world>-<second>.hour`, the second of the game's clock at which it is true. Beside it stands its SHA-256 |
| Due | on every drawing VM 10 minutes of play before its second. Made at least 36 minutes ahead |
| Size | at most 10 MB for each step and drawing VM |
| Memory | two hours of the world one looks at, under 200 MB together |
| Same bytes for all | clouds from space, near clouds, shade, rain, snow and haze read this one file, and carry it by the motion that stands in it |
| Between two hours | the weather is carried by the motion measured between them, then mixed by the share of the time that has passed. The time is that of the picture |
| Taken into use | between two pictures, when it is whole and its sum is right. A file in use is never written to |
| It is late | the last hour stays, and its clouds drift on. When the next one comes, its share grows from 0 over one whole step, so nothing jumps |
| It never comes | the same. After a restart without any hour, the fixed set |

**The maker is a service on one background VM.** It takes each new `.decks` of [`weather.cpp`](../planets/live/weather.cpp) and writes the next hour. It never writes over an hour that exists. After a restart it goes on from the last whole one. It says so when it is less than 36 minutes ahead, and again when less than 10.

**Where it stands.** A first form is drawn without a jump by a test viewer, not on `main`: the same second from two files in a row differs by 0.9 of 255. The weather does not simply go with the wind: on Pelagos it follows 61 % of the low wind and 37 % of the high one, and storms over hot ground on Vesper stand still. So the motion is measured, region by region. That form is too large for this page:

| | Now | Goal |
| --- | --- | --- |
| On the road, for each step | 103 MB | 10 MB |
| In memory, two hours in one file | 230 MB | 200 MB |

**The way there**, measured by packing one hour of Pelagos: the weather alone, without the air made from it, takes 15.7 MB in cells of 15 km, 11.3 MB with values in steps of 160 m and 1.6 % of cover, and 5.9 or 4.3 MB in cells of 30 km. So the weather travels, and each drawing VM makes its air from it. That takes 190 seconds of one core for a step today, far too much, and must fall to a tenth. Not tried yet: how cells of 30 km look, and one step for two or three hours of air with the measured motion between.
