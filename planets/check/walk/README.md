# Walk

Goes through all places, on foot and by picture, and says for each: better, same or worse than the version before. For every landing that moves ground or towns. Runs on a VM with 16 cores and 32 GB, with the live game's data in `~/cpuw-data`, numpy and pillow.

```sh
check/walk/walk.py build ~/before/game ~/built/before     # once for each version, 2 to 4 minutes: the ground for the feet, the renderer with distances, all from that version's source
check/walk/walk.py build ~/after/game ~/built/after
check/walk/walk.py run ~/before/game ~/built/before ~/walk/before
check/walk/walk.py run ~/after/game ~/built/after ~/walk/after           # 7 minutes. Or only some: ... rim-city gorge
check/walk/walk.py compare ~/walk/before ~/walk/after                    # ends with 1 if a place is worse
check/walk/walk.py show ~/walk/after                                     # what is wrong in one version, worst first
```

| File | What it does |
| --- | --- |
| `walk.mjs` | The gateway's own movement code goes there by menu, comes down and walks 20 stretches, 12 of them in streets drawn by lot. It asks the game's ground, floors and walls about every spot of the menu, the paving, the houses and their doors, the stairs, the landing pads, the berths and 6,000 columns of ground under the town. By the sea it also lays sixteen lines across the shore. On Pelagos it picks up to 16 wild trees that stop a body |
| `look.cpp` | The game's own renderer, which also gives the distance of every pixel |
| `walk.py` | Starts both and compares feet and picture: straight down from the eye after each stretch, and at up to 200 level points of floor around it. Writes `table.json` and a picture for every second stretch. `run --large` adds six pictures of 1920 x 1080: from 2 km, from 200 m by day and night, from the edge of the town, from a street by day and night |

What counts as a fault, and how much it must change to count, stands in `KINDS` in `walk.py`. The same points are used for every version, so noise is small. `compare` also calls a place worse if more than half of its paving, houses, stairs or walls are gone, and names the places whose pictures changed most. A number is not a verdict: look at the picture that `table.json` names.

What the lists of a town name one by one, and what counts as wrong there:

| Part | Where from | Wrong |
| --- | --- | --- |
| Doors | `house` in `place.txt`, on the side of the street | ground more than 0.5 m over the threshold, a drop of more than 0.6 m, no room for a body |
| Stairs | `way` with an odd number | an end that meets no other way and lies more than 0.6 m over or under the ground, steeper than 35 degrees |
| Landing pads | `air/flights.tab` | the ground round it 0.5 m off its level, a slope, a roof within 60 m |
| Berths | `berths.tsv` | on dry land, no quay within 24 m |
| Shore | the water line nearest to the arrival, 16 lines 8 m apart, without quays | plants where waves reach (under 1 m over the sea, or within 3 m of the water and under 4 m); less than half of what the version before had: metres of bare beach before the first plants, metres of shore lower than 1 m, foam in the last 10 m of water |
| Trees | the gateway's own trunks over 3 m, within 400 m of the middle of a town or 60 m of an arrival, each seen from 5 m; those in a street, a wall or a doorway first | a trunk that stops a body and is not in the picture; a trunk in the picture that stands in a street, a wall or a doorway |
| Arrivals | every spot of the menu entry (`eye`, `days`, `more`, `far`), through the gateway's own `visit` | less than 1 m over the ground, or something within 3 m on a tenth of the view |

What it does not know: lifts, no town lists them. Doors and houses of towns that are one shape instead of a list: for these it counts gaps under walls that are too low to stand in. In towns that float it also takes water and garden beds for floor, so the feet of the wheel look worse than they are; only the change counts there.
