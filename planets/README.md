# Planets

Simulates five planets from the crust up, and refines them down to 30 cm.

- Out: [planet state](../contracts/planet-state.md).
- `rules/`: what each planet is made of and what follows from it, with sources.
- `simulate/`: big offline simulations. They run on VMs and store their results there.
- `refine/`: fine detail from the stored state, linked into the engine. C++20, no libraries.
- `check/`: tests against real laws and real elevation data, and the "why" tool.
- Noise may only be a tiny disturbance at the start of a simulation.
