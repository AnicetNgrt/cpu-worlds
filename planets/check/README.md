# Check

Judges the land. One path for all: simulated planets, and Earth, the Moon and Mars as measured, in the same tiles, drawn by the same renderer and put through the same laws. Runs on a VM.

| Tool | What it does |
| --- | --- |
| `points.py`, [`points.mjs`](points.mjs) | **The number that counts.** Points chosen by chance on a world, evenly by area, by day, at 8 distances from the globe to 2 m; drawn by the live game's renderer. Then numbered pictures, mixed with photographs, for judges who know nothing, and the share that looks natural. Before landing: `points.py draw WORLD 12 OUT --kind KIND --seed 7` on main and on your version, 2 minutes each |
| `build/draw` | Draws a spot from the 24 distances, straight down and at a slant, in grey and in colour. 1 to 3 s a picture on 16 cores |
| [`live-views.txt`](live-views.txt), `live.py` | The live game: 59 fixed views, the 24 distances, and a comparison of two drawings of the same views with their CPU-seconds |
| `shapes.py` | Bare grey land, ours beside a real range alike in relief, to be judged blind by its shape alone. With the keys of earlier tests it takes the same real places. `shapes.py numbers`: slopes, relief by size, streams, crests, valley floors and grid directions of a height grid beside 48 real places, in 20 s; ends with 1 if ours are outside |
| `grain.py` | Is it a soup of grain? Inside patches of one material: how the contrast is shared out between shapes of 1-3, 3-10, 10-30 and 30-100 pixels, how unevenly the grain lies and how far shapes join into lines. `grain.py flicker`: what else changes when the camera turns a little. The same for photographs. 10 s for 50 pictures |
| `specks.py` | Single specks of land or water, under 4 pixels, in pictures from high up. For every change to a coast, before and after, in the `space-`, `continent-` and `high-` views |
| `edge.py` | Do feet and picture agree where a sheet of new land fades into the old? Finds the edge along 24 lines and compares 20,000 pairs of points in up to 48 squares, in 3 minutes. For every new sheet; ends with 1 above 1 m |
| [`walk/`](walk/README.md) | Goes through all 51 places on foot and by picture: spots of the menu, streets, houses, water, and whether feet and picture agree. Says for each place better, same or worse than the version before. Before every landing that moves ground or towns; ends with 1 if a place is worse |
| `sheet.py` | Puts pictures side by side |
| `laws.py` | Checks what must hold: water, balance, slopes, rivers, grid directions, repeats, level against level. The allowed ranges are measured from real land by the same code: [`ranges.json`](ranges.json) |
| `local_climate.py`, `uneven_rain.py`, `snow_months.py` | The climate of a world beside the measured Earth: twenty places by lot in the climates that lie furthest apart, how rain differs from hill to hill, and the share of land under snow in each month by latitude |
| `spots.py` | Picks places to judge by what lies there, and five by lot |
| `why.py` | Makes a page: click a spot, read its rock, age, flows and what made it, at every level |
| `pairs.py` | Blind test: 50 shuffled pairs of ours and real land, with the key apart. Also counts the answers |
| `real.py` | Turns measured land into our tiles. The places are in [`places.json`](places.json) |
| `noise_hunt.py` | Grows a planet twice from different starting disturbances. History must change, texture must not |
| `photos.py` | Real photos of a place with the same width of ground as our pictures |
| `globe.py`, `shade.py` | Quick grey looks at a World field or a single tile |
| `tiles.cpp` | `make check`: promises of the format and of the river tree |
| `build/refined`, `refined.py` | Makes real land coarse, refines it again and compares the two: slopes, bends, waves by length, grid directions, pictures |

```sh
cd planets && make build/draw build/laws build/why sample
build/draw pelagos - 0 build/tiles out 21.875 4.486 colour=1         # stored tiles alone
build/draw pelagos ~/data 4 - out 10 20 at=16,20,24                  # a World alone, refined on demand
python3 check/real.py world earth 4 ~/data && python3 check/real.py tiles alps ~/tiles/alps
build/draw earth ~/data 4 ~/tiles/alps real 46.02 7.75
python3 check/sheet.py sheet.jpg 2 out real
python3 check/laws.py check pelagos ~/data 4 -                       # ends with 1 if a law is broken
python3 check/why.py pelagos ~/data 4 - 10 20 why.html at=12,16,20
python3 check/pairs.py make pelagos ~/data 4 - ~/data ~/tiles ~/pairs ~/key.json
```

How sure are the laws? Each of 39 places on Earth, judged by the ranges of all the others, is called broken in 58 of 1726 checks: 3.4% false alarms.

The hardest test of refinement: forget all but the 600 m cells of a real place, let `refine()` grow the rest, and look at both.

```sh
build/laws coarse earth ~/data 4 ~/tiles/canyon 36.1 -112.1 6 ~/coarse/canyon
build/draw earth ~/data 4 ~/coarse/canyon grown 36.1 -112.1 at=13,15,17 && build/draw earth ~/data 4 ~/tiles/canyon true 36.1 -112.1 at=13,15,17
```

Real data stops at 1 m (laser scans) or 30 m (all of Earth). Closer than that it looks smooth, so compare with photos there.
