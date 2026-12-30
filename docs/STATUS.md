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

**One game:** the old, live game is edited in place. Its complete source (0.76.202) is in [`game/`](../game/README.md): page, gateway, worker, renderer, core, 42 places, simulation, settings.
**Proof so far:** `game/build.py` builds the whole program. Scene, core, ring and traffic are byte for byte the live ones, and so are the two places tried with their original texts. The other places differ by the folder names we took out. Bow city lost its recorded profile and is built plainly. Twenty views against the live link are next.
**Live on the user's link, 30 December 18:29 CET:** the line at the bottom says how to go up and down. It took 15 s from landing to link, and 3 s to go back. Only the page goes live by itself so far, the gateway and renderer do not.
**To beat, live game, 17:05 UTC:** 0.25 to 1.9 pictures per second at the first five places, longest gap 8.1 s. One of the later flights failed.
**Build times:** a place 2 minutes, the scene 7.5 minutes in one file, the link 4 s. The scene breaks the 5 minute goal until it is split.
**Benchmark:** at today's speed all flights in C++, Odin, FTLC and Blood would take about 28 hours on 400 VMs. Rattle has never finished one. So 30 of 720 pictures per flight get timed first, starting with C++.
**Wrong now:** 47 VMs are connected, the goal is 20. The certificates of the drawing VMs end on 3 January, new ones are planned before that.
**Next:** a second gateway beside the live one, so that renderer changes go live by themselves; one video stream instead of 12 strips; movement test over all places.
