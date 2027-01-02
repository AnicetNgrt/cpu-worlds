# Check

Judges the land. One path for all: simulated planets, and Earth, the Moon and Mars as measured, in the same tiles, drawn by the same renderer and put through the same laws. Runs on a VM.

| Tool | What it does |
| --- | --- |
| `points.py`, [`points.mjs`](points.mjs) | **The number that counts.** Points chosen by chance on a world, evenly by area, by day, at 8 distances from the globe to 2 m; drawn by the live game's renderer. Then numbered pictures, mixed with photographs, for judges who know nothing, and the share that looks natural. Before landing: `points.py draw WORLD 12 OUT --kind KIND --seed 7` on main and on your version, 2 minutes each |
| `build/draw` | Draws a spot from the 24 distances, straight down and at a slant, in grey and in colour. 1 to 3 s a picture on 16 cores |
| [`live-views.txt`](live-views.txt), `live.py` | The live game: 59 fixed views, the 24 distances, and a comparison of two drawings of the same views with their CPU-seconds |
| `shapes.py` | Bare grey land, ours beside a real range alike in relief, to be judged blind by its shape alone. With the keys of earlier tests it takes the same real places. `shapes.py numbers`: slopes, relief by size, streams, crests, valley floors and grid directions of a height grid beside 48 real places, in 20 s; ends with 1 if ours are outside |
| `grain.py` | Grain, smoothness and what is false in a pixel, a second a picture, for ours and for photographs. `look`: the share that is nothing but noise, and the contrast of small, middle and large shapes. `pair BEFORE AFTER`: what changed, largest first. `large` prints the same views 3 times as large for `game/draw/draw.py`, and `false` compares each pixel with the mean of the nine that it covers: that is what crawls in motion |
| `specks.py` | Single specks of land or water, under 4 pixels, in pictures from high up. For every change to a coast, before and after, in the `space-`, `continent-` and `high-` views |
| `shores.py` | Coasts that no planet has: straight inlets side by side like a comb, long straight shores, right corners. `shores.py <data>/<planet>/<level>` prints one line of JSON in 3 s; `fault` is the number of shore cells in combs, over 30 it ends with 1. The Earth, on cells of the same 15 km, has 26,235 shore cells: 10.8% straight, 19 corners, 28 in combs. |
| `walls.py` | Does the land break off somewhere without a cause? Counts cells where the ground steps up or down at once between two gentle sides, and prints the longest rows of them with their places, in some seconds: look at those first |
| `cube.py` | Does the cube grid show? Lays planes on both sides of its 12 edges and round its 8 corners and compares step and bend with the same land 8 cells further in, for any field. A few seconds; finds one face that is 10 m too high; ends with 1 if a seam shows |
| `edges.py` | Does a law leave a line along the edges of the cube? `edges.py <data>/<planet>/<level> [field ...]` holds the row of cells beside each edge against the ten rows further in, in stretches of 32 cells, for every field on land. Found the sand that piled up along 135 degrees east; ends with 1 if one shows |
| `edge.py` | Do feet and picture agree where a sheet of new land fades into the old? Finds the edge along 24 lines and compares 20,000 pairs of points in up to 48 squares, in 3 minutes. For every new sheet; ends with 1 above 1 m |
| [`walk/`](walk/README.md) | Goes through all places on foot and by picture: spots of the menu, streets, houses, water, and whether feet and picture agree. Says for each place better, same or worse than the version before. Before every landing that moves ground or towns; ends with 1 if a place is worse |
| `two_skies.cpp` | Compare vertical cloud cover with the reference climate used to pack the atlas. Both input files come from the same world second. |
| `cloud_prefix.cpp` | `make cloud_prefix`, then `PERI_NEAR_SKY=/path/to/atlas.near build/cloud_prefix`. Check wide cloud bases, projected transmittance, clear sky at cloud tops and the transition between distance and height sampling. Extending a shared ray must preserve all its earlier rows bit for bit at all three spacings. |
| `cloud_projection.cpp` | Run `make cloud_projection`, then `PERI_NEAR_SKY=/path/to/atlas.near build/cloud_projection`. Reintegrate fine columns, compare the light fields, cross rank and footprint boundaries, and check that SIMD rays agree with isolated samples. |
| `cloud_support.cpp` | Run `make cloud_support`, then `PERI_NEAR_SKY=/path/to/atlas.near build/cloud_support`. Cross cloud support and saturation at fixed material coordinates on all six faces. A jump of one density code or more, over one coverage code, a nonfinite value or an empty sample fails the check. |
| `cloud_flow.cpp` | Run `make cloud_flow`, then `PERI_NEAR_SKY=/path/to/atlas.near build/cloud_flow`. Check the area, wind drift and solar frame of each cloud family across the planet. |
| `cloud_transforms.cpp` | Run `make cloud_transforms`, then `PERI_NEAR_SKY=/path/to/atlas.near build/cloud_transforms`. Compare every weather knot and its shared volume transform with direct evaluation. |
| `cloud_sun.cpp` | Run `make cloud_sun`, then `build/cloud_sun`. Tests that direct sunlight follows edits to each cloud deck across seams and resolutions. Uses generated test volumes. |
| `cloud_stencil.cpp` | Run `make cloud_stencil`, then `PERI_NEAR_SKY=/path/to/atlas.near build/cloud_stencil`. Verify ownership and support of four-corner weather interpolation. |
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

## Judge your own change

The same places before and after, each version by an eye of its own that knows nothing. About 10 minutes on a VM with 16 cores that has the draw program.

```sh
real/get-photos.sh VM                                                         # in the private folder: photographs on your VM, ~/photos/judge and ~/photos/kinds
points.py draw pelagos 12 ~/before --kind tundra --seed 7                      # with main
points.py draw pelagos 12 ~/after  --kind tundra --seed 7 --program ~/new/draw # with yours, from your own checkout
points.py blind ~/a ~/a.json 1 20 0 ~/photos/judge ~/before                    # 12 of ours and 8 photographs in ~/a/1
points.py blind ~/b ~/b.json 1 20 0 ~/photos/judge ~/after
points.py score ~/a.json a-answers.json > a-result.json                        # and the same for b
```

- Look at both sheets yourself first. If you see no difference at a glance, no judge is needed.
- Two fresh agents, one for each folder. Each gets the text under the line in [`judge.md`](judge.md), the folder of numbered pictures and a file name for its answers. Nothing else: not what changed, not the other folder, not the key. Copy the pictures to a folder whose name says nothing.
- **Contrast only at the same height of the sun.** A sun over 45 degrees shows little of the shape of bare ground. On Cinder the contrast at 1 to 3 pixels was 0.5 to 1.7 of the photographs' with the sun under 32 degrees, and mostly 0.2 to 0.4 over 45 degrees, from 100 m and 1 km: same ground, other light. Most photographs of the Moon have long shadows.
- **Clouds and sky** have points of their own: `points.py draw pelagos 40 OUT --kind sky --seed 7`, from the ground to 1,000 km, half of them with a low sun, for every world with air.
- **The sharpest test**: `points.py pairs ~/ab ~/ab.json ~/before ~/after` takes only the pictures that changed, old and new one above the other, shuffled. Four fresh judges (`~/ab/1` to `~/ab/4`) get the text "For pairs" in `judge.md`; `points.py prefer ~/ab.json ANSWERS...` says how often it was yours, and what still gives yours away. A picture counts when three of four agree. Two judges are too few: of 10 pairs shown again to two others, 3 got the opposite verdict. Draw 120 points on Pelagos, 40 are enough elsewhere: a change of the season touched 6 of the first 40 and 47 of 120, and only the 120 showed that it was worse from space.
- `points.py compare a-result.json b-result.json` goes point by point: what was no and is yes now, the reverse, and how much is chance.
- Compare `near`. Two sets of 12 differ by chance by up to 10 on Pelagos, 20 on Cinder and Aurelia, 4 on Glacia and Vesper. Less than that is no result: draw more points. Judges of different days are strict in different ways: 40 pictures of Cinder without any change went from 26 to 34. So read `near` of the changed pictures beside `near` of the unchanged ones.
- If a judge calls more than one photograph in five computed, take another judge.
- Kinds: `node points.mjs kinds`. They work on Pelagos; on the other worlds leave `--kind` out.
- Nights: `--kind night` gives points on land with both suns 12 to 40 degrees under the horizon, on every world with ground, in turn from 1.7 m, 20 m, 300 m and 10 km.

How sure are the laws? Each of 39 places on Earth, judged by the ranges of all the others, is called broken in 58 of 1726 checks: 3.4% false alarms.

The hardest test of refinement: forget all but the 600 m cells of a real place, let `refine()` grow the rest, and look at both.

```sh
build/laws coarse earth ~/data 4 ~/tiles/canyon 36.1 -112.1 6 ~/coarse/canyon
build/draw earth ~/data 4 ~/coarse/canyon grown 36.1 -112.1 at=13,15,17 && build/draw earth ~/data 4 ~/tiles/canyon true 36.1 -112.1 at=13,15,17
```

Real data stops at 1 m (laser scans) or 30 m (all of Earth). Closer than that it looks smooth, so compare with photos there.
