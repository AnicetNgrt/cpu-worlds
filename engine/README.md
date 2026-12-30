# Engine

Turns a camera and a world into one finished 1080p picture, on many CPU VMs, in at most 2 CPU-seconds.

- In: [planet state](../contracts/planet-state.md) and [scene](../contracts/scene.md). Out: [frame](../contracts/frame.md).
- C++20, no libraries inside the core, under 15,000 lines. It gets ported to four other languages, so keep it plain.

| Folder | What |
| --- | --- |
| `shared/` | Vectors, camera, threads, stage costs, finished picture, scene reader |
| `import/` | Checks objects and placements |
| `test/` | Stand-in planet, plain city block, ten flights, measuring program |
| `triangles/`, `voxels/` | The two methods being compared. One will be deleted |
| `air/` | Air, clouds and water. Works with either method |
| `cluster/` | Splitting the picture between VMs and joining it |

## Rules for code

- Same input, same picture: no fast-math, no `rcp14` or `rsqrt14`, nothing that depends on which thread ran first or on earlier pictures.
- Build and run on VMs: `make -j8 all`, `make check`, `build/bench-NAME --scene build/block/places.json --flight grass --at 5 --png FOLDER`.

## Decisions

- 30 December: VMs of one player must be in one region. 0.5 to 1 ms round trip inside a region, 6 to 30 ms between regions, measured on 8 VMs.
