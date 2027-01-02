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
```

This runs the gateway's own movement code: menu trip, walk, dive from 3000 km and climb. It fails on a step through the ground, a stop on the way, 2 s without a way out, or a jump in speed. It needs the gateway's data files, and `land.node` from `game/build.py land` in `server/`.

## Rules for the picture

- The renderer must give the same picture on every VM, because one picture is drawn by several. So no `-ffast-math`, no random numbers without a fixed seed, no clock.
- Never two draws from the same dice inside one call or one expression. C++ leaves their order open, and two compilers draw two different meadows. Give each draw a name first.
- A place is one unit with its own `files.json`: the name the code includes, then the file in `game/`. Places share many files. Before you edit one, look up who else uses it: `grep -l <file> game/places/*/files.json`.

## Pixel art

Open **Pixel art** in the top bar or press F7. Picking a resolution asks the cluster to draw that many pixels. Picking a palette first starts at 480 × 270. Choose **Original** to return to the normal 1080p view. These settings are local to the browser. F8 downloads the painted PNG at the selected resolution with the camera embedded.

The same workers draw the scene and light it. The page shades the finished frame using the film palettes or a palette fetched from Lospec by link or slug. It keeps only colors from the selected palette. Short brush marks follow the light across surfaces. Fine ordered dithering preserves small details on edges. The brush pattern stays fixed to the pixel grid as frames change. The display enlarges it with sharp edges. Flight controls and menus stay at screen resolution.
