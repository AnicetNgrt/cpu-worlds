# The game

This is the code of the live game, version 0.76.202. Everyone edits it here, and a landing on `main` brings it to the players.

| Folder | What it is |
| --- | --- |
| [`page/`](page/) | What the browser loads: 13 files. `flight.js` steers, `tiles.js` shows the picture, `zoom.js` and `loadmap.js` are panels |
| [`server/`](server/) | The gateway, `main.mjs`. It holds the players, moves them, tells the dealer (`stream/`) what each one sees and sends the pictures to the page |
| [`worker/`](worker/) | The program on every drawing VM, `server/main.cpp`. It pulls pieces from the dealer and draws them with the renderer |
| [`scene/`](scene/) | The renderer: `render/scene.cpp` and about 680 headers. Land, sea, air, clouds, plants, rock, light. Compiled in 28 parts side by side: [`parts/`](scene/parts/), explained in [`parts.hpp`](scene/render/parts.hpp) |
| [`core/`](core/) | The part of the renderer written in Rattle: terrain heights, surfaces, haze, water. `entry.h` is its door |
| [`places/`](places/) | Towns and ships, each compiled on its own. [`places.json`](places/places.json) lists them |
| [`cable/`](cable/), [`traffic/`](traffic/) | The ring and its cars, and the traffic between towns |
| [`land/`](land/) | The ground for the gateway, compiled from the scene's own files, so that players stand on what they see |
| [`sim/`](sim/) | Weather, storms, towns, orbits and ice: programs without a clock, and `publish.mjs`, which hands their states on when they are due. The same runs on two VMs, so one can go |
| [`settings/`](settings/), [`config.json`](config.json) | Every setting that runs live. `{game}` is the game's folder, `{cache}` the worker's cache |
| [`data.json`](data.json) | The maps and other data files that this version needs, with size and SHA-256. They stay on the VMs, 5 GB. The gateway and every program that draws end with `MAP MISSING` when one of them is not there or has another size. `tools/check` refuses a setting that leads to a map not listed here |

## Build

On an Ubuntu 24.04 VM with g++ 13, clang 18, binutils 2.42 and the Rattle toolchain:

```sh
game/build.py               # everything, into ~/cpuw-build: worker, draw, deal, land.node
game/build.py scene gorge   # only these, to try a change
```

Unchanged parts are reused: a change in one place takes about 2 minutes, in the scene up to 3 (only the parts that the change reaches), and the link 4 seconds. The same source gives the same program, byte for byte.
The core only needs its compiler when `core/` changes. Until then the builder VM has it ready.

## Look at it

```sh
game/draw/draw.py views.txt pictures/     # one view a line: dunes 0 dune-field 3000 20 0 25
```

This draws with the real renderer, without a gateway, and prints CPU-seconds per picture. The line above reads: name, planet, place (or `lat,lon`), metres above ground, degrees down, degrees turned, height of the sun. See [`draw/views.mjs`](draw/views.mjs).

## Fly it without pictures

```sh
node game/test/travel.mjs                 # all 51 places in about a minute on 16 CPUs with 32 GB
node game/test/travel.mjs gorge --trace   # one place, two lines a second
node game/test/routes.mjs                 # guided arrivals, straight segments and camera coverage
```

This runs the gateway's own movement code: menu trip, walk, dive from 3000 km and climb. It fails on a step through the ground, a stop on the way, 2 s without a way out, or a jump in speed. It needs the gateway's data files, and `land.node` from `game/build.py land` in `server/`.

## Rules for the picture

- The renderer must give the same picture on every VM, because one picture is drawn by several. So no `-ffast-math`, no random numbers without a fixed seed, no clock.
- Never two draws from the same dice inside one call or one expression. C++ leaves their order open, and two compilers draw two different meadows. Give each draw a name first.
- A place is one unit with its own `files.json`: the name the code includes, then the file in `game/`. Places share many files. Before you edit one, look up who else uses it: `grep -l <file> game/places/*/files.json`.

## Pixel art

Press F7 or open **Pixel art** in the top bar. Pick an output resolution and a palette, or paste a Lospec link or slug. Picking a palette first starts at 480 × 270. Choose **Original** to return to the normal 1080p view. F8 downloads the painted PNG at the selected resolution with the camera embedded. The HUD, labels and menus use the finest 960 × 540 grid and the selected inks. Without a readable palette they use black, gray and white. The original bitmap lettering comes from [console-font.py](draw/console-font.py).

Press **M** to navigate. Choose a world and a category, or type to search the whole system. Use the arrow keys and Enter to fly. Escape clears a search, then closes the menu.

- **Samples per pixel** averages fully lit colors before matching inks. One draws the chosen grid directly. Four uses a 2 × 2 square. Eight uses the perimeter of a 3 × 3 square. Sixteen uses a 4 × 4 square. The menu shows the actual resolution the cluster draws. Larger cameras cost more time.
- **Nearest edges** keeps the foreground sharp. A depth jump inside a sample square marks an edge. The cluster ranks these pixels by distance across the whole frame. On the closest 1–100% it uses just the nearest sample. At one sample per pixel this control has no effect.
- **Dither width** runs from 0% for solid inks to 100% for the widest blend. Where two ink colors meet on a gradient, the band follows the shorter run of solid color on either side, measured along the gradient. Tight steps get narrow bands. Patterns stay on a one-pixel grid. Every output pixel has a same-color neighbor and belongs to the palette.

**Reset** restores four samples, the nearest 10% and a 24% band. The browser remembers your choices. A link can set them with `samples=4&edges=10&ditherWidth=24` in the fragment. Older `dither=0`, `1` and `2` links select 0%, 24% and 36% respectively.

The player uses the camera glow and the direction and contrast of highlights to distinguish diffuse light, rough surfaces, reflections, bright spots and fine contours. This estimates the material from its appearance. The stream carries no per-pixel material ID. The brush pattern stays fixed to the pixel grid as frames change.

The 4 × 4 tiles represent all whole-cell proportions. The palette search minimizes squared color distance plus a small contrast cost. The film palettes use OKLab. Imported palettes use a display blend with lightness and two color differences. A lower bound discards combinations that cannot win. For each area split the page has the pattern with the highest texture score in each lighting profile. Run `node game/test/dithers.mjs` to enumerate every arrangement and check those choices. `node game/test/mixtures.mjs` checks the fast search against exhaustive pairs, trios and proportions. `node game/test/pigment.mjs` checks the finished pixels.
