# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

- The separate test world is stopped. All work is in the live game's renderer, in its real places.
- The real renderer draws all 101 views (51 places, day and night) on our VMs, without a gateway.
- **CPU-seconds for one 1920 x 1080 picture, 30 December, one VM with 16 cores:** Gorge city at night 62 to 86, Wheel city at night 57 to 67, Garden town 39, Gorge city 37, Wheel city 35, Ocean capital 31, Hanging city 27, Birch wood 19, waterfall 16, volcano 14, canyon rim 14, pack ice 11, dunes 9. The goal is 6 everywhere, then 4, then 2.
- **Where it goes:** in nature 45 to 60% is haze and clouds, 13 to 24% ground. In cities it is spread evenly over finding walls, thin layers, light from the sky, suns and lamps, wall materials and plants: no function takes more than 7%, so parts must be replaced, not tuned.
- **Being replaced now, side by side:** haze and clouds; one shared core that finds every town's walls (today 34 versions); light and materials kept on the walls; plants; ground and water; splitting over VMs; a scene that compiles in under a minute (today 8).
- **Next:** first gains on the live link.

## Planets

**Direction:** all work goes into the live game's own renderer in [`game/scene`](../game/README.md). The simulations in `planets/` now fill its data files and replace its noise, one part at a time.
**Live for players:** nothing yet, the renderer does not go live by itself so far.
**On main, waiting for that, 19:45 CET:** Cinder's ground (craters down to 3 cm in place of a fish-scale pattern, dark lava plains, rays; 6 to 23% cheaper). Dark water without rows of green marks (3% cheaper over 13 views). Lakes stand only where rain beats evaporation: of 43,186 lakes 16,899 stay full, 5,485 are lower, 20,802 are dry; Pelagos from space 20.6 to 16.7 CPU-seconds.
**Next to land:** dunes with one wind each, Aurelia from space, land without ring marks, then valleys over all of Pelagos (their file format is on main).
**Works since 18:55 CET:** 13 specialists each build and draw the real game with its live data, without towns: compile 3 minutes with clang, link 6 s, start 20 to 28 s, then about 1 s per picture on 16 cores. Clang and g++ pictures differ in up to 5% of the pixels, in near grass, not visible by eye.
**Tried and kept out:** a first square of new land (too flat), dunes that form a net seen from 6 km, a Vesper with volcanoes like beads on strings, and dunes that look like corduroy from 60 km and spread square sand patches seen from space. Their speed gain, reported here earlier, was measured on a busy machine and does not count; a clean measurement is running.
**Worst in the live game,** seen by eye: rivers are dark grooves of one width that start and stop at nothing; sand shows as yellow squares from space; dunes have no wind direction; cliffs look like wax; Aurelia looks like woven cloth from far.
**Found:** the live game's rain belts turn around an axis 37 degrees away from the one its seasons use.
**After that:** rain, lakes and sand on Pelagos, valleys over all its land, Vesper.
**Must not get worse:** pack ice near the ground, Canyon rim as a whole, light and water in the Fjord, the lagoon at Palm island, the first dune at Dune field.

## Platform

**One game:** the old, live game is edited in place. Its complete source (0.76.202) is in [`game/`](../game/README.md), and `game/build.py` builds it.
**Proof so far:** the program built here drew 21 views on all five planets, all right by eye. The comparison with the live link, view by view, runs now.
**Cost of a full HD picture, first measurement of the real renderer** (one 16-core VM, busy with other work, second drawing of the same view, CPU-seconds): from space 0.4 to 4, Vesper from 5 km 2.5, dunes 4.3, waterfall 6, birch wood 16, garden town 16, lava bridge 26, gorge city 37, moon capital 39. For 24 per second with 14 VMs a picture may cost 9, if no time is lost.
**Lost on the way to the player,** live flight at 18:05 UTC with 6 players connected: the 14 drawing VMs used about 50 of 224 cores, strangers' VMs took 28 more, the rest waited for the slowest strip. And a picture costs far more than its drawing while the camera moves: dunes 69 CPU-seconds in place of 4.3, waterfall 39 in place of 6. A new way to hand out the drawing is being built: small pieces, pulled by whoever is free.
**Start of the renderer:** 10 minutes without a cache, 90% of it people's heads. They never change with the program, so they are now a ready folder of 3.3 GB.
**Live for players:** the page goes live by itself in 15 s, and back in 3 s. The gateway and renderer do not yet. A second version stands beside the live one, fed by the live world, and drew its first picture at 18:04 UTC. The switch for players is being built.
**New data files** reach the live game with one command, `tools/data`: 200 MB in 13 s.
**Benchmark:** the page the user knows is back under `/compiler-race`, fed by the new queue. The first 10 C++ runs of the real game are under way on 11 VMs, no score yet.
**Wrong now:** 47 VMs are connected, the goal is 20. The drawing VMs' certificates end on 3 January.
**Next:** test players on the second version, then 16 quiet VMs for it; one video stream in place of 12 strips, drawing VMs that never wait for each other, C++ through 10 runs.
