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

**For players:** the user's link still shows the previous game. The new game with the real engine is on a private preview link, and every landing goes there by itself.
**To beat, previous game, 16:05 UTC:** 1.4 pictures per second in the middle of ten places, longest gap 5.5 s.
**Deployment:** 84 s from landing to visible for the newest release, 20 to 48 s for smaller ones. Failed releases went back by themselves.
**Space to ground on Pelagos**, simple grey method, one flight each: 3.1 to 4.1 pictures per second without workers, 10.5 with one, 15.2 with two, 19.6 with three. Near the ground 0.4, 1.0, 2.0 and 2.6: there one picture costs 20 to 34 CPU-seconds, the contract allows 2.
**Video:** one stream, every picture shown (12,552 of 12,552 over ten flights with the stand-in engine), longest gap 297 ms. Not tried on a real iPhone.
**Wrong now:** near the ground the camera can be under the terrain. With more players than VMs, the extra players get no picture.
**Cities:** the first block of Garden town is exported with bricks, paving, lamps and shops behind glass, and looks close to the previous game by day and night. Not in the game yet.
**Next:** ten landings in a row that players do not notice, all of Garden town and Gorge city, the flights again with triangles.
