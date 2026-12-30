# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

- The separate test world is stopped. All work is in the live game's renderer, in its real places.
- The real renderer draws all 101 views (51 places, day and night) on our VMs, without a gateway.
- **Cost of one 1920 x 1080 picture, first drawing after the start, one VM with 16 cores, 30 December evening** (CPU-seconds, and billions of instructions, which neighbours on the same machine do not change): Gorge city at night 51 (231) and by day 47 (224), Ocean capital 28 (174), Garden town at night 26 (159), Birch wood 18 (87), Hanging city at night 17 (121), a coast at night 10 (54), fjord 9 (44), dunes 8 (33), volcano 8 (38), canyon rim 7 (38), waterfall 6 (29), pack ice 3.5 (23). The goal is 6 CPU-seconds everywhere, about 30 billion instructions, then 4, then 2. The numbers here before were too high: the measuring tool itself slowed the program.
- **On main:** haze keeps its memory from tile to tile. Same pictures to the byte, 22 to 38% fewer CPU-seconds in ten nature views.
- **Where it goes:** in nature 45 to 60% is haze and clouds, 13 to 24% ground. In cities it is spread evenly over finding walls, thin layers, light from the sky, suns and lamps, wall materials and plants: no function takes more than 7%, so parts must be replaced, not tuned.
- **Being replaced now, side by side:** haze and clouds; one shared core that finds every town's walls (today 34 versions); light and materials kept on the walls; plants; ground and water; splitting over VMs; a scene that compiles in under a minute (today 8).
- **Next:** first gains on the live link.

## Planets

**Direction:** all work goes into the live game's own renderer in [`game/scene`](../game/README.md). The simulations in `planets/` now fill its data files and replace its noise, one part at a time.
**Live for players:** nothing yet, the renderer does not go live by itself so far.
**On main, waiting for that, 20:00 CET:** Cinder's ground (craters down to 3 cm in place of a fish-scale pattern, dark lava plains, rays; 6 to 23% cheaper). Dark water without rows of green marks (3% cheaper over 13 views). Lakes stand only where rain beats evaporation: of 43,186 lakes 16,899 stay full, 5,485 are lower, 20,802 are dry; the great desert no longer looks like a sieve, but a large orange land on the far side still does. Cost about the same: 184.5 to 183.1 CPU-seconds over 53 views, the whole planet from space 3.2 to 3.5. A dry lake floor seen from 1 km costs 15 to 20% more, because dunes are drawn where there was flat water. The gain from 20.6 to 16.7, also in the message of commit 3fd90a8, was measured wrong and is withdrawn.
**Next to land:** dunes with one wind each, Aurelia from space, land without ring marks, then valleys over all of Pelagos (their file format is on main).
**Works since 18:55 CET:** 13 specialists each build and draw the real game with its live data, without towns: compile 3 minutes with clang, link 6 s, start 20 to 28 s, then about 1 s per picture on 16 cores. Clang and g++ pictures differ in up to 5% of the pixels, in near grass, not visible by eye.
**Tried and kept out:** a first square of new land (too flat), dunes that form a net seen from 6 km, a Vesper with volcanoes like beads on strings, and dunes that look like corduroy from 60 km and spread square sand patches seen from space. Their speed gain, reported here earlier, was measured on a busy machine and does not count; a clean measurement is running.
**Worst in the live game,** seen by eye: rivers are dark grooves of one width that start and stop at nothing; sand shows as yellow squares from space (now the worst thing there, climate is on it); dunes have no wind direction; cliffs look like wax; Aurelia looks like woven cloth from far.
**Found:** the live game's rain belts turn around an axis 37 degrees away from the one its seasons use.
**After that:** rain, lakes and sand on Pelagos, valleys over all its land, Vesper.
**Must not get worse:** pack ice near the ground, Canyon rim as a whole, light and water in the Fjord, the lagoon at Palm island, the first dune at Dune field.

## Platform

**One game:** the old, live game is edited in place. Its source is in [`game/`](../game/README.md), and `game/build.py` builds it: 21 views on all five planets, all right by eye.
**Live for players:** the page, by itself 15 s after a landing, back in 3 s. New today: a short menu of all 51 places with a search and a tab per planet, and H hides everything.
**Wrong now:** since 18:10 UTC the live game draws with an older renderer, 0.76.112. It switched back by itself with 6 players connected, because whole pictures came too late. The dashboard shows which one draws.
**The way out is our own version** of gateway and renderer beside the live one. Two test players moved over and back on 30 December: same place, reconnected in under half a second. The first new picture took 8 s or more on three slow VMs, which is too long. 16 better drawing VMs are being made for it, with test players only.
**Waits for that version,** on `main`: one H.264 stream in place of 12 strips (no picture lost in a small copy of the game, before 78 of 451); smooth trips (51 of 51 places passed in the last test without pictures); the ground under the players built from the same source as the picture; Cinder's new ground.
**Cost of a full HD picture** (one 16-core VM, second drawing, CPU-seconds): from space 0.4 to 4, dunes 4.3, waterfall 6, birch wood 16, gorge city 37, moon capital 39. The higher figures for live flights that stood here (69 at the dunes) were wrong: they counted work for other players and other pictures several times. There is no true live figure yet.
**Drawing VMs that wait for each other:** a new way to hand out the drawing, small pieces pulled by whoever is free, gives about twice as many pictures in first short tests on two VMs (Garden town, 0.33 to 0.50 before, 0.83 after). Not in the game yet.
**Benchmark:** first ten C++ runs of the real game, one flight, 11 VMs: 0.86 pictures per second, 0.57 to 1.16, all with the same pictures. Too uneven, because other people's VMs take processor time: noisy runs will be repeated. Then 25, 100 and 400 VMs.
**New data files** reach the game with one command, `tools/data`: 200 MB in 13 s.
**Also open:** the drawing VMs' certificates end on 3 January; the old game holds more VMs than the goal of 20.
