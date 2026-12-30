# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

- Landed: frame and scene contracts version 1, import check, stand-in planet and city block, ten test flights, measuring program with the six stage costs.
- Measured: VMs of one player must share a region (0.5 to 1 ms, against 6 to 30 ms). Hardware counters work on the VMs.
- Now: triangles and voxels side by side on the same flights. Air and water, and splitting between VMs, are built for either.

## Planets

**On main, 30 December, 16:25 UTC:** the [planet state format](../contracts/planet-state.md); climate from a solve of the moving air; rivers and slopes over a whole planet; glaciers and a snow rule; dune fields; shores and a water surface; lava; the moon Cinder from 129,000 impacts; first rings, jets and clouds of Aurelia; birch, oak, spruce and grass as geometry; one [materials function](../planets/materials/README.md); refining down to 24 cm; a renderer, laws and the "why" tool.
**Live for players:** nothing yet. The engine does not call any of it so far.
**Numbers:** rivers take 100 s for the whole planet in 15 km cells. Materials take 23 to 32 ns per pixel at 3 m and up to 181 at 0.3 mm (goal 60). Colour stays within 6% and brightness within 25% between distances (goal 5%).
**Still fake:** refined hills look like melted clay with nothing new nearer than 16 m; rock colours are bland; dunes and volcanoes too even. Full list, worst first: [findings](../planets/check/FINDINGS.md).
**Late:** the crust of Pelagos, so whole Pelagos waits.
**Next:** whole Pelagos in grey, then one region at all 24 distances.

## Platform

- 30 December, 15:32 UTC: the previous agents are switched off for good. The previous game is up on its link.
- Number to beat, previous game: 0 to 3.6 pictures per second, longest gap 14 s.
- Next: hourly test flight, one-command deployment, new video stream and page, first city block.
