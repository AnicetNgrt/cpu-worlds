# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

- Landed: triangles and voxels both draw all ten test flights: ground, grass, forest, sea, clouds, city by day and night. Exposure adapts like an eye.
- Measured on one 8-core VM, triangles, six views standing still: 0.75 to 1.42 CPU-seconds per picture (city by day 0.75, dive 1.02, night city 1.42). The goal is 2. Moving flights are being measured.
- Voxels at the grass view: 4.2 CPU-seconds, triangles 1.4 to 1.8.
- Weak: clouds look like popcorn, day shadows are too black, grass blades look plastic up close.
- Next: many VMs drawing together on the live link, then the choice between the two.

## Planets

**Direction:** all work goes into the live game's own renderer in [`game/scene`](../game/README.md). The simulations in `planets/` now fill its data files and replace its noise, one part at a time.
**Live for players:** nothing yet.
**Works since 18:45 CET:** 13 specialists each build and draw the real game with its live data, without towns: compile 4.6 min, link 6 s, start 20 to 28 s, then about 1 s per picture on 16 cores.
**Worst in the live game,** seen by eye: rivers and lakes ignore the rain, so deserts are full of lakes of one size; sand shows as yellow squares from space; dunes have no wind direction; cliffs look like wax; Aurelia looks like woven cloth from far; Cinder's ground has a fish-scale pattern.
**Found:** the live game's rain belts turn around an axis 37 degrees away from the one its seasons use.
**First in line:** Aurelia from space, Cinder's ground, Vesper's map, then rain, lakes and sand on Pelagos.
**Must not get worse:** pack ice near the ground, Canyon rim as a whole, light and water in the Fjord, the lagoon at Palm island, the first dune at Dune field.

## Platform

**One game:** the old, live game is edited in place. Its complete source (0.76.202) is in [`game/`](../game/README.md), and `game/build.py` builds it.
**Proof so far:** the program built here drew 21 views on all five planets, all right by eye. The comparison with the live link, view by view, runs now.
**Cost of a full HD picture, first measurement of the real renderer** (one 16-core VM, busy with other work, second drawing of the same view, CPU-seconds): from space 0.4 to 4, Vesper from 5 km 2.5, dunes 4.3, waterfall 6, birch wood 16, garden town 16, lava bridge 26, gorge city 37, moon capital 39. For 24 per second with 14 VMs a picture may cost 9, if no time is lost.
**Lost on the way to the player:** at the dunes 14 VMs could give about 50 pictures per second, live gave 1.3. Known so far: strangers' VMs on the same machines take up to 10 of 16 cores from some drawing VMs, and a picture waits for its slowest strip.
**Start of the renderer:** 10 minutes without a cache, 90% of it people's heads. They never change with the program, so they are now a ready folder of 3.3 GB.
**Live for players:** the page goes live by itself in 15 s, and back in 3 s. The gateway and renderer do not yet: a second version stands beside the live one and gets the running world, but has not drawn a picture yet.
**New data files** reach the live game with one command, `tools/data`: 200 MB in 13 s.
**Benchmark:** its page shows under `/compiler-race`. The first C++ flight of the real game is being drawn, no score yet.
**Wrong now:** 47 VMs are connected, the goal is 20. The drawing VMs' certificates end on 3 January.
**Next:** first picture of the second version, one video stream in place of 12 strips, drawing VMs that never wait for each other, C++ through 10 runs.
