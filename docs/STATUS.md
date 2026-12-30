# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

- Landed: frame and scene contracts version 1, import check, stand-in planet and city block, ten test flights, measuring program with the six stage costs.
- Measured: VMs of one player must share a region (0.5 to 1 ms, against 6 to 30 ms). Hardware counters work on the VMs.
- Now: triangles and voxels side by side on the same flights. Air and water, and splitting between VMs, are built for either.

## Planets

**On main:** the [planet state format](../contracts/planet-state.md), version 1, with readers in C++ and Python, sample tiles (`cd planets && make sample`), whole-planet storage, and a tool that cuts a planet into tiles.
**Live for players:** nothing yet.
**Numbers:** 11 sample tiles from 240 m to 24 cm cells. Children average back to their parents within 2 mm, and borders match exactly.
**Still fake:** the sample shows the grid in its valleys, and refining only smooths.
**Next:** 13 topics run in parallel. First whole Pelagos in grey, then one region at all 24 distances.

## Platform

- 30 December, 15:32 UTC: the previous agents are switched off for good. The previous game is up on its link.
- Number to beat, previous game: 0 to 3.6 pictures per second, longest gap 14 s.
- Next: hourly test flight, one-command deployment, new video stream and page, first city block.
