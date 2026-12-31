# Planets

Simulates five planets from the crust up, and refines them down to 30 cm. Out: [planet state](../contracts/planet-state.md).

## Three laws

1. Noise may only be a tiny disturbance at the start of a simulation: `disturbance()` in `state/sphere.hpp`. It never directly makes a height, colour, texture, edge or mask.
2. Every scale continues the one above. The same state is refined all the way down.
3. Any spot at any zoom can say what made it.

## How it fits together

1. **Whole planet**, cells of 3.8 km on Pelagos: the topics in [`simulate/`](simulate/README.md) work on one `World`, in nature's order, repeated until settled.
2. **Tiles**: `state/pack.cpp` cuts the world into stored tiles.
3. **Refinement**: `refine(parent, x, y)` makes a child twice as fine, down to 24 cm. What each distance must show: [Pelagos](rules/pelagos.md). It is a small simulation, not decoration:
   - The rivers of the child follow the rivers of the parent. The four children of a cell drain, in the end, into the cell their parent drains into. New side streams start where enough water gathers.
   - Heights between rivers follow from wear, creep, sliding and the rock underneath.
   - Every rule reaches only a few cells, so the border of 8 is enough and neighbours match bit for bit.
4. **Materials**: one function turns the state of a spot into colour, roughness and small shapes.
5. **Plants**: grown from rules as geometry, placed by the state.

## Who owns what

| Topic | Files |
| --- | --- |
| Crust and rock | `simulate/crust.*`, `state/rocks.def` |
| Climate and air | `simulate/climate.*`, `simulate/clouds.*` |
| Rivers and slopes | `simulate/rivers.*` |
| Ice and snow, Glacia | `simulate/ice.*`, `simulate/snow.*`, `refine/snow.hpp`, `check/snow*`, `check/valleys.py`, `simulate/glacia.cpp`, `live/glacia_*`, `rules/glacia.md` |
| Wind and sand | `simulate/wind.*`; dunes of a region: `simulate/dunes.cpp`; kinds of dunes for a whole planet: `simulate/dune_kinds.cpp`, laid out by `live/dunes.cpp` |
| Coasts and water | `simulate/coast.*`, `materials/water.*` |
| Volcanoes, Vesper | `simulate/lava.*`, `simulate/vesper.cpp`, `rules/vesper.md`; lava lakes: `game/scene/render/lakes.hpp`, `lake-crust.hpp` |
| Impacts, Cinder | `simulate/impacts.*`, `simulate/cinder.cpp`, `rules/cinder.md` |
| Gas planet and rings, Aurelia | `simulate/gas.*`, `simulate/rings.*`, `simulate/aurelia.cpp`, `rules/aurelia.md` |
| Soil and plants | `simulate/plants.*`, `plants/`, `state/plants.def` |
| Materials | `materials/` |
| Refinement | `refine/` |
| Critic, offline pictures, laws, "why" tool | `check/` |
| Lead: format, order of the simulation, whole Pelagos | `state/`, `simulate/pelagos.cpp`, `rules/pelagos.md` (each topic adds its own section) |

Adding a layer or a field to a shared list is fine for everyone. Say so in the commit message.
