# Play

The game itself: players, one clock, movement, places, fixed flights. A C++20 library without network code: [`game.h`](game.h).

## Where everything is

[`planets.json`](planets.json) is the only place with sizes, masses, spin and orbits. The engine reads it too, for the sun and for planets in the sky.

- Orbits are circles around the star or another planet. Time 0 is 1 January 2026, UTC. `phase_deg` is the angle on the orbit at time 0.
- Not in the file, because they follow from it: gravity = 4/3 · π · G · density · radius. A year = 2π · √(orbit³ / (G · mass in the middle)).
- `day_hours` is one turn against the stars. `"locked"` always shows the same face to what it circles.
- `top_m`: no ground is higher than this above the radius.
- A camera position is in the frame that turns with its planet: +Z north, +X at longitude 0. `Planets::frame` gives the turn, `Planets::sun` the direction of the sunlight.
