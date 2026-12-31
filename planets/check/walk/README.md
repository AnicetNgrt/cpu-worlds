# Walk

Goes through all 51 places, on foot and by picture, and says for each: better, same or worse than the version before. For every landing that moves ground or towns. Runs on a VM with 16 cores and 32 GB, with the live game's data in `~/cpuw-data`, numpy and pillow.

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
| `walk.mjs` | The gateway's own movement code goes there by menu, comes down and walks 20 stretches, 12 of them in streets drawn by lot. It asks the game's ground, floors and walls about every spot of the menu, the paving, the houses and 6,000 columns of ground under the town |
| `look.cpp` | The game's own renderer, which also gives the distance of every pixel |
| `walk.py` | Starts both and compares feet and picture: straight down from the eye after each stretch, and at up to 200 level points of floor around it. Writes `table.json` and a picture for every second stretch. `run --large` adds six pictures of 1920 x 1080: from 2 km, from 200 m by day and night, from the edge of the town, from a street by day and night |

What counts as a fault, and how much it must change to count, stands in `KINDS` in `walk.py`. The same points are used for every version, so noise is small. A number is not a verdict: look at the picture that `table.json` names.

What it does not know: doors (it takes a house whose ground lies half a metre over its street level on all four sides), and houses of towns that are one shape instead of a list. For these it counts gaps under walls that are too low to stand in. In towns that float it also takes water and garden beds for floor, so the feet of the wheel look worse than they are; only the change counts there.
