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

## Flight log

Open **Log** or press **Shift + F6**. Each time you play, the gateway saves your game controls, settings, palette colors, position and view on each physics step, the cameras sent to the renderer, frame timings and machine snapshots. **F9** marks a moment. The graph can jump to a little before the longest gap between frames. Open **Inspect frame** to step between cameras, see the tile that took the most CPU time, and compare rendering, video and browser timing. You can replay from that camera. Tile CPU time sums work across cores. It can exceed elapsed time. Machine and code measurements cover a sampling interval.

On a touchscreen, tap anywhere to restore the controls after hiding them or opening the machine map. Swipes and pinches still change the view.

**F6** starts and stops extra sampling. It can reduce frame rate. A profile adds browser animation, paint and script timings, gateway V8 stacks, per-tile costs, Linux process and thread counters, and native samples on the gateway, video dealer and rendering VMs. The browser's own JS profiler and hardware counters depend on support. Server samples can cover work for multiple players. Turning profiling off leaves the ordinary recording running.

Select a flight and a time. **Replay from here** submits the saved binary cameras, dimensions, sampling and edge settings to the live cluster and applies the recorded palette and dither width. Press **Esc** or steer to stop. The live world keeps moving. The original physics inputs are preserved for analysis. Replay follows the actual cameras even if the steering code has changed.

**Download trace** saves a gzip file of JSON lines. Join frame records on `frame`. The gateway clock in `ms` starts at connection time. Page samples keep the browser's monotonic clock. The start record and machine samples include clock references. Reconnects split a trip into segments with the same trip identifier. The gateway writes compressed chunks roughly once a second. A sudden disconnect may lose the tail. Runs are scoped to a random key in this browser's storage. Keep downloads private.

**Retry with the original world** exports up to five seconds from the selected point. Unpack the tar in a new directory. Its README identifies the release, flight and commands to run. Use the same release, maps and worker settings on a separate VM. The native reader checks the saved world stamp against the restored input files for each camera. It stops on a mismatch. Use the resulting tile times and repeat renders to investigate a slowdown. The raw images precede video encoding and the browser palette pass. CPU scheduling, other players and network delays can vary.

A maintainer with access to the private gateway archive can also take a longer interval. Set `ROOT` to the flight data directory and `ID` to the recording identifier.

```sh
node game/draw/retry.mjs list "$ROOT"
node game/draw/retry.mjs take "$ROOT" "$ID" replay --from 1500 --frames 60
```

Move the new replay directory to the test VM. Set `CPUW_DATA` to the directory containing the matching maps and run the following there.

```sh
python3 game/draw/build-retry.py
node game/draw/retry.mjs draw replay ~/cpuw-build/retry --repeats 2 --ppm
```

The gateway keeps up to 21 days of traces, with separate storage budgets of 18 GiB for logs and 84 GiB for shared world inputs. It reclaims older data under pressure. Save the original world promptly for an important case. Benchmark robots skip recording by default.

For a separate diagnostic pass, set the browser user agent to `cpuw-flight-qa` and keep the same benchmark settings, including `#bench`. Press **F6** to sample while following the route. Stop with **F6** and wait for native samples before downloading. Check for both `machineCode` and `gatewayCode` in the trace. Match page samples by `sample.frame`. On an isolated slot, run `node source/platform/deploy/builder/profiles.mjs SLOT` from the builder's game directory during the pass. The live slot already has a collector. For final timing, repeat the same route with the normal benchmark user agent and sampling off.
