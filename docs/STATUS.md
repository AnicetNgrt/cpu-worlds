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

- 30 December, 15:32 UTC: the previous agents are switched off for good. The previous game is up on its link.
- Number to beat, previous game: 0 to 3.6 pictures per second, longest gap 14 s.
- Next: hourly test flight, one-command deployment, new video stream and page, first city block.
