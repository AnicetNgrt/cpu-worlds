# Engine

Turns a camera and a world into one finished 1080p picture, on many CPU VMs, in at most 2 CPU-seconds.

- In: [planet state](../contracts/planet-state.md) and [scene](../contracts/scene.md). Out: [frame](../contracts/frame.md).
- C++20, no libraries inside the core, under 15,000 lines. It gets ported to four other languages, so keep it plain.
- Decisions with their measurements go here, a few lines each.
