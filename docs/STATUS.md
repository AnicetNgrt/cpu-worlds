# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

- Landed: triangles and voxels both draw all ten test flights: ground, grass, forest, sea, clouds, city by day and night. Exposure adapts like an eye.
- Measured on one 8-core VM, triangles, six views standing still: 0.75 to 1.42 CPU-seconds per picture (city by day 0.75, dive 1.02, night city 1.42). The goal is 2. Moving flights are being measured.
- Voxels at the grass view: 4.2 CPU-seconds, triangles 1.4 to 1.8.
- Weak: clouds look like popcorn, day shadows are too black, grass blades look plastic up close.
- Next: many VMs drawing together on the live link, then the choice between the two.

## Planets

**On main, 30 December, 16:25 UTC:** the [planet state format](../contracts/planet-state.md); climate from a solve of the moving air; rivers and slopes over a whole planet; glaciers and a snow rule; dune fields; shores and a water surface; lava; the moon Cinder from 129,000 impacts; first rings, jets and clouds of Aurelia; birch, oak, spruce and grass as geometry; one [materials function](../planets/materials/README.md); refining down to 24 cm; a renderer, laws and the "why" tool.
**Live for players:** nothing yet. The engine does not call any of it so far.
**Numbers:** rivers take 100 s for the whole planet in 15 km cells. Materials take 23 to 32 ns per pixel at 3 m and up to 181 at 0.3 mm (goal 60). Colour stays within 6% and brightness within 25% between distances (goal 5%).
**Still fake:** refined hills look like melted clay with nothing new nearer than 16 m; rock colours are bland; dunes and volcanoes too even. Full list, worst first: [findings](../planets/check/FINDINGS.md).
**First whole Pelagos** from plates to rivers in 15 km cells, 5 minutes after the crust, in grey. Plates, ridges and arcs read as real. Coasts and old ridges still have saw teeth, and most land is one high rough table without great plains.
**Next:** the same at 3.8 km, then one region at all 24 distances.

## Platform

**One game:** the old, live game is edited in place. Its complete source (0.76.202) is in [`game/`](../game/README.md): page, gateway, worker, renderer, core, 42 places, simulation, settings.
**Proof so far:** `game/build.py` builds the whole program. Scene, core, ring and traffic are byte for byte the live ones, and so are the two places tried with their original texts. The other places differ by the folder names we took out. Bow city lost its recorded profile and is built plainly. Twenty views against the live link are next.
**Live on the user's link, 30 December 18:29 CET:** the line at the bottom says how to go up and down. It took 15 s from landing to link, and 3 s to go back. Only the page goes live by itself so far, the gateway and renderer do not.
**To beat, live game, 17:05 UTC:** 0.25 to 1.9 pictures per second at the first five places, longest gap 8.1 s. One of the later flights failed.
**Build times:** a place 2 minutes, the scene 7.5 minutes in one file, the link 4 s. The scene breaks the 5 minute goal until it is split.
**Benchmark:** at today's speed all flights in C++, Odin, FTLC and Blood would take about 28 hours on 400 VMs. Rattle has never finished one. So 30 of 720 pictures per flight get timed first, starting with C++.
**Wrong now:** 47 VMs are connected, the goal is 20. The certificates of the drawing VMs end on 3 January, new ones are planned before that.
**Next:** a second gateway beside the live one, so that renderer changes go live by themselves; one video stream instead of 12 strips; movement test over all places.
